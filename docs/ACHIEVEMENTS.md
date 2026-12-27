# Achievements

61 achievements for SSX 3 (1370 points), started 2026-12-27. The list players get is
[`achievements/ssx3-recomp.json`](../achievements/ssx3-recomp.json), in the format of
[Recomp Achievements](https://github.com/elripalda/RecompAchievements) (RecompLauncher's own system):
the game's code reports a named event, the list turns it into an achievement. Titles and
descriptions are our own.

**Not RetroAchievements.org:** the same library can sign players in there too, but only for a set that
site already has for the player's copy of the game. Not checked yet whether it has one for the Xbox version.

**Who sees what.** On 2026-12-27 RecompLauncher opens its achievement channel only for test accounts,
and only with a list its team has checked. So the game also keeps the unlocks itself and shows its
own pop-up when the launcher does not.

Rules: "In one event" means player 1, in a real event (not free ride, unless it says so). The
detectors only read the game's memory. Cheats and test tools (boost cheat, autopilot, money key, debug
menu, scripted input) give no achievements at all, also not later
from the save (owner, 2026-12-27). What a save had before
this version, and unlocks made easier by My Rules or a mod with other data, are marked casual. *story* counts for Beaten, *win* finishes the game; Mastered
needs all but the bonus ones.

States: todo / working / seen (fired in a real run when it should, and not when it should not) /
set (fired when a test wrote the game's own counter or record, not yet from play) /
read (found in the code and the save, not seen firing) / dropped (why).

## The list

### First steps

| # | Achievement | How | Points | Event name | State |
|---|---|---|---|---|---|
| 1 | **First Tracks** (story) | Finish a race | 5 | `first_race` | seen |
| 2 | **On the Podium** (story) | Win a medal in Conquer the Mountain | 5 | `first_medal` | seen |
| 3 | **Top Step** | Win a gold medal in Conquer the Mountain | 10 | `first_gold` | seen |
| 4 | **Better Than Gold** | Win a platinum medal in Conquer the Mountain | 25 | `first_platinum` | seen |
| 5 | **Boots Unbuckled** | Land an uber trick | 5 | `first_uber` | seen |
| 6 | **Rail Magic** | Pull off an uber grind | 10 | `first_ubergrind` | seen |
| 7 | **Hands Down** | Do a handplant | 5 | `first_handplant` | seen |
| 8 | **Spell It Out** | Fill in every letter of SUPER UBER in one event | 10 | `super_uber` | seen |

### Peak by peak

| # | Achievement | How | Points | Event name | State |
|---|---|---|---|---|---|
| 9 | **Happiness Is Speed** (story) | Win a medal in every race on Peak 1, plus its rival and peak challenge | 10 | `peak1_races` | set |
| 10 | **Happiness Is Style** (story) | Win a medal in every freestyle event on Peak 1, plus its rival and peak challenge | 10 | `peak1_freestyle` | set |
| 11 | **Going Up** (story) | Complete any goal of Peak 1 and earn the pass to Peak 2 | 10 | `peak2_pass` | set |
| 12 | **Ruthless Pace** (story) | Win a medal in every race on Peak 2, plus its rival and peak challenge | 25 | `peak2_races` | seen |
| 13 | **Ruthless Flair** (story) | Win a medal in every freestyle event on Peak 2, plus its rival and peak challenge | 25 | `peak2_freestyle` | set |
| 14 | **Thin Air** (story) | Complete any goal of Peak 2 and earn the pass to Peak 3 | 10 | `peak3_pass` | set |
| 15 | **Heir to the Throne** (story) | Win a medal in every race on Peak 3, plus its rival and peak challenge | 25 | `peak3_races` | set |
| 16 | **Court Jester** (story) | Win a medal in every freestyle event on Peak 3, plus its rival and peak challenge | 25 | `peak3_freestyle` | set |
| 17 | **Peak 1 Is Yours** | Complete both the Race and the Freestyle goal of Peak 1 | 25 | `peak1_done` | set |
| 18 | **Peak 2 Is Yours** | Complete both the Race and the Freestyle goal of Peak 2 | 25 | `peak2_done` | seen |
| 19 | **Peak 3 Is Yours** | Complete both the Race and the Freestyle goal of Peak 3 | 50 | `peak3_done` | set |
| 20 | **The Whole Mountain** (win) | Complete the Race and Freestyle goals of all three peaks with one rider | 50 | `all_peaks_done` | seen |

### Rivals and the long way down

| # | Achievement | How | Points | Event name | State |
|---|---|---|---|---|---|
| 21 | **Settled in the Backcountry** | Beat a rival who challenged you | 10 | `first_rival` | seen |
| 22 | **No One Left to Beat** | Win all 12 rival challenges with one rider | 50 | `all_rivals` | seen |
| 23 | **Summit to City** (win) | Win gold or better in the All Peak Race | 50 | `all_peak_race` | set |
| 24 | **One Long Combo** (win) | Win gold or better in the All Peak Jam | 50 | `all_peak_jam` | set |

### In one event

| # | Achievement | How | Points | Event name | State |
|---|---|---|---|---|---|
| 25 | **On a Roll** | Do a 10x combo in an event | 5 | `combo_10` | seen |
| 26 | **Keep It Going** | Do a 20x combo in an event | 10 | `combo_20` | set |
| 27 | **Crowd Pleaser** | Score 150,000 points in one event | 10 | `score_150k` | seen |
| 28 | **Headliner** | Score 500,000 points in one event | 25 | `score_500k` | read |
| 29 | **Seven Figures** | Score 1,000,000 points in one event | 50 | `score_1m` | read |
| 30 | **Showing Off** | Land 10 uber tricks in one event | 25 | `ubers_10` | seen |
| 31 | **Still Spelling** | Do 5 super ubers in one event | 25 | `super_ubers_5` | seen |
| 60 | **Spelling Bee** | Do 8 super ubers in one event | 25 | `super_ubers_8` | read |
| 61 | **Word Perfect** | Do 10 super ubers in one event | 50 | `super_ubers_10` | read |
| 32 | **Sparks Everywhere** | Do 5 uber grinds in one event | 25 | `ubergrinds_5` | seen |
| 58 | **Welding Licence** | Do 8 uber grinds in one event | 25 | `ubergrinds_8` | read |
| 59 | **Fireworks** | Do 10 uber grinds in one event | 50 | `ubergrinds_10` | read |
| 33 | **Upside Down Day** | Do 10 handplants in one event | 25 | `handplants_10` | set |
| 52 | **Hold That Pose** | Hold a handplant for 3 seconds | 5 | `handplant_3s` | read |
| 53 | **Arm Day** | Hold a handplant for 5 seconds | 10 | `handplant_5s` | read |
| 54 | **Ice Sculpture** | Hold a handplant for 8 seconds | 25 | `handplant_8s` | read |
| 55 | **Hang Time** | Stay in the air for 5 seconds | 10 | `air_5s` | seen |
| 34 | **Frequent Flyer** | Stay in the air for 8 seconds | 25 | `air_8s` | set |
| 56 | **Need a Boarding Pass** | Stay in the air for 9 seconds | 50 | `air_9s` | read |
| 51 | **First Stop** | Stay on a rail for 25 metres | 5 | `rail_25m` | seen |
| 35 | **Commuter Rail** | Stay on a rail for 120 metres | 10 | `rail_120m` | seen |
| 36 | **End of the Line** | Stay on a rail for 300 metres | 25 | `rail_300m` | set |
| 37 | **Excuse Me** | Knock down 3 riders in one race | 10 | `knockdowns_3` | seen |
| 57 | **Crowd Control** | Knock down 6 riders in one race | 10 | `knockdowns_6` | read |
| 38 | **Snowplow** | Knock down 10 riders in one race | 25 | `knockdowns_10` | set |
| 39 | **Not a Scratch** | Win a race without a single wipeout | 10 | `clean_win` | set |

### Around the mountain

| # | Achievement | How | Points | Event name | State |
|---|---|---|---|---|---|
| 40 | **Shiny Things** | Pick up a collectible snowflake | 5 | `first_collectible` | seen |
| 41 | **Snowflake Sweep** | Pick up every collectible on one peak with one rider | 25 | `peak_collectibles` | set |
| 42 | **Odd Jobs** | Complete a Big Challenge | 5 | `first_challenge` | seen |
| 43 | **Handy Person** | Complete 25 Big Challenges with one rider | 25 | `challenges_25` | set |
| 44 | **Retail Therapy** | Buy something in the lodge | 5 | `first_purchase` | seen |
| 45 | **Pay Day** | Complete the Earnings goal of any peak | 10 | `earnings_goal` | set |
| 46 | **Fully Tuned** | Raise every attribute of one rider to the maximum | 25 | `maxed_rider` | seen |
| 47 | **Full Roster** | Win medals in Conquer the Mountain with five different riders | 25 | `medals_5_riders` | seen |

### For the few (bonus: not needed for Mastered)

| # | Achievement | How | Points | Event name | State |
|---|---|---|---|---|---|
| 48 | **Golden Mountain** | Win gold or better in every event on all three peaks with one rider | 50 | `all_gold` | set |
| 49 | **Pure Platinum** | Win platinum in every event on all three peaks with one rider | 50 | `all_platinum` | set |
| 50 | **Never Touch Down** | Do a 100x combo in an event | 50 | `combo_100` | set |

## How it works

- `src/achievements.h` is the interface; `ach_medals.c`, `ach_tricks.c` and `ach_world.c` find out what
  the player did, once per step of the game's app loop, on its main thread.
- `src/achievements.c` keeps what was unlocked and passes it on. The game's thread only marks and queues;
  a thread of its own writes the file, shows the pop-ups (toolkit `xbox_FramebufferToast`, bottom of the
  picture) and makes every call to the library (`third_party/rl-achievements`, events only).
- The list is compiled in: `cmake/ach_list.cmake` turns the JSON into `ach_list.h` in the build folder,
  and stops the build when an event name or id is used twice or the points are not 5, 10, 25 or 50.
- The file: `ssx3-achievements.json` beside the `UDATA` folder in use (README "Where your saves are"),
  with a `.bak` of the version before. A damaged file is set aside as `.damaged-<time>` and what can be
  read in it is kept. `from_save` = a save had it, `casual` = why; earned again for real, an unlock loses
  both (no second pop-up).
- The F1 menu has "Achievements: 12 of 61" (the list) and "Achievement pop-ups" (also in the launchers and
  `recomplauncher.json`). Under RecompLauncher, when it shows its own, the game shows none.
- **Cheats** (`ssx3_AchCheat`): the boost cheat and the pilots block the event or free ride they were on in,
  until the next one is entered; a ride started from the debug menu, scripted input (`RECOMP_PAD_LIVE`,
  `_SCRIPT`, `_PRESS`, `RECOMP_AUTONAV`), `RECOMP_POKE` and `RECOMP_HF_TIMER_DIV` block the session. What was won
  meanwhile is also in the save, so the detectors mark it (`ssx3_AchMark`, under `marks` in the file) and
  leave it out until it is won without a cheat. That goes on with `RECOMP_ACHIEVEMENTS=0`.

| For tests | |
|---|---|
| `RECOMP_ACH_FILE=<path>` | another file; live.ps1 uses one per run directory, new at each start unless `-Env` names one |
| `RECOMP_ACH_ALLOW_CHEATS=1` | cheats count, but nothing is written or sent to RecompLauncher |
| `RECOMP_ACH_TEST_FIRE=a,b,earlier:c` | these events 5 s after the boot; only with `RECOMP_ACH_ALLOW_CHEATS=1` |
| `RECOMP_ACH_STATS=1` | what the work on the game's thread costs, every 600 steps (they come at 240 a second) |
| `RL_ACH_TEST=<list>` (and `RL_ACH_TEST_LOG`) | the library's own Test Mode |
| `ctest` (`tests/ach_test.c`) | the file, restarts, kills, damage, cheats |

Leaderboards are not used. Easy ones, from numbers the detectors or the game have anyway: race times and
best scores per event, and the highest combo.

## Log

- 2026-12-27: list written from the game's own goals (its four goals per peak, rivals, "bragging
  rights" feats, trophies), then checked against the Recomp Achievements docs. Loop started.
- 2026-12-27: four agents: the core (kept unlocks, pop-up, RecompLauncher), medals and peaks, tricks
  within an event, the mountain and the lodge.
- 2026-12-27: the owner wants cheats to give no achievements at all: blocked instead of casual.
- 2026-12-27: the core: library, file, pop-ups, F1 page, cheats blocked.
- 2026-12-27: medals and peaks (`ach_medals.c`). Descriptions follow the game's rules: only Conquer the
  Mountain stores medals; a peak's Race and Freestyle goals also need its rival and its peak challenge; the
  rider's record is per rider, so the totals are for one rider.
- 2026-12-27: tricks within an event (`ach_tricks.c`), from the totals the game keeps for its Event Stats.
- 2026-12-27: with `RECOMP_ACHIEVEMENTS=0` cheats are still marked, and `RECOMP_ACH_TEST_FIRE` only works
  in a run that keeps nothing.
- 2026-12-27: core, medals and tricks together, PAL and NTSC-U: a race each to the results screen
  (`first_uber`, `first_race`; a Single Event medal rightly gives nothing), slopestyle with and without cheats
  counted, no crash, about 0.7 us per step. Found and fixed: started through the PAL program, NTSC-U counted
  every session as a cheat.
- 2026-12-27: collectibles, Big Challenges, the lodge, earnings, attributes (`ach_world.c`; one hook that only
  looks, `sub_00168520`). Fair cash pays first: only a purchase that needed cash earned with a cheat is left
  out. After the money key nothing that rider buys counts. A collectible taken with a cheat does not come back.
- 2026-12-27: all four parts together: a race (PAL), slopestyle with (NTSC-U) and without (PAL) cheats counted,
  free ride on a full save, the packed Windows program on both discs through its launcher, the AppImage on both
  discs, unit tests: no crash. 60 FPS game speed as v1.6.0. On a visible screen 120.0 and 60.0 pictures a second (v1.6.0:
  119.9 and 60.0). Still open: RecompLauncher itself, two players, and the feats marked "set" from play.
- 2026-12-27: with a save loaded, the first dollar earned made what the save had count as "earned again" (first
  collectible, maxed rider, Earnings goal, challenges): `report` in `ach_world.c` named all of the record each time.
  Now only what is new since the last look. Tested with a made-up record and in free ride on a
  full save (PAL, NTSC-U): the old build says "earned again" at the first dollar, the new one does not; passing
  the Earnings goal still unlocks, a race too, and what is in the file stays.
- 2026-12-27: first session of a player under the real RecompLauncher (v1.7.0): connected; an uber, uber grind,
  super uber, handplant, Big Challenge and purchase each unlocked in free ride, no warnings in the log.
- 2026-12-27: all of the game's Career Highlights are in now (owner): 8 kinds of 3 levels (limits at 0x00301658, 24 are
  needed for 100%, sub_000539D0); 11 were not. Its texts also name 5/10/15 handplants and 10/15/20 ubers, which
  nothing in the game counts as a highlight.
  The new ones: every limit tried outside the game with a made-up record; `rail_25m` and `air_5s` fired by themselves in
  slopestyle (NTSC-U), a race (PAL) went as before.
- 2026-12-27: second session of a player (v1.7.0, two races of Conquer the Mountain): 3 knockdowns, 10x combo, 120 m of
  rail, 10 ubers, 5 super ubers, 5 uber grinds and the fifth rider's medal unlocked.
