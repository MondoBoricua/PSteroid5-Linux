#!/usr/bin/env bash
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "$script_dir/.." && pwd)"
image_name="${PSTEROID5_BUILD_IMAGE:-localhost/psteroid5-ubuntu2204:latest}"
rebuild_image=0

while [[ $# -gt 0 ]]; do
    case "$1" in
        --rebuild-image) rebuild_image=1; shift ;;
        -h|--help)
            cat <<EOF
Usage: $0 [--rebuild-image]
Builds dist/PSteroid5-x86_64.AppImage inside an Ubuntu 22.04 (glibc 2.35) podman container,
runs the full host test suite inside the container, and verifies GLIBC <= 2.35.
EOF
            exit 0
            ;;
        *) echo "Unknown option: $1" >&2; exit 2 ;;
    esac
done

if (( rebuild_image )) || ! podman image exists "$image_name"; then
    echo "==> Building container image $image_name"
    podman build -t "$image_name" -f "$script_dir/Containerfile.ubuntu2204" "$script_dir"
fi

mkdir -p "$repo_root/dist"

source_date_epoch="${SOURCE_DATE_EPOCH:-$(git -C "$repo_root" log -1 --format=%ct 2>/dev/null || date -u +%s)}"

echo "==> Building PSteroid5 and AppImage inside $image_name (SOURCE_DATE_EPOCH=$source_date_epoch)"
podman run --rm \
    -v "$repo_root:/src:Z" \
    -e PSTEROIDS_LIVE="${PSTEROIDS_LIVE:-}" \
    -e APPIMAGE_EPOCH="$source_date_epoch" \
    "$image_name" \
    bash -euo pipefail -c '
work=/tmp/psteroid5-appimage
rm -rf "$work"
mkdir -p "$work"

# 1. Clean reproducible build + full host test suite inside Ubuntu 22.04 (glibc 2.35)
BUILD_DIR="$work/build" PSTEROID5_STATIC_STDLIB=ON /src/linux/build.sh

# 2. Assemble AppDir
appdir="$work/AppDir"
mkdir -p \
    "$appdir/usr/bin" \
    "$appdir/usr/lib" \
    "$appdir/usr/share/psteroid5/licenses"

cp -a /src/linux/packaging/AppRun "$appdir/AppRun"
chmod 755 "$appdir/AppRun"
cp -a /src/linux/packaging/psteroid5.desktop "$appdir/psteroid5.desktop"
cp -a /src/ps5/sce_sys/icon0.png "$appdir/psteroid5.png"
cp -a /src/ps5/sce_sys/icon0.png "$appdir/.DirIcon"

cp -a "$work/build/psteroid5" "$appdir/usr/bin/psteroid5"
strip --strip-unneeded "$appdir/usr/bin/psteroid5"
chmod 755 "$appdir/usr/bin/psteroid5"

# Bundle portable SDL2 2.32.10 + FreeType + its minimal non-system dependencies
for lib in \
    /usr/local/lib/libSDL2-2.0.so.0 \
    /lib/x86_64-linux-gnu/libfreetype.so.6 \
    /lib/x86_64-linux-gnu/libpng16.so.16 \
    /lib/x86_64-linux-gnu/libbrotlidec.so.1 \
    /lib/x86_64-linux-gnu/libbrotlicommon.so.1 \
    /lib/x86_64-linux-gnu/libz.so.1; do
    cp -L "$lib" "$appdir/usr/lib/$(basename "$lib")"
done

# Bundle runtime assets, default server config, font, and license notices
cp -a /src/ps5/server.txt.example "$appdir/usr/share/psteroid5/server.txt"
cp -a /src/ps5/server.txt.example "$appdir/usr/share/psteroid5/server.txt.example"
cp -L /usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf "$appdir/usr/share/psteroid5/font.ttf"
cp -a /src/LICENSE "$appdir/usr/share/psteroid5/LICENSE"
cp -a /src/LICENSE "$appdir/usr/share/psteroid5/licenses/GPL-3.0.txt"
cp -a /src/linux/packaging/THIRD_PARTY_NOTICES.txt "$appdir/usr/share/psteroid5/THIRD_PARTY_NOTICES.txt"
cp -a /src/third_party/mbedtls/LICENSE "$appdir/usr/share/psteroid5/licenses/mbedtls-LICENSE.txt"
cp -a /src/ps5/sounds/CREDITS.txt "$appdir/usr/share/psteroid5/licenses/sounds-CREDITS.txt"
cp -a /usr/local/share/licenses/SDL2/LICENSE.txt "$appdir/usr/share/psteroid5/licenses/SDL2-LICENSE.txt"
cp -a /usr/share/doc/libfreetype6/copyright "$appdir/usr/share/psteroid5/licenses/freetype-LICENSE.txt"
cp -a /usr/share/doc/libpng16-16/copyright "$appdir/usr/share/psteroid5/licenses/libpng-LICENSE.txt"
cp -a /usr/share/doc/libbrotli1/copyright "$appdir/usr/share/psteroid5/licenses/brotli-LICENSE.txt"
cp -a /usr/share/doc/zlib1g/copyright "$appdir/usr/share/psteroid5/licenses/zlib-LICENSE.txt"
cp -a /usr/share/doc/fonts-liberation/copyright "$appdir/usr/share/psteroid5/licenses/liberation-fonts-LICENSE.txt"

# 3. Verify dynamic dependencies and GLIBC <= 2.35 across binary and bundled libs
echo "==> Verifying ldd (with AppDir/usr/lib):"
LD_LIBRARY_PATH="$appdir/usr/lib" ldd "$appdir/usr/bin/psteroid5"

echo "==> Verifying max GLIBC <= 2.35 and no GLIBCXX requirement:"
python3 - "$appdir" <<PY
import pathlib, re, subprocess, sys

appdir = pathlib.Path(sys.argv[1])
targets = [appdir / "usr/bin/psteroid5"] + sorted((appdir / "usr/lib").glob("*.so*"))
max_ver = (0, 0)
max_str = "none"
max_who = ""
for t in targets:
    out = subprocess.check_output(["objdump", "-T", str(t)], text=True, errors="replace")
    vers = sorted(set(re.findall(r"GLIBC_([0-9]+(?:\.[0-9]+)+)", out)), key=lambda s: tuple(map(int, s.split("."))))
    top = vers[-1] if vers else "none"
    print(f"  {t.relative_to(appdir)}: max GLIBC_{top}")
    if vers:
        parsed = tuple(map(int, top.split(".")))
        if parsed > max_ver:
            max_ver, max_str, max_who = parsed, top, str(t.relative_to(appdir))
    if t.name == "psteroid5":
        glibcxx = sorted(set(re.findall(r"GLIBCXX_[0-9.]+", out)))
        if glibcxx:
            raise SystemExit(f"ERROR: unexpected dynamic GLIBCXX symbols in psteroid5: {glibcxx}")

print(f"Overall max GLIBC: {max_str} (from {max_who})")
if max_ver > (2, 35):
    raise SystemExit(f"ERROR: GLIBC {max_str} exceeds 2.35 limit!")
PY

# 4. Pack reproducible Type 2 AppImage (static runtime + gzip squashfs with fixed timestamps)
env -u SOURCE_DATE_EPOCH mksquashfs "$appdir" "$work/psteroid5.squashfs" \
    -root-owned -noappend -comp gzip \
    -all-time "$APPIMAGE_EPOCH" -mkfs-time "$APPIMAGE_EPOCH" \
    -no-progress >/dev/null
cat /usr/local/share/appimage/runtime-x86_64 "$work/psteroid5.squashfs" > /src/dist/PSteroid5-x86_64.AppImage
chmod 755 /src/dist/PSteroid5-x86_64.AppImage
'

(cd "$repo_root/dist" && sha256sum PSteroid5-x86_64.AppImage > PSteroid5-x86_64.AppImage.sha256)
ls -lh "$repo_root/dist/PSteroid5-x86_64.AppImage" "$repo_root/dist/PSteroid5-x86_64.AppImage.sha256"
cat "$repo_root/dist/PSteroid5-x86_64.AppImage.sha256"
