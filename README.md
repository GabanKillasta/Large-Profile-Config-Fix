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

## Included settings fix

This ZIP includes Large Profile Config Fix 1.0.2. A separate profile-fix package is not required, including for manual installation. It handles local settings/profile files from 16,383 bytes through 1 MiB, using the original game parser and an exact supported-engine check.

The same guarded DLL ships in the other mods in this set. When multiple copies are installed, one process-wide claim permits a single active config hook. Other copies stay idle. Existing standalone copies are also safe: the engine entry signature prevents a second hook. The older standalone package can be removed after installing these bundled versions and restarting.

Fully restart Ion after installing or removing a package with native plugins. Ion discovers package plugins independently of cosmetic-module toggles, so disabling a skin alone does not unload this fix. The fix does not choose authentication/P2P consent for you; it preserves saved choices. Source, build instructions and tests: [Large Profile Config Fix 1.0.2](https://github.com/GabanKillasta/Large-Profile-Config-Fix/tree/v1.0.2).
