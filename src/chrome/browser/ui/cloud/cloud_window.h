// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_WINDOW_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_WINDOW_H_

#include <memory>

#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/observer_list.h"
#include "base/observer_list_types.h"
#include "chrome/browser/ui/cloud/cloud_pane_controller.h"
#include "ui/base/unowned_user_data/scoped_unowned_user_data.h"

class BrowserWindowInterface;

namespace gfx {
class Rect;
}

namespace cloud {

class RadarTabs;

// Per-window Cloud UI state shared by the layout, the WebUI page handler and
// the hooks in BrowserView. Owned by the views side (CloudChromeView) and
// found through the browser window's UnownedUserDataHost.
class CloudWindow : public CloudPaneController::Client {
 public:
  DECLARE_USER_DATA(CloudWindow);

  // Implemented by the views side.
  class Delegate {
   public:
    // The pane geometry changed; the browser view must lay out again.
    virtual void InvalidateCloudLayout() = 0;
    // Gives keyboard focus to the Cloud UI document.
    virtual void FocusCloudUI() = 0;
    // Gives keyboard focus to the page in the active pane.
    virtual void FocusActivePane() = 0;
    // See CloudPaneController::Client::SyncPaneViews().
    virtual void SyncPaneViews(bool attach) = 0;
    // Outlines `rect` (in DIPs of the browser view) above the pages while a
    // tab is dragged over the panes; an empty rect clears it.
    virtual void SetDropHint(const gfx::Rect& rect) = 0;

   protected:
    virtual ~Delegate() = default;
  };

  class Observer : public base::CheckedObserver {
   public:
    // Sidebar, layout or active pane changed.
    virtual void OnCloudWindowChanged() {}
    // The browser asked for the address field of `pane` (Ctrl+L, Alt+D...).
    virtual void OnEditRequested(int pane) {}
  };

  CloudWindow(BrowserWindowInterface* browser, Delegate* delegate);
  CloudWindow(const CloudWindow&) = delete;
  CloudWindow& operator=(const CloudWindow&) = delete;
  ~CloudWindow() override;

  static CloudWindow* From(BrowserWindowInterface* browser);

  base::WeakPtr<CloudWindow> GetWeakPtr() {
    return weak_factory_.GetWeakPtr();
  }

  bool sidebar() const { return sidebar_; }
  int layout() const { return panes_->layout(); }
  int active() const { return panes_->active(); }
  BrowserWindowInterface* browser() const { return browser_; }
  CloudPaneController& panes() { return *panes_; }
  // Width in DIPs the native extensions/downloads/app-menu cluster takes at
  // the right end of the top bar. The WebUI keeps that space free.
  int native_tail_width() const { return native_tail_width_; }

  void ToggleSidebar();
  // Switches to `layout` (1-4) panes.
  void SetLayout(int layout);

  // Called by the layout when the native cluster's width changes. Only the
  // WebUI needs to know; the native layout already has the new size.
  void SetNativeTailWidth(int width);

  // Opens the address field of the active pane.
  void RequestEdit();
  void FocusActivePane();
  void SetDropHint(const gfx::Rect& rect);

  void AddObserver(Observer* observer);
  void RemoveObserver(Observer* observer);

  // CloudPaneController::Client:
  void OnPanesChanged() override;
  void SyncPaneViews(bool attach) override;

 private:
  void NotifyChanged();

  raw_ptr<Delegate> delegate_;
  raw_ptr<BrowserWindowInterface> browser_;
  bool sidebar_ = true;
  int saved_layout_ = 1;
  int native_tail_width_ = 0;
  bool edit_requested_ = false;
  base::ObserverList<Observer> observers_;
  std::unique_ptr<CloudPaneController> panes_;
  std::unique_ptr<RadarTabs> radar_tabs_;
  ui::ScopedUnownedUserData<CloudWindow> scoped_user_data_;
  base::WeakPtrFactory<CloudWindow> weak_factory_{this};
};

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_WINDOW_H_
