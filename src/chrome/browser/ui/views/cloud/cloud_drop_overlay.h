// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_VIEWS_CLOUD_CLOUD_DROP_OVERLAY_H_
#define CHROME_BROWSER_UI_VIEWS_CLOUD_CLOUD_DROP_OVERLAY_H_

#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/views/view.h"

// Outlines the part of a pane a dragged tab would take. The Cloud UI document
// sits below the page views, so what it draws is hidden behind the pages; this
// view has a layer of its own above them. It never takes events.
class CloudDropOverlay : public views::View {
  METADATA_HEADER(CloudDropOverlay, views::View)

 public:
  CloudDropOverlay();
  CloudDropOverlay(const CloudDropOverlay&) = delete;
  CloudDropOverlay& operator=(const CloudDropOverlay&) = delete;
  ~CloudDropOverlay() override;

  // `hint` is in this view's coordinates; empty clears it.
  void SetHint(const gfx::Rect& hint);
  const gfx::Rect& hint() const { return hint_; }

  // views::View:
  void OnPaint(gfx::Canvas* canvas) override;

 private:
  gfx::Rect hint_;
};

#endif  // CHROME_BROWSER_UI_VIEWS_CLOUD_CLOUD_DROP_OVERLAY_H_
