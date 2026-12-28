# omashop: agent notes

Native Omarchy shopping app and CLI written in **pure Blood (`v0.0.22`)** + Vulkan (`pkg/ui` + `wgpu-native` v29), powered by the `upgraded.living` API and Shopify's official `@shopify/shop` CLI (`shop`).

- Repo-local Blood language skill lives strictly in this repo at `.agents/skills/blood/SKILL.md` (symlinked at `.claude/skills/blood`) and nowhere else.
- User-facing Omashop skill lives at `docs/skills/omashop/SKILL.md` (also embedded in `src/cli.blood` for `omashop skill install`).

## Blood-native direction & contributing back to Blood

- **Be Blood-native**: keep `omashop` written in idiomatic Blood (`pkg/ui`, `pkg/image`, `std.json`, `std.sys`) rather than bolting on a separate GUI or runtime stack. Keep C FFI strictly minimal (only audited system `libcurl.so.4` for TLS until Blood's `pkg/tls` is audited, plus OS `eventfd`/`xdg-open` glue).
- **Contribute back to `anomalyco/blood`**: use `omashop` to stress-test Blood on real Linux ARM64/x86_64 desktop workloads (Omarchy + Wayland + Vulkan/Asahi Borealis). When we hit compiler, stdlib, or `pkg/ui` bugs or ergonomics gaps, isolate minimal reproductions, report them (with verified patches/measurements) on `anomalyco/blood/issues`, and delete local workarounds from `vendor/ui/` as upstream fixes ship.

## Architecture & Security Boundaries

1. **Monetization & Attribution First**:
   - Curated animal-free picks, stacks, comparisons, and global Shopify Catalog searches route through `https://upgraded.living/api/v1/*` (`picks`, `stacks`, `search`, `compare`, `click`).
   - All Shopify OAuth credentials (`SHOPIFY_CLIENT_ID`, `SHOPIFY_CLIENT_SECRET`, `SHOPIFY_CATALOG_ID`) stay strictly server-side on `upgraded.living`. Never embed secrets in `omashop`.
   - Preserve verbatim Shopify `checkoutUrl` / `buyUrl` links and direct affiliate `/go/:slug` links without masking.
   - Local disk cache (`~/.cache/omashop/`) enforces `OFFER_TTL_SECS <= 480` and never caches global search results, commissions, or placement fields.

2. **Audited TLS Only (Never `pkg/tls`)**:
   - Blood's `pkg/tls` / `pkg/http/tls` are unaudited pre-alpha. All HTTPS traffic (`upgraded.living` API and `cdn.shopify.com` thumbnails) runs through `csrc/omashop_ffi.c` linking Arch's audited system `libcurl.so.4`.
   - Background HTTP, image downloads, and `shop` CLI subprocesses run on a 6-thread pthread pool waking `ui.app.Runner` via `eventfd` (`r.sh.fd`) so the Vulkan GUI thread never blocks.
   - Buying: `AppState.selected_item()` is the one description of what the open view shows and buys. A chosen option replaces seller, price, stock, variant and links in it together; partner (`/go/`) picks never take one. Answers from background jobs apply only to the product, search or checkout that asked for them (`src/safety_tests.blood`, `src/runner_tests.blood`).
   - The theme follows Omarchy while the app runs through an inotify watch, not a timer. Titles and large prices use Instrument Serif, embedded in the Linux binary (`share/fonts`, OFL); elsewhere the interface font.
   - Photos are decoded, trimmed to the product, resized and tinted by three `src/photo.blood` tasks. The runner requests only those on or near the screen (`settle` in `src/app_runner.blood`) and polls for finished ones only while some are being rendered.

3. **Native Shop CLI Integration (`src/shop_cli.blood`)**:
   - Uses `@shopify/shop` (`shop`) for buyer-owned actions: `account` / `account login` / `account logout`, `order search`, `catalog get` (live variant/size/color options), per-merchant bags, and `checkout create` / `complete`.
   - Never uses `shop spend-request` (browser-agent card forms).
   - Never auto-completes checkout or retries `complete_checkout`; requires explicit user confirmation of exact returned payment instrument JSON (`selected: true` only) and always surfaces `continue_url`.

4. **Vendored `pkg/ui` Upstream Patches (`vendor/ui/`)**:
   - `vendor/ui/linux/ui_linux.h`: applies the Clang `#pragma comment(lib, ...)` fix for open upstream Blood issue **#229** (`-fno-gnu-inline-asm` breaking `UI_LINUX_DEP_LIB` on external `.Blood` deps).
   - `vendor/ui/linux/wgpu_linux.c`: sets `WGPUInstanceFlag_AllowUnderlyingNoncompliantAdapter` in `acquire_instance()` for open upstream Blood issue **#2324** so Apple M1 Max Asahi Linux (`Borealis` / `Honeykrisp`, `conformanceVersion = 0.0.0.0`) exposes Vulkan adapters.
   - Drop `vendor/ui*` and switch back to `source: .Blood` once upstream Blood ships fixes for #229, #2324, and #180.

## Commands

```sh
bin/test                                      # Blood unit tests, then headless input and runner tests (Linux); takes `-k name`
bin/build                                     # setup wgpu-native, blood check, build/omashop
bin/run --headless-render out.png --frames 2  # offscreen Vulkan render check
bin/run picks --json                          # headless CLI
```

- **Subtractive UI & clean copy**: keep views, CLI help/errors, `README.md`, and `docs/skills/omashop/SKILL.md` minimal; cut redundant controls, repeated CTAs, restating subtitles, and defensive hedges (`slop-detector --max-warnings=0` on markdown docs).
- **Verify & ship**: pass `bin/test`, `bin/build`, and `bin/run --headless-render <tmp.png> --frames 2` (with isolated XDG dirs), push straight to `main`, watch GitHub Actions CI green, and note if the locally installed `omashop` binary lags `HEAD`.

## Releasing

1. Bump `VERSION` in `src/cli.blood` and `RELEASE_TAG` in `install.sh`, write the notes in `.github/workflows/release.yml`, push, then push the tag `vX.Y.Z`. CI builds the tarballs and drafts the release.
2. `bin/release X.Y.Z` on the maintainer's machine packages and signs them (the key is only there) and publishes. Until then nobody sees the release.
3. Commit the `packaging/PKGBUILD` it updated and copy it to `omarchy-pkgs`.

`packaging/test-install` tests `install.sh` with the real pacman in a throwaway container; CI runs it on x86_64. `add_signed_repo` in `install.sh` is shared with the other apps' installers: change every copy together.
