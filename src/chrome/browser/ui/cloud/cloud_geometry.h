// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_GEOMETRY_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_GEOMETRY_H_

#include <vector>

#include "ui/gfx/geometry/rect.h"
#include "ui/gfx/geometry/size.h"

// Pane geometry of the Cloud UI, ported from the original app's cells() and
// content_of(). The native layout and the WebUI state both use it, so the page
// views always sit exactly in the holes the WebUI draws headers around.
namespace cloud {

inline constexpr int kSidebarWidth = 256;
inline constexpr int kTopBarHeight = 48;
inline constexpr int kPadding = 8;
inline constexpr int kGap = 8;
inline constexpr int kPaneHeaderHeight = 36;
inline constexpr int kMaxPanes = 4;

// The area panes are tiled into, for a host of `size`.
gfx::Rect PaneArea(const gfx::Size& size, bool sidebar);

// Pane cells (header included) for `layout` panes (1-4) tiled in `area`.
std::vector<gfx::Rect> PaneCells(int layout, const gfx::Rect& area);

// The page view rect inside a pane cell: below the header, inside the 1px
// border.
gfx::Rect PaneContent(const gfx::Rect& cell);

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_GEOMETRY_H_
