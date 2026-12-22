#!/bin/bash
# Reapplies Cloud's logo files over the Chromium-branding ones, keeping the
# upstream file names and pixel sizes so the patch is a pure file swap.
#
# theme/ mirrors chrome/app/theme/ and holds the hand-tuned lilac tile set
# (pixel-snapped 16-64 px). The wordmarks and the animation SVG are rendered
# here. Needs rsvg-convert (librsvg2-bin).
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
src="$(cd "$here/../.." && pwd)"
theme="$src/chrome/app/theme"

cp -r "$here/theme/." "$theme/"
cp "$here/cloud.svg" "$theme/chromium/product_logo_animation.svg"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

# Logo + "Cloud" wordmark, 97x22 at 1x and 194x44 at 2x.
wordmark() {  # text_colour output scale
  local w=$((97 * $3)) h=$((22 * $3))
  local mark
  mark="$(sed -e '1d' -e '$d' "$here/mark.svg")"
  cat > "$tmp/name.svg" <<EOF
<svg xmlns="http://www.w3.org/2000/svg" width="$w" height="$h" viewBox="0 0 97 22">
  <svg x="0" y="-2" width="24" height="24" viewBox="0 0 64 64">$mark</svg>
  <text x="28" y="16.5" font-family="Noto Sans, sans-serif" font-weight="700"
        font-size="15" fill="$1">Cloud</text>
</svg>
EOF
  rsvg-convert -w "$w" -h "$h" "$tmp/name.svg" -o "$2"
}
# Tile + "Cloud", 171x32 at 1x and 342x64 at 2x (chrome://version header).
version_logo() {  # text_colour output scale
  local w=$((171 * $3)) h=$((32 * $3))
  local tile
  tile="$(sed -e '1d' -e '$d' "$here/cloud.svg")"
  cat > "$tmp/version.svg" <<EOF
<svg xmlns="http://www.w3.org/2000/svg" width="$w" height="$h" viewBox="0 0 171 32">
  <svg x="0" y="0" width="32" height="32" viewBox="0 0 1024 1024">$tile</svg>
  <text x="40" y="24.5" font-family="Noto Sans, sans-serif" font-size="25"
        fill="$1">Cloud</text>
</svg>
EOF
  rsvg-convert -w "$w" -h "$h" "$tmp/version.svg" -o "$2"
}
components="$src/components/resources"
version_logo '#5F6368' "$components/default_100_percent/chromium/product_logo.png" 1
version_logo '#FFFFFF' "$components/default_100_percent/chromium/product_logo_white.png" 1
version_logo '#5F6368' "$components/default_200_percent/chromium/product_logo.png" 2
version_logo '#FFFFFF' "$components/default_200_percent/chromium/product_logo_white.png" 2
cp "$here/theme/default_100_percent/chromium/product_logo_16.png" \
  "$components/default_100_percent/chromium/favicon_product.png"
cp "$here/theme/default_200_percent/chromium/product_logo_16.png" \
  "$components/default_200_percent/chromium/favicon_product.png"

wordmark '#1F1F1F' "$theme/default_100_percent/chromium/product_logo_name_22.png" 1
wordmark '#FFFFFF' "$theme/default_100_percent/chromium/product_logo_name_22_white.png" 1
wordmark '#1F1F1F' "$theme/default_200_percent/chromium/product_logo_name_22.png" 2
wordmark '#FFFFFF' "$theme/default_200_percent/chromium/product_logo_name_22_white.png" 2
