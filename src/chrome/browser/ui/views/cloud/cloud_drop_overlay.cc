// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/views/cloud/cloud_drop_overlay.h"

#include "cc/paint/paint_flags.h"
#include "third_party/skia/include/core/SkColor.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/compositor/layer.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/geometry/rect_f.h"

namespace {
// Cloud's accent.
constexpr SkColor kAccent = SkColorSetRGB(0x7B, 0x2E, 0xFF);
constexpr float kRadius = 8;
}  // namespace

CloudDropOverlay::CloudDropOverlay() {
  SetPaintToLayer();
  layer()->SetFillsBoundsOpaquely(false);
  SetCanProcessEventsWithinSubtree(false);
  SetVisible(false);
}

CloudDropOverlay::~CloudDropOverlay() = default;

void CloudDropOverlay::SetHint(const gfx::Rect& hint) {
  if (hint == hint_) {
    return;
  }
  hint_ = hint;
  SetVisible(!hint_.IsEmpty());
  SchedulePaint();
}

void CloudDropOverlay::OnPaint(gfx::Canvas* canvas) {
  if (hint_.IsEmpty()) {
    return;
  }
  gfx::RectF rect(hint_);
  rect.Inset(2.f);
  cc::PaintFlags fill;
  fill.setAntiAlias(true);
  fill.setStyle(cc::PaintFlags::kFill_Style);
  fill.setColor(SkColorSetA(kAccent, 0x40));
  canvas->DrawRoundRect(rect, kRadius, fill);
  cc::PaintFlags stroke;
  stroke.setAntiAlias(true);
  stroke.setStyle(cc::PaintFlags::kStroke_Style);
  stroke.setStrokeWidth(2);
  stroke.setColor(kAccent);
  canvas->DrawRoundRect(rect, kRadius, stroke);
}

BEGIN_METADATA(CloudDropOverlay)
END_METADATA
