# Cloud

Cloud is a Chromium fork for memecoin traders. Everything Cloud-specific that
is not a direct edit of an upstream file lives in this directory.

## Patch set (branch `cloud`)

1. **Cloud branding** (hand-made, small):
   - `chrome/app/theme/chromium/BRANDING`: product and company names.
   - `chrome/common/channel_info_posix.cc`: desktop file `cloud.desktop`, so
     the Wayland app id and X11 WM_CLASS are `cloud` / `Cloud`.
   - `chrome/browser/shell_integration_linux.cc`: icon name `cloud`.
   - `chrome/common/chrome_paths_linux.cc`: profile dir `~/.config/cloud`
     (cache `~/.cache/cloud`).
   - `chrome/installer/linux/common/chromium-browser.info`,
     `chrome/installer/linux/BUILD.gn`: package/menu names for .deb/.rpm.
   - Logo files under `chrome/app/theme/{chromium,default_*_percent/chromium}`
     and `components/resources/default_*_percent/chromium` (chrome://version),
     reapplied by `branding/generate_icons.sh` from `branding/theme/` (the
     lilac tile set) with the upstream names and sizes.
2. **Generated strings**: `branding/rebrand_strings.py` renames the product in
   `chromium_strings.grd`, `settings_chromium_strings.grdp`,
   `components_chromium_strings.grd` and their `.xtb` translations.

## Rebasing onto a new Chromium release

```
git fetch --depth 1 origin refs/tags/<ver>:refs/tags/<ver>
git rebase --onto <ver> <old-ver> cloud   # drop the generated strings commit
python3 cloud/branding/rebrand_strings.py && git commit -am "Cloud: generated strings"
gclient sync -D --no-history && gclient runhooks
```

If a binary logo file conflicts, take upstream's and rerun
`cloud/branding/generate_icons.sh`.

## Building

```
cp cloud/args.gn out/Cloud/args.gn && gn gen out/Cloud
nice -n 10 autoninja -j 8 -C out/Cloud chrome
```

`linux/install_desktop_entry.sh` installs a per-user `cloud.desktop` launcher.
