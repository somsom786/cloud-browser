# Contributing

Small fixes can go straight to a pull request. For anything bigger, open an issue first and say what you want to change.

## Where things live

| Path | What's in it |
| --- | --- |
| `src/chrome/browser/ui/cloud` | Radar, split view, safety features, settings, terminal links |
| `src/chrome/browser/ui/views/cloud` | The window itself |
| `src/chrome/browser/resources/cloud` | Sidebar, tabs and new tab page (TypeScript, HTML, CSS) |
| `src/cloud` | Logo, build settings, Linux launcher |
| `patches` | Edits to Chromium's own files |
| `scripts` | Set up, apply and export |

New code goes in the Cloud folders. Only edit one of Chromium's files when there's no other way, and keep that edit to a few lines. Every line in `patches` has to be fixed by hand when Chromium moves.

## Making a change

1. Run `scripts/setup.sh`. It puts Chromium in `chromium/src` with Cloud applied.
2. Edit the files in `chromium/src` and build:

   ```sh
   export PATH="$PWD/chromium/depot_tools:$PATH"
   cd chromium/src
   autoninja -C out/Cloud chrome
   out/Cloud/chrome --user-data-dir=/tmp/cloud-test
   ```

   The last flag gives you a fresh profile, so your real one stays out of it.

3. Copy your work back into the repo:

   ```sh
   cd ../..
   scripts/export.sh
   git diff
   ```

4. Commit and open a pull request. Say what changed and how you tested it. Add a screenshot if it's something you can see.

If your computer runs out of memory while building, add `-j 2` to `autoninja`.

## Good places to start

**Add a terminal.** Add it to `kTerminals` and `TerminalUrl()` in [`cloud_terminals.cc`](src/chrome/browser/ui/cloud/cloud_terminals.cc), and its host to `kAddressHeavyHosts`. Check that the link opens the right coin on every chain the terminal supports.

**Fix a site the Radar misreads.** X, Telegram and Discord change their pages often. The selectors are all in `ADAPTERS` in [`cloud_scanner_script.cc`](src/chrome/browser/ui/cloud/cloud_scanner_script.cc).

**Work on the interface.** The sidebar and tabs are plain TypeScript and CSS in [`resources/cloud/chrome`](src/chrome/browser/resources/cloud/chrome).

## Ground rules

- Text from a web page is never trusted. Put it on screen with `textContent`, not `innerHTML`.
- Anything that acts by itself is off by default.
- Never read, store or send private keys or seed phrases.
- Say so in the pull request if your change contacts a new server.

## Moving to a new Chromium

Change `CHROMIUM_VERSION`, run `scripts/setup.sh` in a new folder and fix whatever patch no longer applies. Then build, test and export.
