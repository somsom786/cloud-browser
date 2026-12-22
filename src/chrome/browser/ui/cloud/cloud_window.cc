// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_window.h"

#include <utility>

#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/cloud/cloud_prefs.h"
#include "chrome/browser/ui/cloud/cloud_radar_tabs.h"
#include "chrome/browser/ui/cloud/cloud_service.h"
#include "components/prefs/pref_service.h"
#include "ui/gfx/geometry/rect.h"

namespace cloud {

DEFINE_USER_DATA(CloudWindow);

CloudWindow::CloudWindow(BrowserWindowInterface* browser, Delegate* delegate)
    : delegate_(delegate),
      browser_(browser),
      scoped_user_data_(browser->GetUnownedUserDataHost(), *this) {
  // A new window starts as the last one was left.
  PrefService* const prefs = browser->GetProfile()->GetPrefs();
  sidebar_ = prefs->GetBoolean(prefs::kSidebar);
  saved_layout_ = prefs->GetInteger(prefs::kLayout);
  panes_ = std::make_unique<CloudPaneController>(browser, this, saved_layout_);
  // Radar: not for private windows, whose pages must leave no history.
  const bool scan = !browser->GetProfile()->IsOffTheRecord();
  if (CloudService* service = CloudService::Get(browser->GetProfile())) {
    if (scan) {
      service->AddWindow(this);
    }
    radar_tabs_ = std::make_unique<RadarTabs>(browser, service, scan);
  }
}

CloudWindow::~CloudWindow() {
  radar_tabs_.reset();
  if (!browser_->GetProfile()->IsOffTheRecord()) {
    // The service outlives windows, but not the profile.
    if (CloudService* service = CloudService::Get(browser_->GetProfile())) {
      service->RemoveWindow(this);
    }
  }
}

// static
CloudWindow* CloudWindow::From(BrowserWindowInterface* browser) {
  return browser ? Get(browser->GetUnownedUserDataHost()) : nullptr;
}

void CloudWindow::ToggleSidebar() {
  sidebar_ = !sidebar_;
  browser_->GetProfile()->GetPrefs()->SetBoolean(prefs::kSidebar, sidebar_);
  NotifyChanged();
}

void CloudWindow::SetLayout(int layout) {
  panes_->SetLayout(layout);
}

void CloudWindow::OnPanesChanged() {
  if (panes_->layout() != saved_layout_) {
    saved_layout_ = panes_->layout();
    browser_->GetProfile()->GetPrefs()->SetInteger(prefs::kLayout,
                                                   saved_layout_);
  }
  NotifyChanged();
}

void CloudWindow::SyncPaneViews(bool attach) {
  delegate_->SyncPaneViews(attach);
}

void CloudWindow::SetNativeTailWidth(int width) {
  if (width == native_tail_width_) {
    return;
  }
  native_tail_width_ = width;
  for (Observer& observer : observers_) {
    observer.OnCloudWindowChanged();
  }
}

void CloudWindow::RequestEdit() {
  delegate_->FocusCloudUI();
  // At startup the new tab page asks for the address field before the Cloud
  // UI has loaded; the first observer gets the request.
  edit_requested_ = observers_.empty();
  for (Observer& observer : observers_) {
    observer.OnEditRequested(panes_->active());
  }
}

void CloudWindow::FocusActivePane() {
  delegate_->FocusActivePane();
}

void CloudWindow::SetDropHint(const gfx::Rect& rect) {
  delegate_->SetDropHint(rect);
}

void CloudWindow::AddObserver(Observer* observer) {
  observers_.AddObserver(observer);
  if (std::exchange(edit_requested_, false)) {
    observer->OnEditRequested(panes_->active());
  }
}

void CloudWindow::RemoveObserver(Observer* observer) {
  observers_.RemoveObserver(observer);
}

void CloudWindow::NotifyChanged() {
  delegate_->InvalidateCloudLayout();
  for (Observer& observer : observers_) {
    observer.OnCloudWindowChanged();
  }
}

}  // namespace cloud
