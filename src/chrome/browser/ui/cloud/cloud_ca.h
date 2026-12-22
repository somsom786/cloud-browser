// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_CA_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_CA_H_

#include <optional>
#include <string_view>

// Token contract addresses, ported from the original app's ca.rs.
namespace cloud {

enum class Chain {
  kSolana,
  kEvm,
};

// Returns the chain if `text` is a plausible token contract address: a
// 0x-prefixed 20-byte hex address, or a mixed-case base58 string that decodes
// to 32 bytes.
std::optional<Chain> ClassifyCa(std::string_view text);

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_CA_H_
