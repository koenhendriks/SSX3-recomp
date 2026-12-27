/*
 * Achievements: the list is achievements/ssx3-recomp.json, the plan and each one's state are in
 * docs/ACHIEVEMENTS.md. The detectors (ach_medals.c, ach_tricks.c, ach_world.c) only read the
 * game's memory, on the game's main thread, and name what the player did; achievements.c does the
 * rest (kept unlocks, pop-up, RecompLauncher).
 */
#ifndef SSX3_ACHIEVEMENTS_H
#define SSX3_ACHIEVEMENTS_H

void ssx3_AchEvent(const char *name);           /* earned just now, by player 1; twice is harmless */
void ssx3_AchEventEarlier(const char *name);    /* a loaded save already had it */
int  ssx3_AchHas(const char *name);             /* already unlocked: no need to look any more */
void ssx3_AchCasual(const char *reason);        /* a cheat or test tool was used ("boost_cheat"...) */
int  ssx3_AchCheated(void);                     /* stub until ach-core's is merged */

void ssx3_AchFrame(void);                       /* once per app step (sub_001AD870) */

/* one per detector file, called by ssx3_AchFrame */
void ssx3_AchMedalsFrame(void);                 /* events, medals, peaks, rivals */
void ssx3_AchTricksFrame(void);                 /* feats within one event */
void ssx3_AchWorldFrame(void);                  /* collectibles, challenges, lodge, riders */

int  ssx3_AchWipeouts(void);                    /* ach_tricks.c: player 1's wipeouts in this event (after it: its last) */

#endif
