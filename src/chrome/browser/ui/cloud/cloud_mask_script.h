// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_MASK_SCRIPT_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_MASK_SCRIPT_H_

#include <string>

namespace cloud {

// Blacks out private keys and recovery phrases in a document, before they are
// painted, and keeps doing so as the page changes. Runs in an isolated world.
std::u16string MaskScript();
// Shows them again.
std::u16string UnmaskScript();

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_MASK_SCRIPT_H_
