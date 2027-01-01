# Omashop

![Omashop running on Omarchy with Vulkan](docs/screenshot.png)

Native shopping app and CLI written in **pure Blood (`v0.0.26`)** with **Vulkan (`pkg/ui` + `wgpu-native`) on Linux/Omarchy** and **Metal + AppKit on macOS Apple Silicon**. Features a full-width photo gallery, live Omarchy themes and macOS dark & light, the vetted animal-free picks from [upgraded.living](https://upgraded.living), clipboard & screen-snip visual search across Shopify Global Catalog, local price-drop/restock & Shop delivery alerts, and native Shop checkout/orders via Shopify's official `shop` CLI.

## Features

- **Visual Curated Gallery (`Ctrl+1`)**: A photo grid as wide as the window, opening instantaneously from local cache (`~/.cache/omashop/`) across every third-party tested, 100% animal-free pick. Open one for a large photo with its verdict, live price, evidence and specs.
- **Curated Stacks (`Ctrl+2`)**: Multi-item setups with live totals and savings vs overpriced equivalents. Open one to see every pick in it.
- **Search All Shopify + Visual Search (`Ctrl+3`, `Ctrl+I`, `Ctrl+Shift+S`)**: Searches millions of Shopify merchants live via `upgraded.living/api/v1/search` with structured filters (max price, country/currency, Animal-Free toggle, sort, pagination), multi-modal `Find Similar`, **clipboard image paste (`Ctrl+I` / `Ctrl+Shift+V`)**, **region screen snip (`Ctrl+Shift+S`, `slurp`+`grim` on Wayland / `screencapture` on macOS)** encoded in pure Blood (`pkg/image`), and live size/option switching via `shop catalog get`.
- **Local Watchlist & Delivery Alerts (`Ctrl+D`, `Ctrl+L`)**: Bookmark any curated or global product (`~/.local/share/omashop/watchlist.json`) to track price drops, target prices, restocks, and Shop order shipment transitions (`Confirmed -> Shipped -> Delivered`), with native desktop notifications (`notify-send` / macOS Notification Center) and an opt-in 15-minute background timer (`omashop alerts enable`).
- **Native Shop Checkout & Orders (`Ctrl+4`, `Ctrl+B`)**: Integrates Shopify's official `@shopify/shop` CLI (`shop`) for in-app device sign-in, live order tracking, per-merchant bags, and single-shot native checkout confirmation, with verbatim browser checkout always one click away.
- **System TLS**: All HTTPS traffic runs through the OS's `libcurl` via a minimal C23 FFI shim.
- **Agent-Drivable CLI**: `omashop picks --json`, `omashop search [query] [--image <path|clipboard>] --json`, `omashop stacks --json`, `omashop watch ...`, `omashop alerts check --notify`, `omashop orders --json`, `omashop account --json`, and `omashop skill install`.

## Keyboard Shortcuts

| Key | Action |
|---|---|
| `Ctrl+1` / `2` / `3` / `4` | Switch Curated / Stacks / Search / Orders |
| Arrow keys | Move the selection, or step between open products |
| `Enter` | Open the selection, or run the search |
| `Ctrl+I` / `Ctrl+Shift+V` | Visual search from clipboard image |
| `Ctrl+Shift+S` | Snip screen region for visual search |
| `Ctrl+D` | Watch / unwatch selected product |
| `Ctrl+L` | Open Watchlist & Delivery Alerts |
| `Ctrl+B` | Open shopping bag |
| `Ctrl+R` | Refresh live prices |
| `Esc` / `?` / `Ctrl+Q` | Go back / Shortcuts / Quit |

## Install

**Omarchy / Arch Linux** (`x86_64` and `aarch64`, signed package; `omarchy update` brings later versions):

```sh
sudo bash -c 'f=$(mktemp) && trap "rm -f $f" EXIT &&
  curl -fsSLo "$f" https://github.com/ferdousbhai/omashop/releases/download/v0.3.5/install.sh &&
  echo "4d2989a0bdc8f40c88f9698461712faa5b718a6bb8cb4f9d7b45c7a83e4f094a  $f" | sha256sum -c && bash "$f"'
```

**macOS 15+ (Apple Silicon, native Metal + `Omashop.app`)**:

```sh
bash -c 'f=$(mktemp) && trap "rm -f $f" EXIT &&
  curl -fsSLo "$f" https://github.com/ferdousbhai/omashop/releases/download/v0.3.5/install.sh &&
  echo "4d2989a0bdc8f40c88f9698461712faa5b718a6bb8cb4f9d7b45c7a83e4f094a  $f" | shasum -a 256 -c && bash "$f"'
```

Run `omashop skill install` to also register `~/.agents/skills/omashop/SKILL.md`. Add `--user` after the last `"$f"` to install under `~/.local` (and `~/Applications` on macOS) without `sudo`.

## Build from source

Requires Blood `v0.0.26`, Clang 19+ (or Xcode CLI tools on macOS), `libcurl`, and (on Linux) Wayland/HarfBuzz/FreeType dev libraries.

```sh
./bin/test
./bin/build
./bin/run
```

## Upstream Blood Contributions Tracked Here

`vendor/ui/` carries one minimal Linux fix pending upstream Blood releases (`anomalyco/blood#229` shipped in `v0.0.26`):
1. [`anomalyco/blood#2324`](https://github.com/anomalyco/blood/issues/2324) (`vendor/ui/linux/wgpu_linux.c`): set `WGPUInstanceFlag_AllowUnderlyingNoncompliantAdapter` so Apple M1 Max Asahi Linux (`Borealis`/`Honeykrisp`, `conformanceVersion = 0.0.0.0`) exposes Vulkan adapters.

## More Omarchy & macOS apps

All native Omarchy and macOS apps live at [ferdousbhai.com](https://ferdousbhai.com):

- [Ghost](https://ferdousbhai.com/ghost) ([GitHub](https://github.com/ferdousbhai/ghost)): local-first personal AI assistant for Omarchy, Linux, and Apple Silicon macOS over your mail, chats, calendar, notes, photos, and files, running on local models or your existing AI subscriptions.
- [For you](https://ferdousbhai.com/for-you) ([GitHub](https://github.com/ferdousbhai/for-you)): local AI chief of staff for Omarchy, Linux, and Apple Silicon macOS across mail, chats, calendar, and GitHub; mutes the noise, queues 1-click actions with undo, and wakes your coding agents when real events hit.
- [Omacloud](https://omacloud.computer/) ([GitHub](https://github.com/ferdousbhai/omacloud)): encrypted iCloud alternative, backup, sync, and machine migration for Omarchy files, dotfiles, settings, and keys.
- [Cloudmail](https://ferdousbhai.com/cloudmail) ([GitHub](https://github.com/ferdousbhai/cloudmail)): private custom-domain email with a Screener, native Linux and macOS apps, web PWA, remote MCP, and CLI on Cloudflare.
- [Algorave](https://ferdousbhai.com/algorave) ([GitHub](https://github.com/ferdousbhai/algorave)): native live-coding music studio with Strudel Web Audio, a time-aware AI DJ, and agent CLI for Omarchy and macOS.
