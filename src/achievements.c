/*
 * achievements.c - what the player unlocked: kept, shown and passed on (achievements.h).
 *
 * The game's thread only marks an achievement and queues it. A thread of our own does all that
 * can wait for a disk or another program: the file, the pop-ups, and the Recomp Achievements
 * library (third_party/rl-achievements), whose calls are all made from that thread. It runs
 * rl_ach_frame once for every app step, late by at most one 50 ms round, so an event still
 * carries the step it happened in.
 *
 * The unlocks are the player's, not a save's: ssx3-achievements.json beside the UDATA folder in
 * use (RECOMP_ACH_FILE names another file). It is written whole to a new file that then takes its
 * place, with the version before as .bak. A damaged one is set aside, and what can still be read
 * in it is kept. Names it has that this build's list has not stay in it. It also has the marks:
 * what a cheat brought into the player's saves (ssx3_AchMark).
 *
 *   RECOMP_ACHIEVEMENTS=0       no unlocks, no pop-ups, no RecompLauncher; only what a cheat brings is
 *                               still marked, or it would count once they are on again
 *   RECOMP_ACH_POPUPS=0         no pop-ups (also in the launcher and the F1 menu)
 *   RECOMP_ACH_ALLOW_CHEATS=1   for tests ridden by a cheat: they count, but nothing is written to the
 *                               file or sent to RecompLauncher
 *   RECOMP_ACH_TEST_FIRE=a,b    fires these events 5 s after the boot; "earlier:a" as from a save. Only with
 *                               RECOMP_ACH_ALLOW_CHEATS, so never into the player's file
 *   RECOMP_ACH_STATS=1          logs what the work on the game's thread costs, every 600 steps
 */
#ifndef _WIN32
#define _GNU_SOURCE
#endif
#include "achievements.h"
#include "log.h"
#include "build_info.h"
#include "rl_achievements.h"
#include "cJSON.h"
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#else
#include "platform/win32_compat.h"
#include <errno.h>
#include <unistd.h>
#endif
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <wchar.h>

extern void xbox_FramebufferToast(const char *text, unsigned ms);
extern int ssx3_SettingsMenuOpen(void);                      /* settings_menu.c */
extern int ssx3_PastBoot(void);                              /* game_state.c */
extern int ssx3_PresenceNow(char *out, size_t n);
extern int ssx3_RideNow(void);
extern int ssx3_BoostCheatKept(void);                        /* ssx3_overrides.c */
extern int ssx3_AutopilotOn(void);                           /* autopilot.c */
extern int ssx3_AiPilotOn(void);                             /* ai_rider.c */
extern void xbox_FramebufferOsd(const char *text);
#ifdef _WIN32
extern BOOL xbox_translate_path(const char *xbox_path, WCHAR *out, DWORD n);     /* toolkit kernel_path.c */
#else
extern BOOL xbox_translate_path(const char *xbox_path, char *out, DWORD n);
#endif
extern int xbox_mods_count(void);                            /* toolkit kernel_mods.c */
extern int xbox_mods_lookup(const char *rel, char *out, size_t n, int (*exists)(char *path));

static const struct { int id; const char *event, *title, *description; int points; } k_list[] = {
#define ACH(id, event, title, description, points) {id, event, title, description, points},
#include "ach_list.h"
#undef ACH
};
#define N_ACH ((int)(sizeof k_list / sizeof k_list[0]))

enum { HAVE = 1, FROM_SAVE = 2, CASUAL = 4, SENT = 8 };     /* SENT: RecompLauncher had it live */
enum { SEEN_SAVE = 1, SEEN_LIVE = 2 };

static SRWLOCK s_lock = SRWLOCK_INIT;           /* everything down to s_queue */
static volatile int s_kept[N_ACH], s_seen[N_ACH];   /* kept: as in the file; seen: this session */
static char s_date[N_ACH][24];
static char s_casual[32];                       /* why this session is casual, "" = it is not */
enum { Q_EVENT, Q_EARLIER, Q_CASUAL, Q_LOADED };
static struct item {
    int kind, i, fresh;                         /* i: in k_list, -1 = not on it */
    LONG step;
    char name[48];
} s_queue[128];
static int s_nqueue;

/* The marks, by hash; a taken-off one stays, so that the file's copy does not bring it back. */
static struct mark { char *key; int on; } *s_marks;
static unsigned s_marks_n, s_marks_size;        /* size: a power of two */
static volatile LONG s_marks_dirty;

static int s_on, s_launcher, s_dry;             /* dry: RECOMP_ACH_ALLOW_CHEATS */
static int s_off;                               /* RECOMP_ACHIEVEMENTS=0: only the marks */
static volatile LONG s_cheated, s_cheat_say, s_money_uses;
static char s_cheat_kind[16];                   /* what blocked this ride */
static char s_session_cheat[16];                /* one that is on for the whole session */
static volatile LONG s_step, s_loads, s_popups = 1, s_quit, s_done, s_running;

/* ---- the game's side --------------------------------------------------------- */

static int find(const char *name)
{
    static signed char table[256];              /* 1 + index, by hash: detectors ask every step */
    static volatile LONG made;
    unsigned h;
    int i;
    if (!made) {                                /* ssx3_AchStart does this before the others run */
        for (i = 0; i < N_ACH; i++) {
            const char *p = k_list[i].event;
            for (h = 5381; *p; p++)
                h = h * 33 + (unsigned char)*p;
            while (table[h & 255])
                h++;
            table[h & 255] = (signed char)(i + 1);
        }
        InterlockedExchange(&made, 1);
    }
    for (h = 5381, i = 0; name[i]; i++)
        h = h * 33 + (unsigned char)name[i];
    for (; (i = table[h & 255]) != 0; h++)
        if (!strcmp(k_list[i - 1].event, name))
            return i - 1;
    return -1;
}

static void now_text(char out[24])
{
    time_t t = time(NULL);
    struct tm tm;
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    strftime(out, 24, "%Y-%m-%d %H:%M:%S", &tm);
}

/* With the lock held. */
static void queue(int kind, int i, int fresh, const char *name)
{
    struct item *q;
    if (s_nqueue == (int)(sizeof s_queue / sizeof s_queue[0]))
        return;                                 /* 128 in 50 ms: never; the kept state has it anyway */
    q = &s_queue[s_nqueue++];
    q->kind = kind;
    q->i = i;
    q->fresh = fresh;
    q->step = s_step;
    snprintf(q->name, sizeof q->name, "%.47s", name);
}

/* An event that is not on the list: said once, and passed on (the library's Test Mode names it). */
static void not_listed(int kind, const char *name)
{
    static char said[16][48];
    static int n;
    int i;
    AcquireSRWLockExclusive(&s_lock);
    for (i = 0; i < n && strcmp(said[i], name); i++)
        ;
    if (i == n && n < 16) {
        snprintf(said[n++], sizeof said[0], "%s", name);
        queue(kind, -1, 0, name);
        log_msg(LOG_WARN, "ACH", "event \"%s\" is not on the list", name);
    }
    ReleaseSRWLockExclusive(&s_lock);
}

/* Unlocked for good: nothing to gain by earning it again. */
static int complete(int kept)
{
    return (kept & HAVE) && !(kept & (FROM_SAVE | CASUAL)) && (!s_launcher || (kept & SENT));
}

int ssx3_AchHas(const char *name)
{
    int i = s_on ? find(name) : -1;
    return !s_on || (i >= 0 && (s_seen[i] || complete(s_kept[i])));
}

static void event(const char *name)
{
    int i = s_on ? find(name) : -1, fresh = 0;
    if (s_off)
        return;
    if (i < 0) {
        if (s_on)
            not_listed(Q_EVENT, name);
        return;
    }
    if (s_seen[i] & SEEN_LIVE)
        return;
    AcquireSRWLockExclusive(&s_lock);
    s_seen[i] |= SEEN_LIVE;
    if (!(s_kept[i] & HAVE)) {
        fresh = 1;
        s_kept[i] = HAVE | (s_casual[0] ? CASUAL : 0);
        now_text(s_date[i]);
        log_msg(LOG_INFO, "ACH", "unlocked: %s (%s%s%s)", k_list[i].title, name,
                s_casual[0] ? ", casual: " : "", s_casual);
    } else if (!s_casual[0] && (s_kept[i] & (FROM_SAVE | CASUAL))) {
        s_kept[i] = HAVE;
        now_text(s_date[i]);
        log_msg(LOG_INFO, "ACH", "earned again, now for real: %s (%s)", k_list[i].title, name);
    }
    queue(Q_EVENT, i, fresh, name);
    ReleaseSRWLockExclusive(&s_lock);
}

void ssx3_AchEvent(const char *name)
{
    static char last[48];
    if (!ssx3_AchCheated()) {
        event(name);
    } else if (s_on && strcmp(last, name)) {
        snprintf(last, sizeof last, "%s", name);
        log_msg(LOG_INFO, "ACH", "no achievement for %s: a cheat was on (%s)", name,
                s_cheated ? s_cheat_kind : s_session_cheat);
    }
}

void ssx3_AchEventEarlier(const char *name)
{
    int i = s_on ? find(name) : -1, fresh = 0;
    if (s_off)
        return;
    if (i < 0) {
        if (s_on)
            not_listed(Q_EARLIER, name);
        return;
    }
    if (s_seen[i])
        return;
    AcquireSRWLockExclusive(&s_lock);
    s_seen[i] |= SEEN_SAVE;
    if (!(s_kept[i] & HAVE)) {
        fresh = 1;
        s_kept[i] = HAVE | FROM_SAVE;
        now_text(s_date[i]);
        log_msg(LOG_INFO, "ACH", "the save had: %s (%s)", k_list[i].title, name);
        queue(Q_EARLIER, i, fresh, name);
    }
    ReleaseSRWLockExclusive(&s_lock);
}

/* ---- cheats ---- */

/* From any thread, also before ssx3_AchStart. */
void ssx3_AchCheat(const char *kind)
{
    int ride = !strcmp(kind, "boost") || !strcmp(kind, "pilot");
    if (!strcmp(kind, "money")) {
        InterlockedIncrement(&s_money_uses);
        log_msg(LOG_INFO, "ACH", "money key: what this rider buys gives no achievements%s", s_dry ? " (allowed here)" : "");
        return;
    }
    if (ride ? s_cheated : s_session_cheat[0])
        return;
    snprintf(ride ? s_cheat_kind : s_session_cheat, sizeof s_cheat_kind, "%s", kind);
    if (ride)
        InterlockedExchange(&s_cheated, 1);
    log_msg(LOG_INFO, "ACH", "cheat (%s): no achievements %s%s", kind,
            ride ? "until the next event or free ride" : "this session", s_dry ? " (allowed here)" : "");
    if (ride)
        InterlockedExchange(&s_cheat_say, 1);
}

int ssx3_AchCheated(void) { return !s_dry && (s_cheated || s_session_cheat[0]); }
unsigned ssx3_AchMoneyKeyUses(void) { return (unsigned)s_money_uses; }

/* Every step: a new event or free ride starts clean, unless the cheat is still on. */
static void ride_watch(void)
{
    static int last = -3, debug;
    int ride = ssx3_RideNow();
    if (ride == last)
        return;
    if (ride == -2)
        debug = 1;                              /* a ride from here on was not started by the menus */
    else if (ride == -1)
        debug = 0;
    if (ride >= 0 && (last < 0 || ride < 17)) {
        InterlockedExchange(&s_cheated, 0);
        if (ssx3_BoostCheatKept())
            ssx3_AchCheat("boost");
        else if (ssx3_AutopilotOn() || ssx3_AiPilotOn())
            ssx3_AchCheat("pilot");
        if (debug)
            ssx3_AchCheat("debug");
    }
    last = ride;
}

/* The key's place, or a free one. With the lock held. */
static struct mark *mark_at(const char *key)
{
    const char *p = key;
    unsigned h = 5381;
    if (!s_marks_size)
        return NULL;
    while (*p)
        h = h * 33 + (unsigned char)*p++;
    for (h ^= h >> 15; s_marks[h & (s_marks_size - 1)].key; h++)
        if (!strcmp(s_marks[h & (s_marks_size - 1)].key, key))
            break;
    return &s_marks[h & (s_marks_size - 1)];
}

/* With the lock held; 1 = it was not so before. */
static int mark_set(const char *key, int on)
{
    struct mark *m;
    if (s_marks_n * 2 >= s_marks_size) {
        struct mark *old = s_marks;
        unsigned n = s_marks_size, i;
        struct mark *bigger = calloc(n ? n * 2 : 256, sizeof *bigger);
        if (!bigger)
            return 0;
        s_marks = bigger;
        s_marks_size = n ? n * 2 : 256;
        for (i = 0; i < n; i++)
            if (old[i].key)
                *mark_at(old[i].key) = old[i];
        free(old);
    }
    m = mark_at(key);
    if (m->key ? m->on == on : !on)
        return 0;
    if (!m->key) {
        size_t len = strlen(key) + 1;
        if (!(m->key = malloc(len)))
            return 0;
        memcpy(m->key, key, len);
        s_marks_n++;
    }
    m->on = on;
    return 1;
}

static void mark(const char *key, int on)
{
    int changed;
    if (!s_on || s_dry)
        return;
    AcquireSRWLockExclusive(&s_lock);
    changed = mark_set(key, on);
    ReleaseSRWLockExclusive(&s_lock);
    if (changed) {
        InterlockedExchange(&s_marks_dirty, 1);
        log_msg(LOG_INFO, "ACH", "%s: %s", on ? "won with a cheat, does not count" : "won again without a cheat, counts", key);
    }
}

void ssx3_AchMark(const char *key) { mark(key, 1); }
void ssx3_AchUnmark(const char *key) { mark(key, 0); }

int ssx3_AchMarked(const char *key)
{
    const struct mark *m;
    int on;
    if (!s_on || s_dry)
        return 0;
    AcquireSRWLockShared(&s_lock);
    m = mark_at(key);
    on = m && m->key && m->on;
    ReleaseSRWLockShared(&s_lock);
    return on;
}

/* From any thread, also before ssx3_AchStart. The first reason counts, for the rest of the session. */
void ssx3_AchCasual(const char *reason)
{
    if (s_casual[0])
        return;
    AcquireSRWLockExclusive(&s_lock);
    if (!s_casual[0]) {
        snprintf(s_casual, sizeof s_casual, "%s", reason);
        queue(Q_CASUAL, -1, 0, reason);
        log_msg(LOG_INFO, "ACH", "unlocks are casual from now on (%s)", reason);
    }
    ReleaseSRWLockExclusive(&s_lock);
}

void ssx3_AchSaveLoaded(void)
{
    LONG n = InterlockedIncrement(&s_loads);
    if (!s_on)
        return;
    log_msg(LOG_DEBUG, "ACH", "a rider's save was loaded (%ld)", (long)n);
    AcquireSRWLockExclusive(&s_lock);
    queue(Q_LOADED, -1, 0, "");
    ReleaseSRWLockExclusive(&s_lock);
}

unsigned ssx3_AchSaveLoads(void) { return (unsigned)s_loads; }

/* RECOMP_ACH_TEST_FIRE */
static void test_fire(void)
{
    static char list[1024];
    static int state;                           /* 0 not read, 1 waiting, 2 done */
    static ULONGLONG at;
    char *p, *next;
    if (state == 2)
        return;
    if (!state) {
        const char *e = getenv("RECOMP_ACH_TEST_FIRE");
        snprintf(list, sizeof list, "%s", e ? e : "");
        state = list[0] && s_dry ? 1 : 2;
        return;
    }
    if (!at && ssx3_PastBoot())
        at = GetTickCount64() + 5000;
    if (!at || GetTickCount64() < at)
        return;
    state = 2;
    for (p = list; p; p = next) {
        if ((next = strchr(p, ',')) != NULL)
            *next++ = 0;
        if (!strncmp(p, "earlier:", 8))
            ssx3_AchEventEarlier(p + 8);
        else if (*p)
            event(p);
    }
}

void ssx3_AchFrame(void)
{
    static int stats = -1;
    static LARGE_INTEGER freq;
    static LONGLONG sum, worst;
    static int n;
    LARGE_INTEGER a, b;
    if (!s_on)
        return;
    if (stats < 0) {
        const char *e = getenv("RECOMP_ACH_STATS");
        stats = e && *e && *e != '0';
        QueryPerformanceFrequency(&freq);
    }
    if (stats)
        QueryPerformanceCounter(&a);
    s_step++;                                   /* only this thread writes it */
    ride_watch();
    test_fire();
    ssx3_AchMedalsFrame();
    ssx3_AchTricksFrame();
    ssx3_AchWorldFrame();
    if (stats) {
        QueryPerformanceCounter(&b);
        b.QuadPart -= a.QuadPart;
        sum += b.QuadPart;
        if (b.QuadPart > worst)
            worst = b.QuadPart;
        if (++n == 600) {
            log_msg(LOG_INFO, "ACH", "per step: %.2f us on average, %.1f us at most",
                    sum * 1e6 / freq.QuadPart / n, worst * 1e6 / freq.QuadPart);
            sum = worst = n = 0;
        }
    }
}

/* ---- the file ---------------------------------------------------------------- */

#ifdef _WIN32
typedef WCHAR pchar;
#define PSEP(c) ((c) == L'\\' || (c) == L'/')
#else
typedef char pchar;
#define PSEP(c) ((c) == '/')
#endif
#define PATHS 1100
static pchar s_file[PATHS - 64];                /* "" = no place to keep it */
static cJSON *s_tree;                           /* the file as it will be written; the worker's */

/* The file's path with something behind it. */
static const pchar *beside(pchar out[PATHS], const char *suffix)
{
    size_t n = 0;
    while (s_file[n]) {
        out[n] = s_file[n];
        n++;
    }
    while (*suffix && n < PATHS - 1)
        out[n++] = (pchar)*suffix++;
    out[n] = 0;
    return out;
}

static FILE *open_file(const pchar *path, const char *mode)
{
#ifdef _WIN32
    return _wfopen(path, *mode == 'r' ? L"rb" : L"wb");
#else
    return fopen(path, *mode == 'r' ? "rb" : "wb");
#endif
}

static int replace_file(const pchar *from, const pchar *to)
{
#ifdef _WIN32
    return MoveFileExW(from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    return rename(from, to) == 0;
#endif
}

/* The whole file, malloc'd. NULL: *missing says whether there is none, or it cannot be read. */
static char *read_file(const pchar *path, int *missing)
{
    FILE *f = open_file(path, "r");
    char *text = NULL;
    long n;
#ifdef _WIN32
    DWORD a = f ? 0 : GetFileAttributesW(path), err = GetLastError();
    *missing = a == INVALID_FILE_ATTRIBUTES && (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND);
#else
    *missing = !f && errno == ENOENT;
#endif
    if (!f)
        return NULL;
    if (fseek(f, 0, SEEK_END) == 0 && (n = ftell(f)) >= 0 && n < 4 * 1024 * 1024 && fseek(f, 0, SEEK_SET) == 0
            && (text = malloc((size_t)n + 1)) != NULL) {
        if (fread(text, 1, (size_t)n, f) == (size_t)n) {
            text[n] = 0;
        } else {
            free(text);
            text = NULL;
        }
    }
    fclose(f);
    return text;
}

/* Written and on the disk. */
static int write_file(const pchar *path, const char *text)
{
    FILE *f = open_file(path, "w");
    int ok;
    if (!f)
        return 0;
    ok = fputs(text, f) >= 0 && fflush(f) == 0;
#ifdef _WIN32
    ok = ok && _commit(_fileno(f)) == 0;
#else
    ok = ok && fsync(fileno(f)) == 0;
#endif
    return fclose(f) == 0 && ok;
}

static cJSON *unlocked_of(const cJSON *tree)
{
    cJSON *u = cJSON_GetObjectItemCaseSensitive(tree, "unlocked");
    return cJSON_IsObject(u) ? u : NULL;
}

static cJSON *new_tree(void)
{
    cJSON *t = cJSON_CreateObject();
    cJSON_AddNumberToObject(t, "format", 1);
    cJSON_AddStringToObject(t, "game", "ssx3-recomp");
    cJSON_AddObjectToObject(t, "unlocked");
    return t;
}

/* A file's marks: those this session has not changed itself. */
static void take_marks(const cJSON *tree)
{
    const cJSON *e;
    AcquireSRWLockExclusive(&s_lock);
    cJSON_ArrayForEach(e, cJSON_GetObjectItemCaseSensitive(tree, "marks")) {
        const struct mark *m = e->string ? mark_at(e->string) : NULL;
        if (e->string && (!m || !m->key))
            mark_set(e->string, 1);
    }
    ReleaseSRWLockExclusive(&s_lock);
}

/* The marks as they are now, into s_tree. */
static void tree_marks(void)
{
    cJSON *o = cJSON_CreateObject();
    unsigned i;
    InterlockedExchange(&s_marks_dirty, 0);
    AcquireSRWLockShared(&s_lock);
    for (i = 0; i < s_marks_size; i++)
        if (s_marks[i].key && s_marks[i].on)
            cJSON_AddNumberToObject(o, s_marks[i].key, 1);
    ReleaseSRWLockShared(&s_lock);
    cJSON_DeleteItemFromObjectCaseSensitive(s_tree, "marks");
    cJSON_AddItemToObject(s_tree, "marks", o);
}

/* The entries that can still be read in a damaged file, for the names on the list. */
static cJSON *salvage(const char *text)
{
    cJSON *t = new_tree();
    char key[64];
    int i;
    for (i = 0; i < N_ACH; i++) {
        const char *p, *end;
        cJSON *e = NULL;
        snprintf(key, sizeof key, "\"%s\"", k_list[i].event);
        if (!(p = strstr(text, key)))
            continue;
        p += strlen(key);
        p += strspn(p, " \t\r\n");
        if (*p != ':')
            continue;
        p += 1 + strspn(p + 1, " \t\r\n");
        if (*p == '{' && (end = strchr(p, '}')) != NULL)
            e = cJSON_ParseWithLength(p, (size_t)(end - p) + 1);
        if (!cJSON_IsObject(e)) {               /* cut off: that he had it is certain, how is not */
            cJSON_Delete(e);
            e = cJSON_CreateObject();
            cJSON_AddStringToObject(e, "casual", "damaged_file");
        }
        cJSON_AddItemToObject(unlocked_of(t), k_list[i].event, e);
    }
    if ((text = strstr(text, "\"marks\"")) != NULL) {  /* "key": 1, ... */
        cJSON *marks = cJSON_AddObjectToObject(t, "marks");
        const char *a = strchr(text, '{'), *b;
        while (a && (a = strchr(a, '"')) != NULL && (b = strchr(a + 1, '"')) != NULL) {
            char name[128];
            if (b - a - 1 > 0 && b - a - 1 < (int)sizeof name && b[1] == ':') {
                snprintf(name, sizeof name, "%.*s", (int)(b - a - 1), a + 1);
                cJSON_AddNumberToObject(marks, name, 1);
            }
            a = b + 1;
        }
    }
    return t;
}

static int entry_flags(const cJSON *e)
{
    return HAVE | (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(e, "from_save")) ? FROM_SAVE : 0)
        | (cJSON_GetObjectItemCaseSensitive(e, "casual") ? CASUAL : 0)
        | (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(e, "sent")) ? SENT : 0);
}

/* What `from` has and s_tree has not, or only from a save or casual. */
static int merge(const cJSON *from)
{
    const cJSON *e;
    cJSON *u = unlocked_of(s_tree);
    int n = 0;
    cJSON_ArrayForEach(e, unlocked_of(from)) {
        const cJSON *mine = cJSON_GetObjectItemCaseSensitive(u, e->string);
        if (mine && (!(entry_flags(mine) & (FROM_SAVE | CASUAL)) || (entry_flags(e) & (FROM_SAVE | CASUAL))))
            continue;
        if (mine)
            cJSON_DeleteItemFromObjectCaseSensitive(u, e->string);
        cJSON_AddItemToObject(u, e->string, cJSON_Duplicate(e, 1));
        n++;
    }
    return n;
}

/* s_tree -> s_kept, for what the game's side does not know yet. */
static void tell_state(void)
{
    int i;
    AcquireSRWLockExclusive(&s_lock);
    for (i = 0; i < N_ACH; i++) {
        const cJSON *e = cJSON_GetObjectItemCaseSensitive(unlocked_of(s_tree), k_list[i].event);
        const cJSON *d = cJSON_GetObjectItemCaseSensitive(e, "date");
        if (!e || (s_kept[i] & HAVE))
            continue;
        s_kept[i] = entry_flags(e);
        snprintf(s_date[i], sizeof s_date[i], "%s", cJSON_IsString(d) ? d->valuestring : "");
    }
    ReleaseSRWLockExclusive(&s_lock);
}

/* Reads the file into s_tree, beside what is there. 1 = read or there is none, 0 = there is one
 * and it cannot be read now. *change: the file on the disk is not as it should be. *text: a good
 * file's contents (free it). */
static int take_file(int *change, char **text)
{
    pchar p[PATHS];
    int missing, bak_missing;
    char *t = read_file(s_file, &missing), *b;
    cJSON *tree;
    *text = NULL;
    if (!t && !missing)
        return 0;
    tree = t ? cJSON_Parse(t) : NULL;
    if (unlocked_of(tree)) {
        merge(tree);
        take_marks(tree);
        cJSON_Delete(tree);
        *text = t;
        return 1;
    }
    cJSON_Delete(tree);
    if (t) {                                    /* damaged */
        char when[24], name[48];
        int i;
        tree = salvage(t);
        merge(tree);
        take_marks(tree);
        log_msg(LOG_WARN, "ACH", "the achievements file is damaged: %d unlocks read from it, and it is set aside",
                cJSON_GetArraySize(unlocked_of(tree)));
        cJSON_Delete(tree);
        free(t);
        now_text(when);
        for (i = 0; when[i]; i++)
            if (when[i] == ' ' || when[i] == ':')
                when[i] = '-';
        snprintf(name, sizeof name, ".damaged-%s", when);
        replace_file(s_file, beside(p, name));
        *change = 1;
    }
    b = read_file(beside(p, ".bak"), &bak_missing);
    tree = b ? cJSON_Parse(b) : NULL;
    if (unlocked_of(tree) && merge(tree)) {
        log_msg(LOG_WARN, "ACH", "unlocks taken from the achievements file's last copy");
        *change = 1;
    }
    take_marks(tree);
    cJSON_Delete(tree);
    free(b);
    return 1;
}

/* 0 = not now. The file is read again first: a second game may have written it since. */
static int save_file(void)
{
    pchar tmp[PATHS], bak[PATHS];
    char suffix[32], *old, *text;
    int change = 0, ok;
    if (!s_file[0] || s_dry)
        return 1;
    if (!take_file(&change, &old))
        return 0;
    tell_state();
    if (old)
        write_file(beside(bak, ".bak"), old);
    free(old);
    tree_marks();
    text = cJSON_Print(s_tree);
    snprintf(suffix, sizeof suffix, ".new-%lu", (unsigned long)GetCurrentProcessId());
    beside(tmp, suffix);
    ok = text && write_file(tmp, text) && replace_file(tmp, s_file);
    if (!ok)
#ifdef _WIN32
        _wremove(tmp);
#else
        remove(tmp);
#endif
    cJSON_free(text);
    return ok;
}

/* An achievement as it is kept now, into s_tree. */
static void tree_set(int i)
{
    cJSON *e = cJSON_CreateObject(), *u = unlocked_of(s_tree);
    char date[24], casual[32];
    int kept;
    AcquireSRWLockShared(&s_lock);
    kept = s_kept[i];
    memcpy(date, s_date[i], sizeof date);
    memcpy(casual, s_casual, sizeof casual);
    ReleaseSRWLockShared(&s_lock);
    cJSON_AddStringToObject(e, "title", k_list[i].title);
    cJSON_AddStringToObject(e, "date", date);
    if (kept & FROM_SAVE)
        cJSON_AddBoolToObject(e, "from_save", 1);
    if (kept & CASUAL)
        cJSON_AddStringToObject(e, "casual", casual[0] ? casual : "yes");
    if (kept & SENT)
        cJSON_AddBoolToObject(e, "sent", 1);
    cJSON_DeleteItemFromObjectCaseSensitive(u, k_list[i].event);
    cJSON_AddItemToObject(u, k_list[i].event, e);
}

/* ---- the worker -------------------------------------------------------------- */

static int s_pop[N_ACH], s_npop, s_from_save;
static ULONGLONG s_pop_until, s_from_save_at;

static void popup(const char *text)
{
    xbox_FramebufferToast(text, 5000);
    s_pop_until = GetTickCount64() + 5300;
}

/* One at a time, 5 s each, not over the boot or the F1 menu. What a save had is one pop-up. */
static void popups(void)
{
    char text[200];
    ULONGLONG now = GetTickCount64();
    if (!s_npop && !s_from_save)
        return;
    if (!s_popups || rl_ach_quiet_toasts()) {   /* off, or RecompLauncher shows its own */
        s_npop = s_from_save = 0;
        return;
    }
    if (now < s_pop_until || !ssx3_PastBoot() || ssx3_SettingsMenuOpen())
        return;
    if (s_npop) {
        int i = s_pop[0];
        memmove(s_pop, s_pop + 1, (size_t)--s_npop * sizeof s_pop[0]);
        snprintf(text, sizeof text, "Achievement: %s (%d points)\n%s", k_list[i].title, k_list[i].points,
                 k_list[i].description);
        if (strlen(k_list[i].description) > 42) {   /* on two lines: a wide panel gets small letters */
            char *p = strchr(text, '\n') + 1, *q = p + strlen(p) / 2;
            while (*q && *q != ' ')
                q++;
            if (*q)
                *q = '\n';
        }
        popup(text);
    } else if (now - s_from_save_at > 1500) {
        snprintf(text, sizeof text, "%d achievement%s from your save\nPress F1 to see the list", s_from_save,
                 s_from_save == 1 ? "" : "s");
        s_from_save = 0;
        popup(text);
    }
}

/* The first time in a session, once the key's own message has been read. */
static void cheat_message(void)
{
    static ULONGLONG at;
    static int done;
    if (done || !s_cheat_say || s_dry || s_off || s_session_cheat[0])
        return;
    if (!at)
        at = GetTickCount64() + 1500;
    if (GetTickCount64() < at)
        return;
    done = 1;
    xbox_FramebufferOsd("Cheat on: no achievements in this event");
}

static void frames_to(LONG step)
{
    static LONG done;
    for (; done < step; done++)
        rl_ach_frame();
}

/* One queued item; 1 when the file has to be written. */
static int take(const struct item *q)
{
    frames_to(q->step);
    switch (q->kind) {
    case Q_CASUAL:
        rl_ach_casual(q->name);
        return 0;
    case Q_LOADED:
        rl_ach_save_loaded();
        return 0;
    case Q_EARLIER:
        rl_ach_event_earlier(q->name);
        break;
    default:
        rl_ach_event(q->name);
        break;
    }
    if (q->i < 0)
        return 0;
    if (q->fresh && q->kind == Q_EARLIER) {
        s_from_save++;
        s_from_save_at = GetTickCount64();
    } else if (q->fresh && s_npop < N_ACH) {
        s_pop[s_npop++] = q->i;
    }
    AcquireSRWLockExclusive(&s_lock);
    if (q->kind == Q_EVENT && !(s_kept[q->i] & (CASUAL | FROM_SAVE)) && rl_ach_connected())
        s_kept[q->i] |= SENT;
    ReleaseSRWLockExclusive(&s_lock);
    tree_set(q->i);
    return 1;
}

static DWORD WINAPI ach_thread(LPVOID start_dirty)
{
    static struct item batch[sizeof s_queue / sizeof s_queue[0]];
    int dirty = start_dirty != NULL, failed = 0, i, n;
    ULONGLONG retry = 0, presence = 0;
    char version[64], where[96];
    snprintf(version, sizeof version, "%s", SSX3_BUILD_COMMIT + (SSX3_BUILD_COMMIT[0] == 'v'));
    rl_ach_set_info("ssx3-recomp", version);
    if (s_dry && getenv("RL_SESSION"))
        log_msg(LOG_INFO, "ACH", "not connected to RecompLauncher (RECOMP_ACH_ALLOW_CHEATS)");
    else if (!s_off && rl_ach_init("", NULL, NULL))
        log_msg(LOG_INFO, "ACH", "connected to RecompLauncher");
    for (i = 0; i < N_ACH && !s_off; i++)       /* what was unlocked without it, or before */
        if (s_kept[i] & HAVE)
            rl_ach_event_earlier(k_list[i].event);
    for (;;) {
        int quit = s_quit != 0;
        ULONGLONG now = GetTickCount64();
        AcquireSRWLockExclusive(&s_lock);
        n = s_nqueue;
        memcpy(batch, s_queue, (size_t)n * sizeof batch[0]);
        s_nqueue = 0;
        ReleaseSRWLockExclusive(&s_lock);
        for (i = 0; i < n; i++)
            dirty |= take(&batch[i]);
        frames_to(s_step);
        dirty |= s_marks_dirty != 0;
        if (dirty && (now >= retry || quit)) {
            if (save_file()) {
                dirty = failed = 0;
            } else {
                if (!failed++)
                    log_msg(LOG_WARN, "ACH", "the achievements file could not be written: tried again every 10 s");
                retry = now + 10000;
            }
        }
        if (quit)
            break;
        popups();
        cheat_message();
        if (now >= presence) {
            presence = now + 1000;
            if (ssx3_PresenceNow(where, sizeof where))
                rl_ach_presence(where);         /* sent only when it changes */
        }
        Sleep(50);
    }
    rl_ach_shutdown();
    InterlockedExchange(&s_done, 1);
    return 0;
}

/* ---- start and end ----------------------------------------------------------- */

/* Beside the UDATA folder the game uses, wherever the toolkit put that. */
static void find_place(void)
{
    static const char name[] = "ssx3-achievements.json";
    size_t n = 0, i;
#ifdef _WIN32
    const WCHAR *own = _wgetenv(L"RECOMP_ACH_FILE");
#else
    const char *own = getenv("RECOMP_ACH_FILE");
#endif
    const size_t max = sizeof s_file / sizeof s_file[0];
    if (own && *own) {
        while (own[n] && n < max - 1)
            n++;
        memcpy(s_file, own, n * sizeof own[0]);
        s_file[n] = 0;
        return;
    }
    if (!xbox_translate_path("\\Device\\Harddisk0\\Partition1\\UDATA", s_file, (DWORD)(max - sizeof name))) {
        s_file[0] = 0;
        return;
    }
    while (s_file[n])
        n++;
    while (n && PSEP(s_file[n - 1]))
        n--;
    while (n && !PSEP(s_file[n - 1]))
        n--;
    for (i = 0; i < sizeof name; i++)
        s_file[n + i] = (pchar)name[i];
}

static int mod_has(char *path)
{
    FILE *f = fopen(path, "rb");
    if (f)
        fclose(f);
    return f != NULL;
}

/* Test tools that are on for the whole session (the cheats call ssx3_AchCheat while they are
 * used), and mods. */
static void tools_at_start(void)
{
    static const struct { const char *env, *kind; } k_env[] = {
        {"RECOMP_PAD_LIVE", "input"}, {"RECOMP_PAD_SCRIPT", "input"}, {"RECOMP_PAD_PRESS", "input"},
        {"RECOMP_AUTONAV", "input"}, {"RECOMP_HF_TIMER_DIV", "speed"},
    };
    /* the game's rules, riders and courses; not its sound, textures, texts or movies */
    static const char *const k_data[] = {
        "data/be/Global.dbl", "data/be/ModeChal.dbl", "data/be/behiloc.dbl", "data/be/charDB.dbl",
        "data/be/rwrdxbx.dat", "data/be/statDB.dbl", "data/scripts/scdat.big", "data/worlds/bam.big",
    };
    char path[1024];
    int i;
    for (i = 0; i < (int)(sizeof k_env / sizeof k_env[0]); i++) {
        const char *e = getenv(k_env[i].env);
        if (e && *e && strcmp(e, "0"))
            ssx3_AchCheat(k_env[i].kind);
    }
    for (i = 0; xbox_mods_count() && i < (int)(sizeof k_data / sizeof k_data[0]); i++)
        if (xbox_mods_lookup(k_data[i], path, sizeof path, mod_has))
            ssx3_AchCasual("data_mod");
}

void ssx3_AchStart(void)
{
    const char *e = getenv("RECOMP_ACHIEVEMENTS");
    int change = 0, have, total, readable;
    char *text = NULL;
    HANDLE th;
    s_off = e && *e == '0';
    if ((e = getenv("RECOMP_ACH_POPUPS")) != NULL && *e == '0')
        s_popups = 0;
    s_dry = (e = getenv("RECOMP_ACH_ALLOW_CHEATS")) != NULL && *e && *e != '0';
    s_launcher = !s_dry && !s_off && (e = getenv("RL_SESSION")) != NULL && *e;
    find("");                                   /* makes its table */
    s_tree = new_tree();
    find_place();
    readable = !s_file[0] || take_file(&change, &text);
    free(text);
    if (!readable)
        log_msg(LOG_WARN, "ACH", "the achievements file cannot be read now: tried again before it is written");
    tell_state();
    s_on = 1;
    have = ssx3_AchCount(&total, NULL, NULL);
    if (s_off)
        log_msg(LOG_INFO, "ACH", "achievements are off (RECOMP_ACHIEVEMENTS=0)");
    else
        log_msg(LOG_INFO, "ACH", "%d of %d achievements unlocked%s", have, total,
            s_dry ? "; new ones are not kept (RECOMP_ACH_ALLOW_CHEATS)" : s_file[0] ? "" : "; no place to keep new ones");
    tools_at_start();
    th = CreateThread(NULL, 0, ach_thread, change ? &s_tree : NULL, 0, NULL);
    if (th) {
        InterlockedExchange(&s_running, 1);
        CloseHandle(th);
    }
}

/* Also from the crash handler, where the worker may never answer: at most half a second. */
void ssx3_AchShutdown(void)
{
    int i;
    if (!s_running || InterlockedExchange(&s_quit, 1))
        return;
    for (i = 0; i < 100 && !s_done; i++)
        Sleep(5);
}

/* ---- the F1 menu ------------------------------------------------------------- */

int ssx3_AchOn(void) { return s_on && !s_off; }
int ssx3_AchPopupsOn(void) { return s_popups != 0; }

void ssx3_AchPopupsSet(int on)
{
    InterlockedExchange(&s_popups, on != 0);
    if (!on)
        xbox_FramebufferToast(NULL, 0);
}

int ssx3_AchCount(int *total, int *points, int *points_total)
{
    int i, n = 0, p = 0, all = 0;
    for (i = 0; i < N_ACH; i++) {
        all += k_list[i].points;
        if (s_kept[i] & HAVE) {
            n++;
            p += k_list[i].points;
        }
    }
    if (total) *total = N_ACH;
    if (points) *points = p;
    if (points_total) *points_total = all;
    return n;
}

int ssx3_AchInfo(int i, struct ssx3_ach_info *out)
{
    if (i < 0 || i >= N_ACH)
        return 0;
    out->title = k_list[i].title;
    out->description = k_list[i].description;
    out->points = k_list[i].points;
    AcquireSRWLockShared(&s_lock);
    out->have = s_kept[i] & HAVE;
    snprintf(out->note, sizeof out->note, "%.10s%s%s", s_date[i],
             s_kept[i] & FROM_SAVE ? ", from an older save" : "", s_kept[i] & CASUAL ? ", casual" : "");
    ReleaseSRWLockShared(&s_lock);
    return 1;
}
