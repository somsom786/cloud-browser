// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include <array>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "base/memory/raw_ptr.h"
#include "chrome/browser/ui/cloud/cloud_features.h"
#include "chrome/browser/ui/cloud/cloud_hooks.h"
#include "chrome/browser/ui/cloud/cloud_window.h"
#include "chrome/browser/ui/views/cloud/cloud_browser_layout.h"
#include "chrome/browser/ui/cloud/cloud_pane_controller.h"
#include "chrome/browser/ui/views/cloud/cloud_chrome_view.h"
#include "chrome/browser/ui/views/cloud/cloud_drop_overlay.h"
#include "chrome/browser/ui/views/cloud/cloud_modal_dialog_host.h"
#include "chrome/browser/ui/views/frame/contents_web_view.h"
#include "components/web_modal/web_contents_modal_dialog_host.h"
#include "chrome/browser/ui/view_ids.h"
#include "chrome/browser/ui/views/extensions/extensions_toolbar_desktop.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/layout/browser_view_layout_delegate_impl.h"
#include "chrome/browser/ui/views/frame/top_container_view.h"
#include "chrome/browser/ui/views/toolbar/pinned_toolbar_actions_container.h"
#include "chrome/browser/ui/views/toolbar/toolbar_divider.h"
#include "chrome/browser/ui/views/toolbar/toolbar_view.h"
#include "ui/compositor/layer.h"
#include "ui/views/layout/flex_layout.h"
#include "ui/views/layout/layout_manager_base.h"
#include "ui/views/view_targeter.h"
#include "ui/views/view_targeter_delegate.h"
#include "ui/base/hit_test.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/gfx/geometry/point.h"
#include "ui/views/view_utils.h"

namespace cloud {

namespace {

CloudChromeView* FindUnderlay(const BrowserView* browser_view) {
  for (views::View* child : browser_view->children()) {
    if (CloudChromeView* const underlay =
            views::AsViewClass<CloudChromeView>(child)) {
      return underlay;
    }
  }
  return nullptr;
}

// The toolbar is a little wider than its buttons (see CloudBrowserLayout), and
// the Cloud UI under the extra width has buttons of its own. Only the used
// right end of the top container takes events.
class ClusterTargetDelegate : public views::ViewTargeterDelegate {
 public:
  explicit ClusterTargetDelegate(BrowserView* browser_view)
      : browser_view_(browser_view) {}

  // views::ViewTargeterDelegate:
  bool DoesIntersectRect(const views::View* target,
                         const gfx::Rect& rect) const override {
    if (target != browser_view_->top_container()) {
      return views::ViewTargeterDelegate::DoesIntersectRect(target, rect);
    }
    const CloudWindow* const window =
        CloudWindow::From(browser_view_->browser());
    gfx::Rect local = target->GetLocalBounds();
    const int used = window ? window->native_tail_width() : 0;
    if (used > 0 && used < local.width()) {
      local.Inset(gfx::Insets::TLBR(0, local.width() - used, 0, 0));
    }
    return local.Intersects(rect);
  }

 private:
  raw_ptr<BrowserView> browser_view_;
};

class ClusterTargeter : private ClusterTargetDelegate,
                        public views::ViewTargeter {
 public:
  explicit ClusterTargeter(BrowserView* browser_view)
      : ClusterTargetDelegate(browser_view),
        views::ViewTargeter(static_cast<ClusterTargetDelegate*>(this)) {}
};

// Reduces the stock toolbar to the cluster Cloud keeps natively at the right
// end of its top bar: the extensions puzzle and pinned extension actions,
// downloads (and the other pinned actions) and the app menu. Back, forward,
// reload, home and the location bar are drawn by the Cloud UI instead; the
// location bar stays alive but hidden, so bubbles that anchor to it fall back
// to the app menu button.
void PrepareToolbar(BrowserView* browser_view) {
  ToolbarView* const toolbar = browser_view->toolbar();
  views::LayoutManager* const layout = toolbar->GetLayoutManager();
  if (!layout) {
    return;
  }
  // The normal toolbar is a FlexLayout. Hiding through the layout manager
  // sticks: code that later calls SetVisible(true) (pref changes for the home
  // and forward buttons, for instance) cannot bring the views back.
  views::FlexLayout* const flex = static_cast<views::FlexLayout*>(layout);
  // With the stretchy location bar hidden the buttons would pile up at the
  // left of the toolbar; keep them against the window's right edge.
  flex->SetMainAxisAlignment(views::LayoutAlignment::kEnd);
  views::ManualLayoutUtil util(flex);
  for (views::View* const child : std::vector<views::View*>(
           toolbar->children().begin(), toolbar->children().end())) {
    const bool keep =
        child == toolbar->extensions_container() ||
        child->GetID() == VIEW_ID_APP_MENU ||
        views::IsViewClass<PinnedToolbarActionsContainer>(child);
    util.SetViewHidden(child, !keep);
    if (views::IsViewClass<ToolbarDivider>(child)) {
      // ToolbarView shows its divider again on every layout, so make it
      // invisible instead of hiding it.
      child->SetPaintToLayer();
      child->layer()->SetOpacity(0);
    }
  }

  // The cluster sits above the Cloud UI document, so it paints into its own
  // layer, and over the top bar without a background of its own.
  views::View* const top_container = browser_view->top_container();
  top_container->SetPaintToLayer();
  top_container->layer()->SetFillsBoundsOpaquely(false);
  top_container->SetEventTargeter(
      std::make_unique<ClusterTargeter>(browser_view));
}

}  // namespace

std::unique_ptr<BrowserViewLayout> MaybeCreateCloudLayout(
    BrowserView* browser_view,
    BrowserViewLayoutViews& views) {
  if (!IsCloudUI(browser_view->browser())) {
    return nullptr;
  }
  // Index 0 keeps the underlay below every other child, so the page views
  // and native leftovers stack on top of it.
  CloudChromeView* const underlay = browser_view->AddChildViewAt(
      std::make_unique<CloudChromeView>(browser_view), 0);
  // The views for the pages of the panes other than the active one come
  // right above it.
  std::array<ContentsWebView*, kMaxPanes> pane_views;
  for (int i = 0; i < kMaxPanes; ++i) {
    pane_views[i] = browser_view->AddChildViewAt(
        std::make_unique<ContentsWebView>(browser_view->GetProfile()), 1 + i);
    pane_views[i]->SetVisible(false);
  }
  underlay->SetPaneViews(pane_views);
  // Above the pages: a tab being dragged over the panes outlines its target.
  underlay->SetDropOverlay(
      browser_view->AddChildView(std::make_unique<CloudDropOverlay>()));
  PrepareToolbar(browser_view);
  return std::make_unique<CloudBrowserLayout>(
      std::make_unique<BrowserViewLayoutDelegateImpl>(*browser_view),
      std::move(views), browser_view, underlay);
}

std::optional<int> NonClientHitTest(BrowserView* browser_view,
                                    const gfx::Point& point) {
  CloudChromeView* const underlay = FindUnderlay(browser_view);
  if (!underlay || !underlay->GetVisible()) {
    return std::nullopt;
  }
  gfx::Point in_browser_view(point);
  views::View::ConvertPointToTarget(browser_view->parent(), browser_view,
                                    &in_browser_view);
  if (!browser_view->GetLocalBounds().Contains(in_browser_view)) {
    return std::nullopt;
  }
  // The native cluster sits in the top bar's drag region; clicks there belong
  // to its buttons.
  const views::View* const top_container = browser_view->top_container();
  if (top_container->GetVisible() &&
      top_container->bounds().Contains(in_browser_view)) {
    // The toolbar is wider than its buttons (see CloudBrowserLayout): only
    // the right end belongs to them.
    const CloudWindow* const window =
        CloudWindow::From(browser_view->browser());
    const int used = window ? window->native_tail_width() : 0;
    if (in_browser_view.x() >= browser_view->width() - used) {
      return HTCLIENT;
    }
  }
  gfx::Point in_underlay(in_browser_view);
  views::View::ConvertPointToTarget(browser_view, underlay, &in_underlay);
  return underlay->IsDraggableAt(in_underlay) ? HTCAPTION : HTCLIENT;
}

bool HidesCaptionButtons(const BrowserView* browser_view) {
  return browser_view && FindUnderlay(browser_view);
}

bool DisablesChromeSplitView(const BrowserWindowInterface* browser) {
  return IsCloudUI(browser);
}

bool FocusLocationBar(BrowserView* browser_view) {
  CloudChromeView* const underlay = FindUnderlay(browser_view);
  if (!underlay) {
    return false;
  }
  // Like the stock omnibox, there is nothing to focus while fullscreen hides
  // the UI.
  if (!underlay->GetVisible()) {
    return true;
  }
  if (CloudWindow* const window = CloudWindow::From(browser_view->browser())) {
    window->RequestEdit();
  }
  return true;
}

bool HandleAccelerator(BrowserView* browser_view,
                       const ui::Accelerator& accelerator) {
  CloudChromeView* const underlay = FindUnderlay(browser_view);
  return underlay && underlay->GetVisible() &&
         underlay->HandleCloudAccelerator(accelerator);
}

void WillChangeActiveTab(BrowserView* browser_view,
                         content::WebContents* old_contents,
                         content::WebContents* new_contents) {
  if (CloudWindow* const window = CloudWindow::From(browser_view->browser())) {
    window->panes().WillChangeActiveTab();
  }
}

void DidChangeActiveTab(BrowserView* browser_view,
                        content::WebContents* old_contents,
                        content::WebContents* new_contents) {
  if (CloudWindow* const window = CloudWindow::From(browser_view->browser())) {
    window->panes().DidChangeActiveTab();
  }
}

web_modal::WebContentsModalDialogHost* GetModalHostFor(
    BrowserView* browser_view,
    content::WebContents* contents) {
  CloudWindow* const window = CloudWindow::From(browser_view->browser());
  CloudChromeView* const underlay = FindUnderlay(browser_view);
  if (!window || !underlay) {
    return nullptr;
  }
  return underlay->modal_host(window->panes().PaneOfContents(contents));
}

}  // namespace cloud
