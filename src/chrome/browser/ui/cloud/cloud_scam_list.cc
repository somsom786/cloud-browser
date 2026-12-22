// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_scam_list.h"

#include <algorithm>
#include <utility>

#include "base/files/file_util.h"
#include "base/files/important_file_writer.h"
#include "base/functional/bind.h"
#include "base/hash/hash.h"
#include "base/json/json_reader.h"
#include "base/strings/string_util.h"
#include "base/task/thread_pool.h"
#include "base/values.h"
#include "chrome/browser/ui/cloud/cloud_net.h"
#include "net/traffic_annotation/network_traffic_annotation.h"
#include "services/network/public/cpp/shared_url_loader_factory.h"
#include "url/gurl.h"

namespace cloud {

namespace {

constexpr char kListUrl[] =
    "https://raw.githubusercontent.com/MetaMask/eth-phishing-detect/main/src/"
    "config.json";
constexpr base::TimeDelta kRefresh = base::Hours(12);
constexpr size_t kMaxBody = 32 * 1024 * 1024;
// A shorter list is a mistake, and must not replace a good one.
constexpr size_t kMinEntries = 1000;

// Never blocked, whatever the list says.
constexpr std::string_view kNeverBlocked[] = {
    "x.com",        "telegram.org", "discord.com", "dexscreener.com",
    "pump.fun",     "axiom.trade",  "gmgn.ai",     "padre.gg",
    "tinyastro.io", "bullx.io",     "jup.ag",      "solscan.io",
    "phantom.com",  "github.com",   "google.com",
};

constexpr net::NetworkTrafficAnnotationTag kAnnotation =
    net::DefineNetworkTrafficAnnotation("cloud_scam_list", R"(
    semantics {
      sender: "Cloud firewall"
      description: "Downloads MetaMask's public list of scam sites."
      trigger: "Cloud starts, and every 12 hours after that."
      data: "None."
      destination: OTHER
      destination_other: "raw.githubusercontent.com"
    }
    policy {
      cookies_allowed: NO
      setting: "Turn off the firewall in the Cloud settings drawer."
      policy_exception_justification: "Not implemented."
    })");

uint64_t HashOf(std::string_view host) {
  return base::FastHash(host);
}

std::optional<std::vector<uint64_t>> LoadFile(const base::FilePath& path) {
  std::string json;
  if (!base::ReadFileToStringWithMaxSize(path, &json, kMaxBody)) {
    return std::nullopt;
  }
  return ScamList::Parse(json);
}

std::optional<std::vector<uint64_t>> ParseAndSave(const base::FilePath& path,
                                                  const base::FilePath& temp) {
  std::string json;
  const bool read = base::ReadFileToStringWithMaxSize(temp, &json, kMaxBody);
  base::DeleteFile(temp);
  if (!read) {
    return std::nullopt;
  }
  std::optional<std::vector<uint64_t>> hashes = ScamList::Parse(json);
  if (hashes && hashes->size() >= kMinEntries) {
    base::ImportantFileWriter::WriteFileAtomically(path, json);
  }
  return hashes;
}

}  // namespace

// static
ScamList& ScamList::Get() {
  static base::NoDestructor<ScamList> list;
  return *list;
}

ScamList::ScamList() = default;
ScamList::~ScamList() = default;

void ScamList::Start(const base::FilePath& dir,
                     scoped_refptr<network::SharedURLLoaderFactory> factory) {
  if (factory_) {
    return;
  }
  factory_ = std::move(factory);
  path_ = dir.AppendASCII("cloud_scam_list.json");
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_VISIBLE},
      base::BindOnce(&LoadFile, path_),
      base::BindOnce(&ScamList::OnLoaded, weak_factory_.GetWeakPtr()));
  timer_.Start(FROM_HERE, kRefresh, this, &ScamList::Refresh);
  Refresh();
}

void ScamList::Stop() {
  factory_.reset();
  timer_.Stop();
  weak_factory_.InvalidateWeakPtrs();
}

bool ScamList::Contains(std::string_view host) const {
  if (hashes_.empty()) {
    return false;
  }
  const std::string lower =
      base::ToLowerASCII(base::TrimString(host, ".", base::TRIM_ALL));
  for (std::string_view h : kNeverBlocked) {
    if (lower == h || (lower.size() > h.size() && lower.ends_with(h) &&
                       lower[lower.size() - h.size() - 1] == '.')) {
      return false;
    }
  }
  if (allowed_.contains(lower)) {
    return false;
  }
  std::string_view part = lower;
  while (true) {
    if (std::ranges::binary_search(hashes_, HashOf(part))) {
      return true;
    }
    const size_t dot = part.find('.');
    if (dot == std::string_view::npos ||
        part.find('.', dot + 1) == std::string_view::npos) {
      return false;
    }
    part.remove_prefix(dot + 1);
  }
}

void ScamList::Allow(std::string_view host) {
  allowed_.insert(base::ToLowerASCII(host));
}

// static
std::optional<std::vector<uint64_t>> ScamList::Parse(const std::string& json) {
  const std::optional<base::Value> parsed =
      base::JSONReader::Read(json, base::JSON_PARSE_RFC);
  const base::DictValue* dict = parsed ? parsed->GetIfDict() : nullptr;
  const base::ListValue* bad = dict ? dict->FindList("blacklist") : nullptr;
  if (!bad) {
    return std::nullopt;
  }
  std::vector<uint64_t> hashes;
  hashes.reserve(bad->size());
  for (const base::Value& v : *bad) {
    if (v.is_string() && v.GetString().find('.') != std::string::npos) {
      hashes.push_back(HashOf(base::ToLowerASCII(v.GetString())));
    }
  }
  std::ranges::sort(hashes);
  return hashes;
}

void ScamList::OnLoaded(std::optional<std::vector<uint64_t>> hashes) {
  if (hashes && (hashes_.empty() || hashes->size() >= kMinEntries)) {
    hashes_ = *std::move(hashes);
  }
}

void ScamList::Refresh() {
  FetchToFile(factory_, UrlOrTestServer("cloud-scam-list-url", kListUrl), kAnnotation,
        kMaxBody,
        base::BindOnce(&ScamList::OnFetched, weak_factory_.GetWeakPtr()));
}

void ScamList::OnFetched(base::FilePath temp) {
  if (temp.empty()) {
    return;
  }
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_VISIBLE},
      base::BindOnce(&ParseAndSave, path_, std::move(temp)),
      base::BindOnce(&ScamList::OnLoaded, weak_factory_.GetWeakPtr()));
}

}  // namespace cloud
