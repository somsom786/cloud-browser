// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_SCANNER_SCRIPT_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_SCANNER_SCRIPT_H_

#include <string>
#include <string_view>

namespace cloud {

// The script injected into an isolated world of a page to find contract
// address candidates (see cloud_scanner_script.cc). `site` is one of "x",
// "telegram", "discord", "web", chosen by the browser from the
// committed URL, never by the page.
std::u16string ScannerScript(std::string_view site);

// The expression the browser runs to take the queued findings:
// "window.__cloudDrain ? window.__cloudDrain(false) : null". With `images`,
// the pictures of new posts come along.
std::u16string DrainExpression(bool images);

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_SCANNER_SCRIPT_H_
