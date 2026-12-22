#!/bin/bash
# Copies your work in a Chromium checkout back into this repo:
#   scripts/export.sh [path to chromium/src]
#
# New files and images go to src/, edits to Chromium's own files go to
# patches/. The renamed strings are skipped, apply.sh generates those.
set -euo pipefail

repo="$(cd "$(dirname "$0")/.." && pwd)"
chromium="$(cd "${1:-$repo/chromium/src}" && pwd)"
base="$(cat "$repo/CHROMIUM_VERSION")"
cd "$chromium"

strings=(
  ':!chrome/app/chromium_strings.grd'
  ':!chrome/app/settings_chromium_strings.grdp'
  ':!chrome/app/resources/chromium_strings_*.xtb'
  ':!components/components_chromium_strings.grd'
  ':!components/strings/components_chromium_strings_*.xtb'
)
images=('*.png' '*.svg' '*.xpm')
not_images=(':!*.png' ':!*.svg' ':!*.xpm')
branding=(
  chrome/app/theme/chromium/BRANDING
  chrome/browser/shell_integration_linux.cc
  chrome/common
  chrome/installer
)

rm -rf "$repo/src"
mkdir -p "$repo/src" "$repo/patches"
{
  git diff --name-only --no-renames --diff-filter=A "$base" -- . "${strings[@]}"
  git diff --name-only --no-renames --diff-filter=M "$base" -- "${images[@]}"
  git ls-files --others --exclude-standard -- \
    cloud chrome/browser/ui/cloud chrome/browser/ui/views/cloud \
    chrome/browser/resources/cloud
} | sort -u | while read -r file; do
  install -D -m "$(stat -c %a "$file")" "$file" "$repo/src/$file"
done

make_patch() {
  local out="$1"
  shift
  git diff --no-renames --no-ext-diff --no-color --abbrev=12 \
    --diff-filter=MD "$base" -- "$@" > "$repo/patches/$out"
}
make_patch branding.patch "${branding[@]}" "${not_images[@]}"
make_patch browser.patch . "${branding[@]/#/:!}" "${strings[@]}" "${not_images[@]}"

echo "Exported $(find "$repo/src" -type f | wc -l) files and 2 patches."
