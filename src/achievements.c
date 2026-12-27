/* achievements.c - see achievements.h. */
#include "achievements.h"
#include "log.h"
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

static void add(const char *name, int earlier)
{
    if (ssx3_AchHas(name) || s_nhave == 64)
        return;
    s_have[s_nhave++] = name;
    log_msg(LOG_INFO, "ACH", "%s%s", name, earlier ? " (the save had it)" : "");
}

void ssx3_AchEvent(const char *name) { add(name, 0); }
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
