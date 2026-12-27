/*
 * ach_medals.c - achievements: events, medals, peak goals and passes, rivals, the All Peak events
 * (achievements.h). Reads only.
 *
 * Nearly all of it is in the game's own career record, which is what its Peak Goals, Career
 * Highlights and Game Status screens read, and what is saved: one of 0xF88 bytes per rider from
 * 0x3469F0, indexed by profile slot * 10 + rider (the cash of ssx3_overrides.c player_cash_va is
 * its +0xAC4). Of it:
 *   +0xAD0  26 results of 8 bytes: +0 done, +1 the medal (signed: -1 none, 0 platinum, 1 gold,
 *           2 silver, 3 bronze), +4 the best time (races, seconds) or score. Written by
 *           sub_00058D50 / sub_00058CD0, cleared by sub_00059860. Which is which (sub_0004AD80):
 *           0-2 the peak challenges' races of Peaks 1-3 (Peak 3's is the All Peak Race), 3-5 their
 *           jams (5 the All Peak Jam), 6-11 the backcountry rival challenges (Peak 1 race, jam,
 *           Peak 2 ...), 12-16 the races, 17-19 slopestyle, 20-22 big air, 23-25 super pipe.
 *   +0xF28  milestones, one bit each (sub_000538A0 asks, sub_000540A0 gives; their texts are the
 *           table at 0x30E640): 11-13 the Freeride goal of Peaks 1-3, 14-16 the Earnings goal.
 * A peak's Race and Freestyle goals (sub_00053680, table 0x286160) are a medal in each of its
 * events AND its rival challenge and peak challenge won. The first of a peak's four goals gives the
 * pass to the next peak (sub_00052FE0). The passes' own bits (+0x278, 12 and 13, set = locked) are
 * not used: they can be open without any goal (the unlock cheat).
 * The game stores all this in Conquer the Mountain only: Single Event (0x367F91 = 1) and two
 * players (2) leave the record alone, and computer riders have none (sub_0004AB70 = 2).
 *
 * Not in the record, so taken from the results screen: any race finished, and a win without a
 * wipeout.
 *
 * CHEATS (ssx3_AchCheated): a medal won with one is in the save like any other, so it is marked
 * with what the rider had won fairly there before, and counts as that until it is won again without
 * a cheat. Marks are by the profile's name, the rider and the result. Cash earned or something found
 * in free ride with a cheat marks the rider's Earnings or Freeride goals not reached yet: they count
 * for a pass once ach_world.c says that they would have been reached without it (ssx3_AchGoalFair).
 */
#include "achievements.h"
#include "recomp/gen/recomp_types.h"
#include <stdio.h>
#include <string.h>

#define PROFILE_OF_P1   VA(0x00346400)      /* player 1's profile number (sub_0004AB70) */
#define PROFILES        VA(0x00345948)      /* 0x20 bytes each: +0 name, +0x0C -1 = none, +0x10 bit 0 = slot, +0x14 rider */
#define RECORDS         VA(0x003469F0)
#define RECORD_SIZE     0xF88u
#define RIDERS          10
#define RESULTS         26
#define WORLD_GOALS     0x1F800u            /* milestones 11-16 */
#define VT_RESULTS      VA(0x00298378)      /* the event results screen */

enum {
    A_FIRST_RACE, A_FIRST_MEDAL, A_FIRST_GOLD, A_FIRST_PLATINUM,
    A_PEAK1_RACES, A_PEAK2_RACES, A_PEAK3_RACES,
    A_PEAK1_FREESTYLE, A_PEAK2_FREESTYLE, A_PEAK3_FREESTYLE,
    A_PEAK2_PASS, A_PEAK3_PASS,
    A_PEAK1_DONE, A_PEAK2_DONE, A_PEAK3_DONE, A_ALL_PEAKS_DONE,
    A_FIRST_RIVAL, A_ALL_RIVALS, A_ALL_PEAK_RACE, A_ALL_PEAK_JAM,
    A_ALL_GOLD, A_ALL_PLATINUM, A_MEDALS_5_RIDERS, A_COUNT
};
static const char *const k_name[A_COUNT] = {
    "first_race", "first_medal", "first_gold", "first_platinum",
    "peak1_races", "peak2_races", "peak3_races",
    "peak1_freestyle", "peak2_freestyle", "peak3_freestyle",
    "peak2_pass", "peak3_pass",
    "peak1_done", "peak2_done", "peak3_done", "all_peaks_done",
    "first_rival", "all_rivals", "all_peak_race", "all_peak_jam",
    "all_gold", "all_platinum", "medals_5_riders",
};
#define BIT(a) (1u << (a))

/* The results that make a peak's Race and Freestyle goal. */
static const uint32_t k_race_goal[3] = {
    BIT(12) | BIT(13) | BIT(6) | BIT(0), BIT(14) | BIT(15) | BIT(8) | BIT(1), BIT(16) | BIT(10) | BIT(2)
};
static const uint32_t k_freestyle_goal[3] = {
    BIT(17) | BIT(20) | BIT(23) | BIT(7) | BIT(3), BIT(18) | BIT(21) | BIT(24) | BIT(9) | BIT(4),
    BIT(19) | BIT(22) | BIT(25) | BIT(11) | BIT(5)
};
#define ALL_RIVALS  0x00000FFFu             /* 0-11: the Game Status page's "Rival Challenges: 12 / 12" */
#define ALL_EVENTS  0x03FFF000u             /* 12-25: its "Gold Medals: 14 / 14" */
#define ALL_RACES   (0x1Fu << 12 | BIT(0) | BIT(1) | BIT(2) | BIT(6) | BIT(8) | BIT(10))

extern int ssx3_InGameNow(void);                    /* game_state.c */
extern volatile uint32_t g_ssx3_ui_screen_vt;       /* ssx3_overrides.c: the active screen */

#define UNMARKED 9
/* Per rider, of the profile in use: as last seen, and the marks. */
static struct {
    int8_t medal[RESULTS];
    int8_t fair[RESULTS];                           /* UNMARKED, or the best medal won without a cheat */
    uint32_t timed, goals, earned, found;           /* results with a time; WORLD_GOALS; career total; see found_of */
    uint32_t cheat_timed, cheat_goals;
    uint32_t has;                                   /* rider_has when last told */
} s_r[RIDERS];
static uint32_t s_profile;                          /* hash of its name, for the marks' keys */

static int better(int medal, int than)
{
    return medal >= 0 && (than < 0 || medal < than);
}

static uint32_t record_of(uint32_t slot, int rider)
{
    return RECORDS + (slot * RIDERS + (uint32_t)rider) * RECORD_SIZE;
}

static int medal_of(uint32_t rec, int i)
{
    rec += 0xAD0 + (uint32_t)i * 8;
    return MEM8(rec) ? (int8_t)MEM8(rec + 1) : -1;
}

static uint32_t timed_of(uint32_t rec)
{
    uint32_t got = 0;
    int i;
    for (i = 0; i < RESULTS; i++)
        if ((ALL_RACES >> i & 1) && MEM32(rec + 0xAD0 + (uint32_t)i * 8 + 4))
            got |= BIT(i);
    return got;
}

/* What the Freeride goal is made of, as ach_world.c reads it: the collectibles (+4, how many in each
 * of 22 areas, 12 bytes apart) and the Big Challenges completed (+0x118, 88 of them, bit 3). The
 * Earnings goal is of +0xAC8, all the cash ever earned. */
static uint32_t found_of(uint32_t rec)
{
    uint32_t n = 0, i;
    for (i = 0; i < 22; i++)
        n += MEM32(rec + 4 + i * 12);
    for (i = 0; i < 88; i++)
        n += MEM32(rec + 0x118 + i * 4) >> 3 & 1;
    return n;
}

static const char *key(const char *kind, int rider, int item, int level)
{
    static char k[64];
    snprintf(k, sizeof k, "%s/%08X/%d/%d/%d", kind, s_profile, rider, item, level);
    return k;
}

static void set_fair(int r, int i, int fair)
{
    if (s_r[r].fair[i] == fair)
        return;
    if (s_r[r].fair[i] != UNMARKED)
        ssx3_AchUnmark(key("medal", r, i, s_r[r].fair[i]));
    if (fair != UNMARKED)
        ssx3_AchMark(key("medal", r, i, fair));
    s_r[r].fair[i] = (int8_t)fair;
}

static int fair_medal(int r, int i, int medal)
{
    int fair = s_r[r].fair[i];
    return fair != UNMARKED && better(medal, fair) ? fair : medal;
}

/* A thing that has or had a mark: to read it (renamed: to give it under the new name too). */
static int marked(const char *k, int renamed, int on)
{
    if (renamed && on)
        ssx3_AchMark(k);
    return renamed ? on : ssx3_AchMarked(k);
}

/* 1 when the save in use is another one than before: its marks are read. A save that only got
 * another name (nothing was loaded and every medal is the same) takes the marks along. */
static int profile_changed(uint32_t prof)
{
    static uint32_t last_slot = 2;
    static unsigned last_loads;
    uint32_t slot = MEM32(prof + 0x10) & 1, name = 2166136261u;
    unsigned loads = ssx3_AchSaveLoads();
    int i, r, f, medals = 0, renamed = slot == last_slot && loads == last_loads;
    for (i = 0; i < 12 && MEM8(prof + i); i++)
        name = (name ^ MEM8(prof + i)) * 16777619u;
    if (renamed && name == s_profile)
        return 0;
    for (r = 0; r < RIDERS; r++)
        for (i = 0; i < RESULTS; i++) {
            int m = medal_of(record_of(slot, r), i);
            medals += m >= 0;
            renamed &= m == s_r[r].medal[i];
        }
    renamed &= medals > 0;
    s_profile = name;
    last_slot = slot;
    last_loads = loads;
    for (r = 0; r < RIDERS; r++) {
        int8_t fair[RESULTS];
        uint32_t timed = 0, goals = 0;
        memset(fair, UNMARKED, sizeof fair);
        for (i = 0; i < RESULTS; i++) {
            for (f = -1; f <= 3; f++)
                if (marked(key("medal", r, i, f), renamed, s_r[r].fair[i] == f))
                    fair[i] = (int8_t)f;
            if (marked(key("race", r, i, 0), renamed, s_r[r].cheat_timed >> i & 1))
                timed |= BIT(i);
        }
        for (i = 11; i <= 16; i++)
            if (marked(key("goal", r, i, 0), renamed, s_r[r].cheat_goals >> i & 1))
                goals |= BIT(i);
        if (!renamed)
            s_r[r].has = 0;
        memcpy(s_r[r].fair, fair, sizeof fair);
        s_r[r].cheat_timed = timed;
        s_r[r].cheat_goals = goals;
    }
    return !renamed;
}

static void look(uint32_t slot)
{
    int r, i;
    for (r = 0; r < RIDERS; r++) {
        uint32_t rec = record_of(slot, r);
        for (i = 0; i < RESULTS; i++)
            s_r[r].medal[i] = (int8_t)medal_of(rec, i);
        s_r[r].timed = timed_of(rec);
        s_r[r].goals = MEM32(rec + 0xF28) & WORLD_GOALS;
        s_r[r].earned = MEM32(rec + 0xAC8);
        s_r[r].found = found_of(rec);
    }
}

/* Rider r was given this medal (0-3) just now for result i. */
static void medal_won(uint32_t slot, int r, int i, int medal)
{
    int before = s_r[r].medal[i], now = medal_of(record_of(slot, r), i), fair = fair_medal(r, i, before);
    s_r[r].medal[i] = (int8_t)now;
    if (ssx3_AchCheated()) {
        if (better(now, before))
            set_fair(r, i, fair);
        return;
    }
    if (better(medal, fair))
        fair = medal;
    set_fair(r, i, better(now, fair) ? fair : UNMARKED);
    /* said on every win: one that an older save had becomes a real one */
    if (i >= 12) {
        ssx3_AchEvent("first_medal");
        if (medal <= 1) ssx3_AchEvent("first_gold");
        if (medal == 0) ssx3_AchEvent("first_platinum");
    } else if (i >= 6)
        ssx3_AchEvent("first_rival");
    else if (i == 2 && medal <= 1)
        ssx3_AchEvent("all_peak_race");
    else if (i == 5 && medal <= 1)
        ssx3_AchEvent("all_peak_jam");
}

/* The result (0-25) that the event being played is, -1 none: sub_0004AD80 with the event
 * (0x346440, game_state.c k_events) and its mode (0x367F92: 4 / 5 a rival's race / jam, 6-8 and
 * 9-11 the peak challenges). */
static int result_index(void)
{
    uint32_t event = MEM32(VA(0x00346440));
    int mode = (int8_t)MEM8(VA(0x00367F92));
    if (mode >= 6 && mode <= 11)
        return mode - 6;
    if (event < 14)
        return 12 + (int)event;
    if (event <= 16 && (mode == 4 || mode == 5))
        return 6 + (int)(event - 14) * 2 + (mode - 4);
    return -1;
}

/* What has changed in the game since the last look, for the rider being played. */
static void changes(uint32_t slot, int r)
{
    uint32_t rec = record_of(slot, r), t = timed_of(rec), taint = 0;
    int cheated = ssx3_AchCheated(), i;
    for (i = 0; i < RESULTS; i++) {
        int m = medal_of(rec, i);
        if (better(m, s_r[r].medal[i]))
            medal_won(slot, r, i, m);
        if ((t & ~s_r[r].timed) >> i & 1) {
            if (cheated) {
                ssx3_AchMark(key("race", r, i, 0));
                s_r[r].cheat_timed |= BIT(i);
            } else if (s_r[r].cheat_timed >> i & 1) {
                ssx3_AchUnmark(key("race", r, i, 0));
                s_r[r].cheat_timed &= ~BIT(i);
            }
        }
    }
    if (cheated && found_of(rec) != s_r[r].found)
        taint |= 7u << 11;
    if (cheated && MEM32(rec + 0xAC8) != s_r[r].earned)
        taint |= 7u << 14;
    taint &= ~(s_r[r].goals | s_r[r].cheat_goals);
    s_r[r].cheat_goals |= taint;
    for (i = 11; i <= 16; i++)
        if (taint >> i & 1)
            ssx3_AchMark(key("goal", r, i, 0));
    for (i = 11; i <= 16; i++)
        if ((s_r[r].cheat_goals & MEM32(rec + 0xF28)) >> i & 1 && ssx3_AchGoalFair((i - 11) % 3, (i - 11) / 3)) {
            ssx3_AchUnmark(key("goal", r, i, 0));
            s_r[r].cheat_goals &= ~BIT(i);
        }
}

/* What a rider has won fairly, as bits of the enum. */
static uint32_t rider_has(int r)
{
    uint32_t won = 0, gold = 0, platinum = 0, got = 0, goals = s_r[r].goals & ~s_r[r].cheat_goals;
    int i, p, done = 0;
    for (i = 0; i < RESULTS; i++) {
        int m = fair_medal(r, i, s_r[r].medal[i]);
        if (m >= 0) won |= BIT(i);
        if (m >= 0 && m <= 1) gold |= BIT(i);
        if (m == 0) platinum |= BIT(i);
    }
    if (s_r[r].timed & ~s_r[r].cheat_timed) got |= BIT(A_FIRST_RACE);
    if (won & ALL_EVENTS)                   got |= BIT(A_FIRST_MEDAL);
    if (gold & ALL_EVENTS)                  got |= BIT(A_FIRST_GOLD);
    if (platinum & ALL_EVENTS)              got |= BIT(A_FIRST_PLATINUM);
    if ((gold & ALL_EVENTS) == ALL_EVENTS)  got |= BIT(A_ALL_GOLD);
    if ((platinum & ALL_EVENTS) == ALL_EVENTS) got |= BIT(A_ALL_PLATINUM);
    if (won & 0xFC0u)                       got |= BIT(A_FIRST_RIVAL);
    if ((won & ALL_RIVALS) == ALL_RIVALS)   got |= BIT(A_ALL_RIVALS);
    if (gold & BIT(2))                      got |= BIT(A_ALL_PEAK_RACE);
    if (gold & BIT(5))                      got |= BIT(A_ALL_PEAK_JAM);
    for (p = 0; p < 3; p++) {
        int race = (won & k_race_goal[p]) == k_race_goal[p];
        int freestyle = (won & k_freestyle_goal[p]) == k_freestyle_goal[p];
        if (race)              got |= BIT(A_PEAK1_RACES + p);
        if (freestyle)         got |= BIT(A_PEAK1_FREESTYLE + p);
        if (race && freestyle) got |= BIT(A_PEAK1_DONE + p), done++;
        if (p < 2 && (race || freestyle || (goals >> (11 + p) & 1) || (goals >> (14 + p) & 1)))
            got |= BIT(A_PEAK2_PASS + p);
    }
    if (done == 3) got |= BIT(A_ALL_PEAKS_DONE);
    return got;
}

/* The results screen has just come up: kind, place and DNF as event_result_note reads them
 * (ssx3_overrides.c); player 1's rider is the first whose profile has a controller. */
static void result_shown(void)
{
    uint32_t mgr = MEM32(VA(0x00369534)), stats = MEM32(VA(0x003680FC)), prof, p;
    int kind = (int8_t)MEM8(VA(0x00367F90)), r;
    if (kind != 0 && kind != 5)                         /* 0 a race, 5 a rival's race */
        return;
    for (r = 0; r < 6; r++)
        if ((int32_t)MEM32(VA(0x00367FDC) + (MEM32(PROFILE_OF_P1 + r * 4) & 0x1F) * 32) > -1)
            break;
    if (r == 6 || MEM8(VA(0x003693FC) + r))             /* did not finish */
        return;
    ssx3_AchEvent("first_race");
    if (MEM32(VA(0x00369458) + r * 4) != 0 || MEM8(VA(0x00367F91)) == 2)
        return;
    /* A race of Conquer the Mountain has three rounds: only the final is "won". */
    if (kind == 0 && (mgr < 0x10000u || (p = MEM32(mgr + 0xC0)) < 0x10000u || MEM32(p) < 3))
        return;
    /* The event's counts, which the game copies when player 1 finishes (sub_00055B20) from the
     * rider's score object to [0x3680FC] + 0x14 + slot * 0xB0: +0x28 and +0x30 the falls
     * (sub_00034D70, called by every crash, sub_0002F620). */
    prof = PROFILES + MEM32(PROFILE_OF_P1) * 32u;
    if (stats < 0x10000u || MEM32(prof + 0x0C) == 0xFFFFFFFFu)
        return;
    stats += 0x14 + (MEM32(prof + 0x10) & 1) * 0xB0;
    if (!MEM32(stats + 0x28) && !MEM32(stats + 0x30))
        ssx3_AchEvent("clean_win");
}

void ssx3_AchMedalsFrame(void)
{
    static int s_ingame, s_wait, s_results, s_award = -1, s_riders;
    int ingame = ssx3_InGameNow(), was = s_ingame, results, award, r, i, riders = 0, live, new_award;
    uint32_t prof, slot, got = 0, p;

    results = ingame && g_ssx3_ui_screen_vt == VT_RESULTS;
    if (results && !s_results)
        result_shown();
    s_results = results;

    /* The medal the event just played gave: [0x3680B0] + 0xC, -1 from the event's start
     * (sub_00052F20) until the game gives one (sub_000544F0, Conquer the Mountain only). It also
     * shows a medal that is no better than the one in the record. */
    p = MEM32(VA(0x003680B0));
    award = p >= 0x10000u ? (int)MEM32(p + 0x0C) : -1;
    new_award = award != s_award && award >= 0 && award <= 3;
    s_award = award;

    /* The record: twice a second, and at once on a medal and on going into or out of the game. */
    if (ingame == was && !new_award && ++s_wait < 30)
        return;
    s_wait = 0;
    s_ingame = ingame;
    prof = PROFILES + MEM32(PROFILE_OF_P1) * 32u;
    if (MEM32(prof + 0x0C) == 0xFFFFFFFFu)              /* no profile */
        return;
    slot = MEM32(prof + 0x10) & 1;
    r = (int8_t)MEM8(prof + 0x14);
    /* Saves are loaded in the menus and progress is made in the game: what is new since the last
     * look, and that was in the game too, was won now. */
    live = !profile_changed(prof) && was && r >= 0 && r < RIDERS;
    if (live) {
        /* the record then has that medal or a better one */
        if (new_award && (i = result_index()) >= 0 && !better(award, medal_of(record_of(slot, r), i)))
            medal_won(slot, r, i, award);
        changes(slot, r);
    }
    look(slot);
    if (live && ssx3_AchCheated())                      /* nothing is said during a cheated event */
        return;
    for (r = 0; r < RIDERS; r++) {
        uint32_t has = rider_has(r);
        riders += has >> A_FIRST_MEDAL & 1;
        got |= has & ~s_r[r].has;
        s_r[r].has = has;
    }
    if (riders >= 5 && s_riders < 5)
        got |= BIT(A_MEDALS_5_RIDERS);
    s_riders = riders;
    for (r = 0; got; r++, got >>= 1)
        if (got & 1) {
            if (live)
                ssx3_AchEvent(k_name[r]);
            else
                ssx3_AchEventEarlier(k_name[r]);
        }
}
