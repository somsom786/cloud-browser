// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_COIN_CHECK_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_COIN_CHECK_H_

#include <deque>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "base/functional/callback.h"
#include "base/memory/scoped_refptr.h"
#include "base/memory/weak_ptr.h"
#include "base/time/time.h"
#include "base/timer/timer.h"
#include "base/values.h"
#include "chrome/browser/ui/cloud/cloud_token.h"
#include "url/gurl.h"

namespace network {
class SharedURLLoaderFactory;
}

namespace cloud {

// What GoPlus found in a token's contract. An empty list means nothing was
// found, which is not the same as the token being safe.
struct CoinCheck {
  // The holders of the token can be stopped from selling it, or lose it.
  bool danger = false;
  std::vector<std::string> warnings;
};

// Reads a GoPlus answer. Returns nullopt when it has no data on `address`,
// which is common in a token's first minutes. Pure, for tests.
std::optional<CoinCheck> ParseCoinCheck(const base::Value& json,
                                        Net net,
                                        std::string_view address);

// Checks tokens with GoPlus' public API, one at a time and newest first. No
// key, no cookies.
class CoinChecker {
 public:
  CoinChecker(scoped_refptr<network::SharedURLLoaderFactory> factory,
              base::RepeatingClosure on_changed);
  CoinChecker(const CoinChecker&) = delete;
  CoinChecker& operator=(const CoinChecker&) = delete;
  ~CoinChecker();

  void Check(const TokenInfo& token);
  // The last result for the token, or null.
  const CoinCheck* Find(const TokenInfo& token) const;

 private:
  struct Job {
    std::string key;
    std::string address;
    Net net;
    int attempt = 0;
  };
  struct Result {
    CoinCheck check;
    base::TimeTicks at;
  };

  void Add(Job job);
  void Pump();
  void OnResponse(Job job, int status, std::optional<std::string> body);

  scoped_refptr<network::SharedURLLoaderFactory> factory_;
  base::RepeatingClosure on_changed_;
  const GURL base_url_;
  std::deque<Job> queue_;
  std::map<std::string, Result> results_;
  bool busy_ = false;
  base::OneShotTimer pump_timer_;
  base::WeakPtrFactory<CoinChecker> weak_factory_{this};
};

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_COIN_CHECK_H_
