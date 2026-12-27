#!/usr/bin/env bash
# Build the launcher and the game inside Valve's Steam Runtime 3 "sniper" SDK, so
# they need only glibc 2.31 and run on SteamOS, Bazzite and most distributions
# since 2021 (docs/LINUX.md). Needs podman, glslc, the Vulkan headers and a
# regenerated tree (scripts/regen.sh; for --ntsc also scripts/regen-ntsc.sh).
#
#   tools/portable/build_portable.sh [--ntsc]
#       -> build-portable/{bin,lib,licenses}; --ntsc adds bin/ssx3_recomp_ntsc
#
# The sources are copied to work/portable/ first and built there, seen as /w in the
# container: the two versions never share generated code, and no path of this
# machine ends up in the programs. A second run compiles only what changed.
set -euo pipefail
TOOLS="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
HERE="$(cd "$TOOLS/../.." && pwd)"
TK="${TK:-$(dirname "$HERE")/xboxrecomp}"
W="$HERE/work/portable"; OUT="$HERE/build-portable"
. "$TOOLS/pins.sh"

variants=pal
[ "${1:-}" = --ntsc ] && variants="pal ntsc"
[ -f "$HERE/src/recomp/gen/port_map.h" ] || { echo "run scripts/regen.sh first" >&2; exit 1; }
case $variants in *ntsc*)
    [ -f "$HERE/work/ntsc/gen/port_map.h" ] || { echo "run scripts/regen-ntsc.sh first" >&2; exit 1; } ;;
esac

mkdir -p "$W"
"$TOOLS/prepare_spv.sh" "$W/spv"
cp "$(fetch "$SDL2_URL" "$SDL2_SHA")" "$W/SDL2.tar.gz"
cp "$(fetch "$TTF_URL" "$TTF_SHA")" "$W/SDL2_ttf.tar.gz"

# -c without -t: a file whose text did not change keeps its time, so Ninja skips it.
rsync -rc --delete --exclude .git --exclude .venv --exclude '/build*' --exclude '/tools' "$TK/" "$W/xboxrecomp/"
for v in $variants; do
    gen="$HERE/src/recomp/gen"; [ $v = ntsc ] && gen="$HERE/work/ntsc/gen"
    mkdir -p "$W/$v/src/recomp/gen"
    rsync -rc "$HERE/CMakeLists.txt" "$W/$v/"
    rsync -rc --delete "$HERE/cmake" "$HERE/tests" "$HERE/achievements" "$HERE/third_party" "$W/$v/"
    rsync -rc --delete --exclude /src/recomp/gen "$HERE/src" "$W/$v/"
    rsync -rc --delete "$gen/" "$W/$v/src/recomp/gen/"
    { git -C "$HERE" describe --always --dirty --abbrev=7; git -C "$HERE" log -1 --format=%cs; } > "$W/$v/BUILD_INFO"
done
cp "$TOOLS/glslc-prebuilt" "$TOOLS/in_sdk.sh" "$W/"

podman image exists "$SDK_IMAGE" || podman pull -q "$SDK_IMAGE" > /dev/null
podman run --rm --network none -v "$W:/w:z" -w /w -e VARIANTS="$variants" "$SDK_IMAGE" bash /w/in_sdk.sh
rm -rf "$OUT" && cp -r "$W/out" "$OUT"
for b in "$OUT"/bin/* "$OUT"/lib/*; do
    v=$(objdump -T "$b" | grep -o 'GLIBC_[0-9.]*' | sort -t. -k2,2n -k3,3n -u | tail -1)
    echo "$(basename "$b") needs $v"
done
