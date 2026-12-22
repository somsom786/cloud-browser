// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_features.h"

#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"

namespace cloud {

BASE_FEATURE(kCloudUI, base::FEATURE_ENABLED_BY_DEFAULT);

bool IsCloudUIEnabled() {
  return base::FeatureList::IsEnabled(kCloudUI);
}

bool IsCloudUI(const BrowserWindowInterface* browser) {
  return browser && browser->GetType() == BrowserWindowInterface::TYPE_NORMAL &&
         IsCloudUIEnabled();
}

}  // namespace cloud
