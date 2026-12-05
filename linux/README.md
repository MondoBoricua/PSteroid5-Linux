# PSteroid5 — Linux Port

Native Linux x86_64 port of [futurepr0n/PSteroid5](https://github.com/futurepr0n/PSteroid5) (which ports [futurepr0n/CSSteroids-2](https://github.com/futurepr0n/CSSteroids-2)), built to run cleanly on SteamOS (Steam Machine / Gaming Mode / gamescope) and desktop Linux (Wayland / X11) without installing extra system packages.

Licensed under **GPL-3.0-or-later** (see [../LICENSE](../LICENSE) and [packaging/THIRD_PARTY_NOTICES.txt](packaging/THIRD_PARTY_NOTICES.txt)).

## Architecture & What Changed

- **Zero changes to `ps5/`**: all 17 portable C++20 headers from `ps5/` (`asteroids_core.hpp`, `mmo_world.hpp`, `coop_lobby.hpp`, `net_http.hpp`, `socketio.hpp`, `server_api.hpp`, `score_store.hpp`, `ship_design.hpp`, `ship_editor.hpp`, `ship_render.hpp`, `pattern_design.hpp`, `editor_geometry.hpp`, `powerups.hpp`, `space_effects.hpp`, `sound.hpp`, `json_lite.hpp`, `ca_bundle.hpp`), `ps5/tls_config.h`, `ps5/tls_entropy.c`, `ps5/sounds/thrust_loop.wav`, `ps5/server.txt.example` and `ps5/sce_sys/icon0.png` are reused directly.
- **Window, input & audio (`linux/src/platform.{hpp,cpp}`)**:
  - **SDL2** (`SDL_WINDOW_FULLSCREEN_DESKTOP` by default, `--windowed` optional, `F11`/`Alt+Enter` toggles fullscreen).
  - **Video backend selection (`linux/packaging/AppRun`)**: on Wayland desktops where `WAYLAND_DISPLAY` is set and `gamescope` is not active (`GAMESCOPE_WAYLAND_DISPLAY` empty and `XDG_CURRENT_DESKTOP != gamescope`), `AppRun` defaults to `SDL_VIDEODRIVER=wayland,x11` if the user did not set `SDL_VIDEODRIVER`. This avoids XWayland + NVIDIA OpenGL presentation stalls (~1 FPS observed on Hyprland/XWayland) while preserving automatic fallback to X11 and keeping SDL2's default X11 path under SteamOS `gamescope`.
  - **Controllers**: `SDL_GameController` mapped 1:1 to the PS5 layout (Xbox, DualSense, DualShock 4, Steam Deck, Steam Input), including hot-plugging, DualSense touchpad support in the ship editor, and a guard against uninitialized `-32768` axes on non-gamepad HID bridges (such as ASUS handheld N-KEY devices). Optional keyboard bindings are also wired into the same logical pad state.
  - **Audio**: 48 kHz stereo `int16_t` SDL2 audio callback feeding `cssteroids::sound::Mixer` (`ps5/sound.hpp`) plus `thrust_loop.wav` (generated at build time by `linux/gen_thrust_pcm.py`). Prefers native `pipewire` when `SDL_AUDIODRIVER` is unset, falling back to SDL's default drivers.
  - **Signals**: ignores `SIGPIPE` so closed TCP/TLS sockets cannot terminate the process; preserves clean `SIGINT`/`SIGTERM` shutdown.
- **Renderer (`linux/src/renderer.{hpp,cpp}`)**:
  - **OpenGL 3.3 Core** with a single-pass **analytic SDF 2D vector batch renderer** (capsules/lines, circles, rings, rounded rects, bordered rects) and a **FreeType** shelf-packed `GL_R8` font atlas rendered in the same `DrawList` to preserve exact painter's order for modals and overlays.
  - All GL functions are loaded dynamically via `SDL_GL_GetProcAddress`, avoiding hard `libGL.so.1` vs `libOpenGL.so.0` link mismatches across X11/gamescope and Wayland.
  - Renders the 1920×1080 logical board into the largest centered 16:9 viewport with `glScissor` and pure black clear, filling 16:9 displays edge-to-edge at native resolution (60–120+ FPS).
- **TLS & Online (`third_party/mbedtls`)**:
  - Builds the vendored mbedTLS 3.6.2 static library with `ps5/tls_config.h` and `ps5/tls_entropy.c` (`getrandom()`), verifying certificates against the bundled Let's Encrypt roots in `ps5/ca_bundle.hpp`.
  - Connects to the same live server configured in `server.txt` (`https://asteroids.futurepr0n.com` by default, bundled in `usr/share/psteroid5/server.txt`).
- **Linux data & config paths**:
  - User data (high scores, pilot name, sound volume, saved ship, owned passphrases, editor drafts, local pattern library, CSP1 import/export): `$PSTEROID5_DATA_DIR`, or `$XDG_DATA_HOME/psteroid5`, or `~/.local/share/psteroid5`.
  - `server.txt` lookup order: `--server <url-or-file>`, `$PSTEROID5_SERVER`, `$PSTEROID5_SERVER_FILE`, `$XDG_DATA_HOME/psteroid5/server.txt`, `$XDG_CONFIG_HOME/psteroid5/server.txt`, `<exe_dir>/server.txt`, `<exe_dir>/../share/psteroid5/server.txt`, `./server.txt`.

## Controls

| Function | DualSense / Xbox / Steam Input | Keyboard (optional) |
| --- | --- | --- |
| Navigate / Move cursor | D-Pad / Left Stick | Arrow keys / WASD |
| Confirm / Fire / Place | Cross / A (`R1`/`RB` or Square/`X` also fire) | `Space` / `Z` / `Enter` |
| Back / Cancel / Editor menu | Circle / B | `X` / `Backspace` |
| Undo / Delete / Passphrase | Square / X | `C` / `Delete` |
| Redo / Submit score / Reload | Triangle / Y | `V` / `Tab` |
| Thrust | `R2`/`RT`, D-Pad Up, or Left Stick Up | `Up`, `W`, or `2` |
| Prev / Next editor tool | `L1`/`LB` / `R1`/`RB` | `Q` / `E` |
| Prev / Next colour | `L2`/`LT` / `R2`/`RT` | `1` / `2` |
| Fine grid / Mirror toggle | `L3` / `R3` | `F` / `M` |
| Editor touchpad cursor & drag | DualSense Touchpad slide + click | — |
| Pause / Options / Save name | Start / Options | `Esc` / `P` |
| Exit game | Hold Start / Options (1.25 s) | Hold `Esc`/`P` or close window |
| Toggle fullscreen | — | `F11` / `Alt+Enter` |

## Building

### Native host build & tests (`cmake -G Ninja`)

Requires `g++` (C++20), `cmake`, `ninja`, `pkg-config`, `python3`, `openssl`, SDL2 (`sdl2`), and FreeType (`freetype2`).

```bash
./linux/build.sh
```

This performs a clean CMake + Ninja build into `linux/build/` and executes all 9 portable host test suites (`test_core`, `test_space`, `test_powerups`, `test_sound`, `test_editor`, `test_patterns`, `test_net` with `ps5/fixture_server.py` HTTP + self-signed HTTPS fixtures, `test_sio`, and `test_mmo` against `ps5/testdata/world_vectors.json`).

### Portable AppImage build for SteamOS (`glibc <= 2.35`)

Requires `podman`.

```bash
./linux/build-appimage.sh
```

This builds a reproducible Ubuntu 22.04 container image (`linux/Containerfile.ubuntu2204`, glibc 2.35) with upstream SDL2 2.32.10 compiled with dynamic (`dlopen`) Wayland/X11/PipeWire/PulseAudio/ALSA backends, compiles `psteroid5` with `-static-libstdc++ -static-libgcc`, runs the full host test suite inside the container, bundles third-party license texts (`GPL-3.0`, `mbedTLS`, Kenney CC0 audio, `SDL2`, `FreeType`, `libpng`, `Brotli`, `zlib`, `Liberation Sans`), packs the SquashFS with fixed timestamps (`-all-time` and `-mkfs-time` from `SOURCE_DATE_EPOCH`, defaulting to the HEAD commit timestamp), verifies `ldd` and `objdump -T | grep GLIBC_` (`<= 2.35`), and outputs:

- `dist/PSteroid5-x86_64.AppImage`
- `dist/PSteroid5-x86_64.AppImage.sha256`

## CLI Options

```text
psteroid5 [--windowed] [--width W] [--height H] [--server URL_OR_FILE]
          [--play] [--fps] [--smoke-frames N] [--smoke-screenshot PATH]
          [--version] [--help]
```
