# Achievements

50 achievements for SSX 3 (1105 points), started 2026-12-27. The list players get is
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
read (found in the code and the save, not seen firing) / dropped (why).

## The list

### First steps

| # | Achievement | How | Points | Event name | State |
|---|---|---|---|---|---|
| 1 | **First Tracks** (story) | Finish a race | 5 | `first_race` | working |
| 2 | **On the Podium** (story) | Win a medal in any event | 5 | `first_medal` | working |
| 3 | **Top Step** | Win a gold medal | 10 | `first_gold` | working |
| 4 | **Better Than Gold** | Win a platinum medal | 25 | `first_platinum` | working |
| 5 | **Boots Unbuckled** | Land an uber trick | 5 | `first_uber` | working |
| 6 | **Rail Magic** | Pull off an uber grind | 10 | `first_ubergrind` | working |
| 7 | **Hands Down** | Do a handplant | 5 | `first_handplant` | working |
| 8 | **Spell It Out** | Fill in every letter of SUPER UBER in one event | 10 | `super_uber` | working |

### Peak by peak

| # | Achievement | How | Points | Event name | State |
|---|---|---|---|---|---|
| 9 | **Happiness Is Speed** (story) | Win a medal in every race event on Peak 1 | 10 | `peak1_races` | working |
| 10 | **Happiness Is Style** (story) | Win a medal in every freestyle event on Peak 1 | 10 | `peak1_freestyle` | working |
| 11 | **Going Up** (story) | Earn the pass to Peak 2 | 10 | `peak2_pass` | working |
| 12 | **Ruthless Pace** (story) | Win a medal in every race event on Peak 2 | 25 | `peak2_races` | working |
| 13 | **Ruthless Flair** (story) | Win a medal in every freestyle event on Peak 2 | 25 | `peak2_freestyle` | working |
| 14 | **Thin Air** (story) | Earn the pass to Peak 3 | 10 | `peak3_pass` | working |
| 15 | **Heir to the Throne** (story) | Win a medal in every race event on Peak 3 | 25 | `peak3_races` | working |
| 16 | **Court Jester** (story) | Win a medal in every freestyle event on Peak 3 | 25 | `peak3_freestyle` | working |
| 17 | **Peak 1 Is Yours** | Complete both the Race and the Freestyle goal of Peak 1 | 25 | `peak1_done` | working |
| 18 | **Peak 2 Is Yours** | Complete both the Race and the Freestyle goal of Peak 2 | 25 | `peak2_done` | working |
| 19 | **Peak 3 Is Yours** | Complete both the Race and the Freestyle goal of Peak 3 | 50 | `peak3_done` | working |
| 20 | **The Whole Mountain** (win) | Complete the Race and Freestyle goals of all three peaks | 50 | `all_peaks_done` | working |

### Rivals and the long way down

| # | Achievement | How | Points | Event name | State |
|---|---|---|---|---|---|
| 21 | **Settled in the Backcountry** | Beat a rival who challenged you | 10 | `first_rival` | working |
| 22 | **No One Left to Beat** | Win every rival challenge on all three peaks | 50 | `all_rivals` | working |
| 23 | **Summit to City** (win) | Win the All Peak Race | 50 | `all_peak_race` | working |
| 24 | **One Long Combo** (win) | Win the All Peak Jam | 50 | `all_peak_jam` | working |

### In one event

| # | Achievement | How | Points | Event name | State |
|---|---|---|---|---|---|
| 25 | **On a Roll** | Do a 10x combo in an event | 5 | `combo_10` | working |
| 26 | **Keep It Going** | Do a 20x combo in an event | 10 | `combo_20` | working |
| 27 | **Crowd Pleaser** | Score 150,000 points in one event | 10 | `score_150k` | working |
| 28 | **Headliner** | Score 500,000 points in one event | 25 | `score_500k` | working |
| 29 | **Seven Figures** | Score 1,000,000 points in one event | 50 | `score_1m` | working |
| 30 | **Showing Off** | Land 10 uber tricks in one event | 25 | `ubers_10` | working |
| 31 | **Still Spelling** | Do 5 super ubers in one event | 25 | `super_ubers_5` | working |
| 32 | **Sparks Everywhere** | Do 5 uber grinds in one event | 25 | `ubergrinds_5` | working |
| 33 | **Upside Down Day** | Do 10 handplants in one event | 25 | `handplants_10` | working |
| 34 | **Frequent Flyer** | Stay in the air for 8 seconds | 25 | `air_8s` | working |
| 35 | **Commuter Rail** | Stay on a rail for 120 metres | 10 | `rail_120m` | working |
| 36 | **End of the Line** | Stay on a rail for 300 metres | 25 | `rail_300m` | working |
| 37 | **Excuse Me** | Knock down 3 riders in one race | 10 | `knockdowns_3` | working |
| 38 | **Snowplow** | Knock down 10 riders in one race | 25 | `knockdowns_10` | working |
| 39 | **Not a Scratch** | Win a race without a single wipeout | 10 | `clean_win` | working |

### Around the mountain

| # | Achievement | How | Points | Event name | State |
|---|---|---|---|---|---|
| 40 | **Shiny Things** | Pick up a collectible snowflake | 5 | `first_collectible` | working |
| 41 | **Snowflake Sweep** | Pick up every collectible on one peak | 25 | `peak_collectibles` | working |
| 42 | **Odd Jobs** | Complete a Big Challenge | 5 | `first_challenge` | working |
| 43 | **Handy Person** | Complete 25 Big Challenges | 25 | `challenges_25` | working |
| 44 | **Retail Therapy** | Buy something in the lodge | 5 | `first_purchase` | working |
| 45 | **Pay Day** | Complete the Earnings goal of any peak | 10 | `earnings_goal` | working |
| 46 | **Fully Tuned** | Raise every attribute of one rider to the maximum | 25 | `maxed_rider` | working |
| 47 | **Full Roster** | Win a medal with five different riders | 25 | `medals_5_riders` | working |

### For the few (bonus: not needed for Mastered)

| # | Achievement | How | Points | Event name | State |
|---|---|---|---|---|---|
| 48 | **Golden Mountain** | Win gold or better in every event on all three peaks | 50 | `all_gold` | working |
| 49 | **Pure Platinum** | Win platinum in every event on all three peaks | 50 | `all_platinum` | working |
| 50 | **Never Touch Down** | Do a 100x combo in an event | 50 | `combo_100` | working |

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
- The F1 menu has "Achievements: 12 of 50" (the list) and "Achievement pop-ups" (also in the launchers and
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
