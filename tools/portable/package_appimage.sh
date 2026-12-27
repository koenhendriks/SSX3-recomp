#!/usr/bin/env bash
# The Linux download for players, in one command: dist/SSX3-recomp-x86_64.AppImage
# (the launcher, the PAL and the NTSC-U program, the HD textures) and its readme.
# No game files: the finished image is unpacked again and every file in it checked
# against the list below, and against your rip when it is here.
#
#   tools/portable/package_appimage.sh [--pal-only]
#
# Needs what build_portable.sh needs; no root and no FUSE. RIP= is the rip for the
# last check (default ../SSX3), PORTABLE_CACHE= where the downloads are kept.
set -euo pipefail
TOOLS="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
HERE="$(cd "$TOOLS/../.." && pwd)"
RIP="${RIP:-$(dirname "$HERE")/SSX3}"
. "$TOOLS/pins.sh"
W="$HERE/work/portable"; APP="$W/SSX3.AppDir"; OUT="$HERE/dist/SSX3-recomp-x86_64.AppImage"

variant=--ntsc
[ "${1:-}" = --pal-only ] && variant=
# The pack is stored with Git LFS: without it a clone has 130-byte pointer files.
first="$(find "$HERE/hd-textures" -name '*.dds' -print -quit)"
[ "$(head -c 4 "$first")" = "DDS " ] || { echo "hd-textures has no textures: git lfs pull --include 'hd-textures/**'" >&2; exit 1; }
"$TOOLS/build_portable.sh" $variant

rm -rf "$APP" && mkdir -p "$APP/usr/share/doc/ssx3-recomp" "$APP/usr/hd-textures"
install -m 755 "$TOOLS/AppRun" "$APP/AppRun"
cp "$TOOLS/ssx3-recomp.desktop" "$TOOLS/ssx3-recomp.svg" "$APP/"
cp "$HERE/recomplauncher.json" "$APP/"              # RecompLauncher reads it at the image's root
ln -s ssx3-recomp.svg "$APP/.DirIcon"
cp -r "$HERE/build-portable/bin" "$HERE/build-portable/lib" "$APP/usr/"
cp "$HERE/keys.example.ini" "$APP/usr/bin/"         # the launcher copies it into the data folder
cp "$HERE/hd-textures/"*.dds "$HERE/hd-textures/ssx3_map.txt" "$HERE/hd-textures/README.txt" "$APP/usr/hd-textures/"
cp "$HERE/LICENSE" "$APP/usr/share/doc/ssx3-recomp/LICENSE.txt"
cp "$HERE/docs/PLAYER-README-LINUX.txt" "$APP/usr/share/doc/ssx3-recomp/README.txt"
cp -r "$HERE/build-portable/licenses" "$APP/usr/share/doc/ssx3-recomp/"
find "$APP" -type f -exec chmod u=rwX,go=rX {} + ; find "$APP" -type d -exec chmod 755 {} +

tool="$W/appimagetool"; cp "$(fetch "$APPIMAGETOOL_URL" "$APPIMAGETOOL_SHA")" "$tool"; chmod +x "$tool"
runtime="$(fetch "$RUNTIME_URL" "$RUNTIME_SHA")"
mkdir -p "$HERE/dist"; rm -f "$OUT"
ARCH=x86_64 "$tool" --appimage-extract-and-run --no-appstream --runtime-file "$runtime" --comp zstd \
    --mksquashfs-opt -Xcompression-level --mksquashfs-opt 19 "$APP" "$OUT" > "$W/appimagetool.log" 2>&1 \
    || { cat "$W/appimagetool.log" >&2; exit 1; }
cp "$HERE/docs/PLAYER-README-LINUX.txt" "$HERE/dist/SSX3-recomp-linux-README.txt"

"$TOOLS/check_package.sh" "$OUT" "$RIP"
ls -l "$OUT" | awk '{printf "%s (%.1f MB)\n", $NF, $5 / 1048576}'
