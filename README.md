<img src="docs/images/hero.webp" alt="Cloud with an X feed on the left and a chart on the right" width="100%">

# Cloud

A browser for trading memecoins, built on Chromium.

Trading usually means a dozen tabs and a lot of copying addresses between them. Cloud puts your feed and your terminal in one window, picks up contract addresses as they get posted, and opens the coin in one click.

## Radar

<img src="docs/images/radar.webp" alt="A post with an address is spotted, looked up on DEX Screener and opened in your terminal" width="100%">

Leave X, Telegram or Discord open in a pane and new coins show up in the sidebar with their price, liquidity and who posted them. Anything DEX Screener doesn't list is dropped, so wallet addresses and typos never reach you.

- Opens coins in Axiom, GMGN, Terminal by Pump.fun, Photon, BullX or DEX Screener
- Loads new coins in the background, so they open right away
- Checks each coin with GoPlus and warns you if it can be frozen, minted or blocked from selling
- Can read addresses in pictures. Turn this on in settings
- Works with Solana, Base and BNB Chain
- Marks posts from the X accounts you track
- Can copy or open new coins by itself. Both are off until you turn them on, and both have an undo

You can also paste an address into the address bar and press Enter.

## Split view

<img src="docs/images/layouts.webp" alt="The four layouts: one page, two, three and a grid of four" width="100%">

Up to four pages at once. Drag a tab onto a pane to put it there, or onto an edge to make a new one.

| Keys | |
| --- | --- |
| `Ctrl Shift 1` to `4` | Change the layout |
| `Ctrl L` | Edit the address |
| `Ctrl S` | Show or hide the sidebar |

Chrome extensions work, wallets included.

## Safety

**Scam sites.** Cloud checks every page against MetaMask's public list and stops the ones on it before they load. The list is kept on your computer.

**Streamer mode.** Private keys and recovery phrases are blacked out on web pages and in wallet popups. It turns on by itself when a page in Cloud shares your screen. Cloud can't tell when OBS is recording, so turn it on yourself before you stream.

## Build it

<img src="docs/images/parts.webp" alt="Chromium plus this repo makes Cloud" width="100%">

You need 64-bit Linux, 16 GB of memory and about 100 GB of free disk space. The first build takes hours. After that, only what you changed gets rebuilt.

```sh
git clone https://github.com/somsom786/cloud-browser.git
cd cloud-browser
scripts/setup.sh
```

The script downloads Chromium, adds Cloud on top and prints the build command when it's done.

## Next up

- [ ] Show what a transaction does before you sign
- [ ] Windows and macOS

Want to take one? Open an issue first so two people don't build the same thing.

## Contributing

Bug reports, fixes and new terminals are all welcome. [CONTRIBUTING.md](CONTRIBUTING.md) shows where things live and how to get a change in. Found a security problem? Please [report it privately](SECURITY.md).

## License

The code is [MPL 2.0](LICENSE). The Cloud name and logo aren't part of that, so give your own version a different name and icon. Chromium and the icons keep [their own licenses](THIRD_PARTY.md).
