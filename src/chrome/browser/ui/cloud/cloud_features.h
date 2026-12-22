// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_FEATURES_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_FEATURES_H_

#include "base/feature_list.h"

class BrowserWindowInterface;

namespace cloud {

// Replaces the tab strip and toolbar of normal browser windows with the Cloud
// UI. Disable with --disable-features=CloudUI to get the stock UI back.
BASE_DECLARE_FEATURE(kCloudUI);

bool IsCloudUIEnabled();

// True if `browser` is a normal tabbed window drawn with the Cloud UI. Popups,
// app and devtools windows keep the stock UI.
bool IsCloudUI(const BrowserWindowInterface* browser);

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_FEATURES_H_
