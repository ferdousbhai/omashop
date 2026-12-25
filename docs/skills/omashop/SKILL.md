---
name: omashop
description: Native Omarchy shopping app and CLI showcasing curated 100% animal-free picks from upgraded.living plus live Shopify Global Catalog search and native Shop checkout/orders via the shop CLI.
---

# Omashop

Use `omashop` for curated animal-free picks, stacks, global Shopify catalog search, and launching the Omashop desktop window.

## Commands

- `omashop` or `omashop open [slug]` — launch the native Vulkan/Wayland Omashop window (optionally focused on a curated pick).
- `omashop picks [--category <cat>] [--grade A|B|C] [--q <query>] [--json]` — list curated animal-free picks with live prices.
- `omashop stacks [--json]` — list curated multi-item protocols with savings totals.
- `omashop search <query> [--max-price <cents>] [--country US] [--all] [--json]` — live search across Shopify Global Catalog via upgraded.living (animal-free filter enabled by default; pass `--all` to disable).
- `omashop orders [--activity active|past|all] [--json]` — list Shop-tracked orders via the official `shop` CLI.
- `omashop account [--json]` — inspect Shop account sign-in status and saved addresses.
- `omashop skill install` — install this skill into `~/.agents/skills/omashop/SKILL.md`.

## Safety & Attribution

- Curated picks and global searches route through `upgraded.living/api/v1/*` so Shopify Global Catalog attribution and partner commissions remain intact.
- Never complete a purchase without explicit user confirmation of merchant, items, quantities, total, and payment instrument.
