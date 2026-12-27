# Sourced by the scripts here: what a package is built with, by exact version and
# sha256 (checked against the digests GitHub publishes with each release, 2026-12-27),
# and fetch(), which downloads into PORTABLE_CACHE (default work/portable/dl) once.
SDK_IMAGE=${SDK_IMAGE:-registry.gitlab.steamos.cloud/steamrt/sniper/sdk@sha256:ee829e4437aa6470b1c094ce52b99f4723ac4b32ccd0c8e13e8750a9949d728c}
GH=https://github.com
SDL2_URL=$GH/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-2.32.10.tar.gz
SDL2_SHA=5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165
TTF_URL=$GH/libsdl-org/SDL_ttf/releases/download/release-2.24.0/SDL2_ttf-2.24.0.tar.gz
TTF_SHA=0b2bf1e7b6568adbdbc9bb924643f79d9dedafe061fa1ed687d1d9ac4e453bfd    # no digest published: Homebrew's
APPIMAGETOOL_URL=$GH/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage
APPIMAGETOOL_SHA=ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
RUNTIME_URL=$GH/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64
RUNTIME_SHA=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d

# fetch URL SHA256: the file's path on stdout
fetch() {
    local dir=${PORTABLE_CACHE:-$HERE/work/portable/dl} f
    f="$dir/$(basename "$1")"
    mkdir -p "$dir"
    [ -f "$f" ] || { curl -sSfL -o "$f.part" "$1" && mv "$f.part" "$f"; } || return 1
    echo "$2  $f" | sha256sum --quiet -c - >&2 || { echo "wrong checksum: $f (delete it to fetch it again)" >&2; return 1; }
    echo "$f"
}
