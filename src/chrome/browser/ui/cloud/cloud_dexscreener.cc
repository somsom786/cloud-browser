// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_dexscreener.h"
#include "net/http/http_response_headers.h"
#include "services/network/public/mojom/url_response_head.mojom.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include "base/functional/bind.h"
#include "base/json/json_reader.h"
#include "base/strings/escape.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversion_utils.h"
#include "base/task/sequenced_task_runner.h"
#include "net/base/load_flags.h"
#include "net/http/http_status_code.h"
#include "net/traffic_annotation/network_traffic_annotation.h"
#include "services/network/public/cpp/resource_request.h"
#include "services/network/public/cpp/shared_url_loader_factory.h"
#include "services/network/public/cpp/simple_url_loader.h"
#include "services/network/public/mojom/fetch_api.mojom.h"

namespace cloud {

namespace {

constexpr char kDefaultBaseUrl[] = "https://api.dexscreener.com";
// At most 120 requests per minute; the documented limit is 300.
constexpr base::TimeDelta kMinInterval = base::Milliseconds(500);
constexpr int kMaxInProgress = 2;
constexpr size_t kMaxQueue = 400;
constexpr size_t kMaxBody = 1024 * 1024;
constexpr base::TimeDelta kFoundTtl = base::Minutes(5);
constexpr base::TimeDelta kUnknownTtl = base::Minutes(10);
constexpr base::TimeDelta kUnavailableTtl = base::Seconds(20);
constexpr size_t kMaxCache = 1000;
// A new token may not be indexed yet: look again after these delays before
// calling an address unknown.
constexpr auto kRetryDelays =
    std::to_array<base::TimeDelta>({base::Seconds(20), base::Seconds(60)});

constexpr net::NetworkTrafficAnnotationTag kAnnotation =
    net::DefineNetworkTrafficAnnotation("cloud_dexscreener", R"(
    semantics {
      sender: "Cloud Radar"
      description:
        "Asks DEX Screener's public API whether a contract address found on "
        "a page is a token, to show its name, price and liquidity in the "
        "Radar and to open it in the chosen trading terminal."
      trigger: "A contract address is detected on a page."
      data: "The contract address. No cookies, no identifiers."
      destination: OTHER
      destination_other: "api.dexscreener.com"
    }
    policy {
      cookies_allowed: NO
      setting: "Turn off scanning in the Cloud settings drawer."
      policy_exception_justification: "Not implemented."
    })");

std::string Sanitize(const std::string* in, size_t max_chars) {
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
    // Controls, bidi overrides, zero-width and format characters.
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

double Number(const base::DictValue* dict, std::string_view key) {
  if (!dict) {
    return -1;
  }
  const base::Value* v = dict->Find(key);
  double d = -1;
  if (v && v->is_double()) {
    d = v->GetDouble();
  } else if (v && v->is_int()) {
    d = v->GetInt();
  } else if (v && v->is_string() && !base::StringToDouble(v->GetString(), &d)) {
    d = -1;
  }
  return std::isfinite(d) && d >= 0 ? d : -1;
}

bool SameAddress(Net net, const std::string* a, std::string_view b) {
  if (!a) {
    return false;
  }
  return net == Net::kSolana ? *a == b : base::EqualsCaseInsensitiveASCII(*a, b);
}

}  // namespace

std::optional<TokenInfo> ParseTokenInfo(const base::Value& json,
                                        std::string_view address) {
  const base::ListValue* pairs = nullptr;
  if (json.is_list()) {
    pairs = &json.GetList();
  } else if (json.is_dict()) {
    pairs = json.GetDict().FindList("pairs");
  }
  if (!pairs) {
    return std::nullopt;
  }
  std::optional<TokenInfo> best;
  bool best_is_base = false;
  double best_liquidity = -2;
  // Looks at no more pairs than the API ever returns.
  const size_t limit = std::min<size_t>(pairs->size(), 100);
  for (size_t i = 0; i < limit; ++i) {
    const base::DictValue* pair = (*pairs)[i].GetIfDict();
    if (!pair) {
      continue;
    }
    const std::string* chain_id = pair->FindString("chainId");
    const std::optional<Net> net =
        chain_id ? NetFromKey(*chain_id) : std::nullopt;
    if (!net) {
      continue;
    }
    const base::DictValue* base_token = pair->FindDict("baseToken");
    const base::DictValue* quote_token = pair->FindDict("quoteToken");
    const bool is_base =
        base_token &&
        SameAddress(*net, base_token->FindString("address"), address);
    const bool is_quote =
        !is_base && quote_token &&
        SameAddress(*net, quote_token->FindString("address"), address);
    if (!is_base && !is_quote) {
      continue;
    }
    const std::string* pair_address = pair->FindString("pairAddress");
    if (!pair_address || pair_address->empty() || pair_address->size() > 100) {
      continue;
    }
    const double liquidity = Number(pair->FindDict("liquidity"), "usd");
    // The token as the base of a pair beats the token as the quote; then the
    // deeper pool wins.
    if (best && ((best_is_base && !is_base) ||
                 (best_is_base == is_base && liquidity <= best_liquidity))) {
      continue;
    }
    const base::DictValue* token_dict = is_base ? base_token : quote_token;
    TokenInfo info;
    info.net = *net;
    info.address = Sanitize(token_dict->FindString("address"), 64);
    info.pair = Sanitize(pair_address, 100);
    info.symbol = Sanitize(token_dict->FindString("symbol"), 24);
    info.name = Sanitize(token_dict->FindString("name"), 48);
    if (const std::string* dex = pair->FindString("dexId")) {
      info.dex = Sanitize(dex, 24);
    }
    info.price_usd = is_base ? Number(pair, "priceUsd") : -1;
    info.liquidity_usd = liquidity;
    info.volume_h24_usd = Number(pair->FindDict("volume"), "h24");
    info.pair_created_ms = std::max(0.0, Number(pair, "pairCreatedAt"));
    if (info.address.empty() || info.pair.empty()) {
      continue;
    }
    best = std::move(info);
    best_is_base = is_base;
    best_liquidity = liquidity;
  }
  return best;
}

struct DexScreenerClient::Job : public base::RefCounted<Job> {
  std::string key;
  std::string address;
  Chain chain;
  std::vector<Callback> callbacks;
  int pending_units = 0;
  int attempt = 0;
  int max_attempts = 0;
  bool failed = false;
  std::optional<TokenInfo> best;

 private:
  friend class base::RefCounted<Job>;
  ~Job() = default;
};

DexScreenerClient::DexScreenerClient(
    scoped_refptr<network::SharedURLLoaderFactory> factory,
    const GURL& base_url_override)
    : factory_(std::move(factory)),
      base_url_(base_url_override.is_valid() ? base_url_override
                                             : GURL(kDefaultBaseUrl)) {}

DexScreenerClient::~DexScreenerClient() = default;

void DexScreenerClient::Verify(const std::string& address,
                               Chain chain,
                               Callback callback,
                               bool retry_unknown) {
  // The key only has to tell addresses apart: the same EVM address is the
  // same query whatever its case.
  const std::string key = chain == Chain::kEvm
                              ? "evm:" + base::ToLowerASCII(address)
                              : "sol:" + address;
  const auto cached = cache_.find(key);
  if (cached != cache_.end()) {
    const base::TimeDelta ttl =
        cached->second.result.status == Status::kVerified  ? kFoundTtl
        : cached->second.result.status == Status::kUnknown ? kUnknownTtl
                                                           : kUnavailableTtl;
    if (base::TimeTicks::Now() - cached->second.at < ttl) {
      base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
          FROM_HERE,
          base::BindOnce(std::move(callback), cached->second.result));
      return;
    }
    cache_.erase(cached);
  }
  if (const auto it = in_flight_.find(key); it != in_flight_.end()) {
    it->second->callbacks.push_back(std::move(callback));
    return;
  }
  auto job = base::MakeRefCounted<Job>();
  job->key = key;
  job->address = address;
  job->chain = chain;
  job->max_attempts = retry_unknown ? static_cast<int>(kRetryDelays.size()) : 0;
  job->callbacks.push_back(std::move(callback));
  in_flight_[key] = job;
  Enqueue(std::move(job));
}

void DexScreenerClient::Enqueue(scoped_refptr<Job> job) {
  const bool sol = job->chain == Chain::kSolana;
  job->pending_units = sol ? 1 : 2;
  job->failed = false;
  job->best.reset();
  // A backed-up queue drops its oldest job: the newest detections matter.
  while (queue_.size() + job->pending_units > kMaxQueue) {
    Unit dropped = std::move(queue_.front());
    queue_.pop_front();
    if (--dropped.job->pending_units == 0) {
      FinishJob(dropped.job, Result{Status::kUnavailable, std::nullopt});
    }
  }
  if (sol) {
    queue_.push_back({job, Net::kSolana});
  } else {
    queue_.push_back({job, Net::kBase});
    queue_.push_back({job, Net::kBsc});
  }
  Pump();
}

GURL DexScreenerClient::UrlFor(Net net, const std::string& address) const {
  // `address` passed ClassifyCa(): only letters and digits.
  return base_url_.Resolve(
      "/tokens/v1/" + std::string(NetKey(net)) + "/" + address);
}

void DexScreenerClient::Pump() {
  if (queue_.empty() || in_progress_ >= kMaxInProgress ||
      pump_timer_.IsRunning()) {
    return;
  }
  const base::TimeTicks now = base::TimeTicks::Now();
  const base::TimeTicks earliest = std::max(next_request_, paused_until_);
  if (earliest > now) {
    pump_timer_.Start(FROM_HERE, earliest - now,
                      base::BindOnce(&DexScreenerClient::Pump,
                                     base::Unretained(this)));
    return;
  }
  next_request_ = now + kMinInterval;
  Unit unit = std::move(queue_.front());
  queue_.pop_front();
  StartUnit(std::move(unit));
  if (!queue_.empty()) {
    pump_timer_.Start(FROM_HERE, kMinInterval,
                      base::BindOnce(&DexScreenerClient::Pump,
                                     base::Unretained(this)));
  }
}

void DexScreenerClient::StartUnit(Unit unit) {
  auto request = std::make_unique<network::ResourceRequest>();
  request->url = UrlFor(unit.net, unit.job->address);
  request->method = "GET";
  request->credentials_mode = network::mojom::CredentialsMode::kOmit;
  request->referrer_policy = net::ReferrerPolicy::NO_REFERRER;
  request->headers.SetHeader("Accept", "application/json");
  auto loader = network::SimpleURLLoader::Create(std::move(request),
                                                 kAnnotation);
  loader->SetTimeoutDuration(base::Seconds(15));
  loader->SetRetryOptions(0, 0);
  ++in_progress_;
  ++requests_sent_;
  network::SimpleURLLoader* const raw = loader.get();
  raw->DownloadToString(
      factory_.get(),
      base::BindOnce(&DexScreenerClient::OnResponse,
                     weak_factory_.GetWeakPtr(), std::move(unit),
                     std::move(loader)),
      kMaxBody);
}

void DexScreenerClient::OnResponse(Unit unit,
                                   std::unique_ptr<network::SimpleURLLoader> loader,
                                   std::optional<std::string> body) {
  --in_progress_;
  int status = 0;
  if (loader->ResponseInfo() && loader->ResponseInfo()->headers) {
    status = loader->ResponseInfo()->headers->response_code();
  }
  if (status == net::HTTP_TOO_MANY_REQUESTS) {
    // Back off for everyone, and ask again.
    backoff_ = backoff_.is_zero() ? base::Seconds(30)
                                  : std::min(backoff_ * 2, base::Minutes(5));
    paused_until_ = base::TimeTicks::Now() + backoff_;
    queue_.push_front(std::move(unit));
    Pump();
    return;
  }
  if (status == net::HTTP_OK) {
    backoff_ = base::TimeDelta();
  }
  std::optional<TokenInfo> token;
  bool failed = true;
  if (status == net::HTTP_OK && body && body->size() <= kMaxBody) {
    std::optional<base::Value> json = base::JSONReader::Read(*body, base::JSON_PARSE_RFC);
    if (json) {
      failed = false;
      token = ParseTokenInfo(*json, unit.job->address);
    }
  }
  FinishUnit(unit.job, unit.net, std::move(token), failed);
  Pump();
}

void DexScreenerClient::FinishUnit(scoped_refptr<Job> job,
                                   Net net,
                                   std::optional<TokenInfo> token,
                                   bool failed) {
  job->failed |= failed;
  if (token && (!job->best || token->liquidity_usd > job->best->liquidity_usd)) {
    job->best = std::move(token);
  }
  if (--job->pending_units > 0) {
    return;
  }
  if (job->best) {
    FinishJob(job, Result{Status::kVerified, job->best});
    return;
  }
  if (job->failed) {
    FinishJob(job, Result{Status::kUnavailable, std::nullopt});
    return;
  }
  if (job->attempt < job->max_attempts) {
    // Not found, but a new token may still be on its way into the index.
    const base::TimeDelta delay = kRetryDelays.at(job->attempt++);
    base::SequencedTaskRunner::GetCurrentDefault()->PostDelayedTask(
        FROM_HERE,
        base::BindOnce(&DexScreenerClient::Enqueue, weak_factory_.GetWeakPtr(),
                       job),
        delay);
    return;
  }
  FinishJob(job, Result{Status::kUnknown, std::nullopt});
}

void DexScreenerClient::FinishJob(scoped_refptr<Job> job, Result result) {
  in_flight_.erase(job->key);
  if (cache_.size() >= kMaxCache) {
    cache_.clear();
  }
  // An unknown answer that was not retried (a typed address) is not kept: the
  // token may be indexed a minute later.
  if (result.status != Status::kUnknown || job->max_attempts > 0) {
    cache_[job->key] = {result, base::TimeTicks::Now()};
  }
  std::vector<Callback> callbacks = std::move(job->callbacks);
  for (Callback& callback : callbacks) {
    std::move(callback).Run(result);
  }
}

}  // namespace cloud
