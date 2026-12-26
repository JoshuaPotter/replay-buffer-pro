# Keep documentation updated

Before finishing any task that changes behavior, architecture, build steps, config keys, or file layout, check whether each file/folder below needs updating — and update it in the same change if so. Stale docs are a regression, not optional cleanup. If a change has no doc impact, that's fine — but check explicitly rather than skipping by default.

- `README.md` — short front page: tagline, demo video, main features, one download per platform, and links (user-facing). Don't add install steps, usage details, version requirements or build steps to it; they live on the website and in `docs/`, and copies drift.
- `AGENTS.md` — architecture map, runtime flows, key components, build/config details (for LLM coding agents).
- `site/*` — GitHub Pages website source, built with Astro (user-facing, public distribution).
- `docs/*` — developer-facing technical documentation and architecture details.

When in doubt about which file should change, prefer matching the audience: end users → `site/*`; contributors/developers → `docs/*`; coding agents → `AGENTS.md`.
