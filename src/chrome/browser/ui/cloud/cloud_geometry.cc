// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_geometry.h"

#include <algorithm>

namespace cloud {

gfx::Rect PaneArea(const gfx::Size& size, bool sidebar) {
  const int x0 = sidebar ? kSidebarWidth : kPadding;
  return gfx::Rect(x0, kTopBarHeight,
                   std::max(240, size.width() - x0 - kPadding),
                   std::max(200, size.height() - kTopBarHeight - kPadding));
}

std::vector<gfx::Rect> PaneCells(int layout, const gfx::Rect& area) {
  const int x0 = area.x();
  const int y0 = area.y();
  const int cw = area.width();
  const int ch = area.height();
  const int half_w = (cw - kGap) / 2;
  const int half_h = (ch - kGap) / 2;
  switch (layout) {
    case 1:
      return {area};
    case 2: {
      // The left pane gets 44% so a chart on the right has the most room.
      const int left = static_cast<int>((cw - kGap) * 0.44);
      return {gfx::Rect(x0, y0, left, ch),
              gfx::Rect(x0 + left + kGap, y0, cw - left - kGap, ch)};
    }
    case 3: {
      const int right = x0 + half_w + kGap;
      const int rw = cw - half_w - kGap;
      return {gfx::Rect(x0, y0, half_w, ch), gfx::Rect(right, y0, rw, half_h),
              gfx::Rect(right, y0 + half_h + kGap, rw, ch - half_h - kGap)};
    }
    default: {
      const int rx = x0 + half_w + kGap;
      const int by = y0 + half_h + kGap;
      const int rw = cw - half_w - kGap;
      const int bh = ch - half_h - kGap;
      return {gfx::Rect(x0, y0, half_w, half_h), gfx::Rect(rx, y0, rw, half_h),
              gfx::Rect(x0, by, half_w, bh), gfx::Rect(rx, by, rw, bh)};
    }
  }
}

gfx::Rect PaneContent(const gfx::Rect& cell) {
  return gfx::Rect(cell.x() + 1, cell.y() + kPaneHeaderHeight,
                   std::max(1, cell.width() - 2),
                   std::max(1, cell.height() - kPaneHeaderHeight - 1));
}

}  // namespace cloud
