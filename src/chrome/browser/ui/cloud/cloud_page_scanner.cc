// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_page_scanner.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "base/functional/bind.h"
#include "base/json/json_reader.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversion_utils.h"
#include "chrome/browser/ui/cloud/cloud_scanner_script.h"
#include "chrome/browser/ui/cloud/cloud_terminals.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/web_contents.h"
#include "content/public/common/isolated_world_ids.h"
#include "third_party/skia/include/core/SkBitmap.h"
#include "ui/gfx/geometry/size.h"
#include "url/gurl.h"

namespace cloud {

namespace {

// The isolated world the scanner lives in.
constexpr int32_t kWorldId = content::ISOLATED_WORLD_ID_CONTENT_END + 7;
constexpr size_t kMaxResult = 256 * 1024;
constexpr size_t kMaxDetections = 100;
constexpr size_t kMaxImages = 6;
constexpr uint32_t kMaxImageSize = 2048;
constexpr base::TimeDelta kPoll = base::Milliseconds(700);

bool HostIs(std::string_view host, std::string_view site) {
  return host == site || (host.size() > site.size() && host.ends_with(site) &&
                          host[host.size() - site.size() - 1] == '.');
}

// A display name with controls, bidi overrides and format characters taken
// out, at most `max_chars` characters.
std::string CleanName(const std::string* in, size_t max_chars) {
  std::string out;
  if (!in || !base::IsStringUTF8(*in)) {
    return out;
  }
  size_t chars = 0;
  for (size_t i = 0; i < in->size() && chars < max_chars;) {
    base_icu::UChar32 c;
    if (!base::ReadUnicodeCharacter(*in, &i, &c)) {
      break;
    }
    ++i;
    if (c < 0x20 || (c >= 0x7f && c <= 0x9f) || (c >= 0x200b && c <= 0x200f) ||
        (c >= 0x2028 && c <= 0x202e) || (c >= 0x2060 && c <= 0x206f) ||
        c == 0xfeff || c == 0xfffc || c == 0xfffd) {
      continue;
    }
    base::WriteUnicodeCharacter(c, &out);
    ++chars;
  }
  return std::string(base::TrimWhitespaceASCII(out, base::TRIM_ALL));
}

}  // namespace

bool IsXHandle(std::string_view s) {
  return !s.empty() && s.size() <= 15 &&
         std::ranges::all_of(s, [](char c) {
           return base::IsAsciiAlphaNumeric(c) || c == '_';
         });
}

std::optional<std::string> SiteOf(const GURL& url, bool scan_generic) {
  if (!url.SchemeIsHTTPOrHTTPS() || !url.has_host()) {
    return std::nullopt;
  }
  const std::string_view host = url.host();
  if (HostIs(host, "x.com") || HostIs(host, "twitter.com")) {
    return "x";
  }
  if (host == "web.telegram.org") {
    return "telegram";
  }
  if (HostIs(host, "discord.com")) {
    return "discord";
  }
  if (!scan_generic || IsAddressHeavyHost(host)) {
    return std::nullopt;
  }
  return "web";
}

namespace {

// Who posted `d` and when.
Detection PostOf(const base::DictValue& d) {
  Detection post;
  // X handles are strict; other sites' names are display text.
  post.author = CleanName(d.FindString("author"), 40);
  post.post = CleanName(d.FindString("post"), 40);
  if (std::optional<double> ts = d.FindDouble("ts");
      ts && std::isfinite(*ts) && *ts > 1.4e12 && *ts < 4.1e12) {
    post.post_ms = *ts;
  }
  post.quoted = d.FindBool("quoted").value_or(false);
  post.ad = d.FindBool("ad").value_or(false);
  return post;
}

}  // namespace

std::optional<Drain> ParseDrain(const base::Value& value) {
  if (!value.is_string() || value.GetString().size() > kMaxResult) {
    return std::nullopt;
  }
  const std::optional<base::Value> parsed = base::JSONReader::Read(
      value.GetString(), base::JSON_PARSE_CHROMIUM_EXTENSIONS);
  const base::DictValue* dict = parsed ? parsed->GetIfDict() : nullptr;
  if (!dict || dict->FindInt("v") != 1) {
    return std::nullopt;
  }
  Drain drain;
  if (const std::string* path = dict->FindString("path")) {
    drain.page.path = CleanName(path, 64);
  }
  if (const std::string* ready = dict->FindString("ready")) {
    drain.page.ready = *ready == "complete";
  }
  if (std::optional<double> mut = dict->FindDouble("mut");
      mut && std::isfinite(*mut)) {
    drain.page.last_mutation_ms = *mut;
  }
  if (const base::ListValue* images = dict->FindList("images")) {
    for (const base::Value& item : *images) {
      const base::DictValue* d = item.GetIfDict();
      const std::string* src = d ? d->FindString("src") : nullptr;
      if (!src || src->size() > 2048 || drain.images.size() >= kMaxImages) {
        continue;
      }
      GURL url(*src);
      if (url.SchemeIs("https") || url.SchemeIsBlob()) {
        drain.images.push_back({std::move(url), PostOf(*d)});
      }
    }
  }
  const base::ListValue* items = dict->FindList("items");
  if (!items) {
    return drain;
  }
  for (const base::Value& item : *items) {
    if (drain.detections.size() >= kMaxDetections) {
      break;
    }
    const base::DictValue* d = item.GetIfDict();
    const std::string* ca = d ? d->FindString("ca") : nullptr;
    if (!ca || ca->size() > 64) {
      continue;
    }
    const std::optional<Chain> chain = ClassifyCa(*ca);
    if (!chain || ca->find_first_of(" \t\r\n") != std::string::npos) {
      continue;
    }
    Detection detection = PostOf(*d);
    detection.ca = *ca;
    detection.chain = *chain;
    drain.detections.push_back(std::move(detection));
  }
  return drain;
}

CloudPageScanner::CloudPageScanner(content::WebContents* contents,
                                   Sink* sink)
    : content::WebContentsObserver(contents), sink_(sink) {
  timer_.Start(FROM_HERE, kPoll, this, &CloudPageScanner::Tick);
}

CloudPageScanner::~CloudPageScanner() = default;

void CloudPageScanner::PrimaryPageChanged(content::Page& page) {
  // A new document has no script yet.
  injected_site_.clear();
  in_flight_ = false;
}

void CloudPageScanner::Tick() {
  content::WebContents* const contents = web_contents();
  if (in_flight_ || !contents || contents->IsBeingDestroyed() ||
      contents->IsLoading()) {
    return;
  }
  if (contents->GetVisibility() != content::Visibility::VISIBLE) {
    return;
  }
  content::RenderFrameHost* const frame = contents->GetPrimaryMainFrame();
  if (!frame || !frame->IsRenderFrameLive()) {
    return;
  }
  const std::optional<std::string> site =
      SiteOf(contents->GetLastCommittedURL(), sink_->ScanGeneric());
  if (!site) {
    injected_site_.clear();
    return;
  }
  if (injected_site_ != *site) {
    Inject(*site);
    return;
  }
  in_flight_ = true;
  frame->ExecuteJavaScriptInIsolatedWorld(
      DrainExpression(sink_->ReadImages()),
      base::BindOnce(&CloudPageScanner::OnDrained, weak_factory_.GetWeakPtr()),
      kWorldId);
}

void CloudPageScanner::Inject(const std::string& site) {
  content::RenderFrameHost* const frame =
      web_contents()->GetPrimaryMainFrame();
  injected_site_ = site;
  in_flight_ = true;
  frame->ExecuteJavaScriptInIsolatedWorld(
      ScannerScript(site),
      base::BindOnce(
          [](base::WeakPtr<CloudPageScanner> self, base::Value) {
            if (self) {
              self->in_flight_ = false;
            }
          },
          weak_factory_.GetWeakPtr()),
      kWorldId);
}

void CloudPageScanner::OnDrained(base::Value result) {
  in_flight_ = false;
  content::WebContents* const contents = web_contents();
  if (!contents) {
    return;
  }
  if (result.is_none()) {
    // The document lost the script (a new document without a page change
    // notification): inject again.
    injected_site_.clear();
    return;
  }
  std::optional<Drain> drain = ParseDrain(result);
  if (!drain) {
    return;
  }
  const GURL& url = contents->GetLastCommittedURL();
  const std::optional<std::string> site = SiteOf(url, sink_->ScanGeneric());
  if (!site) {
    return;
  }
  drain->page.site = *site;
  drain->page.host = url.host();
  for (PageImage& image : drain->images) {
    contents->DownloadImage(
        image.url, /*is_favicon=*/false, gfx::Size(), kMaxImageSize,
        /*bypass_cache=*/false,
        base::BindOnce(&CloudPageScanner::OnImage, weak_factory_.GetWeakPtr(),
                       drain->page, std::move(image.post)));
  }
  sink_->OnDrain(contents, drain->page, std::move(drain->detections));
}

void CloudPageScanner::OnImage(PageInfo page,
                               Detection post,
                               int id,
                               int status,
                               const GURL& url,
                               const std::vector<SkBitmap>& bitmaps,
                               const std::vector<gfx::Size>& sizes) {
  if (web_contents() && !bitmaps.empty()) {
    sink_->OnImage(web_contents(), page, post, bitmaps.front());
  }
}

}  // namespace cloud
