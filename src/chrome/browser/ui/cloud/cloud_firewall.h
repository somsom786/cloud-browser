// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_FIREWALL_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_FIREWALL_H_

#include <string>

#include "content/public/browser/navigation_throttle.h"

namespace cloud {

// Stops a page or frame from loading when its site is on the scam list.
class FirewallThrottle : public content::NavigationThrottle {
 public:
  explicit FirewallThrottle(content::NavigationThrottleRegistry& registry);
  FirewallThrottle(const FirewallThrottle&) = delete;
  FirewallThrottle& operator=(const FirewallThrottle&) = delete;
  ~FirewallThrottle() override;

  // content::NavigationThrottle:
  ThrottleCheckResult WillStartRequest() override;
  ThrottleCheckResult WillRedirectRequest() override;
  const char* GetNameForLogging() override;

 private:
  ThrottleCheckResult Check();
};

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_FIREWALL_H_
