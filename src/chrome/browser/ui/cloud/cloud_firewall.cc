// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_firewall.h"

#include <memory>

#include "base/strings/escape.h"
#include "base/strings/string_util.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/cloud/cloud_hooks.h"
#include "chrome/browser/ui/cloud/cloud_prefs.h"
#include "chrome/browser/ui/cloud/cloud_scam_list.h"
#include "chrome/browser/ui/cloud/cloud_service.h"
#include "components/prefs/pref_service.h"
#include "content/public/browser/navigation_handle.h"
#include "content/public/browser/navigation_throttle_registry.h"
#include "content/public/browser/web_contents.h"
#include "net/base/net_errors.h"
#include "url/gurl.h"

namespace cloud {

namespace {

constexpr char kPage[] = R"(<!doctype html><meta charset="utf-8">
<meta name="viewport" content="width=device-width"><title>Blocked by Cloud</title>
<style>
html{height:100%}
body{margin:0;min-height:100%;display:grid;place-items:center;background:#EFEAFD;
color:#0B0C0E;font:17px/1.5 Inter,system-ui,sans-serif}
main{max-width:460px;padding:40px 28px}
i{display:grid;place-items:center;width:56px;height:56px;border-radius:18px;
background:#E5484D;color:#fff;font:600 30px/1 Inter,system-ui,sans-serif}
h1{margin:26px 0 10px;font-size:32px;line-height:1.12;letter-spacing:-.03em}
p{margin:0 0 12px;color:#4F4A63}
b{color:#0B0C0E;overflow-wrap:anywhere}
</style><main><i>!</i><h1>This is a known scam site</h1>
<p><b>$HOST</b> is on a public list of sites that steal from wallets, so Cloud
didn't open it.</p>
<p>If you connected a wallet to it before, move your funds to a new one.</p></main>)";

}  // namespace

void AddNavigationThrottles(content::NavigationThrottleRegistry& registry) {
  registry.AddThrottle(std::make_unique<FirewallThrottle>(registry));
}

FirewallThrottle::FirewallThrottle(
    content::NavigationThrottleRegistry& registry)
    : content::NavigationThrottle(registry) {}

FirewallThrottle::~FirewallThrottle() = default;

content::NavigationThrottle::ThrottleCheckResult
FirewallThrottle::WillStartRequest() {
  return Check();
}

content::NavigationThrottle::ThrottleCheckResult
FirewallThrottle::WillRedirectRequest() {
  return Check();
}

const char* FirewallThrottle::GetNameForLogging() {
  return "CloudFirewallThrottle";
}

content::NavigationThrottle::ThrottleCheckResult FirewallThrottle::Check() {
  const GURL& url = navigation_handle()->GetURL();
  if (!url.SchemeIsHTTPOrHTTPS() || !ScamList::Get().Contains(url.host())) {
    return PROCEED;
  }
  content::WebContents* const contents = navigation_handle()->GetWebContents();
  Profile* const profile =
      Profile::FromBrowserContext(contents->GetBrowserContext());
  if (!profile->GetOriginalProfile()->GetPrefs()->GetBoolean(
          prefs::kFirewall)) {
    return PROCEED;
  }
  const bool main_frame = navigation_handle()->IsInPrimaryMainFrame();
  if (CloudService* service = CloudService::Get(profile)) {
    service->OnBlocked(contents, url, main_frame);
  }
  std::string html = kPage;
  base::ReplaceFirstSubstringAfterOffset(&html, 0, "$HOST",
                                         base::EscapeForHTML(url.host()));
  return ThrottleCheckResult(main_frame ? CANCEL : BLOCK_REQUEST,
                             net::ERR_BLOCKED_BY_CLIENT, std::move(html));
}

}  // namespace cloud
