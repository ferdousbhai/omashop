---
name: omashop
description: Curated 100% animal-free picks from upgraded.living, live Shopify Global Catalog text/image search, local price/restock watchlist & delivery alerts, and Shop orders/account via `omashop`.
---

# Omashop

## Quick Reference

| Task | Command |
|---|---|
| Curated picks (default 15) | `omashop picks [--category C] [--grade A\|B\|C] [--q Q] [--country US] [--limit N] [--json]` |
| Curated stacks (default 15) | `omashop stacks [--country US] [--limit N] [--json]` |
| Global search (default 10) | `omashop search [query] [--image PATH\|clipboard] [--max-price CENTS] [--country US] [--currency CODE] [--limit N] [--all] [--json]` |
| Watchlist (read / mutate) | `omashop watch list [--limit N] [--json]` / `add <slug\|gid> [--target CENTS] [--country US]` / `rm <key>` |
| Alerts (read / check) | `omashop alerts status [--json]` / `check [--notify] [--country US] [--limit N] [--json]` |
| Alert timer (mutate) | `omashop alerts enable` / `disable` |
| Orders & account | `omashop orders [--activity active\|past\|all] [--limit N] [--json]` / `omashop account [--json]` |
| GUI / skill | `omashop open [slug]` / `omashop skill install` |

## Rules

- **Animal-free default**: `search` filters animal-free unless `--all` is requested.
- **No silent purchases**: `omashop` never completes checkout. Never buy via `shop` without explicit user confirmation of merchant, items, quantities, total, and payment instrument.
- **Attribution**: keep picks, global search, and watchlist lookups on `omashop` (`upgraded.living/api/v1/*`).
- **Mutations**: `watch add/rm` updates `~/.local/share/omashop/watchlist.json` (reversible); confirm before `alerts enable` (15m timer).
- **Auth**: if `orders`/`account` reports signed out, have the user run `shop account login`.
