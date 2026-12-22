// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_token.h"

#include "base/strings/string_util.h"

namespace cloud {

std::string_view NetKey(Net net) {
  switch (net) {
    case Net::kSolana:
      return "solana";
    case Net::kBase:
      return "base";
    case Net::kBsc:
      return "bsc";
  }
  return "solana";
}

std::optional<Net> NetFromKey(std::string_view key) {
  if (key == "solana") {
    return Net::kSolana;
  }
  if (key == "base") {
    return Net::kBase;
  }
  if (key == "bsc") {
    return Net::kBsc;
  }
  return std::nullopt;
}

std::string CaKey(Net net, std::string_view address) {
  // EVM addresses are one token whatever the case of their checksum; the same
  // address on Base and BSC is two tokens.
  if (net == Net::kSolana) {
    return std::string(address);
  }
  return std::string(NetKey(net)) + ":" + base::ToLowerASCII(address);
}

}  // namespace cloud
