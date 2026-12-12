# Large Profile Config Fix

Fixes saved settings returning to defaults when modded profiles grow beyond the retail engine's **16,383-byte loading limit**. This can affect audio, FOV, mod choices and saved Ion authentication/P2P consent.

Built and checked with **Ion 1.31.15 Patch 1**. The Thunderstore Ion dependency is an older packaged build; install the tested [Ion GitHub release](https://github.com/r2ion/Ion/releases/tag/v1.31.15_1) if needed.

Install through a mod manager. For manual installation, extract this ZIP into its own folder under `Titanfall2/R2Northstar/packages/`, then fully restart Ion. Do not use live mod reloads for these native packages.

The plugin reads oversized `profile.cfg` and `settings.cfg` through the existing engine parser using a bounded heap buffer, up to 1 MiB. It does not force consent choices, change normal saving, or modify the game DLL on disk. Small files use the original reader.

## Supported build

The exact retail engine SHA-256 is checked before installing the hook: `58eb1a1b44b30275bdd21368de264d856bc310d37d93a0f76f111f0026913487`. Unsupported engine builds are left alone. Fully restart after enabling/disabling; live unloading is refused.

Verified with a real oversized profile, a clean exit and a restart retaining settings and existing consent. Uses MinHook; its license is bundled. Source and validation are on GitHub.
This project is AI-assisted. Third-party artwork and code retain their original ownership and notices.

## Repository and downloads

Text scripts and metadata are in `package/`. Complete install/upload ZIPs are attached to this repository's GitHub releases, including binary textures/models that are too large for ordinary Git commits. `ASSET_INDEX.json` records every payload file and SHA-256. Do not install the source tree as a complete mod without the matching release assets.

Package icon: AI-generated artwork created for this mod. See `ICON-PROMPT.md`.
