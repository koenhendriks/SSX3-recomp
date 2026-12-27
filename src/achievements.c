/* achievements.c - see achievements.h. */
#include "achievements.h"
#include "log.h"
#include <stdlib.h>
#include <string.h>

static const char *s_have[64];
static int s_nhave;

int ssx3_AchHas(const char *name)
{
    int i;
    for (i = 0; i < s_nhave; i++)
        if (!strcmp(s_have[i], name))
            return 1;
    return 0;
}

/* Stub until ach-core's is merged: a cheat on at any moment since the event or
 * free ride was entered; RECOMP_ACH_ALLOW_CHEATS=1 lets tests through. */
int ssx3_AchCheated(void)
{
    extern int ssx3_BoostCheatOn(void), ssx3_AutopilotOn(void);
    extern volatile int g_ssx3_event_entries;
    static int allow = -1, pilot, cheated, entry;
    if (allow < 0) {
        const char *e = getenv("RECOMP_ACH_ALLOW_CHEATS"), *p = getenv("RECOMP_AI_PILOT");
        allow = e && *e && *e != '0';
        pilot = p && *p && *p != '0';
    }
    if (entry != g_ssx3_event_entries) {
        entry = g_ssx3_event_entries;
        cheated = 0;
    }
    cheated |= pilot || ssx3_BoostCheatOn() || ssx3_AutopilotOn();
    return cheated && !allow;
}

static void add(const char *name, int earlier)
{
    if (ssx3_AchHas(name) || s_nhave == 64)
        return;
    s_have[s_nhave++] = name;
    log_msg(LOG_INFO, "ACH", "%s%s", name, earlier ? " (the save had it)" : "");
}

void ssx3_AchEvent(const char *name)
{
    if (!ssx3_AchCheated())
        add(name, 0);
}

void ssx3_AchEventEarlier(const char *name) { add(name, 1); }

void ssx3_AchCasual(const char *reason)
{
    log_msg(LOG_DEBUG, "ACH", "casual: %s", reason);
}

void ssx3_AchFrame(void)
{
    ssx3_AchMedalsFrame();
    ssx3_AchTricksFrame();
    ssx3_AchWorldFrame();
}
