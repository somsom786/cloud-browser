// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_TERMINALS_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_TERMINALS_H_

#include <span>
#include <string_view>

#include "chrome/browser/ui/cloud/cloud_token.h"

class GURL;

namespace cloud {

struct TerminalSpec {
  // The value of the cloud.terminal pref.
  const char* key;
  const char* label;
  // The host the terminal's pages are on.
  const char* host;
};

// The terminals the picker offers, default first.
std::span<const TerminalSpec> Terminals();

// The terminal with `key`, or the default one.
const TerminalSpec& TerminalOrDefault(std::string_view key);

// The page of `token` on `terminal`. Only ever built from the verified
// token, never from a URL a page supplied. Terminals that do not support the
// token's chain fall back to DexScreener, which is keyed by the pair address
// the verification returned.
GURL TerminalUrl(std::string_view terminal, const TokenInfo& token);

// True if `host` is a terminal, explorer or DEX host whose pages list many
// addresses; the generic scanner leaves those alone.
bool IsAddressHeavyHost(std::string_view host);

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_TERMINALS_H_
