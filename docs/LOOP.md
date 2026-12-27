# Work loop (issues and player reports after v1.1.0)

Started 2026-12-26. Order: Prio 1 completely, then Prio 2, then Prio 3. Each
item is worked on by one subagent in its own workspace, then reviewed, merged
and tested together before a release. Player reports are private: only their
number and the finding are written here, never logs, names or paths.

When everything is done (Prio 1-4 finished, or what is left can no longer be worked on), all
work is pushed and no agent runs: stop the loop and shut the PC down (owner, 2026-12-26).
Stopping early for the usage limit is not "done": no shutdown then.

States: todo / working / review / merged / released / blocked / not a bug.

## Prio 1: assigned issues (then a release)

| Issue | What | State | Notes |
|---|---|---|---|
| #47 | World and riders squeezed since v0.2.8 | released | the console's widescreen flag made the game widen its camera on top of ours (v0.2.9-v1.1.0, every wide shape). Checked: camera vs picture aspect in 25 window/setting combinations, Select Character before/after. Not checked: split screen, real fullscreen |
| #48 | Option: menus stretched to the full width | released | `RECOMP_MENU_STRETCH`, off by default, live in F1; riders in menus keep their proportions. Not tested: transport prompt, Buy Gear, results screens; Linux launcher not compiled |
| #51 | HUD jumping (points counter, "late spin", Super Uber bar) | released | each element's side now comes from the game's own layout table (src/hud_place.c) instead of a guess from its box. Jumps per ~85 s ride: slopestyle 116 -> 0, race 57 -> 0, big air 25 -> 0; also 0 on NTSC-U |
| PR #52 | merc1er: high FPS re-runs the captured frame instead of redrawing it | released | sound; 6 fixes on top, among them a crash that was already in v1.1.0 (HD textures off above 60 FPS). At 240: 60.1 game frames and 240.1 images a second (before: 59.3 / 228.7). Not tested: AMD/Intel, older drivers |

## Prio 2: player reports since v1.0.0 (then a release)

Four reports, all for v1.0.0.

| Report | Finding | State | Notes |
|---|---|---|---|
| #169066 | Flicker above 60 FPS | fixed in v1.1.0 | the terrain pairing fix, #50 |
| #169066 | Freezes of 2 s, 6.5 s and 2 s (start-up, entering a race, race start) on a fast PC; the player did not mention them | released | the first start of a new version compiled the big shaders on the drawing thread; now ahead of time on worker threads. Worst frame on an empty shader cache 517 -> 21 ms at 60, 2525 -> 25 ms at 240. Not tested on AMD/Intel or slow CPUs |
| #224344 | Flicker above 60 FPS | fixed in v1.1.0 | #50 |
| #201365 | Riders and course glitching at the race start, frame rate slowing to a crawl; laptop, GTX 1050 | released | settings nobody chose now fit the PC (resolution, MSAA, draw distance); a full graphics card falls back to system memory instead of white riders. The player's own cause is unproven: no usable log |
| (found) | Crash about 2 s after a start, or a pad and keyboard dead for the session, when the PC is busy at that moment | released | the game cancelled its 50 ms pad query while our answer was on its way; forced: 12 of 12 crashed before, 0 of 12 after. The crash report could hang the game too (6 of 16), now written by a second process |
| #209936 | Plays great, no remarks | not a bug | |
| (all) | Two of three logs were only the toolkit's small side log | released | every player start writes the session log to logs\ and a copy beside the program; no separate side log any more; the home folder is written as %USERPROFILE%. Not tested with the real RecompLauncher |

## Prio 3: the other open issues

| Issue | What | State | Notes |
|---|---|---|---|
| #12 | Linux does not build | released | confirmed: nothing had been compiled there since many changes, and 5 of 6 starts then crashed (guest memory not fully reserved). Builds and passes its tests in clean Debian, Arch, Fedora and Ubuntu 24.04 containers; scripts/linux-deps.sh names everything missing before compiling. Also fixed: invisible F1 menu, a use after free when resizing, crash reports |
| #32 | Crash at launch | fixed earlier | both logs: v0.2.7, the PAL-only program, started on the NTSC-U disc; that disc has its own program since v1.0.0. The third report (missing Vulkan function) was fixed in v0.2.10, confirmed by that player |
| #34 | Keep everything in the launcher's folder | released | opt-in: a folder named `portable` beside the program holds saves, emulated disk and logs; the first start copies the saves over, once. Not the default: a player who unzips each version into a new folder would see older saves again. "Project Avalanche" is another project's folder (a port of SSX 2012). Not tested: the changed Open logs button, the NTSC-U program |
| #37 | Linux AppImage | released | one 227 MB file with launcher, both programs and the HD textures; its contents are checked against the rip. Starts on Arch, Ubuntu 22.04 and Fedora. Not run on a real graphics card |
| #38 | Offer to join forces | for the owner | a question, not a bug: only the owner can answer it |
| #39 | Options do not load at start | released | confirmed. The game's own routine for it was in the program but never called; the hard disk check now runs it: options, volumes and all high scores are there on the first menu, both discs. `RECOMP_LOAD_OPTIONS=0` = off. If the newest options save is damaged an older one is not tried. Not tested: options saves made on an NTSC-U disc |
| #44 | Build fails at GetModuleFileNameA | released | confirmed and fixed with #12; gcc 15 and clang 21 |
| #46 | Steam Deck | released, open for a test on a Deck | the AppImage with `--play`, and RecompLauncher on Linux (Prio 4). The hang at "starting up" was our own bug, on Windows too: the game's frame timer could lose its signal when the PC was busy at that moment. Under Wine, four starts at once: 36 of 36 hung before, 0 of 44 after |

## Prio 4: RecompLauncher (owner, 2026-12-27)

| What | State | Notes |
|---|---|---|
| RecompLauncher on Linux | released | its catalog offered our Linux file since v1.4.0, but recomplauncher.json named the Windows program only. Now it is in the AppImage and names it. Tested with the real RecompLauncher 0.95 Beta 3 here, offline: adding the AppImage, its own check of the file (no errors), Easy Setup with a full PAL image, an NTSC-U image and a PAL folder, Play to the race briefing, settings from its page, Big Picture mode, a wrong disc's message. Everything written is in `recompdata` |
| Straight into the game | released | no launcher in between; the settings the game gets are the same as from launcher.exe's normal Play (compared on Windows). A disc image can be picked on Windows too: RecompLauncher unpacks it |
| Not tested | | the real RecompLauncher on Windows (its start was imitated), its Flatpak, a download from its catalog, a Steam Deck |

## Needs a real Linux machine

This Ubuntu has software graphics, no controllers and no audible sound. To check on a Linux PC
and a Steam Deck:

From source:
1. SteamOS: `scripts/linux-deps.sh`, run the commands it prints, then
   `scripts/linux-setup.sh <rip folder or .iso>`. It should finish without help.
2. `build-linux/launcher`, Play, F3 in a race: a steady 60? Does the log's `[SETTINGS] automatic`
   line suit the graphics card? AMD, NVIDIA and Intel.
3. Controller: Back+Start opens the menu, d-pad and A/B work in it, rumble, unplug and replug.
4. Sound by ear: music, effects, crackle.
5. A Wayland desktop and gamescope: F11, resizing, focus; Steam's Stop leaves a "session ended" line.
6. Start it about 20 times. An old abort (`malloc(): unaligned tcache chunk`, ~3 in 35 on an Apple
   Mac with Asahi) did not come back in 40 starts here, but its cause was never found: if it stops
   by itself, keep the newest `logs/ssx3_*.log`.

The AppImage (`dist/SSX3-recomp-x86_64.AppImage`):
1. Desktop mode: start it, choose the game files with both buttons, Play.
2. Add it to Steam with the launch option `--play`; gaming mode: does it fill 1280x800, is it sharp?
3. Controller only: menus, a race, the Back+Start menu, quit through Steam.
4. Suspend and resume, frame rate; save, restart, load.
5. `--play` with no game chosen yet: can the launcher be used by trackpad or touch?
6. #46: ask for the Proton version and a log.
7. RecompLauncher: install SSX3-recomp from its catalog, pick the disc, Play, also from Big Picture mode.

Frame rates above 60 and 5.1 sound do not exist on Linux: they use Direct3D and XAudio2.

## Log

- 2026-12-26: loop started; three workspaces made; Prio 1 handed to three agents.
- 2026-12-26: the owner added open PR #52 to Prio 1; fourth agent.
- 2026-12-26: frame rates are only measured on a quiet PC (owner's rule): agents run one
  game window each, and measurements go through a lock that waits for all other runs and
  builds and holds new ones back. Numbers taken before that are discarded.
- 2026-12-26: #47 fixed and merged locally.
- 2026-12-26: PR #52 reviewed, fixed and merged locally. Left alone: five older Vulkan
  validation messages (missing TRANSFER_SRC on the upload buffers, overlapping push-constant
  ranges, ...), the same with and without the PR.
- 2026-12-26: #48 merged locally.
- 2026-12-26: #51 merged locally, with a fix for the tinted band in widescreen split screen.
  Test rides from now on: races and freestyle on the AI rider, no super pipe (owner).
- 2026-12-26: Prio 1 complete, tested together on both discs (HUD jumps 0; 60/120/240 FPS held
  on a quiet PC: 60.0 / 119.8 / 240.1 images a second; HD textures toggled at 240 without a
  crash). Released as v1.2.0.
- 2026-12-27: log fix merged locally.
- 2026-12-27: freeze fix merged locally. Seen, not looked into: 240 with "legacy" pacing shows
  180 images a second (also before).
- 2026-12-27: weak-PC defaults and the start-up crash merged locally; all of Prio 2 in main.
- 2026-12-27: Prio 2 complete, tested together on both discs, released as v1.3.0. The monitors
  slept during the last frame rate runs (v1.2.0 showed the same 4-5 images a second then), so
  120 and 240 were checked by what the renderer produced (60 + 180 images a second), not on a
  screen: worth one look on an awake one.
- 2026-12-27: Prio 3 started with four agents. Installed in this Ubuntu for it: the documented
  Linux build packages, clang, podman, xvfb, vulkan-tools, zenity. It has software Vulkan only:
  Linux runs prove behaviour here, not speed.
- 2026-12-27: #34 merged locally. Found with it: since v0.2.9 new saves go to the AppData
  folder, not the game folder as both readmes said; corrected.
- 2026-12-27: #12 and #44 merged locally, toolkit patch updated. The guest stack now stays in
  Windows crash logs too.
- 2026-12-27: #39 merged locally.
- 2026-12-27: #34, #37, #39, #44 and #12 tested together on both discs and released as v1.4.0,
  for the first time with a Linux file. A crash inside the crash report no longer repeats.
  Still open: #46 (the hang under Wine) and #38 (for the owner).
- 2026-12-27: the start-up hang (#46) fixed and merged; the owner added Prio 4, RecompLauncher
  on Linux and straight into the game. Tested together on both discs and released as v1.5.0.
  This time the monitors were awake: 60.0 / 120.0 / 240.1 images a second on the screen (PAL),
  119.7 at 120 (NTSC-U), no sound underruns.
