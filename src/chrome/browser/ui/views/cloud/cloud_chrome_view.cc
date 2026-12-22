// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/views/cloud/cloud_chrome_view.h"

#include "base/functional/bind.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/cloud/cloud_chrome_ui.h"
#include "chrome/browser/ui/cloud/cloud_pane_controller.h"
#include "chrome/browser/ui/views/cloud/cloud_drop_overlay.h"
#include "chrome/browser/ui/views/cloud/cloud_modal_dialog_host.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/contents_web_view.h"
#include "chrome/browser/ui/webui/webui_embedding_context.h"
#include "chrome/grit/branded_strings.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_contents_observer.h"
#include "third_party/blink/public/common/input/web_input_event.h"
#include "content/public/browser/web_ui.h"
#include "content/public/common/referrer.h"
#include "third_party/blink/public/mojom/page/draggable_region.mojom.h"
#include "ui/base/accelerators/accelerator.h"
#include "ui/base/accelerators/accelerator_manager.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/page_transition_types.h"
#include "ui/events/event_constants.h"
#include "ui/events/keycodes/keyboard_codes.h"
#include "ui/gfx/draggable_region.h"
#include "ui/views/focus/focus_manager.h"
#include "url/gurl.h"

namespace {

// Like WebUIContentsWrapperT<CloudChromeUI>, without registering a WebUI name
// for metrics (that list is a generated header many files include).
class CloudChromeContentsWrapper : public WebUIContentsWrapper {
 public:
  explicit CloudChromeContentsWrapper(Profile* profile)
      : WebUIContentsWrapper(GURL(cloud::kCloudChromeURL),
                             profile,
                             IDS_PRODUCT_NAME,
                             /*webui_resizes_host=*/false,
                             /*esc_closes_ui=*/false,
                             /*supports_draggable_regions=*/true,
                             CloudChromeUI::GetWebUIName()) {
    SetEmbedder();
  }

  // WebUIContentsWrapper:
  void ReloadWebContents() override {
    web_contents()->GetController().LoadURL(
        GURL(cloud::kCloudChromeURL), content::Referrer(),
        ui::PAGE_TRANSITION_AUTO_TOPLEVEL, std::string());
    SetEmbedder();
  }
  base::WeakPtr<WebUIContentsWrapper> GetWeakPtr() override {
    return weak_ptr_factory_.GetWeakPtr();
  }

 private:
  void SetEmbedder() {
    content::WebUI* const webui = web_contents()->GetWebUI();
    if (CloudChromeUI* const ui =
            webui && webui->GetController()
                ? webui->GetController()->GetAs<CloudChromeUI>()
                : nullptr) {
      ui->set_embedder(weak_ptr_factory_.GetWeakPtr());
    }
  }

  base::WeakPtrFactory<WebUIContentsWrapper> weak_ptr_factory_{this};
};

}  // namespace

// Reports real input (not programmatic focus changes) to the page of a pane.
class CloudChromeView::PaneInputObserver : public content::WebContentsObserver {
 public:
  PaneInputObserver(CloudChromeView* view, int pane)
      : view_(view), pane_(pane) {}

  void Watch(content::WebContents* contents) { Observe(contents); }

  // content::WebContentsObserver:
  void DidGetUserInteraction(const blink::WebInputEvent& event) override {
    switch (event.GetType()) {
      case blink::WebInputEvent::Type::kMouseDown:
      case blink::WebInputEvent::Type::kTouchStart:
      case blink::WebInputEvent::Type::kRawKeyDown:
        view_->OnPaneInput(pane_);
        break;
      default:
        break;
    }
  }

 private:
  raw_ptr<CloudChromeView> view_;
  const int pane_;
};

CloudChromeView::CloudChromeView(BrowserView* browser_view)
    : views::WebView(browser_view->browser()->GetProfile()),
      browser_view_(browser_view) {
  BrowserWindowInterface* const browser = browser_view->browser();
  cloud_window_ = std::make_unique<cloud::CloudWindow>(browser, this);
  contents_wrapper_ =
      std::make_unique<CloudChromeContentsWrapper>(browser->GetProfile());
  contents_wrapper_->SetHost(weak_factory_.GetWeakPtr());
  SetWebContents(contents_wrapper_->web_contents());
  webui::SetBrowserWindowInterface(contents_wrapper_->web_contents(), browser);
}

CloudChromeView::~CloudChromeView() {
  if (contents_wrapper_) {
    contents_wrapper_->SetHost(nullptr);
  }
  SetWebContents(nullptr);
  contents_wrapper_.reset();
}

bool CloudChromeView::IsDraggableAt(const gfx::Point& point) const {
  return draggable_region_ && draggable_region_->contains(point.x(), point.y());
}

bool CloudChromeView::HandleCloudAccelerator(
    const ui::Accelerator& accelerator) {
  if (accelerator.key_state() != ui::Accelerator::KeyState::PRESSED) {
    return false;
  }
  const ui::KeyboardCode key = accelerator.key_code();
  switch (accelerator.modifiers()) {
    case ui::EF_CONTROL_DOWN:
      if (key == ui::VKEY_L) {
        cloud_window_->RequestEdit();
        return true;
      }
      if (key == ui::VKEY_S) {
        cloud_window_->ToggleSidebar();
        return true;
      }
      return false;
    case ui::EF_ALT_DOWN:
      if (key == ui::VKEY_D) {
        cloud_window_->RequestEdit();
        return true;
      }
      return false;
    case ui::EF_CONTROL_DOWN | ui::EF_SHIFT_DOWN:
      if (key >= ui::VKEY_1 && key <= ui::VKEY_4) {
        cloud_window_->SetLayout(key - ui::VKEY_0);
        return true;
      }
      return false;
    default:
      return false;
  }
}

void CloudChromeView::ShowUI() {}

void CloudChromeView::CloseUI() {}

bool CloudChromeView::HandleKeyboardEvent(
    content::WebContents* source,
    const input::NativeWebKeyboardEvent& event) {
  return unhandled_keyboard_event_handler_.HandleKeyboardEvent(
      event, GetFocusManager());
}

void CloudChromeView::DraggableRegionsChanged(
    const std::vector<blink::mojom::DraggableRegionPtr>& regions,
    content::WebContents* contents) {
  draggable_region_ = gfx::DraggableRegionsToSkRegion(regions);
}

void CloudChromeView::InvalidateCloudLayout() {
  browser_view_->InvalidateLayout();
}

void CloudChromeView::FocusCloudUI() {
  RequestFocus();
}

void CloudChromeView::FocusActivePane() {
  if (views::WebView* const contents =
          browser_view_->GetActiveContentsWebView();
      contents && contents->web_contents()) {
    contents->RequestFocus();
  }
}

void CloudChromeView::SetPaneViews(
    std::array<ContentsWebView*, cloud::kMaxPanes> pane_views) {
  for (int i = 0; i < cloud::kMaxPanes; ++i) {
    pane_views_[i] = pane_views[i];
    modal_hosts_[i] =
        std::make_unique<cloud::CloudModalDialogHost>(browser_view_, i);
    input_observers_[i] = std::make_unique<PaneInputObserver>(this, i);
  }
}

cloud::CloudModalDialogHost* CloudChromeView::modal_host(int pane) const {
  return pane >= 0 && pane < cloud::kMaxPanes ? modal_hosts_[pane].get()
                                              : nullptr;
}

void CloudChromeView::OnPaneInput(int pane) {
  // Activating swaps page views: never in the middle of the input event that
  // caused it.
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE,
      base::BindOnce(
          [](base::WeakPtr<CloudChromeView> self, int pane) {
            if (!self || !self->GetWidget() || !self->GetWidget()->IsVisible()) {
              return;
            }
            cloud::CloudPaneController& panes = self->cloud_window_->panes();
            ContentsWebView* const view = self->pane_views_[pane];
            // Only if the page that got the input is still that pane's page.
            if (view && view->web_contents() &&
                view->web_contents() == panes.PaneContents(pane) &&
                pane != panes.active()) {
              panes.ActivatePane(pane);
            }
          },
          weak_factory_.GetWeakPtr(), pane));
}

void CloudChromeView::SyncPaneViews(bool attach) {
  if (!pane_views_[0]) {
    return;
  }
  cloud::CloudPaneController& panes = cloud_window_->panes();
  views::WebView* const active_view = browser_view_->GetActiveContentsWebView();
  auto wanted = [&panes](int pane) -> content::WebContents* {
    return pane < panes.layout() && pane != panes.active()
               ? panes.PaneContents(pane)
               : nullptr;
  };
  // First let go of every page that is not meant to be here: a page can only
  // be attached to one view.
  for (int i = 0; i < cloud::kMaxPanes; ++i) {
    if (pane_views_[i]->web_contents() != wanted(i)) {
      pane_views_[i]->SetWebContents(nullptr);
    }
  }
  if (attach) {
    for (int i = 0; i < cloud::kMaxPanes; ++i) {
      content::WebContents* const contents = wanted(i);
      // The browser view's own view may still hold the page while it swaps.
      if (contents && pane_views_[i]->web_contents() != contents &&
          (!active_view || active_view->web_contents() != contents)) {
        pane_views_[i]->SetWebContents(contents);
      }
    }
  }
  for (int i = 0; i < cloud::kMaxPanes; ++i) {
    input_observers_[i]->Watch(pane_views_[i]->web_contents());
  }
  NotifyModalHosts();
}

void CloudChromeView::SetDropHint(const gfx::Rect& rect) {
  if (!drop_overlay_) {
    return;
  }
  drop_overlay_->SetHint(rect);
  browser_view_->InvalidateLayout();
}

void CloudChromeView::NotifyModalHosts() {
  for (const auto& host : modal_hosts_) {
    if (host) {
      host->NotifyPositionRequiresUpdate();
    }
  }
}

void CloudChromeView::OnBoundsChanged(const gfx::Rect& previous_bounds) {
  views::WebView::OnBoundsChanged(previous_bounds);
  NotifyModalHosts();
  if (CloudChromeUI* const ui = GetUI()) {
    ui->OnHostResized();
  }
}

void CloudChromeView::AddedToWidget() {
  views::WebView::AddedToWidget();
  // High priority, so that they win over the browser's own bindings for the
  // same keys (Ctrl+S saves the page) while a view rather than a page has
  // focus. Pages are handled by cloud::HandleAccelerator().
  views::FocusManager* const focus_manager = GetFocusManager();
  if (!focus_manager) {
    return;
  }
  focus_manager->RegisterAccelerator(
      ui::Accelerator(ui::VKEY_S, ui::EF_CONTROL_DOWN),
      ui::AcceleratorManager::kHighPriority, this);
  for (int key = ui::VKEY_1; key <= ui::VKEY_4; ++key) {
    focus_manager->RegisterAccelerator(
        ui::Accelerator(static_cast<ui::KeyboardCode>(key),
                        ui::EF_CONTROL_DOWN | ui::EF_SHIFT_DOWN),
        ui::AcceleratorManager::kHighPriority, this);
  }
}

void CloudChromeView::RemovedFromWidget() {
  if (views::FocusManager* const focus_manager = GetFocusManager()) {
    focus_manager->UnregisterAccelerators(this);
  }
  views::WebView::RemovedFromWidget();
}

bool CloudChromeView::AcceleratorPressed(const ui::Accelerator& accelerator) {
  return HandleCloudAccelerator(accelerator) ||
         views::WebView::AcceleratorPressed(accelerator);
}

CloudChromeUI* CloudChromeView::GetUI() {
  content::WebUI* const webui =
      contents_wrapper_ ? contents_wrapper_->web_contents()->GetWebUI()
                        : nullptr;
  return webui && webui->GetController()
             ? webui->GetController()->GetAs<CloudChromeUI>()
             : nullptr;
}

BEGIN_METADATA(CloudChromeView)
END_METADATA
