#!/bin/bash
# Puts Cloud on top of a clean Chromium checkout:
#   scripts/apply.sh [path to chromium/src]
set -euo pipefail

repo="$(cd "$(dirname "$0")/.." && pwd)"
chromium="$(cd "${1:-$repo/chromium/src}" && pwd)"
base="$(cat "$repo/CHROMIUM_VERSION")"
cd "$chromium"

found="$(sed 's/^[A-Z]*=//' chrome/VERSION | paste -sd.)"
if [ "$found" != "$base" ]; then
  echo "Cloud needs Chromium $base, this checkout is $found." >&2
  exit 1
fi
if [ -e chrome/browser/ui/cloud ]; then
  echo "Cloud is already applied here." >&2
  exit 1
fi

git apply --check "$repo"/patches/*.patch
git apply "$repo"/patches/*.patch
cp -r "$repo/src/." .
python3 cloud/branding/rebrand_strings.py
echo "Cloud is applied to $chromium"
