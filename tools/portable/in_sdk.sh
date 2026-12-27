#!/bin/bash
# Inside the Steam Runtime SDK container, started by build_portable.sh with
# work/portable as /w: SDL, the programs, and out/{bin,lib,licenses}.
#
# SDL2 is built here: the SDK's is sdl2-compat over an SDL3 that links every X11,
# Wayland and sound library, so one missing on the player's machine (libXss on
# many) would stop the program. SDL's own build looks for each at run time.
# Bundled: only what is not on every desktop. The rest (glibc, the Vulkan loader,
# fontconfig, the display and sound stack) must be the machine's own, because its
# graphics driver uses it too.
set -euo pipefail
export CC=gcc-14 CXX=g++-14
D=/w/deps
run() { "$@" > /w/step.log 2>&1 || { tail -60 /w/step.log >&2; exit 1; }; }

if [ ! -f $D/.done ]; then
    rm -rf $D /w/deps-src && mkdir -p $D /w/deps-src
    for t in SDL2 SDL2_ttf; do mkdir /w/deps-src/$t; tar -xzf /w/$t.tar.gz -C /w/deps-src/$t --strip-components=1; done
    run cmake -S /w/deps-src/SDL2 -B /w/deps-src/b-sdl -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=$D \
        -DCMAKE_INSTALL_LIBDIR=lib -DSDL_STATIC=OFF -DSDL_TEST=OFF -DSDL_RPATH=OFF
    cp /w/step.log /w/sdl-config.log
    run ninja -C /w/deps-src/b-sdl install
    run cmake -S /w/deps-src/SDL2_ttf -B /w/deps-src/b-ttf -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=$D \
        -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_PREFIX_PATH=$D -DSDL2TTF_VENDORED=ON -DSDL2TTF_HARFBUZZ=OFF -DSDL2TTF_SAMPLES=OFF
    run ninja -C /w/deps-src/b-ttf install
    touch $D/.done
fi

# An RPATH (not RUNPATH) of ../lib: also for libraries of libraries, and unlike
# LD_LIBRARY_PATH it does not reach what the launcher starts (zenity, xdg-open).
install -m 755 /w/glslc-prebuilt /usr/local/bin/glslc
export SPV_DIR=/w/spv
rm -rf /w/out && mkdir -p /w/out/bin /w/out/lib /w/out/licenses
for v in $VARIANTS; do
    b=/w/build-$v
    cmake -S /w/$v -B $b -G Ninja -DCMAKE_BUILD_TYPE=Release -DXBOXRECOMP_DIR=/w/xboxrecomp \
        -DSSX3_DEPS_CHECK=OFF -DCMAKE_PREFIX_PATH=$D -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON -DCMAKE_INSTALL_RPATH='$ORIGIN/../lib' \
        -DCMAKE_EXE_LINKER_FLAGS='-Wl,--disable-new-dtags -Wl,--as-needed' > $b.cmake.log || { cat $b.cmake.log; exit 1; }
    case $v in
        pal) ninja -C $b ssx3_recomp launcher
             cp $b/ssx3_recomp $b/launcher /w/out/bin/ ;;
        *)   ninja -C $b ssx3_recomp
             cp $b/ssx3_recomp /w/out/bin/ssx3_recomp_$v ;;
    esac
done

cd /w/out
# Every library a program asks for is either bundled or on this list.
objdump -p bin/* $D/lib/libSDL2-2.0.so.0 $D/lib/libSDL2_ttf-2.0.so.0 | awk '/NEEDED/{print $2}' | sort -u | while read -r so; do
    case $so in
        libc.so.6|libm.so.6|libpthread.so.0|libdl.so.2|librt.so.1|ld-linux*) ;;
        libvulkan.so.1|libfontconfig.so.1|libgcc_s.so.1) ;;
        libSDL2-2.0.so.0|libSDL2_ttf-2.0.so.0) cp -L $D/lib/$so lib/ ;;
        *) echo "in_sdk.sh: $so is needed: bundle it, or list it as the machine's own" >&2; exit 1 ;;
    esac
done
strip --strip-unneeded bin/* lib/*          # the crash reports use .dynsym (-rdynamic), which stays
cp /w/deps-src/SDL2/LICENSE.txt licenses/SDL2.txt
cp /w/deps-src/SDL2_ttf/LICENSE.txt licenses/SDL2_ttf.txt
cp /w/deps-src/SDL2_ttf/external/freetype/LICENSE.TXT licenses/FreeType.txt
cp /w/xboxrecomp/LICENSE licenses/xboxrecomp.txt
RL=/w/pal/third_party/rl-achievements
cp $RL/LICENSE licenses/RecompAchievements.txt
cp $RL/sdk/third_party/rcheevos/LICENSE licenses/rcheevos.txt
cp $RL/sdk/third_party/cjson/LICENSE licenses/cJSON.txt
[ -f /w/xboxrecomp/NOTICE ] && cp /w/xboxrecomp/NOTICE licenses/xboxrecomp-NOTICE.txt
ls -l bin lib
