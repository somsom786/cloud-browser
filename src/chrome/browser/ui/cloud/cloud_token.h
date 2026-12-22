// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_TOKEN_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_TOKEN_H_

#include <optional>
#include <string>
#include <string_view>

namespace cloud {

// The chains Cloud follows. Solana comes first in every feature.
enum class Net {
  kSolana,
  kBase,
  kBsc,
};

// DexScreener's chainId of `net`: "solana", "base", "bsc".
std::string_view NetKey(Net net);
std::optional<Net> NetFromKey(std::string_view key);

// What DexScreener says about a token. Every string comes from the network
// and is sanitized (printable UTF-8, bounded) by the parser; numbers that
// the API did not give are negative.
struct TokenInfo {
  // The token's contract address, as DexScreener spells it.
  std::string address;
  Net net = Net::kSolana;
  // The address of the token's most liquid pair; needed by terminals that key
  // their pages by pair.
  std::string pair;
  std::string symbol;
  std::string name;
  std::string dex;
  double price_usd = -1;
  double liquidity_usd = -1;
  double volume_h24_usd = -1;
  // Milliseconds since the Unix epoch, or 0.
  double pair_created_ms = 0;
};

// The key addresses are deduplicated by: Solana addresses are case sensitive,
// EVM ones are not.
std::string CaKey(Net net, std::string_view address);

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_TOKEN_H_
