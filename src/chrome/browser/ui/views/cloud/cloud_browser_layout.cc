// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/views/cloud/cloud_browser_layout.h"

#include <algorithm>
#include <utility>

#include "chrome/browser/ui/cloud/cloud_geometry.h"
#include "chrome/browser/ui/cloud/cloud_window.h"
#include "chrome/browser/ui/views/cloud/cloud_chrome_view.h"
#include "chrome/browser/ui/views/cloud/cloud_drop_overlay.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/contents_web_view.h"
#include "chrome/browser/ui/views/frame/custom_corners_background.h"
#include "chrome/browser/ui/views/frame/multi_contents_view.h"
#include "chrome/browser/ui/views/frame/tab_strip_region_view.h"
#include "chrome/browser/ui/views/frame/vertical_tab_strip_background_blur_backdrop.h"
#include "chrome/browser/ui/views/frame/vertical_tab_strip_region_view.h"
#include "chrome/browser/ui/views/infobars/infobar_container_view.h"
#include "chrome/browser/ui/views/side_panel/side_panel.h"
#include "chrome/browser/ui/views/toolbar/toolbar_view.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/views/view.h"

namespace {

// Room beyond the used width that the toolbar always has. The extensions
// container only grows to show one more pinned action if it is offered room
// for it, and that takes more than the action's own width. Events in the
// slack go to the Cloud UI below (see ClusterTargeter).
constexpr int kClusterSlack = 120;
// Before the first measurement: the extensions puzzle and the app menu.
constexpr int kInitialClusterWidth = 80;

}  // namespace

CloudBrowserLayout::CloudBrowserLayout(
    std::unique_ptr<BrowserViewLayoutDelegate> delegate,
    BrowserViewLayoutViews views,
    BrowserView* browser_view,
    CloudChromeView* underlay)
    : BrowserViewTabbedLayoutImpl(std::move(delegate), std::move(views)),
      browser_view_(browser_view),
      underlay_(underlay) {
  ToolbarView* const toolbar = browser_view->toolbar();
  observations_.AddObservation(toolbar);
  for (views::View* const child : toolbar->children()) {
    observations_.AddObservation(child);
  }
}

CloudBrowserLayout::~CloudBrowserLayout() = default;

CloudBrowserLayout::ProposedLayout CloudBrowserLayout::CalculateProposedLayout(
    const BrowserLayoutParams& params) const {
  ProposedLayout layout =
      BrowserViewTabbedLayoutImpl::CalculateProposedLayout(params);

  // Fullscreen (F11 or a page going fullscreen) keeps the stock behaviour:
  // the page fills the window and the Cloud UI is hidden.
  if (browser_view_->IsFullscreen()) {
    layout.AddChild(underlay_, gfx::Rect(), false);
    for (int i = 0; i < cloud::kMaxPanes; ++i) {
      if (views::View* const pane_view = underlay_->pane_view(i)) {
        layout.AddChild(pane_view, gfx::Rect(), false);
      }
    }
    return layout;
  }

  const gfx::Rect host(views().browser_view->size());
  layout.AddChild(underlay_, host, true);
  if (CloudDropOverlay* const overlay = underlay_->drop_overlay()) {
    const bool hinting = !overlay->hint().IsEmpty();
    layout.AddChild(overlay, hinting ? host : gfx::Rect(), hinting);
  }

  auto find = [&layout](views::View* view) -> ProposedLayout* {
    if (!view) {
      return nullptr;
    }
    const auto it = layout.children.find(view);
    return it == layout.children.end() ? nullptr : &it->second;
  };
  auto hide = [&find](views::View* view) {
    if (ProposedLayout* const child = find(view)) {
      child->bounds = gfx::Rect();
      child->visibility = false;
    }
  };
  hide(views().horizontal_tab_strip_region_view);
  hide(views().vertical_tab_strip_region_view);
  hide(views().vertical_tab_strip_top_corner);
  hide(views().vertical_tab_strip_bottom_corner);
  hide(views().vertical_tab_strip_background_blur_backdrop);
  hide(views().main_shadow_overlay);
  hide(views().main_background_region);

  cloud::CloudWindow* const window =
      cloud::CloudWindow::From(browser_view_->browser());

  // The toolbar is kept as a small native cluster at the right end of the top
  // bar: extension actions and the puzzle menu, downloads and the app menu.
  // Bubbles and popups anchor to its buttons. Everything else in the toolbar
  // is hidden (see PrepareToolbar()); the top container's other children
  // are hidden here.
  if (ProposedLayout* const top = find(views().top_container)) {
    // The toolbar is wider than its buttons by a little slack: the extensions
    // container only grows (to show a newly pinned action, for instance) if
    // there is room for it. The WebUI keeps just the used width free.
    const int used = window && window->native_tail_width() > 0
                         ? window->native_tail_width()
                         : kInitialClusterWidth;
    const int width = std::min(used + kClusterSlack, host.width() / 3);
    top->bounds =
        gfx::Rect(host.width() - width, 0, width, cloud::kTopBarHeight);
    top->visibility = true;
    for (auto& [child, child_layout] : top->children) {
      if (child == views().toolbar) {
        child_layout.bounds = gfx::Rect(top->bounds.size());
        child_layout.visibility = true;
      } else {
        child_layout.bounds = gfx::Rect();
        child_layout.visibility = false;
      }
    }
  }

  const int pane_count = window ? window->layout() : 1;
  const int active = window ? std::min(window->active(), pane_count - 1) : 0;
  const std::vector<gfx::Rect> cells = cloud::PaneCells(
      pane_count,
      cloud::PaneArea(host.size(), window ? window->sidebar() : true));
  // The browser view's own content area shows the active pane's page; the
  // other panes' pages sit in views of their own.
  gfx::Rect content = cloud::PaneContent(cells[active]);
  for (int i = 0; i < cloud::kMaxPanes; ++i) {
    if (views::View* const pane_view = underlay_->pane_view(i)) {
      const bool shown = i < pane_count && i != active;
      layout.AddChild(pane_view,
                      shown ? cloud::PaneContent(cells[i]) : gfx::Rect(),
                      shown);
    }
  }

  // The side panel docks inside the active pane, on the right.
  if (ProposedLayout* const side_panel = find(views().side_panel);
      side_panel && !side_panel->bounds.IsEmpty() &&
      side_panel->visibility.value_or(true)) {
    const int width = std::min(side_panel->bounds.width(), content.width() / 2);
    side_panel->bounds = gfx::Rect(content.right() - width, content.y(), width,
                                   content.height());
    content.set_width(content.width() - width);
  }

  // Infobars sit at the top of the active pane, under its header.
  if (ProposedLayout* const infobars = find(views().infobar_container);
      infobars && infobars->visibility.value_or(false)) {
    const int height = std::min(infobars->bounds.height(), content.height());
    infobars->bounds =
        gfx::Rect(content.x(), content.y(), content.width(), height);
    content.Inset(gfx::Insets::TLBR(height, 0, 0, 0));
  }

  if (ProposedLayout* const contents = find(views().multi_contents_view)) {
    contents->bounds = content;
  }
  views().multi_contents_view->SetShouldShowTopSeparator(false);
  return layout;
}

void CloudBrowserLayout::ConfigureTopContainerBackground(
    const BrowserLayoutParams& params,
    CustomCornersBackground* background) {
  BrowserViewTabbedLayoutImpl::ConfigureTopContainerBackground(params,
                                                               background);
  // The Cloud UI behind the cluster draws the top bar.
  if (!browser_view_->IsFullscreen()) {
    background->SetVisible(false);
  }
}

void CloudBrowserLayout::DoPostLayoutVisualAdjustments(
    const BrowserLayoutParams& params) {
  BrowserViewTabbedLayoutImpl::DoPostLayoutVisualAdjustments(params);
  if (browser_view_->IsFullscreen()) {
    return;
  }
  if (auto* const toolbar_background =
          views().toolbar->background()
              ? views().toolbar->background()->AsA<CustomCornersBackground>()
              : nullptr) {
    toolbar_background->SetVisible(false);
  }
}

void CloudBrowserLayout::OnViewBoundsChanged(views::View* observed_view) {
  UpdateClusterWidth();
}

void CloudBrowserLayout::OnViewIsDeleting(views::View* observed_view) {
  observations_.RemoveObservation(observed_view);
}

void CloudBrowserLayout::UpdateClusterWidth() {
  cloud::CloudWindow* const window =
      cloud::CloudWindow::From(browser_view_->browser());
  const views::View* const toolbar = browser_view_->toolbar();
  if (!window || toolbar->width() <= 0) {
    return;
  }
  // The buttons are packed against the right edge (see PrepareToolbar()), so
  // the space they use is what is right of the leftmost visible one.
  int left = toolbar->width();
  for (const views::View* const child : toolbar->children()) {
    if (child->GetVisible() && !child->bounds().IsEmpty()) {
      left = std::min(left, child->x());
    }
  }
  const int used = toolbar->width() - left;
  if (used <= 0 || used == window->native_tail_width()) {
    return;
  }
  window->SetNativeTailWidth(used);
  browser_view_->InvalidateLayout();
}
