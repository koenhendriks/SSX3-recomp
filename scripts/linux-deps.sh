#!/usr/bin/env bash
# Is everything there to build on Linux? Lists all that is missing at once and the
# command that installs it; exit 1 then. Never runs sudo itself.
#
#   scripts/linux-deps.sh           # for scripts/linux-setup.sh: all it needs
#   scripts/linux-deps.sh build     # only what CMake needs (CMakeLists.txt runs this)
#
# A library counts when a program including its header compiles and links: SteamOS
# lists its packages as installed but leaves out their headers.
set -uo pipefail

CC="${CC:-cc}"
missing=()
have() { command -v "$1" >/dev/null 2>&1; }
builds() {      # <header> [<flags>...]
    local h=$1; shift
    printf '#include <%s>\nint main(int argc, char **argv) { (void)argc; (void)argv; return 0; }\n' "$h" \
        | "$CC" -x c - -o /dev/null "$@" >/dev/null 2>&1
}

tools=(glslc pkg-config)
[ "${1:-}" = build ] || tools+=(git git-lfs python3 cmake ninja)
for c in "${tools[@]}"; do have "$c" || missing+=("$c"); done
# scripts/setup.sh: without pip for a venv (Debian's python3-venv) it downloads with curl
if [ "${1:-}" != build ] && have python3 && ! python3 -c 'import ensurepip' 2>/dev/null && ! have curl; then
    missing+=(curl)
fi

if ! have "$CC"; then
    missing+=("a C compiler (gcc or clang)" "maybe libraries (not checked without a compiler)")
elif ! builds stdio.h -lm; then
    missing+=("the C library's headers")
elif have pkg-config; then
    while read -r pc header; do
        # shellcheck disable=SC2046
        pkg-config --exists "$pc" && builds "$header" $(pkg-config --cflags --libs "$pc") && continue
        case $pc in
            SDL2_ttf|fontconfig) [ "${1:-}" = build ] || echo "note: $pc not found: the game builds, the launcher (settings window) is skipped" >&2; launcher_note=1 ;;
            *) missing+=("$pc (headers)") ;;
        esac
    done <<LIBS
sdl2 SDL.h
epoxy epoxy/gl.h
openssl openssl/sha.h
vulkan vulkan/vulkan.h
SDL2_ttf SDL_ttf.h
fontconfig fontconfig/fontconfig.h
LIBS
fi

[ ${#missing[@]} -gt 0 ] || [ -n "${launcher_note:-}" ] || exit 0
[ ${#missing[@]} -gt 0 ] || [ "${1:-}" != build ] || exit 0

if [ ${#missing[@]} -gt 0 ]; then
    printf -v list '%s, ' "${missing[@]}"
    echo "missing: ${list%, }" >&2
fi
echo "Install with:" >&2
id=$(. /etc/os-release 2>/dev/null && echo "${ID:-} ${ID_LIKE:-}")
case " $id " in
    *" steamos "*)
        # Without --needed: the packages are "installed", only their headers are missing.
        echo "  sudo steamos-readonly disable" >&2
        echo "  sudo pacman-key --init && sudo pacman-key --populate archlinux holo" >&2
        echo "  sudo pacman -Sy base-devel gcc glibc linux-api-headers pkgconf cmake ninja git git-lfs python sdl2 sdl2_ttf \\" >&2
        echo "      freetype2 harfbuzz glib2 fontconfig libepoxy libglvnd openssl vulkan-headers vulkan-icd-loader shaderc" >&2
        echo "  sudo steamos-readonly enable" >&2
        echo "  (a SteamOS update removes them again; the game you built keeps working)" >&2 ;;
    *" fedora "*|*" rhel "*)
        echo "  sudo dnf install gcc gcc-c++ cmake ninja-build pkgconf-pkg-config git git-lfs python3 sdl2-compat-devel \\" >&2
        echo "      SDL2_ttf-devel fontconfig-devel libepoxy-devel openssl-devel vulkan-headers vulkan-loader-devel glslc" >&2 ;;
    *" arch "*)
        echo "  sudo pacman -Syu --needed base-devel cmake ninja git git-lfs python sdl2 sdl2_ttf fontconfig \\" >&2
        echo "      libepoxy openssl vulkan-headers vulkan-icd-loader shaderc" >&2 ;;
    *" debian "*|*" ubuntu "*)
        echo "  sudo apt-get install build-essential cmake ninja-build git git-lfs python3 python3-venv pkg-config \\" >&2
        echo "      libsdl2-dev libsdl2-ttf-dev libfontconfig-dev libepoxy-dev libssl-dev libvulkan-dev glslc" >&2 ;;
    *)
        echo "  your package manager: a C toolchain, cmake, ninja, pkg-config, git, git-lfs, python3, SDL2, SDL2_ttf," >&2
        echo "  fontconfig, libepoxy, OpenSSL, the Vulkan headers and loader (all with headers), and glslc" >&2 ;;
esac
[ ${#missing[@]} -eq 0 ]
