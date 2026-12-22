#!/bin/bash
# Installs a per-user launcher for a local out/Cloud build: cloud.desktop with
# an absolute Exec path, plus the logo as the "cloud" hicolor icon.
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
src="$(cd "$here/../.." && pwd)"
chrome="${1:-$src/out/Cloud/chrome}"
data="${XDG_DATA_HOME:-$HOME/.local/share}"

install -Dm644 "$src/cloud/branding/cloud.svg" \
  "$data/icons/hicolor/scalable/apps/cloud.svg"
for s in 24 48 64 128 256; do
  install -Dm644 "$src/chrome/app/theme/chromium/linux/product_logo_$s.png" \
    "$data/icons/hicolor/${s}x${s}/apps/cloud.png"
done
sed "s|^Exec=cloud|Exec=$chrome|" "$here/cloud.desktop" \
  > "$data/applications/cloud.desktop"
update-desktop-database "$data/applications" 2>/dev/null || true
echo "Installed $data/applications/cloud.desktop -> $chrome"
