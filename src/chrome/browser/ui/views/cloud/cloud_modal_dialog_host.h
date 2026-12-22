// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_VIEWS_CLOUD_CLOUD_MODAL_DIALOG_HOST_H_
#define CHROME_BROWSER_UI_VIEWS_CLOUD_CLOUD_MODAL_DIALOG_HOST_H_

#include "base/memory/raw_ptr.h"
#include "base/observer_list.h"
#include "components/web_modal/web_contents_modal_dialog_host.h"
#include "ui/gfx/geometry/rect.h"

class BrowserView;

namespace cloud {

// Places the tab-modal dialogs (JS alerts, passkey and permission sheets...) of
// the tab in one pane over that pane, whichever pane the browser view's own
// content area happens to be showing.
class CloudModalDialogHost : public web_modal::WebContentsModalDialogHost {
 public:
  CloudModalDialogHost(BrowserView* browser_view, int pane);
  CloudModalDialogHost(const CloudModalDialogHost&) = delete;
  CloudModalDialogHost& operator=(const CloudModalDialogHost&) = delete;
  ~CloudModalDialogHost() override;

  // The pane's page area in the browser widget.
  gfx::Rect PaneBounds() const;

  // web_modal::ModalDialogHost:
  gfx::NativeView GetHostView() const override;
  gfx::Point GetDialogPosition(const gfx::Size& dialog_size) override;
  bool ShouldActivateDialog() const override;
  bool ShouldConstrainDialogBoundsByHost() override;
  void AddObserver(web_modal::ModalDialogHostObserver* observer) override;
  void RemoveObserver(web_modal::ModalDialogHostObserver* observer) override;
  void NotifyPositionRequiresUpdate() override;

  // web_modal::WebContentsModalDialogHost:
  gfx::Size GetMaximumDialogSize() override;

 private:
  const raw_ptr<BrowserView> browser_view_;
  const int pane_;
  base::ObserverList<web_modal::ModalDialogHostObserver> observers_;
};

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_VIEWS_CLOUD_CLOUD_MODAL_DIALOG_HOST_H_
