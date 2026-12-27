#!/usr/bin/env bash
# From your own SSX 3 rip to a playable Linux build, in one command:
#
#   scripts/linux-setup.sh <rip folder | disc image .iso>
#
# 1. checks the tools and libraries the build needs, and says what to install
#    (it never runs sudo itself),
# 2. puts the game in game/: from a folder, default.xbe is copied and the rest
#    linked (regen writes beside the XBE, never into your rip); an ISO is
#    extracted (extract-xiso or xdvdfs),
# 3. checks default.xbe is SSX 3,
# 4. fetches the HD texture pack (Git LFS), then runs scripts/setup.sh,
#    scripts/regen.sh and the CMake/Ninja build.
#
# Safe to re-run: an existing game/ is kept, setup.sh skips what is done.
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SRC="${1:-}"
if [ -z "$SRC" ] || [ ! -e "$SRC" ]; then
    echo "usage: scripts/linux-setup.sh <rip folder with default.xbe and data/ | disc image .iso>" >&2
    exit 2
fi
SRC="$(realpath "$SRC")"

# ── 1. dependencies ─────────────────────────────────────────────────────
"$HERE/scripts/linux-deps.sh" || exit 1

# ── 2. the game files ───────────────────────────────────────────────────
GAME="$HERE/game"
if [ -L "$GAME" ] && [ ! -e "$GAME" ]; then
    echo "game/ is a link to a folder that is gone ($(readlink "$GAME")): remove it or remount, then re-run" >&2
    exit 1
elif [ -e "$GAME/default.xbe" ] || [ -e "$GAME/DEFAULT.XBE" ]; then
    echo "game/: already there, kept"
elif [ -d "$SRC" ]; then
    xbe=default.xbe
    [ -e "$SRC/$xbe" ] || xbe=DEFAULT.XBE
    [ -e "$SRC/$xbe" ] || {
        echo "$SRC has no default.xbe: pick the folder that holds default.xbe and data/" >&2; exit 1; }
    [ -e "$GAME" ] && { echo "game/ exists but has no default.xbe: move it away first" >&2; exit 1; }
    # The XBE is copied (3 MB) because regen writes its analysis beside it; the
    # rest (2 GB of data/) is linked, so your rip is read, never written.
    mkdir "$GAME"
    cp "$SRC/$xbe" "$GAME/$xbe"
    for f in "$SRC"/*; do
        case "$(basename "$f")" in "$xbe"|default_analysis.json) continue ;; esac   # regen writes both
        ln -s "$f" "$GAME/$(basename "$f")"
    done
    echo "game/: $xbe copied, the rest linked from $SRC"
else
    mkdir -p "$GAME"
    if command -v extract-xiso >/dev/null; then
        extract-xiso -x "$SRC" -d "$GAME"
    elif command -v xdvdfs >/dev/null; then
        xdvdfs unpack "$SRC" "$GAME"
    else
        rmdir "$GAME"
        echo "to read a disc image, install extract-xiso or xdvdfs, or extract it and pass the folder" >&2
        exit 1
    fi
fi
XBE="$GAME/default.xbe"
[ -e "$XBE" ] || XBE="$GAME/DEFAULT.XBE"

# ── 3. is it SSX 3? ─────────────────────────────────────────────────────
python3 -I - "$XBE" <<'EOF'
import struct, sys
d = open(sys.argv[1], "rb").read()
if d[:4] != b"XBEH":
    sys.exit(f"{sys.argv[1]} is not an Xbox executable")
base, cert = struct.unpack_from("<I", d, 0x104)[0], struct.unpack_from("<I", d, 0x118)[0]
tid = struct.unpack_from("<I", d, cert - base + 8)[0]
name = d[cert - base + 0xC:cert - base + 0xC + 80].decode("utf-16-le", "replace").split("\0")[0]
if tid != 0x4541003C:
    sys.exit(f"this is {name or 'another game'} (title {tid:08X}), not SSX 3 (4541003C)")
print(f"default.xbe: {name}, title {tid:08X}")
EOF

# ── 4. toolkit, HD textures, lift, build ─────────────────────────────────
# hd-textures/ is in Git LFS: a clone without it holds pointer files. --skip-repo
# sets the LFS filter for this clone only and leaves git hooks alone.
# Listed into a variable first: grep -q stops at the first match, and under pipefail the
# writer's broken pipe would make the test false and skip the pull.
lfs_files=$(git -C "$HERE" lfs ls-files)
if grep -q " - hd-textures/" <<<"$lfs_files"; then   # "-": not fetched yet
    git -C "$HERE" lfs install --local --skip-repo
    git -C "$HERE" lfs pull --include "hd-textures/**"
fi
"$HERE/scripts/setup.sh"
XBE="$XBE" "$HERE/scripts/regen.sh"
cmake -S "$HERE" -B "$HERE/build-linux" -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja -C "$HERE/build-linux"

echo
echo "Done. Play: build-linux/launcher (settings window), or tools/play.sh"
