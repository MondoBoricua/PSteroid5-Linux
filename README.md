# PSteroid5

A native PS5 homebrew port of [CSSteroids-2](https://github.com/futurepr0n/CSSteroids-2), the browser
Asteroids game. It plays against the same live server as the browser version, so PS5 and browser
pilots share high scores, ships and the online world.

- Single player arcade action
- MULTIPLAYER: two-player co-op rooms over a 10-round campaign
- MMO: drop into the shared online world with browser players at any time
- Power-ups in every mode: extra life, rapid fire, spray and shield
- Hangar: fly any ship from the public gallery, or load your own by passphrase
- Ship editor: hulls and repeating pattern artwork, presets, local pattern library and browser-compatible saves (controller/touchpad)
- Parallax space, arcing shooting stars and ship-coloured power-up trails
- Online high scores

Tested on PS5 Phat/BD, firmware 4.03.

## Linux / SteamOS port (this fork)

This fork adds a **native Linux build** of PSteroid5 for desktop Linux, the Steam Deck and SteamOS devices.
It reuses the game code in `ps5/` unchanged and adds a Linux platform layer in `linux/`
(SDL2 window, controller and audio, OpenGL renderer, the same online server as the PS5 build).

- **Download:** `PSteroid5-x86_64.AppImage` from [Releases](../../releases). It needs no installed packages
  (glibc 2.35 or newer). Make it executable and run it, or add it to Steam as a non-Steam game.
- **Controls:** any controller SDL knows (Xbox, DualSense, Steam Input), mapped like the PS5 version; keyboard works too.
- **Build from source:** see [linux/README.md](linux/README.md).

All credit for the game goes to **futurepr0n** ([PSteroid5](https://github.com/futurepr0n/PSteroid5)) and the
CSSteroids-2 browser game it ports. Linux port by **MT3K**. Licensed GPL-3.0-or-later like the original;
bundled third-party licenses are listed in `linux/packaging/THIRD_PARTY_NOTICES.txt`.

---

## Install
Extract the release zip and copy the `PPSA77305` folder to `/data/homebrew/` (or `homebrew/` on a
USB drive), then scan with [ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus).
Title ID `PPSA77305`. If you installed an earlier build as `PPSA99305`, delete that tile first.

## Source
CSSteroids-2 is a **read-only reference** for gameplay rules and the server API; this port talks
to that project's unchanged Node/MySQL server over the network and makes no changes to its source.

- Port details, controls and server setup: [ps5/README.md](ps5/README.md)
- Plan and milestones: [docs/plans/2026-10-23-ps5-native-port.md](docs/plans/2026-10-23-ps5-native-port.md)
- Ship editor evidence: [docs/ship-editor-report.md](docs/ship-editor-report.md)

Build (Windows PowerShell with the PS5 PayloadSDK/Vulkan toolchain in WSL):
`& .\Build-PS5.ps1 *> .\build-ps5.log` → `dist/PPSA77305/`.

## License
GPL-3.0-or-later (see [LICENSE](LICENSE)). Bundled components keep their own licences:
mbedTLS (Apache-2.0, `third_party/mbedtls`), and the PS5 platform, renderer and toolchain
libraries listed in the package's `THIRD_PARTY_NOTICES.txt` and `licenses/`.

Update work and console acceptance plan:
[01.004.000 pattern authoring](docs/plans/2026-10-31-pattern-authoring.md).
