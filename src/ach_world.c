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
 * The game's tables: an area's peak (sub_0004E7D0), a challenge's area, the Earnings goals, and what
 * the Freeride goal asks: bronze for the peak's collectibles and for its challenges (sub_00053680).
 *
 * What came with a cheat is kept as marks (ssx3_AchMark) under the profile's name, which is also what
 * the game names the save after, and the rider:
 *   collectible/<name>/<rider>/<area>.<n>   left out; for good, as it cannot be picked up again
 *   challenge/<name>/<rider>/<n>            left out until it is completed again without a cheat
 *   earnings/<name>/<rider>/<bit>           how much was earned with a cheat (MONEY_STEP), and
 *   cash/<name>/<rider>/<bit>               how much of that is still in the cash: fair cash pays first
 *   bought/<name>/<rider>                   something was bought that needed such cash,
 *   attribute/<name>/<rider>                and this was an attribute: they cannot be bought again
 *   money/<name>/<rider>                    the money key was used: nothing this rider buys counts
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
#define BRONZE_COLLECT VA(0x00285C94)   /* 0x10 apart, a peak each: 40, 60, 70 (sub_00052CE0) */
#define BRONZE_CHALL   VA(0x00285CC4)   /* the same: 12, 12, 12 (sub_00052D30) */

#define AREAS         22
#define N_CHALLENGE   88
#define N_ATTRIBUTE   7
#define ATTRIBUTE_MAX 55                /* sub_0004E570 sells nothing above it */
#define ATTRIBUTE_NEW 5                 /* a new rider has 5 everywhere */
#define MONEY_STEP    256               /* sums are marked in these, rounded up: not for each dollar */
#define MONEY_BITS    20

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
static int32_t s_bad_earned, s_bad_cash;        /* this rider's, with a cheat; the marks are rounded up */
static unsigned s_fair_goals;                   /* bit peak * 2 = Freeride, + 1 = Earnings */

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

/* A sum of money as marks, one for each bit of the number of steps. */
static int32_t marked_sum(const char *what, const World *w)
{
    char k[96];
    int32_t steps = 0;
    int i;
    for (i = 0; i < MONEY_BITS; i++)
        if (ssx3_AchMarked(key(k, what, w, i, -1)))
            steps |= 1 << i;
    return steps * MONEY_STEP;
}

static void mark_sum(const char *what, const World *w, int32_t sum)
{
    char k[96];
    int32_t steps = sum / MONEY_STEP + (sum % MONEY_STEP > 0);
    int i;
    if (steps >= 1 << MONEY_BITS)
        steps = (1 << MONEY_BITS) - 1;
    for (i = 0; i < MONEY_BITS; i++)
        mark(key(k, what, w, i, -1), steps >> i & 1);
}

static int has_mark(const char *what, const World *w)
{
    char k[96];
    return ssx3_AchMarked(key(k, what, w, -1, -1));
}

/* What this record says was done without a cheat: all of it for a loaded one (earlier), else only what
 * is new since the last look, as the rest was not done now. */
static void report(const World *w, void (*event)(const char *), int earlier)
{
    char k[96];
    static int logged[8];
    static struct { int collected[3], challenges, maxed; int32_t earned; } was;
    int collected[3] = {0}, left_out[3] = {0}, of[3] = {0}, done[3] = {0}, challenges, i, n;
    int money = has_mark("money", w), maxed;
    int32_t earned = w->earned - s_bad_earned;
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
    for (i = 0; i < N_CHALLENGE; i++) {
        uint32_t area = MEM32(CHALLENGE_AREA + (uint32_t)i * 0x24u), peak;
        if (!w->challenge[i] || area >= AREAS)
            continue;
        peak = MEM32(AREA_PEAK + area * 0x64u);
        if (peak <= 2)
            done[peak] += !ssx3_AchMarked(key(k, "challenge", w, i, -1));
    }
    challenges = done[0] + done[1] + done[2];
    maxed = w->maxed == N_ATTRIBUTE && !money && !has_mark("attribute", w);
    if (earlier)
        memset(&was, 0, sizeof was);
    s_fair_goals = 0;
    for (i = 0; i < 3; i++) {
        int32_t goal = (int32_t)MEM32(EARNINGS_GOAL + (uint32_t)i * 4u);
        if (collected[i] > was.collected[i]) {
            event("first_collectible");
            if (of[i] > 0 && collected[i] >= of[i])
                event("peak_collectibles");
        }
        if (earned >= goal) {
            s_fair_goals |= 2u << i * 2;
            if (was.earned < goal)
                event("earnings_goal");
        }
        if (collected[i] >= (int32_t)MEM32(BRONZE_COLLECT + (uint32_t)i * 0x10u)
            && done[i] >= (int32_t)MEM32(BRONZE_CHALL + (uint32_t)i * 0x10u))
            s_fair_goals |= 1u << i * 2;
    }
    if (challenges > was.challenges) {
        event("first_challenge");
        if (challenges >= 25)
            event("challenges_25");
    }
    if (maxed && !was.maxed)
        event("maxed_rider");
    if (earlier || !ssx3_AchCheated()) {        /* nothing is said during a cheated ride: then after it */
        memcpy(was.collected, collected, sizeof was.collected);
        was.challenges = challenges;
        was.maxed = maxed;
        was.earned = earned;
    }
    if (earlier && w->earned > w->cash && !money && !has_mark("bought", w))     /* less left than was earned */
        event("first_purchase");
    {
        /* not for every trick that earns a dollar */
        int now[8] = { collected[0], collected[1], collected[2], left_out[0] + left_out[1] + left_out[2],
                       challenges, w->maxed, money, (int)s_fair_goals };
        if (!earlier && !memcmp(now, logged, sizeof now))
            return;
        memcpy(logged, now, sizeof logged);
    }
    log_msg(LOG_DEBUG, "ACH", "rider record%s: collectibles %d/%d %d/%d %d/%d, challenges %d, attributes at "
            "the maximum %d, earned %d, cash %d, goals %02X; with a cheat: collectibles %d, earned %d, cash %d%s",
            earlier ? " (loaded)" : "", collected[0], of[0], collected[1], of[1], collected[2], of[2],
            challenges, w->maxed, w->earned, w->cash, s_fair_goals, left_out[0] + left_out[1] + left_out[2],
            s_bad_earned, s_bad_cash, money ? ", money key" : "");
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
        s_bad_earned += b->earned - a->earned;
        s_bad_cash += b->earned - a->earned;
        mark_sum("earnings", b, s_bad_earned);
    }
}

/* Only buying takes cash away (sub_0004E150 and sub_0004E570: attributes, gear, tricks, cheats...).
 * Fair cash pays first, so it was enough when all of the other is still there. */
static void bought(const World *a, const World *b)
{
    char k[96];
    if (b->cash >= s_bad_cash) {
        if (!has_mark("money", b))
            ssx3_AchEvent("first_purchase");
        return;
    }
    mark(key(k, "bought", b, -1, -1), 1);
    if (b->attributes > a->attributes)
        mark(key(k, "attribute", b, -1, -1), 1);
}

/* The marks of what a rider did with money. */
static void forget_money(const World *w)
{
    char k[96];
    mark_sum("earnings", w, 0);
    mark_sum("cash", w, 0);
    mark(key(k, "money", w, -1, -1), 0);
    mark(key(k, "bought", w, -1, -1), 0);
    mark(key(k, "attribute", w, -1, -1), 0);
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
        mark_sum("earnings", &b, marked_sum("earnings", &a));
        mark_sum("cash", &b, marked_sum("cash", &a));
        mark(key(to, "money", &b, -1, -1), has_mark("money", &a));
        mark(key(to, "bought", &b, -1, -1), has_mark("bought", &a));
        mark(key(to, "attribute", &b, -1, -1), has_mark("attribute", &a));
    }
}

static int s_have;                      /* there is a rider, and look() knows the record */
static unsigned s_money_keys;

static void look(void)
{
    static World last;
    static unsigned loads;
    char k[96];
    World w;
    uint32_t done;
    int again = 0, i;
    if (!read_world(&w, -1)) {
        s_have = 0;
        return;
    }
    if (s_have && loads == ssx3_AchSaveLoads() && w.rec == last.rec && strcmp(w.who, last.who) && !went_back(&last, &w)) {
        renamed(last.who);
        memcpy(last.who, w.who, sizeof last.who);
    }
    if (ssx3_AchMoneyKeyUses() != s_money_keys) {
        s_money_keys = ssx3_AchMoneyKeyUses();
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
    if (s_have && !again && loads == ssx3_AchSaveLoads() && !memcmp(&w, &last, sizeof w))
        return;
    if (!s_have || loads != ssx3_AchSaveLoads() || w.rec != last.rec || strcmp(w.who, last.who) || went_back(&last, &w)) {
        if (is_new(&w))
            forget_money(&w);
        s_bad_earned = marked_sum("earnings", &w);
        s_bad_cash = marked_sum("cash", &w);
        if (s_bad_cash > w.cash)
            s_bad_cash = w.cash;
        report(&w, ssx3_AchEventEarlier, 1);
    } else {
        mark_gains(&last, &w, ssx3_AchCheated());
        if (w.cash < last.cash)
            bought(&last, &w);
        if (s_bad_cash > w.cash)
            s_bad_cash = w.cash;
        mark_sum("cash", &w, s_bad_cash);
        report(&w, ssx3_AchEvent, 0);
    }
    loads = ssx3_AchSaveLoads();
    last = w;
    s_have = 1;
}

void ssx3_AchWorldFrame(void)
{
    static int tick;
    if (++tick % 8 == 0 || ssx3_AchMoneyKeyUses() != s_money_keys)      /* some 8 times a second */
        look();
}

/* For the peaks' passes (ach_medals.c), from what is marked up to this moment. */
int ssx3_AchGoalFair(int peak, int goal)
{
    if (peak < 0 || peak > 2 || goal < 0 || goal > 1)
        return 0;
    look();
    return s_have && (s_fair_goals >> (peak * 2 + goal) & 1);
}
