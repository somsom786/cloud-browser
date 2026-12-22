// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_VIEWS_CLOUD_CLOUD_CHROME_VIEW_H_
#define CHROME_BROWSER_UI_VIEWS_CLOUD_CLOUD_CHROME_VIEW_H_

#include <array>
#include <memory>
#include <optional>
#include <vector>

#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "chrome/browser/ui/cloud/cloud_geometry.h"
#include "chrome/browser/ui/cloud/cloud_window.h"
#include "chrome/browser/ui/webui/top_chrome/webui_contents_wrapper.h"
#include "third_party/skia/include/core/SkRegion.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/controls/webview/unhandled_keyboard_event_handler.h"
#include "ui/views/controls/webview/webview.h"

class BrowserView;
class CloudChromeUI;
class ContentsWebView;
class CloudDropOverlay;

namespace cloud {
class CloudModalDialogHost;
}

// Hosts chrome://cloud-chrome.top-chrome across the whole browser view, behind
// the page views. Everything the Cloud UI draws (top bar, tab strip, sidebar,
// pane headers) lives in that one document.
class CloudChromeView : public views::WebView,
                        public WebUIContentsWrapper::Host,
                        public cloud::CloudWindow::Delegate {
  METADATA_HEADER(CloudChromeView, views::WebView)

 public:
  explicit CloudChromeView(BrowserView* browser_view);
  CloudChromeView(const CloudChromeView&) = delete;
  CloudChromeView& operator=(const CloudChromeView&) = delete;
  ~CloudChromeView() override;

  // True if `point` (in this view's coordinates) is in an `app-region: drag`
  // area of the Cloud UI, such as the empty parts of the top bar.
  bool IsDraggableAt(const gfx::Point& point) const;

  // Runs the Cloud shortcut for `accelerator`: Ctrl+L or Alt+D (address
  // field), Ctrl+S (sidebar) or Ctrl+Shift+1-4 (layout). Returns false if
  // `accelerator` is not one of them.
  bool HandleCloudAccelerator(const ui::Accelerator& accelerator);

  // Hands over the views that show the panes other than the active one. They
  // are children of the browser view, laid out by CloudBrowserLayout.
  void SetPaneViews(
      std::array<ContentsWebView*, cloud::kMaxPanes> pane_views);
  ContentsWebView* pane_view(int pane) const { return pane_views_[pane]; }
  // The dialog host of the tabs shown in `pane`.
  cloud::CloudModalDialogHost* modal_host(int pane) const;
  // Created by the hook that installs the Cloud UI.
  void SetDropOverlay(CloudDropOverlay* overlay) { drop_overlay_ = overlay; }
  CloudDropOverlay* drop_overlay() const { return drop_overlay_; }

  // WebUIContentsWrapper::Host:
  void ShowUI() override;
  void CloseUI() override;
  bool HandleKeyboardEvent(content::WebContents* source,
                           const input::NativeWebKeyboardEvent& event) override;
  void DraggableRegionsChanged(
      const std::vector<blink::mojom::DraggableRegionPtr>& regions,
      content::WebContents* contents) override;

  // cloud::CloudWindow::Delegate:
  void InvalidateCloudLayout() override;
  void FocusCloudUI() override;
  void FocusActivePane() override;
  void SyncPaneViews(bool attach) override;
  void SetDropHint(const gfx::Rect& rect) override;

  // views::View:
  void OnBoundsChanged(const gfx::Rect& previous_bounds) override;
  void AddedToWidget() override;
  void RemovedFromWidget() override;
  bool AcceleratorPressed(const ui::Accelerator& accelerator) override;

 private:
  CloudChromeUI* GetUI();
  // The user clicked or typed in the page of a non-active pane: that pane
  // becomes the active one.
  void OnPaneInput(int pane);
  void NotifyModalHosts();

  raw_ptr<BrowserView> browser_view_;
  // Declared before the contents so that the page handler, which lives in the
  // WebUI, never outlives it.
  std::unique_ptr<cloud::CloudWindow> cloud_window_;
  std::unique_ptr<WebUIContentsWrapper> contents_wrapper_;
  std::array<raw_ptr<ContentsWebView>, cloud::kMaxPanes> pane_views_ = {};
  raw_ptr<CloudDropOverlay> drop_overlay_;
  std::array<std::unique_ptr<cloud::CloudModalDialogHost>, cloud::kMaxPanes>
      modal_hosts_;
  // Tells which pane the user's mouse or keys went to.
  class PaneInputObserver;
  std::array<std::unique_ptr<PaneInputObserver>, cloud::kMaxPanes>
      input_observers_;
  std::optional<SkRegion> draggable_region_;
  // Lets browser accelerators (Ctrl+T, Ctrl+W...) work while the Cloud UI has
  // focus.
  views::UnhandledKeyboardEventHandler unhandled_keyboard_event_handler_;
  base::WeakPtrFactory<CloudChromeView> weak_factory_{this};
};

#endif  // CHROME_BROWSER_UI_VIEWS_CLOUD_CLOUD_CHROME_VIEW_H_
