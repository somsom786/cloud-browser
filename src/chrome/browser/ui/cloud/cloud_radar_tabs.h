// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_RADAR_TABS_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_RADAR_TABS_H_

#include <map>
#include <memory>
#include <set>

#include "base/memory/raw_ptr.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/tabs/tab_strip_model_observer.h"

class BrowserWindowInterface;

namespace content {
class WebContents;
}

namespace cloud {

class CloudPageScanner;
class CloudService;

// Gives every tab of a window streamer mode and, with `scan`, a page scanner
// that reports to the profile's CloudService. Private windows are not
// scanned: Radar history is persisted.
class RadarTabs : public TabStripModelObserver {
 public:
  RadarTabs(BrowserWindowInterface* browser, CloudService* service, bool scan);
  RadarTabs(const RadarTabs&) = delete;
  RadarTabs& operator=(const RadarTabs&) = delete;
  ~RadarTabs() override;

  // TabStripModelObserver:
  void OnTabStripModelChanged(TabStripModel* tab_strip_model,
                              const TabStripModelChange& change,
                              const TabStripSelectionChange& selection) override;

 private:
  void Add(content::WebContents* contents);
  void Remove(content::WebContents* contents);

  raw_ptr<CloudService> service_;
  const bool scan_;
  std::set<content::WebContents*> covered_;
  std::map<content::WebContents*, std::unique_ptr<CloudPageScanner>> scanners_;
};

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_RADAR_TABS_H_
