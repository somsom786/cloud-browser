// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_VIEWS_CLOUD_CLOUD_BROWSER_LAYOUT_H_
#define CHROME_BROWSER_UI_VIEWS_CLOUD_CLOUD_BROWSER_LAYOUT_H_

#include <memory>

#include "base/memory/raw_ptr.h"
#include "base/scoped_multi_source_observation.h"
#include "chrome/browser/ui/views/frame/layout/browser_view_tabbed_layout_impl.h"
#include "ui/views/view_observer.h"

class BrowserView;
class CloudChromeView;

namespace views {
class View;
}

// The tabbed browser layout with Cloud's chrome: the Cloud UI underlay fills
// the browser view, the native tab strip is hidden, the toolbar shrinks to a
// cluster (extensions, downloads, app menu) at the right end of the top bar,
// and the active page goes into the content rect of its pane cell.
class CloudBrowserLayout : public BrowserViewTabbedLayoutImpl,
                           public views::ViewObserver {
 public:
  CloudBrowserLayout(std::unique_ptr<BrowserViewLayoutDelegate> delegate,
                     BrowserViewLayoutViews views,
                     BrowserView* browser_view,
                     CloudChromeView* underlay);
  CloudBrowserLayout(const CloudBrowserLayout&) = delete;
  CloudBrowserLayout& operator=(const CloudBrowserLayout&) = delete;
  ~CloudBrowserLayout() override;

 protected:
  // BrowserViewTabbedLayoutImpl:
  ProposedLayout CalculateProposedLayout(
      const BrowserLayoutParams& params) const override;
  void ConfigureTopContainerBackground(
      const BrowserLayoutParams& params,
      CustomCornersBackground* background) override;
  void DoPostLayoutVisualAdjustments(
      const BrowserLayoutParams& params) override;

  // views::ViewObserver:
  // The native cluster is as wide as its buttons need (pinned extensions come
  // and go): measure it whenever one of them moves.
  void OnViewBoundsChanged(views::View* observed_view) override;
  void OnViewIsDeleting(views::View* observed_view) override;

 private:
  raw_ptr<BrowserView> browser_view_;
  void UpdateClusterWidth();

  base::ScopedMultiSourceObservation<views::View, views::ViewObserver>
      observations_{this};
  raw_ptr<CloudChromeView> underlay_;
};

#endif  // CHROME_BROWSER_UI_VIEWS_CLOUD_CLOUD_BROWSER_LAYOUT_H_
