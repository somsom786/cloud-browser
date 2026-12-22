// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_coin_check.h"

#include <algorithm>
#include <utility>

#include "base/functional/bind.h"
#include "base/json/json_reader.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/string_util.h"
#include "base/strings/stringprintf.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/browser/ui/cloud/cloud_net.h"
#include "net/traffic_annotation/network_traffic_annotation.h"
#include "services/network/public/cpp/shared_url_loader_factory.h"

namespace cloud {

namespace {

// GoPlus allows 30 requests a minute without a key.
constexpr base::TimeDelta kInterval = base::Milliseconds(2200);
constexpr base::TimeDelta kTtl = base::Minutes(10);
constexpr base::TimeDelta kRetry = base::Seconds(45);
constexpr int kMaxAttempts = 3;
constexpr size_t kMaxQueue = 30;
constexpr size_t kMaxResults = 300;
constexpr size_t kMaxBody = 1024 * 1024;

constexpr net::NetworkTrafficAnnotationTag kAnnotation =
    net::DefineNetworkTrafficAnnotation("cloud_coin_check", R"(
    semantics {
      sender: "Cloud coin checks"
      description:
        "Asks GoPlus' public API whether a token in the Radar can be frozen, "
        "minted or blocked from being sold, to warn the user about it."
      trigger: "A token is added to the Radar."
      data: "The token's contract address. No cookies, no identifiers."
      destination: OTHER
      destination_other: "api.gopluslabs.io"
    }
    policy {
      cookies_allowed: NO
      setting: "Turn off coin checks in the Cloud settings drawer."
      policy_exception_justification: "Not implemented."
    })");

bool Is(const base::DictValue& dict, std::string_view key) {
  const std::string* v = dict.FindString(key);
  return v && *v == "1";
}

bool IsNo(const base::DictValue& dict, std::string_view key) {
  const std::string* v = dict.FindString(key);
  return v && *v == "0";
}

// Solana's authorities: {"authority": [...], "status": "1"}.
bool HasStatus(const base::DictValue& dict, std::string_view key) {
  const base::DictValue* inner = dict.FindDict(key);
  return inner && Is(*inner, "status");
}

double Fraction(const base::DictValue& dict, std::string_view key) {
  const std::string* v = dict.FindString(key);
  double d = 0;
  return v && base::StringToDouble(*v, &d) && d >= 0 && d <= 1 ? d : 0;
}

// The share of the ten biggest wallets. Pools and lockers, which GoPlus tags
// or marks as contracts, are left out.
double TopHolders(const base::DictValue& dict) {
  const base::ListValue* holders = dict.FindList("holders");
  double sum = 0;
  if (!holders) {
    return 0;
  }
  for (const base::Value& item : *holders) {
    const base::DictValue* h = item.GetIfDict();
    const std::string* tag = h ? h->FindString("tag") : nullptr;
    if (!h || (tag && !tag->empty()) || h->FindInt("is_locked") == 1 ||
        h->FindInt("is_contract") == 1) {
      continue;
    }
    sum += Fraction(*h, "percent");
  }
  return sum;
}

}  // namespace

std::optional<CoinCheck> ParseCoinCheck(const base::Value& json,
                                        Net net,
                                        std::string_view address) {
  const base::DictValue* root = json.GetIfDict();
  const base::DictValue* result = root ? root->FindDict("result") : nullptr;
  if (!result) {
    return std::nullopt;
  }
  const base::DictValue* t = nullptr;
  for (const auto [key, value] : *result) {
    if (net == Net::kSolana ? key == address
                            : base::EqualsCaseInsensitiveASCII(key, address)) {
      t = value.GetIfDict();
    }
  }
  if (!t) {
    return std::nullopt;
  }
  CoinCheck check;
  const auto bad = [&](const char* text) {
    check.danger = true;
    check.warnings.emplace_back(text);
  };
  const auto warn = [&](std::string text) {
    check.warnings.push_back(std::move(text));
  };
  if (net == Net::kSolana) {
    if (!t->FindDict("mintable") || !t->FindDict("freezable")) {
      return std::nullopt;
    }
    if (Is(*t, "non_transferable")) {
      bad("Can't be sold");
    }
    if (HasStatus(*t, "freezable")) {
      bad("Can be frozen");
    }
    if (HasStatus(*t, "balance_mutable_authority")) {
      bad("Owner can take tokens");
    }
    if (HasStatus(*t, "mintable")) {
      warn("More can be minted");
    }
    if (const base::DictValue* fee = t->FindDict("transfer_fee");
        fee && !fee->empty()) {
      warn("Takes a fee per trade");
    }
  } else {
    if (!t->FindString("is_honeypot") && !t->FindString("is_open_source")) {
      return std::nullopt;
    }
    if (Is(*t, "is_honeypot") || Is(*t, "cannot_sell_all")) {
      bad("Can't be sold");
    }
    if (Is(*t, "owner_change_balance")) {
      bad("Owner can take tokens");
    }
    if (Is(*t, "transfer_pausable")) {
      bad("Trading can be paused");
    }
    const double tax = std::max(Fraction(*t, "buy_tax"), Fraction(*t, "sell_tax"));
    if (tax >= 0.05) {
      warn(base::StringPrintf("%.0f%% tax", tax * 100));
    }
    if (Is(*t, "is_mintable")) {
      warn("More can be minted");
    }
    if (Is(*t, "is_blacklisted")) {
      warn("Can block wallets");
    }
    if (Is(*t, "hidden_owner")) {
      warn("Hidden owner");
    }
    if (IsNo(*t, "is_open_source")) {
      warn("Code is hidden");
    }
  }
  if (const double top = TopHolders(*t); top >= 0.4) {
    warn(base::StringPrintf("Top 10 hold %.0f%%", std::min(top, 1.0) * 100));
  }
  return check;
}

CoinChecker::CoinChecker(scoped_refptr<network::SharedURLLoaderFactory> factory,
                         base::RepeatingClosure on_changed)
    : factory_(std::move(factory)),
      on_changed_(std::move(on_changed)),
      base_url_(UrlOrTestServer("cloud-goplus-url",
                                "https://api.gopluslabs.io")) {}

CoinChecker::~CoinChecker() = default;

void CoinChecker::Check(const TokenInfo& token) {
  const std::string key = CaKey(token.net, token.address);
  if (const auto it = results_.find(key);
      it != results_.end() && base::TimeTicks::Now() - it->second.at < kTtl) {
    return;
  }
  Add({key, token.address, token.net});
}

const CoinCheck* CoinChecker::Find(const TokenInfo& token) const {
  const auto it = results_.find(CaKey(token.net, token.address));
  return it != results_.end() ? &it->second.check : nullptr;
}

void CoinChecker::Add(Job job) {
  if (std::ranges::find(queue_, job.key, &Job::key) != queue_.end()) {
    return;
  }
  queue_.push_front(std::move(job));
  if (queue_.size() > kMaxQueue) {
    queue_.pop_back();
  }
  Pump();
}

void CoinChecker::Pump() {
  if (busy_ || queue_.empty() || pump_timer_.IsRunning()) {
    return;
  }
  Job job = std::move(queue_.front());
  queue_.pop_front();
  busy_ = true;
  // The address passed ClassifyCa(): only letters and digits.
  const std::string path =
      job.net == Net::kSolana
          ? "/api/v1/solana/token_security?contract_addresses=" + job.address
          : std::string("/api/v1/token_security/") +
                (job.net == Net::kBase ? "8453" : "56") +
                "?contract_addresses=" + job.address;
  Fetch(factory_, base_url_.Resolve(path), kAnnotation, kMaxBody,
        base::BindOnce(&CoinChecker::OnResponse, weak_factory_.GetWeakPtr(),
                       std::move(job)));
}

void CoinChecker::OnResponse(Job job,
                             int status,
                             std::optional<std::string> body) {
  busy_ = false;
  std::optional<CoinCheck> check;
  if (status == 200 && body) {
    if (const std::optional<base::Value> json =
            base::JSONReader::Read(*body, base::JSON_PARSE_RFC)) {
      check = ParseCoinCheck(*json, job.net, job.address);
    }
  }
  if (check) {
    if (results_.size() >= kMaxResults) {
      results_.clear();
    }
    results_[job.key] = {*std::move(check), base::TimeTicks::Now()};
    on_changed_.Run();
  } else if (++job.attempt < kMaxAttempts) {
    base::SequencedTaskRunner::GetCurrentDefault()->PostDelayedTask(
        FROM_HERE,
        base::BindOnce(&CoinChecker::Add, weak_factory_.GetWeakPtr(),
                       std::move(job)),
        kRetry);
  }
  pump_timer_.Start(FROM_HERE, kInterval,
                    base::BindOnce(&CoinChecker::Pump, base::Unretained(this)));
}

}  // namespace cloud
