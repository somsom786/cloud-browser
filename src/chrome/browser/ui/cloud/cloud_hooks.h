// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_HOOKS_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_HOOKS_H_

// Entry points called from small hooks in existing Chromium files. Keep this
// header free of heavy includes: it is only included by the hooked .cc files.

#include <memory>
#include <optional>

class BrowserView;
class BrowserWindowInterface;
class BrowserViewLayout;
struct BrowserViewLayoutViews;

namespace content {
class NavigationThrottleRegistry;
class WebContents;
}

namespace user_prefs {
class PrefRegistrySyncable;
}

namespace web_modal {
class WebContentsModalDialogHost;
}

namespace gfx {
class Point;
}

namespace ui {
class Accelerator;
}

namespace cloud {

// Installs the Cloud chrome underlay into `browser_view` and returns the Cloud
// layout, or returns null (leaving `views` untouched) when the window does not
// use the Cloud UI.
std::unique_ptr<BrowserViewLayout> MaybeCreateCloudLayout(
    BrowserView* browser_view,
    BrowserViewLayoutViews& views);

// Hit test for a point (in the coordinates of `browser_view`'s parent) inside
// a Cloud window: HTCAPTION over the Cloud UI's drag regions, HTCLIENT
// elsewhere in the browser view. Empty when the stock logic should decide.
std::optional<int> NonClientHitTest(BrowserView* browser_view,
                                    const gfx::Point& point);

// True when the frame must not show its own caption buttons, because the
// Cloud UI draws the window controls.
bool HidesCaptionButtons(const BrowserView* browser_view);

// True in a Cloud window, which has its own split view (panes): Chrome's
// split tabs are not offered there.
bool DisablesChromeSplitView(const BrowserWindowInterface* browser);

// Opens the Cloud address field of the active pane in place of the omnibox,
// which is hidden in a Cloud window. Returns false when `browser_view` does
// not show the Cloud UI.
bool FocusLocationBar(BrowserView* browser_view);

// Runs a Cloud shortcut (see CloudChromeView::HandleCloudAccelerator) before
// the page sees the key, so sites cannot swallow it. Returns true if it ran.
bool HandleAccelerator(BrowserView* browser_view,
                       const ui::Accelerator& accelerator);

// Called by BrowserView::OnActiveTabChanged() before and after it swaps the
// page views: the pages of the Cloud panes that are not active move between
// their views and the browser view's own (see CloudPaneController).
void WillChangeActiveTab(BrowserView* browser_view,
                         content::WebContents* old_contents,
                         content::WebContents* new_contents);
void DidChangeActiveTab(BrowserView* browser_view,
                        content::WebContents* old_contents,
                        content::WebContents* new_contents);

// The host that places the tab-modal dialogs of `contents` over its pane, or
// null when `browser_view` is not a Cloud window or `contents` is in no pane.
web_modal::WebContentsModalDialogHost* GetModalHostFor(
    BrowserView* browser_view,
    content::WebContents* contents);

// Adds the firewall to a navigation (see cloud_firewall.h).
void AddNavigationThrottles(content::NavigationThrottleRegistry& registry);

// Registers Cloud's profile prefs (see cloud_prefs.h).
void RegisterProfilePrefs(user_prefs::PrefRegistrySyncable* registry);

// The URL chrome://newtab opens for regular (not off-the-record) profiles when
// the Cloud UI is enabled, or null for the stock new tab page.
const char* NewTabPageURL();

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_HOOKS_H_
