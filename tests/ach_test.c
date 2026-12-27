/* The achievements core (src/achievements.c) without the game: what is unlocked, what stays
 * unlocked over restarts, kills and damaged files, and that a cheat gives nothing, also not later.
 * Every line of main() is one start of the "game": this program again, with the steps as its
 * arguments. Run in an empty folder of its own under the build folder. */
#define _GNU_SOURCE
#include "achievements.h"
#include "log.h"
#include "platform/win32_compat.h"
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* ---- the game around it ---- */
static int s_ride = -1, s_f7, s_toasts, s_osd;
static char s_toast[256];
void log_msg(int level, const char *cat, const char *fmt, ...)
{
    va_list ap;
    (void)level; (void)cat;
    va_start(ap, fmt);
    fputs("      ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
}
void xbox_FramebufferToast(const char *text, unsigned ms)
{
    (void)ms;
    if (text) {
        s_toasts++;
        snprintf(s_toast, sizeof s_toast, "%s", text);
    }
}
void xbox_FramebufferOsd(const char *text) { (void)text; s_osd++; }
int ssx3_SettingsMenuOpen(void) { return 0; }
int ssx3_PastBoot(void) { return 1; }
int ssx3_PresenceNow(char *out, size_t n) { snprintf(out, n, "In the menus"); return 1; }
int ssx3_RideNow(void) { return s_ride; }
int ssx3_BoostCheatKept(void) { return s_f7; }
int ssx3_AutopilotOn(void) { return 0; }
int ssx3_AiPilotOn(void) { return 0; }
BOOL xbox_translate_path(const char *p, char *out, DWORD n) { (void)p; snprintf(out, n, "saves/UDATA"); return 1; }
int xbox_mods_count(void) { return 0; }
int xbox_mods_lookup(const char *rel, char *out, size_t n, int (*exists)(char *)) { (void)rel; (void)out; (void)n; (void)exists; return 0; }
void ssx3_AchMedalsFrame(void) {}
void ssx3_AchTricksFrame(void) {}
void ssx3_AchWorldFrame(void) {}

static int session(int argc, char **argv)
{
    int i, bad = 0;
    ssx3_AchStart();
    for (i = 0; i < argc; i++) {
        char op[32] = "", arg[128] = "", *want;
        int got = -1;
        sscanf(argv[i], "%31[^=]=%127s", op, arg);
        want = strchr(arg, ':');
        if (want)
            *want++ = 0;
        if (!strcmp(op, "ride")) s_ride = atoi(arg);
        else if (!strcmp(op, "f7")) s_f7 = atoi(arg);
        else if (!strcmp(op, "ev")) ssx3_AchEvent(arg);
        else if (!strcmp(op, "early")) ssx3_AchEventEarlier(arg);
        else if (!strcmp(op, "casual")) ssx3_AchCasual(arg);
        else if (!strcmp(op, "cheat")) ssx3_AchCheat(arg);
        else if (!strcmp(op, "mark")) ssx3_AchMark(arg);
        else if (!strcmp(op, "unmark")) ssx3_AchUnmark(arg);
        else if (!strcmp(op, "wait")) usleep((useconds_t)atoi(arg) * 1000);
        else if (!strcmp(op, "kill")) { usleep(400000); kill(getpid(), SIGKILL); }
        else if (!strcmp(op, "has")) got = ssx3_AchHas(arg);
        else if (!strcmp(op, "marked")) got = ssx3_AchMarked(arg);
        else if (!strcmp(op, "cheated")) { got = ssx3_AchCheated(); want = arg; }
        else if (!strcmp(op, "count")) { got = ssx3_AchCount(NULL, NULL, NULL); want = arg; }
        else if (!strcmp(op, "toasts")) { got = s_toasts; want = arg; }
        else if (!strcmp(op, "osd")) { got = s_osd; want = arg; }
        else { fprintf(stderr, "what is %s?\n", argv[i]); return 1; }
        if (got >= 0 && got != atoi(want)) {
            fprintf(stderr, "  FAIL: %s is %d\n", argv[i], got);
            bad = 1;
        }
        ssx3_AchFrame();
    }
    ssx3_AchShutdown();
    return bad;
}

static const char *s_self;
static int s_bad;
static void start(const char *what, const char *steps)
{
    char cmd[8192];
    int r;
    fprintf(stderr, "- %s\n", what);
    snprintf(cmd, sizeof cmd, "%s %s", s_self, steps);
    r = system(cmd);
    if (r != 0 && !strstr(steps, "kill")) {
        fprintf(stderr, "  FAILED: %s\n", what);
        s_bad = 1;
    }
}

#define FILE_ "saves/ssx3-achievements.json"
static void file_has(const char *text, int want)
{
    static char b[65536];
    FILE *f = fopen(FILE_, "r");
    size_t n = f ? fread(b, 1, sizeof b - 1, f) : 0;
    if (f) fclose(f);
    b[n] = 0;
    if ((strstr(b, text) != NULL) != want) {
        fprintf(stderr, "  FAIL: %s %s in the file:\n%s\n", text, want ? "is not" : "is", b);
        s_bad = 1;
    }
}

int main(int argc, char **argv)
{
    char dir[] = "ach_test_XXXXXX", self[4096];
    if (argc > 1)
        return session(argc - 1, argv + 1);
    if (!realpath(argv[0], self) || !mkdtemp(dir) || chdir(dir) || mkdir("saves", 0755))
        return 1;
    s_self = self;
    unsetenv("RECOMP_ACH_FILE"); unsetenv("RECOMP_ACHIEVEMENTS"); unsetenv("RL_SESSION");
    setenv("RECOMP_ACH_POPUPS", "1", 1);

    start("nothing yet, then one", "count=0 ride=0 ev=first_race ev=first_race has=first_race:1 wait=200 toasts=1");
    start("still there, no second pop-up", "count=1 has=first_race:1 ride=0 ev=first_race wait=200 toasts=0");
    start("killed right after one", "ride=0 ev=first_medal kill=1");
    start("the kill lost nothing", "count=2 has=first_medal:1");
    start("from a save, then earned", "early=first_gold count=3 has=first_gold:1");
    file_has("from_save", 1);
    start("a save's can be earned again", "has=first_gold:0 ride=0 ev=first_gold wait=200 toasts=0");
    file_has("from_save", 0);
    start("casual, then for real", "casual=my_rules ride=0 ev=peak1_done");
    file_has("my_rules", 1);
    start("", "has=peak1_done:0 ride=0 ev=peak1_done");
    file_has("my_rules", 0);

    start("F7: nothing, also not when it goes off before the finish",
          "count=4 ride=1 f7=1 cheat=boost cheated=1 f7=0 ev=peak2_done cheated=1 has=peak2_done:0 count=4"
          " mark=medal/p/3/1 ride=-1 cheated=1 ev=peak2_done wait=1800 osd=1 count=4");
    start("the next start: the mark is there, unlocks count again",
          "marked=medal/p/3/1:1 marked=medal/p/3/2:0 cheated=0 ride=1 cheated=0 unmark=medal/p/3/1 marked=medal/p/3/1:0");
    start("taken off for good", "marked=medal/p/3/1:0");
    file_has("medal/p/3/1", 0);
    start("a new ride is clean, unless the cheat is still on",
          "ride=1 cheat=pilot cheated=1 ride=-3 cheated=1 ride=1 wait=1 cheated=0 f7=1 ride=17 wait=1 ride=2 wait=1 cheated=1");
    start("the debug menu's rides", "ride=-2 wait=1 ride=1 wait=1 cheated=1 ride=-1 wait=1 ride=2 wait=1 cheated=1");
    start("the money key is no cheat for the ride", "ride=1 wait=1 cheat=money cheated=0 mark=money/p/1");
    setenv("RECOMP_PAD_LIVE", "x", 1);
    start("scripted input", "ride=1 cheated=1 ev=peak3_done count=4");
    setenv("RECOMP_ACH_ALLOW_CHEATS", "1", 1);
    start("allowed for tests, not kept", "ride=1 cheat=boost cheated=0 ev=peak3_done mark=x/y count=5 wait=200 toasts=1");
    unsetenv("RECOMP_ACH_ALLOW_CHEATS");
    unsetenv("RECOMP_PAD_LIVE");
    start("", "count=4 marked=x/y:0");
    file_has("peak3_done", 0);
    setenv("RECOMP_ACHIEVEMENTS", "0", 1);
    start("turned off: no unlocks, but a cheat is still remembered",
          "ride=1 cheat=boost cheated=1 mark=off/a ride=-1 ride=2 wait=1 ev=peak3_done early=all_gold wait=200 toasts=0 osd=0");
    unsetenv("RECOMP_ACHIEVEMENTS");
    start("", "count=4 marked=off/a:1 has=peak3_done:0 has=all_gold:0 unmark=off/a");

    if (system("head -c 330 " FILE_ " > t && mv t " FILE_ " && rm -f " FILE_ ".bak"))
        return 1;
    start("a cut-off file: what can be read stays", "ride=0 ev=peak3_done");
    file_has("first_race", 1);
    file_has("peak3_done", 1);
    if (system("ls saves | grep -q damaged"))
        s_bad = 1, fprintf(stderr, "  FAIL: the damaged file is gone\n");
    start("", "mark=a/b/c mark=d/e/f");
    if (system("sed -i 's/^{/{{/' " FILE_ " && rm -f " FILE_ ".bak"))
        return 1;
    start("marks in a damaged file", "marked=a/b/c:1 marked=d/e/f:1 marked=first_race:0 has=first_race:1");
    start("", "ride=0 ev=all_peaks_done");
    if (system(": > " FILE_))
        return 1;
    start("an empty file: the last copy", "has=first_race:1 marked=a/b/c:1 wait=200");
    if (system("rm " FILE_))
        return 1;
    start("no file: the last copy", "has=first_race:1 marked=a/b/c:1");
    if (system("sed -i 's/\"unlocked\":[[:space:]]*{/\"unlocked\": {\"from_the_future\": {\"date\": \"2030\"},/' " FILE_))
        return 1;
    start("a name this list has not stays", "ride=0 ev=earnings_goal");
    file_has("from_the_future", 1);
    if (system("rm -f " FILE_ "* && mkdir " FILE_))
        return 1;
    start("a place that cannot be written: the game goes on", "ride=0 ev=first_race has=first_race:1");
    if (!s_bad && chdir("..") == 0) {
        char rm[64];
        snprintf(rm, sizeof rm, "rm -r %s", dir);
        s_bad = system(rm) != 0;
    }
    fprintf(stderr, s_bad ? "FAILED (%s)\n" : "ok\n", dir);
    return s_bad;
}
