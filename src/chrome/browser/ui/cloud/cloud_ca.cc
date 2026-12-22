// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_ca.h"

#include <stdint.h>

#include <algorithm>
#include <string>
#include <vector>

#include "base/strings/strcat.h"
#include "base/strings/string_util.h"

namespace cloud {

namespace {

constexpr std::string_view kBase58 =
    "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz";

// Number of bytes `s` decodes to, or nullopt if it isn't base58.
std::optional<size_t> Base58Length(std::string_view s) {
  std::vector<uint8_t> bytes;
  for (const char c : s) {
    const size_t digit = kBase58.find(c);
    if (digit == std::string_view::npos) {
      return std::nullopt;
    }
    uint32_t carry = static_cast<uint32_t>(digit);
    for (uint8_t& b : bytes) {
      carry += b * 58u;
      b = carry & 0xff;
      carry >>= 8;
    }
    while (carry) {
      bytes.push_back(carry & 0xff);
      carry >>= 8;
    }
  }
  const size_t zeros =
      std::ranges::find_if(s, [](char c) { return c != '1'; }) - s.begin();
  return bytes.size() + zeros;
}

}  // namespace

std::optional<Chain> ClassifyCa(std::string_view text) {
  const std::string_view s = base::TrimWhitespaceASCII(text, base::TRIM_ALL);
  if (s.size() == 42 && s.starts_with("0x") &&
      std::ranges::all_of(s.substr(2), base::IsHexDigit<char>)) {
    return Chain::kEvm;
  }
  if (s.size() >= 32 && s.size() <= 44 && Base58Length(s) == 32u &&
      std::ranges::any_of(s, base::IsAsciiDigit<char>) &&
      std::ranges::any_of(s, base::IsAsciiLower<char>) &&
      std::ranges::any_of(s, base::IsAsciiUpper<char>)) {
    return Chain::kSolana;
  }
  return std::nullopt;
}

}  // namespace cloud
