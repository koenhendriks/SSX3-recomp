# Work loop (issues and player reports after v1.1.0)

Started 2026-12-26. Order: Prio 1 completely, then Prio 2, then Prio 3. Each
item is worked on by one subagent in its own workspace, then reviewed, merged
and tested together before a release. Player reports are private: only their
number and the finding are written here, never logs, names or paths.

When everything is done (Prio 1-3 finished, or what is left can no longer be worked on), all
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
| #12 | Linux does not build | in progress | agent p3-linux |
| #32 | Crash at launch | fixed earlier | both logs: v0.2.7, the PAL-only program, started on the NTSC-U disc; that disc has its own program since v1.0.0. The third report (missing Vulkan function) was fixed in v0.2.10, confirmed by that player |
| #34 | Keep everything in the launcher's folder | merged | opt-in: a folder named `portable` beside the program holds saves, emulated disk and logs; the first start copies the saves over, once. Not the default: a player who unzips each version into a new folder would see older saves again. "Project Avalanche" is another project's folder (a port of SSX 2012). Not tested: the changed Open logs button, the NTSC-U program |
| #37 | Linux AppImage | in progress | agent p3-appimage |
| #38 | Offer to join forces | for the owner | a question, not a bug: only the owner can answer it |
| #39 | Options do not load at start | in progress | agent p3-options |
| #44 | Build fails at GetModuleFileNameA | in progress | agent p3-linux |
| #46 | Steam Deck | in progress | agent p3-appimage |

## Needs a real Linux machine

Nothing yet.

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
