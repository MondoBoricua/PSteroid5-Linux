# PSteroid5 for Linux / SteamOS

A native Linux build of [PSteroid5](https://github.com/futurepr0n/PSteroid5), the vector Asteroids game by
**futurepr0n** (a port of the [CSSteroids-2](https://github.com/futurepr0n/CSSteroids-2) browser game). It plays
against the same live server as the PS5 and browser versions, so everyone shares high scores, co-op rooms, the
online world and the ship gallery.

Runs on desktop Linux (Wayland or X11), the Steam Deck and SteamOS devices in Gaming Mode. It ships as one
self-contained AppImage: no packages to install, no Proton.

- Single player, two-player co-op rooms, and the shared MMO world with browser and PS5 pilots
- Controllers through SDL (Xbox, DualSense, DualShock 4, Steam Deck, Steam Input), mapped like the PS5 version; keyboard too
- Ship hangar and ship editor, online high scores

## Screenshots

Captured from the Linux build at 1920x1080.

![Single player](docs/screenshots/linux/gameplay.png)

| Main menu with the server high scores | Shared online world |
| --- | --- |
| ![Main menu](docs/screenshots/linux/menu.png) | ![Shared world](docs/screenshots/linux/shared-world.png) |
| **Hangar: the public ship gallery** | **Ship designer** |
| ![Hangar](docs/screenshots/linux/hangar.png) | ![Ship designer](docs/screenshots/linux/ship-editor.png) |

## Requirements

> **Windows:** a native Windows build is coming soon. Until then, Windows players can play the original browser version at https://asteroids.futurepr0n.com, on the same server.

- x86_64 Linux with glibc 2.35 or newer (`ldd --version`). SteamOS 3.x, Steam Deck, Arch, Fedora, Ubuntu 22.04+ all qualify.
- OpenGL 3.3 graphics (any Mesa or NVIDIA driver from the last decade).

## Install

```bash
mkdir -p ~/Games/PSteroid5 && cd ~/Games/PSteroid5
curl -fLO https://github.com/MondoBoricua/PSteroid5-Linux/releases/latest/download/PSteroid5-x86_64.AppImage
curl -fLO https://github.com/MondoBoricua/PSteroid5-Linux/releases/latest/download/PSteroid5-x86_64.AppImage.sha256
sha256sum -c PSteroid5-x86_64.AppImage.sha256
chmod +x PSteroid5-x86_64.AppImage
./PSteroid5-x86_64.AppImage
```

It starts fullscreen; `--windowed` opens a window, `F11` toggles. Hold Start/Options (or `Esc`) to quit.
If your system has no FUSE, run it as `./PSteroid5-x86_64.AppImage --appimage-extract-and-run`.

**App menu entry (optional):**

```bash
cd ~/Games/PSteroid5
./PSteroid5-x86_64.AppImage --appimage-extract psteroid5.png >/dev/null
install -Dm644 squashfs-root/psteroid5.png ~/.local/share/icons/hicolor/256x256/apps/psteroid5.png
rm -rf squashfs-root
cat > ~/.local/share/applications/psteroid5.desktop <<EOF
[Desktop Entry]
Type=Application
Name=PSteroid5
Comment=Vector Asteroids with online scores, co-op and a shared world
Exec=$HOME/Games/PSteroid5/PSteroid5-x86_64.AppImage
Icon=psteroid5
Categories=Game;ArcadeGame;
EOF
```

**Steam / Gaming Mode:** in Desktop Mode open Steam, choose *Games > Add a Non-Steam Game to My Library*,
*Browse…* to `~/Games/PSteroid5/PSteroid5-x86_64.AppImage` and add it. Do not set a compatibility tool: it is a
native Linux game. Covers are on [SteamGridDB](https://www.steamgriddb.com/search/grids?term=PSteroid5).

## Install it with an AI agent

Paste this prompt into a coding agent that has a shell on the machine (it works for any agent that can run
commands):

```text
Install the native Linux game PSteroid5 on this machine, from
https://github.com/MondoBoricua/PSteroid5-Linux (latest release). Work as the normal user: no sudo,
no system packages, do not touch other games or Steam settings except as described below.

1. Check the machine: `uname -m` must be x86_64 and `ldd --version` must report glibc 2.35 or newer.
   If either fails, stop and tell me.
2. Download into ~/Games/PSteroid5/ both release assets:
   https://github.com/MondoBoricua/PSteroid5-Linux/releases/latest/download/PSteroid5-x86_64.AppImage
   https://github.com/MondoBoricua/PSteroid5-Linux/releases/latest/download/PSteroid5-x86_64.AppImage.sha256
   Run `sha256sum -c PSteroid5-x86_64.AppImage.sha256` inside that folder. If it does not print OK,
   delete the download and stop. Then `chmod +x PSteroid5-x86_64.AppImage`.
3. Test it: run `./PSteroid5-x86_64.AppImage --windowed --smoke-frames 120` inside a graphical session
   (it opens a window for about two seconds and exits by itself). It must exit with code 0 and print a line
   starting with "PSteroid5 ready". If it complains about FUSE, retry with --appimage-extract-and-run
   before the other options. If there is no graphical session (for example over SSH), set DISPLAY or
   WAYLAND_DISPLAY to the user's session first. Report the "PSteroid5 video", "GL" and "audio" lines.
4. Add an app menu entry: extract the icon with
   `./PSteroid5-x86_64.AppImage --appimage-extract psteroid5.png`, install it as
   ~/.local/share/icons/hicolor/256x256/apps/psteroid5.png, remove the extracted squashfs-root folder, and
   write ~/.local/share/applications/psteroid5.desktop (Type=Application, Name=PSteroid5,
   Exec=<absolute path to the AppImage>, Icon=psteroid5, Categories=Game;ArcadeGame;).
5. Steam (only if I asked for it): the safe way is for me to add it from Steam with
   "Games > Add a Non-Steam Game to My Library". If you add it yourself, Steam must be fully closed first,
   back up userdata/<id>/config/shortcuts.vdf, and edit that binary file only with a VDF library
   (for example Python `vdf`, with a load/dump round-trip check), never by hand. Use
   Exe="\"<absolute AppImage path>\"", StartDir="\"<its folder>/\"", AppName="PSteroid5" and
   appid = crc32(Exe + AppName) | 0x80000000. Do not set a Proton or compatibility tool. On SteamOS Gaming
   Mode, Steam restarts itself when closed; stop steam-launcher.service (systemctl --user) while editing.
6. Finish with a short report: install path, sha256 check result, smoke-test output, and what you added
   (menu entry, Steam shortcut).
```

## Controls

| Function | Controller | Keyboard |
| --- | --- | --- |
| Turn | Left stick / D-Pad | Left / Right, A / D |
| Thrust | R2 / RT, D-Pad Up | Up, W |
| Fire / Confirm | Cross / A, R1 / RB | Space, Z, Enter |
| Back | Circle / B | X, Backspace |
| Menu / Pause | Start / Options | Esc, P |
| Quit | Hold Start / Options | Hold Esc, or close the window |

Ship editor controls and every option: [linux/README.md](linux/README.md).

## Build from source

`./linux/build.sh` builds natively and runs the host tests; `./linux/build-appimage.sh` builds the portable
AppImage inside an Ubuntu 22.04 container with podman. Details in [linux/README.md](linux/README.md).

## Credits and license

All credit for the game goes to **futurepr0n** ([PSteroid5](https://github.com/futurepr0n/PSteroid5)) and the
CSSteroids-2 browser game it ports. The game code in `ps5/` is used unchanged; the Linux platform layer in
`linux/` (SDL2 window, input and audio, OpenGL renderer) is by **MT3K**. GPL-3.0-or-later like the original
(see [LICENSE](LICENSE)); bundled third-party licenses are in `linux/packaging/THIRD_PARTY_NOTICES.txt` and inside
the AppImage.

---

## Original PS5 version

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

### Install on PS5
Extract the release zip and copy the `PPSA77305` folder to `/data/homebrew/` (or `homebrew/` on a
USB drive), then scan with [ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus).
Title ID `PPSA77305`. If you installed an earlier build as `PPSA99305`, delete that tile first.

### Source
CSSteroids-2 is a **read-only reference** for gameplay rules and the server API; this port talks
to that project's unchanged Node/MySQL server over the network and makes no changes to its source.

- Port details, controls and server setup: [ps5/README.md](ps5/README.md)
- Plan and milestones: [docs/plans/2026-10-23-ps5-native-port.md](docs/plans/2026-10-23-ps5-native-port.md)
- Ship editor evidence: [docs/ship-editor-report.md](docs/ship-editor-report.md)

Build (Windows PowerShell with the PS5 PayloadSDK/Vulkan toolchain in WSL):
`& .\Build-PS5.ps1 *> .\build-ps5.log` → `dist/PPSA77305/`.

### License
GPL-3.0-or-later (see [LICENSE](LICENSE)). Bundled components keep their own licences:
mbedTLS (Apache-2.0, `third_party/mbedtls`), and the PS5 platform, renderer and toolchain
libraries listed in the package's `THIRD_PARTY_NOTICES.txt` and `licenses/`.

Update work and console acceptance plan:
[01.004.000 pattern authoring](docs/plans/2026-10-31-pattern-authoring.md).
