#!/usr/bin/env bash
# The renderer's shaders as SPIR-V in OUT (default work/portable/spv), made on
# this machine because the Steam Runtime SDK has no glslc (glslc-prebuilt takes
# them from there). Needs glslc and the Vulkan headers.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT=${1:-$HERE/work/portable/spv}
B="$HERE/work/portable/build-spv"
mkdir -p "$B"
cmake -S "$HERE/src/vk" -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Release > "$B/cmake.log" || { cat "$B/cmake.log" >&2; exit 1; }
ninja -C "$B" vkr > "$B/ninja.log" || { cat "$B/ninja.log" >&2; exit 1; }
rm -rf "$OUT" && mkdir -p "$OUT"
cp "$B"/vkr_gen/*.spv "$OUT/"
echo "$(ls "$OUT"/*.spv | wc -l) shaders in $OUT"
