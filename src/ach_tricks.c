/*
 * ach_tricks.c - achievements: feats within one event (combos, scores, ubers,
 * rails, air, knockdowns) (achievements.h). Reads only.
 *
 * The game counts all of it itself. Every rider base has a trick object at
 * +0x760, and that a block of 0xAC bytes at +0xF4 with the event's totals:
 * cleared when an event starts or restarts (sub_000321F0), shown on Event
 * Stats (sub_000D9C40) and merged into the rider's career when the event ends
 * (sub_000553D0), which also hands out the "Career Highlights" (sub_00055380,
 * limits at 0x00301658, 8 kinds of 3: all of them are here). Found from the
 * strings of those screens.
 *
 * What the game means by them:
 *  - a trick is added on its landing (sub_00034E90); a wipeout or a reset
 *    throws the running one away (sub_00034D70, sub_00034C30), so nothing
 *    here needs a check of its own for that. An uber grind and a handplant
 *    are added as they start.
 *  - an uber grind is an uber too (sub_00035370 adds one to both).
 *  - a super uber is an uber done at uberLevel 6 or more, i.e. with "UBER"
 *    spelled out (sub_00032630).
 *  - a combo is added when it ends, with its multiplier (sub_000347E0).
 *  - air and a held handplant are in seconds and rail in centimetres,
 *    rounded to the nearest before they are compared: 7.5 s of air is the
 *    game's "8 seconds".
 *  - riding over the finish line ends the counting (sub_00023E90 adds the
 *    combo still running first).
 */
#include "achievements.h"
#include "log.h"
#include "recomp/gen/recomp_types.h"
#include <math.h>

extern uint32_t ssx3_RiderObj(int i);           /* game_state.c: rider base of slot i */
extern int ssx3_InGameMenuUp(void);             /* ssx3_overrides.c */
extern uint32_t xbox_TickCountMs(void);

/* the event's totals, from the start of the block */
enum {
    ST_HANDPLANTS  = 0x0C,
    ST_TRICKS      = 0x14,
    ST_UBERS       = 0x18,
    ST_SUPERUBERS  = 0x1C,
    ST_UBERGRINDS  = 0x20,
    ST_WIPEOUTS    = 0x28,
    ST_KNOCKDOWNS  = 0x2C,
    ST_AIR         = 0x50,                      /* float: the longest, s */
    ST_RAIL        = 0x58,                      /* float: the longest, cm */
    ST_HANDPLANT   = 0x5C,                      /* float: the longest, s */
    ST_COMBO       = 0x88,                      /* the best */
    ST_SCORE       = 0x9C                       /* what 0x00369408 gets at the finish */
};

/* where a feat counts */
enum { ANYWHERE = 1, EVENT, RACE, SCORED };

static const struct {
    const char *name;
    int off, limit, where;
} k_feats[] = {
    { "first_uber",      ST_UBERS,      1,       ANYWHERE },
    { "first_ubergrind", ST_UBERGRINDS, 1,       ANYWHERE },
    { "first_handplant", ST_HANDPLANTS, 1,       ANYWHERE },
    { "combo_10",        ST_COMBO,      10,      EVENT },
    { "combo_20",        ST_COMBO,      20,      EVENT },
    { "combo_100",       ST_COMBO,      100,     EVENT },
    { "score_150k",      ST_SCORE,      150000,  SCORED },
    { "score_500k",      ST_SCORE,      500000,  SCORED },
    { "score_1m",        ST_SCORE,      1000000, SCORED },
    { "ubers_10",        ST_UBERS,      10,      EVENT },
    { "super_ubers_5",   ST_SUPERUBERS, 5,       EVENT },
    { "ubergrinds_5",    ST_UBERGRINDS, 5,       EVENT },
    { "handplants_10",   ST_HANDPLANTS, 10,      EVENT },
    { "air_8s",          ST_AIR,        8,       EVENT },
    { "rail_120m",       ST_RAIL,       12000,   EVENT },
    { "rail_300m",       ST_RAIL,       30000,   EVENT },
    { "knockdowns_3",    ST_KNOCKDOWNS, 3,       RACE },
    { "knockdowns_10",   ST_KNOCKDOWNS, 10,      RACE },
    { "super_ubers_8",   ST_SUPERUBERS, 8,       EVENT },
    { "super_ubers_10",  ST_SUPERUBERS, 10,      EVENT },
    { "ubergrinds_8",    ST_UBERGRINDS, 8,       EVENT },
    { "ubergrinds_10",   ST_UBERGRINDS, 10,      EVENT },
    { "handplant_3s",    ST_HANDPLANT,  3,       EVENT },
    { "handplant_5s",    ST_HANDPLANT,  5,       EVENT },
    { "handplant_8s",    ST_HANDPLANT,  8,       EVENT },
    { "air_5s",          ST_AIR,        5,       EVENT },
    { "air_9s",          ST_AIR,        9,       EVENT },
    { "rail_25m",        ST_RAIL,       2500,    EVENT },
    { "knockdowns_6",    ST_KNOCKDOWNS, 6,       RACE }
};

#define NFEATS (int)(sizeof k_feats / sizeof k_feats[0])       /* at most 31: the bits of s_said */

static uint32_t s_rider;                        /* the rider being counted, 0 = nobody */
static uint32_t s_said;                         /* told in this event: a bit per feat, NFEATS = super_uber */
static uint32_t s_over;                         /* a rider past the finish, until a restart or "in game" is left */
static uint32_t s_menu_at;                      /* past the finish: last time a menu was up or totals were not zero */
static int s_over_kind, s_kind, s_rules_told;

static int guest_ok(uint32_t va)
{
    return va >= 0x10000u && (va < 0x04000000u || (va >= 0x80000000u && va < 0x84000000u));
}

static int stat(uint32_t st, int off)
{
    if (off == ST_AIR || off == ST_RAIL || off == ST_HANDPLANT) {
        float f = MEMF(st + off);
        return isfinite(f) && f > 0.0f && f < 1e7f ? (int)(f + 0.5f) : 0;   /* as sub_000553D0 */
    }
    return (int)MEM32(st + off);
}

/* Player 1's trick object while in game, else 0. A rider of class Player
 * (vtable 0x00282B08; a computer rider has 0x00282520) in slot 0, with the
 * human flag +0x844 set; the trick object points back at +0x1A4. Not while
 * a saved replay is watched (0x003680DC, set by sub_00054BA0; it stays 0 in
 * the replay on an event's results, which counting() keeps out). */
static uint32_t player_tricks(uint32_t *rider)
{
    uint32_t app = MEM32(VA(0x003A930C)), state, r, t;   /* the app's state: in game (game_state.c) */
    if (!guest_ok(app) || !guest_ok(state = MEM32(app + 4)) || MEM32(state) != VA(0x00299D7C)) {
        s_over = 0;
        return 0;
    }
    r = ssx3_RiderObj(0);
    if (!r || MEM8(VA(0x003680DC)) || MEM32(r) != VA(0x00282B08) || !MEM8(r + 0x844))
        return 0;
    t = MEM32(r + 0x760);
    if (!guest_ok(t) || MEM32(t + 0x1A4) != r)
        return 0;
    *rider = r;
    return t;
}

/* Is this rider's event being counted? It starts with every total at zero and
 * is over once the finish time +0x4D0 (-1 on the way) is set, with that last
 * frame still in. Behind the results the game then runs the course again from
 * the start (a replay: totals from zero, tricks added again), and puts the old
 * totals back after it: that must not count. All that time a menu is up, which
 * tells it from a Restart chosen there (same state, same rider: zero totals
 * and no menu for half a second, less than the countdown).
 * Totals that were not zero when the event (or free ride) began, or that hold
 * something done with a cheat when ssx3_AchCheated() has gone back to 0, count
 * for nothing until the game clears them. */
static int counting(uint32_t r, uint32_t st, int kind)
{
    static int cheated;
    int fresh = !MEM32(st + ST_TRICKS) && !MEM32(st + ST_UBERS) && !MEM32(st + ST_COMBO)
                && !MEM32(st + ST_HANDPLANTS) && !MEM32(st + ST_KNOCKDOWNS) && !MEM32(st + ST_WIPEOUTS);
    int finished = MEMF(r + 0x4D0) >= 0.0f, was = cheated;
    cheated = ssx3_AchCheated();
    if (s_over == r && s_over_kind == kind) {
        uint32_t now = xbox_TickCountMs();
        if (finished || !fresh || ssx3_InGameMenuUp())
            s_menu_at = now;
        if (now - s_menu_at < 500)
            return 0;
        s_rider = 0;                            /* Restart was chosen */
    }
    s_over = 0;
    if (finished) {
        s_over = r;
        s_over_kind = kind;
        s_menu_at = xbox_TickCountMs();
    }
    if (fresh && !finished) {
        if (s_rider != r || s_kind != kind)
            s_rules_told = 0;
        s_rider = r;
        s_kind = kind;
        s_said = 0;
        return 1;
    }
    if (s_rider != r || s_kind != kind || (was && !cheated)) {
        s_rider = 0;
        return 0;
    }
    return 1;
}

static void say(int bit, const char *name)
{
    if (s_said >> bit & 1)
        return;
    s_said |= 1u << bit;                        /* once an event: with a cheat on it is not kept */
    if (!ssx3_AchHas(name))
        ssx3_AchEvent(name);
}

void ssx3_AchTricksFrame(void)
{
    uint32_t r = 0, t = player_tricks(&r), st = t + 0xF4;
    int kind, i;
    if (!t) {
        s_rider = 0;
        return;
    }
    /* the event's kind: 0 race, 1 slopestyle, 2 big air, 3 super pipe, 4 free
     * ride and Big Challenges, 5 against a rival or the clock (All Peak Race),
     * 6 the same for points (from the table at 0x002FF100) */
    kind = (int8_t)MEM8(VA(0x00367F90));
    if (!counting(r, st, kind))
        return;
    /* My Rules: "Unlimited boost" is bit 0 of the rules and makes the rider's
     * boostMode +0x370 0 (sub_000134C0); the others make an event no easier */
    if (kind != 4 && !s_rules_told && (MEM32(VA(0x00367FB4)) & 1) && MEM32(r + 0x370) == 0) {
        s_rules_told = 1;
        ssx3_AchCasual("my_rules");
    }
    /* uberLevel: one per uber, 10 = every letter of SUPER UBER (sub_0002F480);
     * the boost cheat writes 11 */
    if (MEM32(r + 0x360) == 10)
        say(NFEATS, "super_uber");
    for (i = 0; i < NFEATS; i++) {
        int where = k_feats[i].where, n;
        if ((kind == 4 && where != ANYWHERE) || (where == RACE && kind != 0 && kind != 5)
                || (where == SCORED && (kind == 0 || kind == 5)))
            continue;
        n = stat(st, k_feats[i].off);
        if (where == SCORED && (int)MEM32(t + 0x1C0) > 0)
            n -= (int)MEM32(t + 0x1C0);         /* Bragging Rights: points given at the start */
        if (n >= k_feats[i].limit)
            say(i, k_feats[i].name);
    }
}
