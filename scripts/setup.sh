#!/bin/bash
# Downloads Chromium, applies Cloud and prepares the build folder.
# Needs about 100 GB of free disk space and a few hours the first time.
#   scripts/setup.sh [folder, default: ./chromium]
set -euo pipefail

repo="$(cd "$(dirname "$0")/.." && pwd)"
root="${1:-$repo/chromium}"
base="$(cat "$repo/CHROMIUM_VERSION")"
mkdir -p "$root"
root="$(cd "$root" && pwd)"
cd "$root"

if ! command -v gclient > /dev/null; then
  [ -d depot_tools ] || git clone --depth 1 \
    https://chromium.googlesource.com/chromium/tools/depot_tools.git
  export PATH="$root/depot_tools:$PATH"
fi

cat > .gclient <<'EOF'
solutions = [
  {
    "name": "src",
    "url": "https://chromium.googlesource.com/chromium/src.git",
    "managed": False,
    "custom_deps": {},
    "custom_vars": {},
  },
]
EOF

[ -d src ] || git clone --depth 1 --branch "$base" \
  https://chromium.googlesource.com/chromium/src.git src
gclient sync -D --no-history --nohooks
./src/build/install-build-deps.sh
gclient runhooks

[ -e src/chrome/browser/ui/cloud ] || "$repo/scripts/apply.sh" "$root/src"
cd src
mkdir -p out/Cloud
cp cloud/args.gn out/Cloud/args.gn
gn gen out/Cloud

cat <<EOF

Ready. Build and run it with:
  export PATH="$root/depot_tools:\$PATH"
  cd $root/src
  autoninja -C out/Cloud chrome
  out/Cloud/chrome
EOF
