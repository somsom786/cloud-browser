// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_PAGE_SCANNER_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_PAGE_SCANNER_H_

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/timer/timer.h"
#include "base/values.h"
#include "chrome/browser/ui/cloud/cloud_ca.h"
#include "content/public/browser/web_contents_observer.h"
#include "url/gurl.h"

class SkBitmap;

namespace cloud {

// An address candidate a page showed. Everything is validated and bounded
// here; the page is untrusted, so the site and host come from the committed
// URL, not from the page, and "tracked" is decided later by the service.
struct Detection {
  std::string ca;
  Chain chain = Chain::kSolana;
  // The poster: an X handle without "@", or a bounded display name.
  std::string author;
  std::string post;
  // Post time in ms since the epoch, or 0 when the page did not say.
  double post_ms = 0;
  // Shown in a quote or embedded card rather than the post itself.
  bool quoted = false;
  bool ad = false;
};

// What the scanner knows of the page it reads.
struct PageInfo {
  // "x", "telegram", "discord" or "web".
  std::string site;
  std::string host;
  // The path of the page, e.g. "/aio" or "/login".
  std::string path;
  // document.readyState was "complete".
  bool ready = false;
  // Milliseconds since the epoch of the page's last DOM change.
  double last_mutation_ms = 0;
};

// True for a valid X handle (without "@"): 1-15 letters, digits, underscores.
bool IsXHandle(std::string_view s);

// The site key of `url` ("x", "telegram", "discord", "web"), or
// nullopt when the page is not scanned: not http(s), a terminal or explorer
// full of addresses, or a generic page while `scan_generic` is off.
std::optional<std::string> SiteOf(const GURL& url, bool scan_generic);

// Parses what the injected script returned. Pure, for tests: bounded sizes,
// strict types, every address checked with ClassifyCa().
struct PageImage {
  GURL url;
  // Who posted it and when; without an address.
  Detection post;
};
struct Drain {
  PageInfo page;
  std::vector<Detection> detections;
  std::vector<PageImage> images;
};
std::optional<Drain> ParseDrain(const base::Value& value);

// Reads the contract address candidates a page shows, through a script in an
// isolated world, and hands them to the sink. The script only reads the DOM.
class CloudPageScanner : public content::WebContentsObserver {
 public:
  class Sink {
   public:
    virtual bool ScanGeneric() = 0;
    virtual bool ReadImages() = 0;
    // A picture of a post, to look for addresses in.
    virtual void OnImage(content::WebContents* contents,
                         const PageInfo& page,
                         const Detection& post,
                         const SkBitmap& image) = 0;
    virtual void OnDrain(content::WebContents* contents,
                         const PageInfo& page,
                         std::vector<Detection> detections) = 0;

   protected:
    virtual ~Sink() = default;
  };

  // Reads `contents` only while it is visible.
  CloudPageScanner(content::WebContents* contents, Sink* sink);
  CloudPageScanner(const CloudPageScanner&) = delete;
  CloudPageScanner& operator=(const CloudPageScanner&) = delete;
  ~CloudPageScanner() override;

  // content::WebContentsObserver:
  void PrimaryPageChanged(content::Page& page) override;

 private:
  void Tick();
  void OnDrained(base::Value result);
  void OnImage(PageInfo page,
               Detection post,
               int id,
               int status,
               const GURL& url,
               const std::vector<SkBitmap>& bitmaps,
               const std::vector<gfx::Size>& sizes);
  void Inject(const std::string& site);

  raw_ptr<Sink> sink_;
  bool in_flight_ = false;
  // The site the page was injected as, so a different one is re-injected.
  std::string injected_site_;
  base::RepeatingTimer timer_;
  base::WeakPtrFactory<CloudPageScanner> weak_factory_{this};
};

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_PAGE_SCANNER_H_
