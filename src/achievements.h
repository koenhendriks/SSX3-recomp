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
int  ssx3_AchHas(const char *name);             /* already unlocked: no need to look any more. 0 again
                                                 * at the next start for one that a save had or a cheat
                                                 * helped with: earned for real, it loses that mark */
void ssx3_AchCasual(const char *reason);        /* made easier: My Rules, a mod with other data */

/* How many times a rider's save was loaded so far. It goes up on the main thread, when the save
 * is in the game's memory: what the game says is won right after that, the save had. */
unsigned ssx3_AchSaveLoads(void);

/* Cheats give no achievements at all: ssx3_AchEvent does nothing while ssx3_AchCheated().
 * What a cheat brought is also in the player's save, where a later start finds it again, so the
 * detector marks each such thing (a key of its own, like "medal/<profile>/<rider>/<event>"),
 * leaves marked ones out, and unmarks one that is earned again without a cheat. */
void ssx3_AchCheat(const char *kind);           /* by the cheat, while it is on: "boost", "pilot"; for the
                                                 * whole session: "debug", "poke", "input", "speed"; and
                                                 * "money", once for each use of the money key */
int  ssx3_AchCheated(void);                     /* a cheat was on at any moment since this event or free
                                                 * ride was entered (until the next one is) */
unsigned ssx3_AchMoneyKeyUses(void);            /* goes up when the money key gives player 1's rider cash:
                                                 * then mark "money/<profile>/<rider>" */
void ssx3_AchMark(const char *key);             /* kept in the achievements file */
int  ssx3_AchMarked(const char *key);
void ssx3_AchUnmark(const char *key);

void ssx3_AchFrame(void);                       /* once per app step (sub_001AD870) */

/* one per detector file, called by ssx3_AchFrame */
void ssx3_AchMedalsFrame(void);                 /* events, medals, peaks, rivals */
void ssx3_AchTricksFrame(void);                 /* feats within one event */
void ssx3_AchWorldFrame(void);                  /* collectibles, challenges, lodge, riders */

/* ach_world.c: 1 = player 1's rider reached this goal of the peak (0-2) without cheats: goal 0 =
 * Freeride (collectibles and Big Challenges), 1 = Earnings. Main thread. */
int  ssx3_AchGoalFair(int peak, int goal);

/* for the program around it */
void ssx3_AchStart(void);                       /* main.c, once the save folder is known */
void ssx3_AchShutdown(void);                    /* the process ends: what waits is written and sent */
void ssx3_AchSaveLoaded(void);                  /* ssx3_overrides.c: a rider's save was loaded */

/* for the F1 menu, from any thread */
struct ssx3_ach_info {
    const char *title, *description;
    int points, have;
    char note[64];                              /* "2026-12-27", "2026-12-27, from an older save"... */
};
int  ssx3_AchOn(void);                          /* 0 = RECOMP_ACHIEVEMENTS=0 */
int  ssx3_AchCount(int *total, int *points, int *points_total);     /* how many are unlocked */
int  ssx3_AchInfo(int i, struct ssx3_ach_info *out);                /* 0 past the end of the list */
void ssx3_AchPopupsSet(int on);
int  ssx3_AchPopupsOn(void);

#endif
