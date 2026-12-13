#!/usr/bin/env bash
# The NTSC-U build's generated code, beside the PAL one: the same steps as
# scripts/regen.sh on the NTSC-U XBE, with every output under work/ntsc/
# (gen/ = the lifted C, decomp/, port/) and a private copy of the toolkit
# (tools.disasm writes its analysis into the toolkit's own folder: the PAL
# one must stay PAL for `regen.sh lift`, stackwalk.py, ...).
#
#   scripts/regen-ntsc.sh            # all steps (~2 min)
#   scripts/regen-ntsc.sh lift       # only the C lift (after adding an override)
#
# The XBE defaults to ../SSX3-ntsc/default.xbe; set XBE_NTSC=... otherwise.
# Then: scripts/sync-windows.sh --ntsc and C:\Code\Xbox\ssx3-recomp-ntsc\tools\build.bat
# (docs/PORTS.md, "The NTSC-U build of a release").
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SRC_TK="${TK:-$(dirname "$HERE")/xboxrecomp}"
NT="$HERE/work/ntsc"
XBE="${XBE_NTSC:-$(dirname "$HERE")/SSX3-ntsc/default.xbe}"
[ -f "$XBE" ] || { echo "no NTSC-U XBE at $XBE (set XBE_NTSC)" >&2; exit 1; }
mkdir -p "$NT/tk" "$NT/gen" "$NT/port"
# the toolkit as it is now (with the local patch), minus what regen does not need
rsync -a --delete --exclude .git --exclude .venv --exclude build --exclude 'tools/*/output' \
    "$SRC_TK/" "$NT/tk/"
TK="$NT/tk" PY="${PY:-$SRC_TK/.venv/bin/python}" XBE="$XBE" \
    GEN_DIR="$NT/gen" DECOMP_DIR="$NT/decomp" PORT_DIR="$NT/port" \
    "$HERE/scripts/regen.sh" "$@"
grep -q 'SSX3_BUILD_VARIANT' "$NT/gen/port_map.h" && grep 'SSX3_BUILD_NAME' "$NT/gen/port_map.h"
