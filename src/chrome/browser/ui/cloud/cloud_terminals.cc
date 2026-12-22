// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_terminals.h"

#include <algorithm>

#include "base/strings/strcat.h"
#include "url/gurl.h"

namespace cloud {

namespace {

constexpr TerminalSpec kTerminals[] = {
    {"axiom", "Axiom", "axiom.trade"},
    {"gmgn", "GMGN", "gmgn.ai"},
    {"terminal", "Terminal", "trade.padre.gg"},
    {"photon", "Photon", "photon-sol.tinyastro.io"},
    {"bullx", "BullX", "neo.bullx.io"},
    {"dexscreener", "DEX Screener", "dexscreener.com"},
};

// Hosts whose pages are full of addresses (feeds of every new token, wallet
// and transaction pages): scanning them would flood the Radar.
constexpr std::string_view kAddressHeavyHosts[] = {
    "axiom.trade",      "gmgn.ai",         "photon-sol.tinyastro.io",
    "padre.gg",
    "neo.bullx.io",     "bullx.io",        "dexscreener.com",
    "pump.fun",         "birdeye.so",      "solscan.io",
    "solana.fm",        "explorer.solana.com", "etherscan.io",
    "basescan.org",     "bscscan.com",     "jup.ag",
    "raydium.io",       "geckoterminal.com", "coingecko.com",
    "coinmarketcap.com", "phantom.app",    "solflare.com",
};

GURL DexScreenerUrl(const TokenInfo& token) {
  return GURL(base::StrCat({"https://dexscreener.com/", NetKey(token.net), "/",
                            token.pair.empty() ? token.address : token.pair}));
}

}  // namespace

std::span<const TerminalSpec> Terminals() {
  return kTerminals;
}

const TerminalSpec& TerminalOrDefault(std::string_view key) {
  for (const TerminalSpec& spec : kTerminals) {
    if (key == spec.key) {
      return spec;
    }
  }
  return kTerminals[0];
}

GURL TerminalUrl(std::string_view terminal, const TokenInfo& token) {
  const std::string_view key = TerminalOrDefault(terminal).key;
  const bool sol = token.net == Net::kSolana;
  if (key == "gmgn") {
    // https://gmgn.ai/llms.txt: /{sol|eth|base|bsc}/token/{address}.
    return GURL(base::StrCat({"https://gmgn.ai/", sol ? "sol" : NetKey(token.net),
                              "/token/", token.address}));
  }
  if (key == "axiom") {
    // Axiom's pages are keyed by pair. Chains: sol, bnb, base.
    if (sol && !token.pair.empty()) {
      return GURL(base::StrCat({"https://axiom.trade/meme/", token.pair}));
    }
    if (!sol) {
      return GURL(base::StrCat({"https://axiom.trade/meme/",
                                token.pair.empty() ? token.address : token.pair,
                                "?chain=",
                                token.net == Net::kBsc ? "bnb" : "base"}));
    }
  }
  if (key == "terminal" && sol) {
    // Terminal by Pump.fun, formerly Padre. Other chains go to DEX Screener.
    return GURL(base::StrCat(
        {"https://trade.padre.gg/trade/solana/", token.address}));
  }
  if (key == "photon" && sol && !token.pair.empty()) {
    // Photon only trades Solana and keys its pages by pair.
    return GURL(base::StrCat(
        {"https://photon-sol.tinyastro.io/en/lp/", token.pair}));
  }
  if (key == "bullx") {
    // Neo terminal; the chain ids are Solana's 1399811149, Base 8453, BSC 56.
    const char* chain_id =
        sol ? "1399811149" : (token.net == Net::kBase ? "8453" : "56");
    return GURL(base::StrCat({"https://neo.bullx.io/terminal?chainId=", chain_id,
                              "&address=", token.address}));
  }
  return DexScreenerUrl(token);
}

bool IsAddressHeavyHost(std::string_view host) {
  return std::ranges::any_of(kAddressHeavyHosts, [&](std::string_view h) {
    return host == h || (host.size() > h.size() && host.ends_with(h) &&
                         host[host.size() - h.size() - 1] == '.');
  });
}

}  // namespace cloud
