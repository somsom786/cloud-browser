// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_pane_controller.h"

#include <algorithm>
#include <utility>
#include <vector>

#include "base/auto_reset.h"
#include "base/functional/bind.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/cloud/cloud_geometry.h"
#include "chrome/browser/ui/navigator/browser_navigator.h"
#include "chrome/browser/ui/navigator/browser_navigator_params.h"
#include "chrome/browser/ui/tabs/tab_enums.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/common/webui_url_constants.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/page_transition_types.h"
#include "ui/base/window_open_disposition.h"
#include "url/gurl.h"

namespace cloud {

namespace {

using Panes = std::array<tabs::TabHandle, kMaxPanes>;

}  // namespace

CloudPaneController::CloudPaneController(BrowserWindowInterface* browser,
                                         Client* client,
                                         int layout)
    : browser_(browser),
      client_(client),
      layout_(std::clamp(layout, 1, kMaxPanes)) {
  if (TabStripModel* const tab_strip = model()) {
    tab_strip->AddObserver(this);
    if (tab_strip->count() > 0) {
      Reconcile();
      ScheduleNewTabs();
    }
  }
}

CloudPaneController::~CloudPaneController() = default;

TabStripModel* CloudPaneController::model() const {
  return browser_ ? browser_->GetTabStripModel() : nullptr;
}

int CloudPaneController::IndexInModel(tabs::TabHandle tab) const {
  TabStripModel* const tab_strip = model();
  tabs::TabInterface* const found = tab.Get();
  if (!tab_strip || !found) {
    return -1;
  }
  const int index = tab_strip->GetIndexOfTab(found);
  return index >= 0 && index < tab_strip->count() ? index : -1;
}

bool CloudPaneController::InModel(tabs::TabHandle tab) const {
  return IndexInModel(tab) >= 0;
}

tabs::TabHandle CloudPaneController::PaneTab(int pane) const {
  return pane >= 0 && pane < kMaxPanes ? panes_[pane] : tabs::TabHandle::Null();
}

content::WebContents* CloudPaneController::PaneContents(int pane) const {
  const tabs::TabHandle handle = PaneTab(pane);
  if (handle == tabs::TabHandle::Null() || !InModel(handle)) {
    return nullptr;
  }
  return handle.Get()->GetContents();
}

int CloudPaneController::PaneOfTab(tabs::TabHandle tab) const {
  if (tab == tabs::TabHandle::Null()) {
    return -1;
  }
  for (int i = 0; i < layout_; ++i) {
    if (panes_[i] == tab) {
      return i;
    }
  }
  return -1;
}

int CloudPaneController::PaneOfContents(
    const content::WebContents* contents) const {
  if (!contents) {
    return -1;
  }
  for (int i = 0; i < layout_; ++i) {
    if (PaneContents(i) == contents) {
      return i;
    }
  }
  return -1;
}

void CloudPaneController::ForgetHidden(tabs::TabHandle tab) {
  for (int i = layout_; i < kMaxPanes; ++i) {
    if (panes_[i] == tab) {
      panes_[i] = tabs::TabHandle::Null();
    }
  }
}

bool CloudPaneController::FillPanes() {
  TabStripModel* const tab_strip = model();
  if (!tab_strip) {
    return false;
  }
  bool changed = false;
  for (int i = 0; i < layout_; ++i) {
    if (panes_[i] != tabs::TabHandle::Null()) {
      continue;
    }
    // The last tab that is not shown, like the original app.
    for (int index = tab_strip->count() - 1; index >= 0; --index) {
      const tabs::TabHandle candidate =
          tab_strip->GetTabAtIndex(index)->GetHandle();
      if (PaneOfTab(candidate) < 0) {
        ForgetHidden(candidate);
        panes_[i] = candidate;
        changed = true;
        break;
      }
    }
  }
  return changed;
}

bool CloudPaneController::Reconcile(bool follow_active_tab) {
  TabStripModel* const tab_strip = model();
  if (!tab_strip || reconciling_ || tab_strip->count() == 0) {
    return false;
  }
  base::AutoReset<bool> guard(&reconciling_, true);
  const int old_layout = layout_;
  const int old_active = active_;
  const Panes old_panes = panes_;

  // Tabs that were closed or moved to another window.
  for (tabs::TabHandle& pane : panes_) {
    if (pane != tabs::TabHandle::Null() && !InModel(pane)) {
      pane = tabs::TabHandle::Null();
    }
  }
  // One tab, one pane (the first one wins).
  for (int i = 0; i < kMaxPanes; ++i) {
    for (int j = i + 1; j < kMaxPanes; ++j) {
      if (panes_[i] != tabs::TabHandle::Null() && panes_[j] == panes_[i]) {
        panes_[j] = tabs::TabHandle::Null();
      }
    }
  }
  active_ = std::clamp(active_, 0, layout_ - 1);

  // The active tab is the active pane's tab: either it is in a pane, and
  // that pane becomes the active one, or it takes the active pane's place.
  if (tabs::TabInterface* const active_tab =
          follow_active_tab ? tab_strip->GetActiveTab() : nullptr) {
    const tabs::TabHandle handle = active_tab->GetHandle();
    const int shown = PaneOfTab(handle);
    if (shown >= 0) {
      active_ = shown;
    } else {
      ForgetHidden(handle);
      panes_[active_] = handle;
    }
  }
  FillPanes();

  return old_layout != layout_ || old_active != active_ ||
         old_panes != panes_;
}

void CloudPaneController::Apply() {
  TabStripModel* const tab_strip = model();
  if (!tab_strip) {
    return;
  }
  // Settles the panes without letting the tab strip's current active tab
  // override the change that is being applied.
  Reconcile(/*follow_active_tab=*/false);
  const tabs::TabHandle wanted = panes_[active_];
  if (wanted != tabs::TabHandle::Null()) {
    const int index = IndexInModel(wanted);
    if (index >= 0 && index != tab_strip->active_index()) {
      // The hooks of BrowserView::OnActiveTabChanged() swap the views.
      tab_strip->ActivateTabAt(
          index, TabStripUserGestureDetails(
                     TabStripUserGestureDetails::GestureType::kMouse));
    }
  }
  Reconcile();
  client_->SyncPaneViews(/*attach=*/true);
  client_->OnPanesChanged();
  ScheduleNewTabs();
}

void CloudPaneController::SetLayout(int layout) {
  if (layout < 1 || layout > kMaxPanes) {
    return;
  }
  layout_ = layout;
  active_ = std::min(active_, layout_ - 1);
  FillPanes();
  Apply();
}

void CloudPaneController::ActivatePane(int pane) {
  if (pane < 0 || pane >= layout_) {
    return;
  }
  if (panes_[pane] == tabs::TabHandle::Null() || !InModel(panes_[pane])) {
    return;
  }
  active_ = pane;
  Apply();
}

void CloudPaneController::ShowTab(tabs::TabHandle tab) {
  if (!InModel(tab)) {
    return;
  }
  const int shown = PaneOfTab(tab);
  if (shown >= 0) {
    active_ = shown;
  } else {
    ForgetHidden(tab);
    panes_[active_] = tab;
  }
  Apply();
}

void CloudPaneController::TabToPane(tabs::TabHandle tab, int pane) {
  if (pane < 0 || pane >= layout_ || !InModel(tab)) {
    return;
  }
  const int from = PaneOfTab(tab);
  if (from >= 0) {
    std::swap(panes_[pane], panes_[from]);
  } else {
    ForgetHidden(tab);
    panes_[pane] = tab;
  }
  active_ = pane;
  Apply();
}

void CloudPaneController::DropTab(tabs::TabHandle tab,
                                  int pane,
                                  mojom::DropZone zone) {
  if (pane < 0 || pane >= layout_ || !InModel(tab)) {
    return;
  }
  if (zone == mojom::DropZone::kReplace) {
    TabToPane(tab, pane);
    return;
  }
  // Insert before or after `pane`.
  int at = zone == mojom::DropZone::kBefore ? pane : pane + 1;
  const int from = PaneOfTab(tab);
  std::vector<tabs::TabHandle> shown(panes_.begin(), panes_.begin() + layout_);
  ForgetHidden(tab);
  if (from >= 0) {
    // Already shown: the same panes in another order.
    shown.erase(shown.begin() + from);
    if (at > from) {
      --at;
    }
    shown.insert(shown.begin() + at, tab);
  } else if (layout_ < kMaxPanes) {
    // Not shown: room for one more pane.
    shown.insert(shown.begin() + at, tab);
    ++layout_;
  } else {
    // A full layout has no room: the tab takes the pane's place.
    at = pane;
    shown[at] = tab;
  }
  for (int i = 0; i < layout_; ++i) {
    panes_[i] = shown[i];
  }
  active_ = at;
  Apply();
}

void CloudPaneController::ExpandPane(int pane) {
  if (pane < 0 || pane >= layout_) {
    return;
  }
  std::swap(panes_[0], panes_[pane]);
  layout_ = 1;
  active_ = 0;
  Apply();
}

void CloudPaneController::ClosePane(int pane) {
  if (layout_ < 2 || pane < 0 || pane >= layout_) {
    return;
  }
  const tabs::TabHandle active_tab = panes_[active_];
  const tabs::TabHandle closed = panes_[pane];
  // The pane leaves the layout but its tab stays in the window, parked after
  // the visible panes so that growing the layout again brings it back.
  for (int i = pane; i + 1 < kMaxPanes; ++i) {
    panes_[i] = panes_[i + 1];
  }
  panes_[kMaxPanes - 1] = closed;
  --layout_;
  const int moved = PaneOfTab(active_tab);
  active_ = moved >= 0 ? moved : std::min(active_, layout_ - 1);
  Apply();
}

void CloudPaneController::WillChangeActiveTab() {
  Reconcile();
  client_->SyncPaneViews(/*attach=*/false);
}

void CloudPaneController::DidChangeActiveTab() {
  const bool changed = Reconcile();
  client_->SyncPaneViews(/*attach=*/true);
  if (changed) {
    client_->OnPanesChanged();
  }
  ScheduleNewTabs();
}

void CloudPaneController::OnTabStripModelChanged(
    TabStripModel* tab_strip_model,
    const TabStripModelChange& change,
    const TabStripSelectionChange& selection) {
  // A link that opens a new foreground tab (target=_blank, window.open) in
  // a split layout shows it in the next pane, next to the page that opened it.
  PlaceOpenedTab(change, selection);
  // Tabs come, go and are selected: a closed tab's pane takes another tab,
  // and a removed tab leaves its pane view.
  const bool changed = Reconcile();
  client_->SyncPaneViews(/*attach=*/true);
  if (changed) {
    client_->OnPanesChanged();
  }
  ScheduleNewTabs();
}

void CloudPaneController::PlaceOpenedTab(
    const TabStripModelChange& change,
    const TabStripSelectionChange& selection) {
  TabStripModel* const tab_strip = model();
  if (layout_ < 2 || !tab_strip || reconciling_ ||
      change.type() != TabStripModelChange::kInserted ||
      !selection.active_tab_changed() || !selection.new_tab ||
      change.GetInsert()->contents.size() != 1 ||
      change.GetInsert()->contents[0].tab != selection.new_tab) {
    return;
  }
  const int index = tab_strip->GetIndexOfTab(selection.new_tab);
  tabs::TabInterface* const opener =
      index >= 0 ? tab_strip->GetOpenerOfTabAt(index) : nullptr;
  if (!opener) {
    return;
  }
  const tabs::TabHandle fresh = selection.new_tab->GetHandle();
  const tabs::TabHandle from = opener->GetHandle();
  const int opener_pane = PaneOfTab(from);
  const int fresh_pane = PaneOfTab(fresh);
  int target;
  if (opener_pane >= 0 && fresh_pane < 0) {
    // The tab strip told us first: the opener is still in its pane.
    target = (opener_pane + 1) % layout_;
  } else if (opener_pane < 0 && fresh_pane >= 0 &&
             selection.old_tab == opener) {
    // The window already put the new tab in the pane of the page that
    // opened it, which was the active one: give that page its pane back.
    panes_[fresh_pane] = from;
    target = (fresh_pane + 1) % layout_;
  } else {
    return;
  }
  ForgetHidden(fresh);
  panes_[target] = fresh;
  active_ = target;
}

void CloudPaneController::ScheduleNewTabs() {
  bool empty = false;
  for (int i = 0; i < layout_; ++i) {
    empty |= panes_[i] == tabs::TabHandle::Null();
  }
  if (!empty || new_tabs_pending_) {
    return;
  }
  new_tabs_pending_ = true;
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(&CloudPaneController::OpenNewTabs,
                                weak_factory_.GetWeakPtr()));
}

void CloudPaneController::OpenNewTabs() {
  new_tabs_pending_ = false;
  TabStripModel* const tab_strip = model();
  if (!tab_strip || tab_strip->closing_all() || tab_strip->count() == 0) {
    return;
  }
  // Each new tab lands in an empty pane through Reconcile(); at most one per
  // pane.
  for (int attempt = 0; attempt < kMaxPanes; ++attempt) {
    bool empty = false;
    for (int i = 0; i < layout_; ++i) {
      empty |= panes_[i] == tabs::TabHandle::Null();
    }
    if (!empty) {
      return;
    }
    NavigateParams params(browser_, GURL(chrome::kChromeUINewTabURL),
                          ui::PAGE_TRANSITION_TYPED);
    params.disposition = WindowOpenDisposition::NEW_BACKGROUND_TAB;
    Navigate(&params);
    if (!params.navigated_or_inserted_contents) {
      return;
    }
    // The tab strip observer filled the pane during the insertion.
  }
}

}  // namespace cloud
