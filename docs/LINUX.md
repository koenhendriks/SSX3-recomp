# Linux build

One command does all of it, from your rip folder or disc image (it checks the
dependencies and says what to install):

```bash
scripts/linux-setup.sh ~/SSX3        # or: scripts/linux-setup.sh ssx3.iso
```

By hand:

```bash
scripts/setup.sh && scripts/regen.sh      # as on Windows (XBE in disk/SSX3 or ../SSX3)
ln -s disk/SSX3 game                      # exe opens game/default.xbe from the cwd
scripts/linux-deps.sh                     # names what is missing and how to install it (CMake runs it too)
cmake -S . -B build-linux -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja -C build-linux && tools/play.sh       # keyboard = player 1, logs in play_std*.txt
build-linux/launcher                      # or: the settings window, then Play
```

`build-linux/launcher` (src/launcher/launcher_sdl.c, SDL2 + SDL2_ttf +
fontconfig; skipped by CMake when those are missing) is the Windows launcher's
counterpart (its full window: the Windows one's simple window, "Show advanced"
and the warning, 2026-12-26, are not in this one). It has the same settings, the same `launcher.ini` next to it, and
the same `RECOMP_*` hand-off. "Auto" resolution comes from the desktop the
launcher is on, "Auto" aspect ratio follows the game window, and
`RECOMP_USB_PADS` comes from the number of controllers. It has no frame rate row
(images between the game's frames need the Windows presenter's shared textures;
`RECOMP_FPS` is ignored) and no 5.1 row (XAudio2). Resolution, anti-aliasing and
draw distance on their defaults ("Auto") count as chosen by nobody, so automatic
quality (`src/auto_quality.c`) may lower them on a slow PC; to have exactly 4x or
1.5x there, set `RECOMP_AUTO_QUALITY=0` or use the F1 menu. In game, F11 or
Alt+Enter toggles borderless fullscreen. The folder picker is zenity
or kdialog, and you can also type the path. The game starts in the launcher's
folder, or its parent when `hd-textures/` is there (`build-linux/` in this
tree). Without a terminal, its output goes to `logs/` beside the game folder
(the last 20 sessions).

Ctrl+C, `kill`, a logout and Steam's Stop end the game like closing its window:
the log is complete and has the session's summary. A crash or an abort (`malloc():
...`) leaves a `[CRASH]` report with the call stack in the log.

Dependencies: `scripts/linux-deps.sh` compiles against each library, so it also finds
packages whose headers are missing. **SteamOS** is such a system: its image lists gcc,
glibc and the libraries as installed but leaves out their headers, so `pacman --needed`
skips them; the script prints the command without `--needed`, with the steps around it
(read-only system off and on again; an update of SteamOS removes the packages again).

Tested on
aarch64 (Asahi) with GCC 16, on x86-64 (Arch, GCC, NVIDIA RTX 4080 SUPER; Ubuntu 26.04,
GCC 15 and Clang 21, llvmpipe),
and on x86-64 Fedora 44 (KDE Plasma, Wayland, GCC 16, AMD RX 6800 XT on
RADV), where boot, menus, races, Conquer the Mountain and audio work.

Fedora 44 ships SDL2 as `sdl2-compat` on top of SDL3, and the game runs on it
as is. Everything for the game and the launcher:

```bash
sudo dnf install gcc gcc-c++ cmake ninja-build git git-lfs python3 sdl2-compat-devel \
    SDL2_ttf-devel fontconfig-devel libepoxy-devel openssl-devel \
    vulkan-headers vulkan-loader-devel glslc
```

The HD texture pack (`hd-textures/`) is stored with Git LFS. Without git-lfs a clone holds 131-byte pointer
files there, and every HD texture fails with `not a DX10 DDS` in the log. After installing it, in the clone:
`git lfs install --local --skip-repo && git lfs pull --include "hd-textures/**"` (`--skip-repo` leaves git hooks
alone).

Fedora's ffmpeg has no libx264, which `RECOMP_RECORD` uses.

## The AppImage: the download for players

```bash
scripts/regen.sh && scripts/regen-ntsc.sh      # the generated code of both discs
tools/portable/package_appimage.sh             # dist/SSX3-recomp-x86_64.AppImage + its readme
```

One file (227 MB, the HD textures are 207 MB of it) with the launcher, both game programs and the HD pack, and no game files:
`check_package.sh` unpacks the finished image and stops when a file is not on its list or equals a file of the
rip. It runs on any x86-64 Linux with glibc 2.31 or newer and a Vulkan 1.3 loader and driver. The programs are
compiled in Valve's Steam Runtime 3 "sniper" SDK (podman), and everything fetched (the SDK, SDL2, SDL2_ttf,
appimagetool, the AppImage runtime) is pinned by checksum in `tools/portable/pins.sh`. `--pal-only` leaves the
NTSC-U program out.

- Only SDL2 and SDL2_ttf are bundled (`usr/lib`, found by RPATH). SDL is built from source, not taken from the SDK:
  that one is sdl2-compat over an SDL3 that links every X11, Wayland and sound library, so a machine without libXss
  could not start it. glibc, the Vulkan loader, fontconfig and the display and sound stack are the machine's own.
- The image is read-only. `AppRun` sets `SSX3_DATA_DIR` (`~/.local/share/ssx3-recomp`), and the launcher keeps
  `launcher.ini`, `keys.ini`, `mods/`, `logs/`, `saves/` and `system/` there: the last two through `RECOMP_SAVE_DIR`
  and `RECOMP_SYSTEM_DIR`, unless one of those is set. The first start copies the saves of a source build
  (`~/.local/share/xboxrecomp`), else those in the game folder; if that copy fails it plays on the old place.
- Without a game folder chosen, a `game/` folder, a `default.xbe` or an `.iso` beside the AppImage is used, so
  `--play` works at the first start with only a controller. If there is none, `--play` opens the launcher.
- In Steam's gaming mode the game takes the whole screen (`gaming_mode()`).

Checked (2026-12-27, llvmpipe, Xvfb) in clean containers of Arch, Ubuntu 22.04 and Fedora 45 with the rip read-only:
the launcher, a race on both discs and from an `.iso`, a save written and read again at the next start, through FUSE
and with `--appimage-extract-and-run`. Not yet on a real GPU, a Steam Deck, or in gamescope.

`docs/PLAYER-README-LINUX.txt` is the readme for players, with the steps for Steam and the Steam Deck.

## One folder for another Linux machine

For your own machines: the same programs with your game files, saves and mods in one folder.

```bash
tools/portable/build_portable.sh               # -> build-portable/; --ntsc adds the NTSC-U program
tools/portable/make_bundle.sh ~/Games/SSX3
```

The folder has `Play SSX 3.sh` (`launcher --play`: the saved settings, straight into the game, no window; add it
to Steam as a non-Steam game), `SSX 3 Settings.sh` (the launcher), `install-shortcuts.sh` (app-menu entries),
and `bin/ lib/ game/ hd-textures/ mods/`. The folder holds your game files: keep it to yourself.

Checked (2026-10-25): headless races in plain Ubuntu 24.04 (llvmpipe, Vulkan 1.4, loader 1.3.275) and 22.04
(llvmpipe, Vulkan 1.3) containers, and on Fedora 44 with RADV. The game fetches `vkCmdPushDescriptorSet` from the
device, because loaders before 1.4 do not export it (the game stopped at its first draw with `undefined symbol`),
and uses `VK_KHR_push_descriptor` on a Vulkan 1.3 driver.

## Status x86-64 (2026-10-20)

Boot -> menus -> race load -> briefing in ~15 s with `RECOMP_AUTONAV=race`, then
the race at a steady 60 FPS (p99 ~19 ms) on the Vulkan renderer. Three fresh
system dirs in a row booted to the frontend. Not yet checked by hand: playing
with the keyboard or a pad, audio by ear.

## Status (2026-10-14)

Boots through intro to the menus on aarch64 (Asahi, M2) with a window (SDL2,
`RECOMP_FB_WINDOW`, default in main.c). Not yet checked: playing, audio, input,
speed.

What makes it work on POSIX:

- `src/mmio_posix.c`: SIGSEGV handler decodes the host load/store for APU / OHCI
  registers (device callbacks, `xbox_OhciMmioAccess`) and steps over it.
  aarch64: LDP/STP, SIMD and exclusives are declined. x86-64: moves,
  movzx/movsx/movsxd, ALU/test/cmp with a register or an immediate, xchg,
  inc/dec, SSE movd/movq; string instructions are declined. A declined access
  shows up as a `[CRASH]` with its instruction bytes.
- AC'97 bus-master reset (RR bit) trap: page made read-only, writes emulated in
  `main.c` (`ac97_arm`).
- Hardware TSO (`PR_SET_MEM_MODEL`, Apple cores) for the guest's x86 ordering.
- Guest memory reserved at 0x100000000000 so the 0xFD000000+ apertures fit.
- Case-insensitive path resolution (`fix_path_case`). Partition images like on
  Windows: `Partition0.img` with the table and sparse `Partition1-5.img` in the
  system dir (`RECOMP_SYSTEM_DIR`, else a folder `portable` that you made beside
  the program or beside its `bin/`, else `~/.local/share/xboxrecomp`; the saves
  are in it too, README "Where your saves are"). The bare
  device name opens the image, which XAPI formats as the cache drive at boot.
  With a trailing separator it opens the rules-table directory (the E: mount).
  Without the images the cache format failed (partition length 0) and the title
  quit to the dashboard at boot.
- `video/fb_present_sdl.c`: framebuffer window, BMP dump, `RECOMP_SNAP_TRIGGER`.
- Thread dump (`RECOMP_THREAD_DUMP_SECS`, SIGUSR2) and `RECOMP_PEEK_EVERY_MS`.

## Not ported

- `RECOMP_WATCH` (hardware watchpoints), Toolhelp-based dumps.
- Frame rates above 60 and 5.1 audio (see above).
- Audio: SDL2 audio queue behind the `xa2_*` interface (apu_xaudio2.c), not checked by ear.
- SEH (`RtlUnwind`, `RaiseException`) is a shim in `win32_compat.c`.
