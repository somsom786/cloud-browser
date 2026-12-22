// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_CHROME_PAGE_HANDLER_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_CHROME_PAGE_HANDLER_H_

#include <stdint.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "base/containers/flat_map.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/scoped_observation.h"
#include "base/task/cancelable_task_tracker.h"
#include "chrome/browser/ui/cloud/cloud_chrome.mojom.h"
#include "chrome/browser/ui/cloud/cloud_service.h"
#include "chrome/browser/ui/cloud/cloud_window.h"
#include "chrome/browser/ui/tabs/tab_strip_model_observer.h"
#include "components/history/core/browser/history_types.h"
#include "content/public/browser/web_contents_observer.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"
#include "mojo/public/cpp/bindings/pending_remote.h"
#include "mojo/public/cpp/bindings/receiver.h"
#include "mojo/public/cpp/bindings/remote.h"

class BrowserWindowInterface;
class CloudChromeUI;
class TabStripModel;

namespace tabs {
class TabInterface;
}

// Serves one chrome://cloud-chrome.top-chrome document. Builds the coalesced
// state (the port of the original app's App::flush) and runs the commands the
// UI sends. Every id and index coming from the renderer is validated.
class CloudChromePageHandler : public cloud::mojom::PageHandler,
                               public TabStripModelObserver,
                               public content::WebContentsObserver,
                               public cloud::CloudWindow::Observer,
                               public cloud::CloudService::Observer {
 public:
  CloudChromePageHandler(
      CloudChromeUI* webui,
      BrowserWindowInterface* browser,
      mojo::PendingRemote<cloud::mojom::Page> page,
      mojo::PendingReceiver<cloud::mojom::PageHandler> receiver);
  CloudChromePageHandler(const CloudChromePageHandler&) = delete;
  CloudChromePageHandler& operator=(const CloudChromePageHandler&) = delete;
  ~CloudChromePageHandler() override;

  // Pushes the state on the next turn of the message loop, once, no matter
  // how many changes come in before then.
  void ScheduleUpdate();

  // cloud::mojom::PageHandler:
  void Ready() override;
  void Window(cloud::mojom::WindowAction action) override;
  void Nav(cloud::mojom::NavAction action) override;
  void NewTab() override;
  void CloseTab(int32_t id) override;
  void ShowTab(int32_t id) override;
  void MoveTab(int32_t id, int32_t to) override;
  void TabToPane(int32_t id, int32_t pane) override;
  void DropTab(int32_t id, int32_t pane, cloud::mojom::DropZone zone) override;
  void SetDropHint(int32_t x, int32_t y, int32_t width, int32_t height) override;
  void FocusPane(int32_t pane) override;
  void Pane(int32_t pane, cloud::mojom::PaneAction action) override;
  void SetLayout(int32_t n) override;
  void ToggleSidebar() override;
  void StartEdit(int32_t pane) override;
  void Go(int32_t pane, const std::string& text) override;
  void Open(const GURL& url) override;
  void OpenExtensions() override;
  void OpenCa(const std::string& ca) override;
  void CopyCa(const std::string& ca) override;
  void PreloadCa(const std::string& ca) override;
  void SetSetting(const std::string& key, bool on) override;
  void SetTerminal(const std::string& key) override;
  void SetText(const std::string& key, const std::string& value) override;
  void ToastAction(int32_t token) override;
  void ClearRadar() override;
  void OpenTracker() override;

  // TabStripModelObserver:
  void OnTabStripModelChanged(
      TabStripModel* tab_strip_model,
      const TabStripModelChange& change,
      const TabStripSelectionChange& selection) override;
  void OnTabChangedAt(tabs::TabInterface* tab,
                      TabChangeType change_type) override;

  // content::WebContentsObserver (the active tab):
  void DidChangeThemeColor() override;
  void PrimaryPageChanged(content::Page& page) override;

  // cloud::CloudWindow::Observer:
  void OnCloudWindowChanged() override;
  void OnEditRequested(int pane) override;

  // cloud::CloudService::Observer:
  void OnRadarChanged() override;
  void OnToast(cloud::CloudWindow* window,
               const cloud::ToastInfo& toast) override;

 private:
  // Tells the handler when a page shown in a pane changes what the pane's
  // header shows (its theme colour, address or loading state).
  class PaneWatcher;

  struct CachedIcon {
    uint32_t generation_id = 0;
    std::string data_url;
  };

  TabStripModel* tab_strip_model();
  // Returns the index of the tab with handle `id` in this window, or -1.
  int IndexOfTab(int32_t id);
  void ObserveActiveTab();
  // Watches the pages of the visible panes.
  void WatchPanes();
  // Makes `pane` the active one, for the pane's own commands.
  bool Activate(int32_t pane);
  void PushState();
  cloud::mojom::StatePtr BuildState();
  std::string TrackedText() const;
  // Opens `url` in the pane after the active one (making room first).
  void OpenInNextPane(const GURL& url);
  // Reloads `hist_` from the profile's most visited sites.
  void RefreshHistory();
  void OnHistory(history::MostVisitedURLList urls);
  // The favicon of `tab` as a data: URL, re-encoded only when it changes.
  std::string IconOf(tabs::TabInterface* tab,
                     base::flat_map<int32_t, CachedIcon>& next_cache);

  raw_ptr<CloudChromeUI> webui_;
  raw_ptr<BrowserWindowInterface> browser_;
  raw_ptr<cloud::CloudWindow> window_;
  bool ready_ = false;
  bool update_pending_ = false;
  cloud::mojom::StatePtr last_state_;
  // A pane whose address field was asked to open before the page was ready.
  std::optional<int> pending_edit_;
  base::flat_map<int32_t, CachedIcon> icon_cache_;
  // Addresses the address field can complete to.
  std::vector<std::string> hist_;
  base::CancelableTaskTracker history_tracker_;
  std::vector<std::unique_ptr<PaneWatcher>> pane_watchers_;
  base::ScopedObservation<cloud::CloudWindow, cloud::CloudWindow::Observer>
      window_observation_{this};
  raw_ptr<cloud::CloudService> service_ = nullptr;
  base::ScopedObservation<cloud::CloudService, cloud::CloudService::Observer>
      service_observation_{this};

  mojo::Remote<cloud::mojom::Page> page_;
  mojo::Receiver<cloud::mojom::PageHandler> receiver_;
  base::WeakPtrFactory<CloudChromePageHandler> weak_factory_{this};
};

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_CHROME_PAGE_HANDLER_H_
