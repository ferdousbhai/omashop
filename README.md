# Omashop

![Omashop running on Omarchy with Vulkan](docs/screenshot.png)

Native Omarchy shopping app and CLI written in **pure Blood (`v0.0.22`)** with Vulkan GPU rendering (`pkg/ui` + `wgpu-native` v29), live Omarchy theme & Hyprland rounding, curated 100% animal-free picks from [upgraded.living](https://upgraded.living), live Shopify Global Catalog search, and native Shop checkout/orders via Shopify's official `shop` CLI.

## Features

- **Curated Index (`Ctrl+1`)**: Opens instantaneously from local cache (`~/.cache/omashop/`, strictly respecting Shopify's <=480s price/availability TTL) showcasing 100 third-party tested, 100% animal-free picks across 10 categories with live prices, assay verdicts, overpriced traps avoided, and product photos.
- **Curated Stacks (`Ctrl+2`)**: Multi-item protocols with live totals and savings vs overpriced equivalents.
- **Search All Shopify (`Ctrl+3`)**: Searches millions of Shopify merchants live via `upgraded.living/api/v1/search` with structured filters (max price, country/currency, Animal-Free toggle, sort, pagination), multi-modal "Find Similar", and live variant/size options via `shop catalog get`.
- **Native Shop Experience (`Ctrl+4`, `Ctrl+B`, Connect Shop)**: Integrates Shopify's official `@shopify/shop` CLI (`shop`) for in-app device sign-in, live order & shipment tracking, per-merchant bags, and native checkout confirmation — while keeping browser checkout (`checkout_url`) one click away.
- **Audited TLS Only**: All HTTPS traffic runs through Arch's audited `libcurl.so.4` via a minimal C23 FFI shim (never Blood's unaudited pre-alpha `pkg/tls`).
- **Agent-Drivable CLI**: `omashop picks --json`, `omashop search "query" --json`, `omashop stacks --json`, `omashop orders --json`, `omashop account --json`, and `omashop skill install`.

## Keyboard Shortcuts

| Key | Action |
|---|---|
| `Ctrl+1` / `2` / `3` / `4` | Switch Curated / Stacks / Search All / Orders |
| `Up` / `Down` | Navigate list items |
| `Enter` (Search tab) | Run global Shopify catalog search |
| `Ctrl+B` | Open shopping bag |
| `Ctrl+R` | Refresh live prices |
| `Esc` | Close modal / dismiss error |
| `?` or `F1` | Toggle shortcuts overlay |
| `Ctrl+Q` | Quit Omashop |

## Install

On Omarchy / Arch Linux (`x86_64` and `aarch64`; installs `@shopify/shop` automatically if missing):

```sh
curl -fsSL https://ferdousbhai.com/omashop/install.sh | sudo bash
```

Pass `--with-skill` to also register `~/.agents/skills/omashop/SKILL.md`, or `--user` to install under `~/.local` without `sudo`.

## Build from source

Requires Blood `v0.0.22`, Clang 19+, `curl`, Wayland/HarfBuzz/FreeType dev libraries, and `@shopify/shop`.

```sh
./bin/test
./bin/build
./bin/install-local
```

## Upstream Blood Contributions Tracked Here

`vendor/ui/` carries two minimal Linux fixes pending upstream Blood releases:
1. [`anomalyco/blood#229`](https://github.com/anomalyco/blood/issues/229) (`vendor/ui/linux/ui_linux.h`): use Clang `#pragma comment(lib, ...)` in `UI_LINUX_DEP_LIB` so external builds don't fail under `-fno-gnu-inline-asm`.
2. [`anomalyco/blood#2324`](https://github.com/anomalyco/blood/issues/2324) (`vendor/ui/linux/wgpu_linux.c`): set `WGPUInstanceFlag_AllowUnderlyingNoncompliantAdapter` so Apple M1 Max Asahi Linux (`Borealis`/`Honeykrisp`, `conformanceVersion = 0.0.0.0`) exposes Vulkan adapters.
