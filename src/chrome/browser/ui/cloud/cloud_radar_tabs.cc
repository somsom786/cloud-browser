// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_radar_tabs.h"

#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/cloud/cloud_page_scanner.h"
#include "chrome/browser/ui/cloud/cloud_service.h"
#include "chrome/browser/ui/cloud/cloud_streamer.h"
#include "content/public/browser/web_contents.h"

namespace cloud {

RadarTabs::RadarTabs(BrowserWindowInterface* browser,
                     CloudService* service,
                     bool scan)
    : service_(service), scan_(scan) {
  TabStripModel* const model = browser->GetTabStripModel();
  model->AddObserver(this);
  for (int i = 0; i < model->count(); ++i) {
    Add(model->GetWebContentsAt(i));
  }
}

RadarTabs::~RadarTabs() {
  for (content::WebContents* contents : covered_) {
    service_->streamer().Remove(contents);
  }
}

void RadarTabs::OnTabStripModelChanged(
    TabStripModel* tab_strip_model,
    const TabStripModelChange& change,
    const TabStripSelectionChange& selection) {
  switch (change.type()) {
    case TabStripModelChange::kInserted:
      for (const auto& inserted : change.GetInsert()->contents) {
        Add(inserted.contents);
      }
      break;
    case TabStripModelChange::kRemoved:
      for (const auto& removed : change.GetRemove()->contents) {
        Remove(removed.contents);
      }
      break;
    case TabStripModelChange::kReplaced:
      Remove(change.GetReplace()->old_contents);
      Add(change.GetReplace()->new_contents);
      break;
    default:
      break;
  }
}

void RadarTabs::Add(content::WebContents* contents) {
  if (!contents || !covered_.insert(contents).second) {
    return;
  }
  service_->streamer().Add(contents);
  if (!scan_) {
    return;
  }
  scanners_[contents] =
      std::make_unique<CloudPageScanner>(contents, service_);
}

void RadarTabs::Remove(content::WebContents* contents) {
  scanners_.erase(contents);
  if (covered_.erase(contents)) {
    service_->streamer().Remove(contents);
  }
}

}  // namespace cloud
