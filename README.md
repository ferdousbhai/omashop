# Omashop

![Omashop running on Omarchy with Vulkan](docs/screenshot.png)

Native shopping app and CLI written in **pure Blood (`v0.0.22`)** with **Vulkan (`pkg/ui` + `wgpu-native`) on Linux/Omarchy** and **Metal + AppKit on macOS Apple Silicon**. Features a full-width photo gallery, live Omarchy themes and macOS dark & light, the vetted animal-free picks from [upgraded.living](https://upgraded.living), clipboard & screen-snip visual search across Shopify Global Catalog, local price-drop/restock & Shop delivery alerts, and native Shop checkout/orders via Shopify's official `shop` CLI.

## Features

- **Visual Curated Gallery (`Ctrl+1`)**: A photo grid as wide as the window, opening instantaneously from local cache (`~/.cache/omashop/`, strictly respecting Shopify's <=480s price/availability TTL) across every third-party tested, 100% animal-free pick. Open one for a large photo with its verdict, live price, evidence and specs.
- **Curated Stacks (`Ctrl+2`)**: Multi-item setups with live totals and savings vs overpriced equivalents. Open one to see every pick in it.
- **Search All Shopify + Visual Search (`Ctrl+3`, `Ctrl+I`, `Ctrl+Shift+S`)**: Searches millions of Shopify merchants live via `upgraded.living/api/v1/search` with structured filters (max price, country/currency, Animal-Free toggle, sort, pagination), multi-modal `Find Similar`, **clipboard image paste (`Ctrl+I` / `Ctrl+Shift+V`)**, **region screen snip (`Ctrl+Shift+S`, `slurp`+`grim` on Wayland / `screencapture` on macOS)** encoded in pure Blood (`pkg/image`), and live size/option switching via `shop catalog get`.
- **Local Watchlist & Delivery Alerts (`Ctrl+D`, `Ctrl+L`)**: Bookmark any curated or global product (`~/.local/share/omashop/watchlist.json`) to track price drops, target prices, restocks, and Shop order shipment transitions (`Confirmed -> Shipped -> Delivered`), with native desktop notifications (`notify-send` / macOS Notification Center) and an opt-in 15-minute background timer (`omashop alerts enable`).
- **Native Shop Checkout & Orders (`Ctrl+4`, `Ctrl+B`)**: Integrates Shopify's official `@shopify/shop` CLI (`shop`) for in-app device sign-in, live order tracking, per-merchant bags, and single-shot native checkout confirmation — with verbatim browser checkout always one click away.
- **Audited TLS Only**: All HTTPS traffic runs through the OS's audited `libcurl` via a minimal C23 FFI shim (never Blood's unaudited pre-alpha `pkg/tls`).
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
curl -fsSL https://ferdousbhai.com/omashop/install.sh | sudo bash
```

**macOS 15+ (Apple Silicon, native Metal + `Omashop.app`)**:

```sh
curl -fsSL https://ferdousbhai.com/omashop/install.sh | bash
```

Pass `--with-skill` to also register `~/.agents/skills/omashop/SKILL.md`, or `--user` to install under `~/.local` (and `~/Applications` on macOS) without `sudo`.

## Build from source

Requires Blood `v0.0.22`, Clang 19+ (or Xcode CLI tools on macOS), `libcurl`, and (on Linux) Wayland/HarfBuzz/FreeType dev libraries.

```sh
./bin/test
./bin/build
./bin/run
```

## Upstream Blood Contributions Tracked Here

`vendor/ui/` carries two minimal Linux fixes pending upstream Blood releases:
1. [`anomalyco/blood#229`](https://github.com/anomalyco/blood/issues/229) (`vendor/ui/linux/ui_linux.h`): use Clang `#pragma comment(lib, ...)` in `UI_LINUX_DEP_LIB` so external builds don't fail under `-fno-gnu-inline-asm`.
2. [`anomalyco/blood#2324`](https://github.com/anomalyco/blood/issues/2324) (`vendor/ui/linux/wgpu_linux.c`): set `WGPUInstanceFlag_AllowUnderlyingNoncompliantAdapter` so Apple M1 Max Asahi Linux (`Borealis`/`Honeykrisp`, `conformanceVersion = 0.0.0.0`) exposes Vulkan adapters.
