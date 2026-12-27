/*
 * ach_world.c - achievements: collectibles, Big Challenges, the lodge, attributes (achievements.h).
 * Reads only.
 *
 * Everything is in player 1's career record, the one its cash is in (player_cash_va in
 * ssx3_overrides.c): records of 0xF88 bytes per slot * 10 + rider, saved with the profile. The
 * fields were found through the functions that fill the Peak Goals screen (sub_000BA310) and are
 * read the way those do:
 *   collectibles    12 bytes per area (22 areas): how many, and at +4 a bit for each (sub_0004EFA0
 *                   sets it). sub_0004E7D0 adds up those of a peak, sub_0004E6B0 how many there are.
 *                   One that was picked up is gone from the mountain for that rider.
 *   Big Challenges  a dword per challenge (88), bit 3 = completed (sub_0004F3C0): sub_0004F510.
 *                   Doing one again changes nothing here, so sub_00168520 tells (ssx3_overrides.c).
 *   attributes      7 bytes, bought up to 55 (sub_0004E570)
 *   cash, and the career total earned, which the Earnings goal compares: sub_0004E070, sub_00052C20
 * The game's tables: an area's peak (sub_0004E7D0), a challenge's area, the Earnings goals.
 *
 * What came with a cheat is kept as marks (ssx3_AchMark) under the profile's name, which is also what
 * the game names the save after, and the rider:
 *   collectible/<name>/<rider>/<area>.<n>   left out; for good, as it cannot be picked up again
 *   challenge/<name>/<rider>/<n>            left out until it is completed again without a cheat
 *   earnings/<name>/<rider>/<bit>           the bits of the sum that was earned with a cheat
 *   money/<name>/<rider>                    the cash is not all earned (the money key, or earned with a
 *                                           cheat): what this rider buys from then on does not count
 */
#include "achievements.h"
#include "log.h"
#include "recomp/gen/recomp_types.h"
#include <stdio.h>
#include <string.h>

#define PLAYER_PROFILE VA(0x00346400)   /* player 1's profile number */
#define PROFILES       VA(0x00345948)   /* 32 bytes each: the name (12), +0x0C -1 = none, +0x10 bit 0 slot,
                                         * +0x14 rider */
#define RECORD_SIZE    0xF88u
#define COLLECTED      VA(0x003469F4)
#define CHALLENGES     VA(0x00346B08)
#define CASH           VA(0x003474B4)
#define EARNED         VA(0x003474B8)
#define ATTRIBUTES     VA(0x003475CF)
#define AREA_PEAK      VA(0x002FE12C)   /* 0x64 apart */
#define AREA_COLLECT   VA(0x003001F8)   /* collectibles in an area, a byte each */
#define CHALLENGE_AREA VA(0x002FF5A8)   /* 0x24 apart; the challenge's id is 0x10 before it */
#define EARNINGS_GOAL  VA(0x00285CE8)   /* a dword per peak: 100,000, 250,000, 1,000,000 */

#define AREAS         22
#define N_CHALLENGE   88
#define N_ATTRIBUTE   7
#define ATTRIBUTE_MAX 55                /* sub_0004E570 sells nothing above it */
#define ATTRIBUTE_NEW 5                 /* a new rider has 5 everywhere */
#define EARNINGS_BITS 28

/* What the game has for one rider. */
typedef struct {
    char who[48];                       /* "<name>/<rider>" */
    uint32_t rec;                       /* offset of the rider's record; the tables start at 0 */
    uint32_t collected[AREAS][2];
    uint8_t challenge[N_CHALLENGE];
    int attributes, maxed;
    int32_t cash, earned;
} World;

static volatile uint32_t s_challenge_done;      /* the id of one just completed, also again */

/* sub_00168520 (ssx3_overrides.c): player 1 completed this Big Challenge, the first time or not. */
void ssx3_AchChallengeDone(uint32_t id) { s_challenge_done = id; }

/* The record of player 1's rider, as the game finds it (sub_0004AB70, sub_0004AB30), or of another
 * rider in the same save. */
static int read_world(World *w, int rider)
{
    uint32_t profile = MEM32(PLAYER_PROFILE), p, rec;
    int i;
    size_t n = 0;
    memset(w, 0, sizeof *w);
    if (profile > 5)
        return 0;
    p = PROFILES + profile * 32u;
    if (rider < 0)
        rider = (int)(int8_t)MEM8(p + 0x14);
    if (MEM32(p + 0x0C) == 0xFFFFFFFFu || rider < 0 || rider > 9)
        return 0;
    for (i = 0; i < 12 && MEM8(p + (uint32_t)i); i++) {
        uint8_t c = MEM8(p + (uint32_t)i);
        n += (size_t)snprintf(w->who + n, sizeof w->who - n, c > 0x20 && c < 0x7F && c != '/' && c != '%'
                              ? "%c" : "%%%02X", c);
    }
    snprintf(w->who + n, sizeof w->who - n, "/%d", rider);
    w->rec = rec = ((MEM32(p + 0x10) & 1u) * 10u + (uint32_t)rider) * RECORD_SIZE;
    for (i = 0; i < AREAS; i++) {
        w->collected[i][0] = MEM32(COLLECTED + rec + (uint32_t)i * 12u + 4u);
        w->collected[i][1] = MEM32(COLLECTED + rec + (uint32_t)i * 12u + 8u);
    }
    for (i = 0; i < N_CHALLENGE; i++)
        w->challenge[i] = (uint8_t)(MEM32(CHALLENGES + rec + (uint32_t)i * 4u) >> 3 & 1u);
    for (i = 0; i < N_ATTRIBUTE; i++) {
        int v = (int8_t)MEM8(ATTRIBUTES + rec + (uint32_t)i);
        w->attributes += v;
        w->maxed += v >= ATTRIBUTE_MAX;
    }
    w->cash = (int32_t)MEM32(CASH + rec);
    w->earned = (int32_t)MEM32(EARNED + rec);
    return 1;
}

static int has_collectible(const World *w, int area, int n) { return (int)(w->collected[area][n >> 5] >> (n & 31) & 1u); }

static const char *key(char out[96], const char *what, const World *w, int a, int b)
{
    int n = snprintf(out, 96, "%s/%s", what, w->who);
    if (a >= 0)
        n += snprintf(out + n, 96 - (size_t)n, "/%d", a);
    if (b >= 0)
        snprintf(out + n, 96 - (size_t)n, ".%d", b);
    return out;
}

static void mark(const char *k, int on)
{
    if (on && !ssx3_AchMarked(k))
        ssx3_AchMark(k);
    else if (!on && ssx3_AchMarked(k))
        ssx3_AchUnmark(k);
}

/* What this rider earned with a cheat: a mark for each bit of the sum. */
static int32_t cheated_earnings(const World *w)
{
    char k[96];
    int32_t sum = 0;
    int i;
    for (i = 0; i < EARNINGS_BITS; i++)
        if (ssx3_AchMarked(key(k, "earnings", w, i, -1)))
            sum |= 1 << i;
    return sum;
}

static void cheated_earnings_set(const World *w, int64_t sum)
{
    char k[96];
    int i;
    if (sum >= 1 << EARNINGS_BITS)
        sum = (1 << EARNINGS_BITS) - 1;
    for (i = 0; i < EARNINGS_BITS; i++)
        mark(key(k, "earnings", w, i, -1), (int)(sum >> i & 1));
}

/* What this record says was done without a cheat, whenever that was. */
static void report(const World *w, void (*event)(const char *), int earlier)
{
    char k[96];
    int collected[3] = {0}, left_out[3] = {0}, of[3] = {0}, challenges = 0, i, n;
    int tainted = ssx3_AchMarked(key(k, "money", w, -1, -1));
    int32_t cheated = cheated_earnings(w);
    for (i = 0; i < AREAS; i++) {
        uint32_t peak = MEM32(AREA_PEAK + (uint32_t)i * 0x64u);
        if (peak > 2)
            continue;
        of[peak] += (int8_t)MEM8(AREA_COLLECT + (uint32_t)i);
        for (n = 0; n < 64; n++) {
            if (!has_collectible(w, i, n))
                continue;
            if (ssx3_AchMarked(key(k, "collectible", w, i, n)))
                left_out[peak]++;
            else
                collected[peak]++;
        }
    }
    for (i = 0; i < N_CHALLENGE; i++)
        if (w->challenge[i] && MEM32(CHALLENGE_AREA + (uint32_t)i * 0x24u) < AREAS)
            challenges += !ssx3_AchMarked(key(k, "challenge", w, i, -1));
    for (i = 0; i < 3; i++) {
        if (collected[i] > 0)
            event("first_collectible");
        if (of[i] > 0 && collected[i] >= of[i])
            event("peak_collectibles");
        if (w->earned - cheated >= (int32_t)MEM32(EARNINGS_GOAL + (uint32_t)i * 4u))
            event("earnings_goal");
    }
    if (challenges > 0)
        event("first_challenge");
    if (challenges >= 25)
        event("challenges_25");
    if (w->maxed == N_ATTRIBUTE && !tainted)
        event("maxed_rider");
    if (earlier && w->earned > w->cash && !tainted)     /* less left than was earned: something was bought */
        event("first_purchase");
    log_msg(LOG_DEBUG, "ACH", "rider record%s: collectibles %d/%d %d/%d %d/%d, challenges %d, attributes at "
            "the maximum %d, earned %d, cash %d; with a cheat: collectibles %d, earned %d%s",
            earlier ? " (loaded)" : "", collected[0], of[0], collected[1], of[1], collected[2], of[2],
            challenges, w->maxed, w->earned, w->cash, left_out[0] + left_out[1] + left_out[2], cheated,
            tainted ? ", cash" : "");
}

/* A record nobody played yet: marks under this name are of a save that is gone. */
static int is_new(const World *w)
{
    static const World none;
    return !w->earned && !w->cash && !memcmp(w->collected, none.collected, sizeof w->collected)
        && !memcmp(w->challenge, none.challenge, sizeof w->challenge) && w->attributes <= N_ATTRIBUTE * ATTRIBUTE_NEW;
}

/* Something went down that only goes up: another save, or a new career. */
static int went_back(const World *a, const World *b)
{
    int i;
    for (i = 0; i < AREAS; i++)
        if ((a->collected[i][0] & ~b->collected[i][0]) || (a->collected[i][1] & ~b->collected[i][1]))
            return 1;
    for (i = 0; i < N_CHALLENGE; i++)
        if (a->challenge[i] && !b->challenge[i])
            return 1;
    return b->earned < a->earned || b->attributes < a->attributes;
}

/* What is new since a: marked when a cheat was on, unmarked when it was earned after all. */
static void mark_gains(const World *a, const World *b, int cheated)
{
    char k[96];
    int i, n;
    for (i = 0; i < AREAS; i++)
        for (n = 0; n < 64; n++)
            if (has_collectible(b, i, n) && !has_collectible(a, i, n))
                mark(key(k, "collectible", b, i, n), cheated);
    for (i = 0; i < N_CHALLENGE; i++)
        if (b->challenge[i] && !a->challenge[i])
            mark(key(k, "challenge", b, i, -1), cheated);
    if (cheated && b->earned > a->earned) {
        cheated_earnings_set(b, (int64_t)cheated_earnings(b) + b->earned - a->earned);
        mark(key(k, "money", b, -1, -1), 1);
    }
}

/* The game was saved under another name: the marks of all its riders go with it. */
static void renamed(const char *old)
{
    char from[96], to[96];
    World a, b;
    int rider, i, n;
    for (rider = 0; rider < 10; rider++) {
        if (!read_world(&b, rider))
            return;
        a = b;
        snprintf(a.who, sizeof a.who, "%.*s/%d", (int)strcspn(old, "/"), old, rider);
        for (i = 0; i < AREAS; i++)
            for (n = 0; n < 64; n++)
                if (has_collectible(&b, i, n))
                    mark(key(to, "collectible", &b, i, n), ssx3_AchMarked(key(from, "collectible", &a, i, n)));
        for (i = 0; i < N_CHALLENGE; i++)
            if (b.challenge[i])
                mark(key(to, "challenge", &b, i, -1), ssx3_AchMarked(key(from, "challenge", &a, i, -1)));
        cheated_earnings_set(&b, cheated_earnings(&a));
        mark(key(to, "money", &b, -1, -1), ssx3_AchMarked(key(from, "money", &a, -1, -1)));
    }
}

void ssx3_AchWorldFrame(void)
{
    static World last;
    static int have, tick;
    static unsigned loads, money_keys;
    char k[96];
    World w;
    uint32_t done;
    int again = 0, i;
    if (++tick % 8 && ssx3_AchMoneyKeyUses() == money_keys)     /* some 8 times a second */
        return;
    if (!read_world(&w, -1)) {
        have = 0;
        return;
    }
    if (have && loads == ssx3_AchSaveLoads() && w.rec == last.rec && strcmp(w.who, last.who) && !went_back(&last, &w)) {
        renamed(last.who);
        memcpy(last.who, w.who, sizeof last.who);
    }
    if (ssx3_AchMoneyKeyUses() != money_keys) {
        money_keys = ssx3_AchMoneyKeyUses();
        mark(key(k, "money", &w, -1, -1), 1);
    }
    done = s_challenge_done;
    s_challenge_done = 0;
    if (done && !ssx3_AchCheated())
        for (i = 0; i < N_CHALLENGE; i++)
            if (MEM32(CHALLENGE_AREA - 0x10u + (uint32_t)i * 0x24u) == done && w.challenge[i]
                && ssx3_AchMarked(key(k, "challenge", &w, i, -1))) {
                ssx3_AchUnmark(k);
                again = 1;
            }
    if (have && !again && loads == ssx3_AchSaveLoads() && !memcmp(&w, &last, sizeof w))
        return;
    if (!have || loads != ssx3_AchSaveLoads() || w.rec != last.rec || strcmp(w.who, last.who) || went_back(&last, &w)) {
        if (is_new(&w)) {
            cheated_earnings_set(&w, 0);
            mark(key(k, "money", &w, -1, -1), 0);
        }
        report(&w, ssx3_AchEventEarlier, 1);
    } else {
        mark_gains(&last, &w, ssx3_AchCheated());
        report(&w, ssx3_AchEvent, 0);
        /* Only buying takes cash away (sub_0004E150 and sub_0004E570: attributes, gear, tricks, cheats...). */
        if (w.cash < last.cash && !ssx3_AchMarked(key(k, "money", &w, -1, -1)))
            ssx3_AchEvent("first_purchase");
    }
    loads = ssx3_AchSaveLoads();
    last = w;
    have = 1;
}
