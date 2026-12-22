// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/views/cloud/cloud_modal_dialog_host.h"

#include <algorithm>
#include <vector>

#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface_iterator.h"
#include "chrome/browser/ui/cloud/cloud_geometry.h"
#include "chrome/browser/ui/cloud/cloud_window.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "components/web_modal/modal_dialog_host.h"
#include "ui/gfx/geometry/point.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/gfx/geometry/size.h"
#include "ui/views/widget/widget.h"

namespace cloud {

namespace {
// The stock host lets dialogs overlap the toolbar by this much.
constexpr int kOverlap = 3;
}  // namespace

CloudModalDialogHost::CloudModalDialogHost(BrowserView* browser_view, int pane)
    : browser_view_(browser_view), pane_(pane) {}

CloudModalDialogHost::~CloudModalDialogHost() {
  observers_.Notify(&web_modal::ModalDialogHostObserver::OnHostDestroying);
}

gfx::Rect CloudModalDialogHost::PaneBounds() const {
  const CloudWindow* const window = CloudWindow::From(browser_view_->browser());
  const int layout = window ? window->layout() : 1;
  const std::vector<gfx::Rect> cells = PaneCells(
      layout,
      PaneArea(browser_view_->size(), window ? window->sidebar() : true));
  const gfx::Rect content = PaneContent(cells[std::min<size_t>(
      static_cast<size_t>(std::max(pane_, 0)), cells.size() - 1)]);
  return browser_view_->ConvertRectToWidget(content);
}

gfx::NativeView CloudModalDialogHost::GetHostView() const {
  views::Widget* const host_widget = views::Widget::GetWidgetForNativeView(
      browser_view_->GetWidgetForAnchoring()->GetNativeView());
  return host_widget ? host_widget->GetNativeView() : gfx::NativeView();
}

gfx::Point CloudModalDialogHost::GetDialogPosition(
    const gfx::Size& dialog_size) {
  const gfx::Rect pane = PaneBounds();
  const int centered = pane.CenterPoint().x() - dialog_size.width() / 2;
  const int x = std::min(std::max(centered, 0),
                         std::max(0, browser_view_->width() - dialog_size.width()));
  return gfx::Point(x, pane.y() - kOverlap);
}

bool CloudModalDialogHost::ShouldActivateDialog() const {
  return GetLastActiveBrowserWindowInterfaceWithAnyProfile() ==
         browser_view_->browser();
}

bool CloudModalDialogHost::ShouldConstrainDialogBoundsByHost() {
  return true;
}

void CloudModalDialogHost::AddObserver(
    web_modal::ModalDialogHostObserver* observer) {
  observers_.AddObserver(observer);
}

void CloudModalDialogHost::RemoveObserver(
    web_modal::ModalDialogHostObserver* observer) {
  observers_.RemoveObserver(observer);
}

void CloudModalDialogHost::NotifyPositionRequiresUpdate() {
  observers_.Notify(
      &web_modal::ModalDialogHostObserver::OnPositionRequiresUpdate);
}

gfx::Size CloudModalDialogHost::GetMaximumDialogSize() {
  // As in the stock host, dialogs may be wider than a small pane: they stay
  // inside the browser window instead.
  const gfx::Rect pane = PaneBounds();
  const gfx::Rect window = browser_view_->ConvertRectToWidget(
      browser_view_->GetLocalBounds());
  return gfx::Size(window.width(), std::max(0, pane.bottom() - pane.y() + kOverlap));
}

}  // namespace cloud
