// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_DEXSCREENER_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_DEXSCREENER_H_

#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "base/functional/callback.h"
#include "base/memory/ref_counted.h"
#include "base/memory/weak_ptr.h"
#include "base/time/time.h"
#include "base/timer/timer.h"
#include "base/values.h"
#include "chrome/browser/ui/cloud/cloud_ca.h"
#include "chrome/browser/ui/cloud/cloud_token.h"
#include "url/gurl.h"

namespace network {
class SharedURLLoaderFactory;
class SimpleURLLoader;
}  // namespace network

namespace cloud {

// Picks the token `address` out of a DexScreener answer (`json` is the array
// of /tokens/v1/{chain}/{address}, or an object with a "pairs" array) and
// summarizes its most liquid pair. Returns nullopt when the answer has no
// pair of `address` on one of the chains Cloud follows. Everything taken from
// the answer is sanitized. Pure, for tests.
std::optional<TokenInfo> ParseTokenInfo(const base::Value& json,
                                        std::string_view address);

// Verifies contract addresses against DexScreener's public API
// (https://docs.dexscreener.com/api/reference):
//
//   GET /tokens/v1/{chainId}/{tokenAddress}   300 requests per minute
//
// No key, no cookies, no referrer. Cloud keeps well below the limit: at most
// one request every 500 ms (120 per minute), results are cached (found for
// five minutes, unknown for ten, after two later retries because a brand new
// token may not be indexed yet), identical requests share one call, and a
// 429 pauses all calls with backoff.
class DexScreenerClient {
 public:
  enum class Status {
    // DexScreener lists the address as a token on Solana, Base or BSC.
    kVerified,
    // DexScreener does not know the address (a wallet, a typo, a token on
    // another chain). Never acted upon.
    kUnknown,
    // The service did not answer. The address stays unverified.
    kUnavailable,
  };
  struct Result {
    Status status = Status::kUnavailable;
    std::optional<TokenInfo> token;
  };
  using Callback = base::OnceCallback<void(Result)>;

  // `base_url_override`, when valid, replaces https://api.dexscreener.com;
  // only used by tests against a local server.
  DexScreenerClient(scoped_refptr<network::SharedURLLoaderFactory> factory,
                    const GURL& base_url_override = GURL());
  DexScreenerClient(const DexScreenerClient&) = delete;
  DexScreenerClient& operator=(const DexScreenerClient&) = delete;
  ~DexScreenerClient();

  // `address` must have passed ClassifyCa(). `callback` runs once, later.
  // With `retry_unknown`, an address DexScreener does not list is asked for
  // twice more later (a brand new token may not be indexed yet) before the
  // answer is "unknown". Without it, the first answer counts: for an address
  // the user typed and waits on.
  void Verify(const std::string& address,
              Chain chain,
              Callback callback,
              bool retry_unknown = true);

  int requests_sent() const { return requests_sent_; }

 private:
  struct Job;
  struct CacheEntry {
    Result result;
    base::TimeTicks at;
  };
  // One HTTP request of a job.
  struct Unit {
    scoped_refptr<Job> job;
    Net net;
  };

  void Enqueue(scoped_refptr<Job> job);
  void Pump();
  void StartUnit(Unit unit);
  void OnResponse(Unit unit,
                  std::unique_ptr<network::SimpleURLLoader> loader,
                  std::optional<std::string> body);
  void FinishUnit(scoped_refptr<Job> job,
                  Net net,
                  std::optional<TokenInfo> token,
                  bool failed);
  void FinishJob(scoped_refptr<Job> job, Result result);
  GURL UrlFor(Net net, const std::string& address) const;

  scoped_refptr<network::SharedURLLoaderFactory> factory_;
  GURL base_url_;
  std::deque<Unit> queue_;
  std::map<std::string, CacheEntry> cache_;
  std::map<std::string, scoped_refptr<Job>> in_flight_;
  base::TimeTicks next_request_;
  // After a 429: no request before this time.
  base::TimeTicks paused_until_;
  base::TimeDelta backoff_;
  int in_progress_ = 0;
  int requests_sent_ = 0;
  base::OneShotTimer pump_timer_;
  base::WeakPtrFactory<DexScreenerClient> weak_factory_{this};
};

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_DEXSCREENER_H_
