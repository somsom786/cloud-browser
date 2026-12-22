// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_PANE_CONTROLLER_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_PANE_CONTROLLER_H_

#include <array>

#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "chrome/browser/ui/cloud/cloud_chrome.mojom.h"
#include "chrome/browser/ui/cloud/cloud_geometry.h"
#include "chrome/browser/ui/tabs/tab_strip_model_observer.h"
#include "components/tabs/public/tab_interface.h"

class BrowserWindowInterface;
class TabStripModel;

namespace content {
class WebContents;
}

namespace cloud {

// The pane model of a Cloud window: up to four panes, each showing one tab,
// in a layout of 1-4 visible panes. A port of the original app's panes,
// layout, active, show_tab, tab_to_pane, fill_panes and pane_action.
//
// Chrome keeps one active tab per window and puts that tab in the browser
// view's content area. The invariant is that the active tab is the tab of the
// active pane. The other panes' tabs are shown in extra views next to it, and
// are swapped with the active view by the Will/DidChangeActiveTab hooks in
// BrowserView::OnActiveTabChanged.
//
// All state is derived again from the tab strip by Reconcile(), which never
// changes the tab strip, so it is safe to run from inside tab strip
// notifications.
class CloudPaneController : public TabStripModelObserver {
 public:
  class Client {
   public:
    // The layout, the active pane or the tabs in the panes changed.
    virtual void OnPanesChanged() = 0;
    // Brings the views showing the non-active panes in line with the model.
    // The non-active panes' tabs that the active view still shows (while it
    // is being swapped) are only attached when `attach` is true and the active
    // view no longer holds them.
    virtual void SyncPaneViews(bool attach) = 0;

   protected:
    virtual ~Client() = default;
  };

  CloudPaneController(BrowserWindowInterface* browser,
                      Client* client,
                      int layout);
  CloudPaneController(const CloudPaneController&) = delete;
  CloudPaneController& operator=(const CloudPaneController&) = delete;
  ~CloudPaneController() override;

  int layout() const { return layout_; }
  int active() const { return active_; }

  // The tab shown in `pane` (0-3), or a null handle when the pane is empty.
  tabs::TabHandle PaneTab(int pane) const;
  // Its contents, or null.
  content::WebContents* PaneContents(int pane) const;
  // The visible pane showing `contents` or the tab, or -1.
  int PaneOfContents(const content::WebContents* contents) const;
  int PaneOfTab(tabs::TabHandle tab) const;

  // Commands from the UI. Every tab handle and index is validated.
  void SetLayout(int layout);
  void ActivatePane(int pane);
  // Makes `tab` the active tab: in its pane if it is shown, else in the
  // active pane.
  void ShowTab(tabs::TabHandle tab);
  // Puts `tab` in `pane` (swapping with the pane it was in) and activates it.
  void TabToPane(tabs::TabHandle tab, int pane);
  // Drops `tab` on `pane`: replaces the pane's tab, or, on an edge, makes room
  // next to the pane by growing the layout.
  void DropTab(tabs::TabHandle tab, int pane, mojom::DropZone zone);
  // Makes the tab of `pane` the only one.
  void ExpandPane(int pane);
  // Removes `pane` from the layout. Its tab stays open.
  void ClosePane(int pane);

  // Hooks of BrowserView::OnActiveTabChanged().
  void WillChangeActiveTab();
  void DidChangeActiveTab();

  // TabStripModelObserver:
  void OnTabStripModelChanged(
      TabStripModel* tab_strip_model,
      const TabStripModelChange& change,
      const TabStripSelectionChange& selection) override;

 private:
  TabStripModel* model() const;
  bool InModel(tabs::TabHandle tab) const;
  int IndexInModel(tabs::TabHandle tab) const;
  // Forgets `tab` in the panes that are not visible.
  void ForgetHidden(tabs::TabHandle tab);
  // Derives the model from the tab strip. Returns true if it changed.
  bool Reconcile(bool follow_active_tab = true);
  // See OnTabStripModelChanged().
  void PlaceOpenedTab(const TabStripModelChange& change,
                      const TabStripSelectionChange& selection);
  // Fills empty visible panes with the last tab that is not shown. Returns
  // true if something was filled.
  bool FillPanes();
  // Opens new tabs for the panes that have none to show; posted, because it
  // changes the tab strip.
  void ScheduleNewTabs();
  void OpenNewTabs();
  // Makes the tab strip's active tab the active pane's tab and tells the
  // client.
  void Apply();

  raw_ptr<BrowserWindowInterface> browser_;
  raw_ptr<Client> client_;
  int layout_;
  int active_ = 0;
  std::array<tabs::TabHandle, kMaxPanes> panes_;
  bool reconciling_ = false;
  bool new_tabs_pending_ = false;
  base::WeakPtrFactory<CloudPaneController> weak_factory_{this};
};

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_PANE_CONTROLLER_H_
