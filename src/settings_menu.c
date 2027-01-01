/*
 * In-game settings menu (2026-12-06): the launcher's settings that can change
 * while playing, plus the live toggles (F4-F8), on an overlay.
 *
 *   F1, or Back + Start on a controller, opens and closes it.
 *   Up / Down picks a line, Left / Right (or Enter / A) changes it,
 *   Esc / B closes. Opening it during a race pauses the game first.
 *
 * While it is open the game sees every pad at rest (xbox_InputSetBlocked);
 * the menu reads the keyboard keys and the controllers itself. Render
 * settings go to the render thread (ssx3_LiveRender, vkr_backend.c), applied
 * at the next frame; the rest take effect at once. Lines marked "next start"
 * only change what "Save as launcher defaults" writes to launcher.ini (the
 * launcher passes them on at the next Play). Every change is logged as
 * INFO [SETTINGS] "menu: ...". Polled from mark.c's input thread (50 ms).
 * "Achievements: 12 of 50" opens a page of its own with the list.
 */
#include "achievements.h"
#include "log.h"
#ifdef _WIN32
#include <windows.h>
#include <xinput.h>
#else
#include "platform/win32_compat.h"
#include <strings.h>
#include <unistd.h>
#endif
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int xbox_FramebufferKeyPresses(int vk);
extern int xbox_FramebufferKeyDown(int vk);
extern void xbox_FramebufferMenu(const char *text);
extern void xbox_FramebufferOsd(const char *text);
extern void xbox_FramebufferHint(const char *text, unsigned ms);
extern int ssx3_SettingsFileOn(void);                /* settings_file.c */
extern void ssx3_SettingsFileGet(const char *want, char *out, size_t n);
extern int ssx3_SettingsFileSet(const char *const *names, const char *const *values, int count);
extern int ssx3_PastBoot(void);                      /* game_state.c */
extern void xbox_FramebufferSetFpsOverlay(int on);
extern int xbox_FramebufferFpsOverlayOn(void);
extern void xbox_FramebufferSetFullscreen(int on);
extern int xbox_FramebufferIsFullscreen(void);
extern void xbox_InputSetBlocked(int on);
extern int xbox_PadInject(const char *line);
extern uint32_t xbox_TickCountMs(void);

extern void ssx3_LiveRender(int what, int value);    /* src/vk/vkr_backend.c */
extern int ssx3_LiveHdTextures(int on);
extern int ssx3_LiveHdTexturesOn(void);
extern void ssx3_LiveShadows(int on);
extern int ssx3_LiveShadowsOn(void);
extern void ssx3_LiveHudEdges(int on);
extern int ssx3_LiveHudEdgesOn(void);
extern void ssx3_LiveMenuStretch(int on);            /* ssx3_overrides.c */
extern int ssx3_LiveMenuStretchOn(void);
extern void ssx3_LiveDrawDistSet(float mul);         /* ssx3_overrides.c */
extern void ssx3_DrawDist(float *setting, float *in_use);
extern void ssx3_LiveLodDistSet(float mul);
extern float ssx3_LodDist(void);
extern int ssx3_BoostCheatToggle(void);
extern int ssx3_BoostCheatKept(void);
extern int ssx3_InGameMenuUp(void);
extern int ssx3_InGameNow(void);                     /* game_state.c */
extern void ssx3_LiveCamera(int on);                 /* camera_mode.c */
extern int ssx3_LiveCameraOn(void);
extern int ssx3_AutopilotToggle(void);               /* autopilot.c */
extern int ssx3_AutopilotOn(void);

#define K_F1     0x70
#define K_UP     0x26
#define K_DOWN   0x28
#define K_LEFT   0x25
#define K_RIGHT  0x27
#define K_RETURN 0x0D
#define K_ESCAPE 0x1B

enum {
    I_RES, I_MSAA, I_ANISO, I_DRAW, I_LOD, I_SHADOWS, I_SHADOWQ, I_HDTEX, I_MBLUR, I_CRT, I_CAM,
    I_HUD, I_MENUS, I_FPS, I_FULL, I_FRATE, I_AUDIO, I_LOG, I_BOOST, I_AUTO,
    I_ACHPOP, I_ACH, I_SAVE, I_CLOSE, I_COUNT
};

static const char *const k_onoff[] = {"Off", "On"};
static const char *const k_res[] = {"Auto", "480p", "720p", "1080p", "1440p", "2160p"};
static const int k_res_h[] = {0, 480, 720, 1080, 1440, 2160};
static const char *const k_msaa[] = {"Off", "2x", "4x", "8x"};
static const int k_msaa_n[] = {1, 2, 4, 8};
static const char *const k_aniso[] = {"Trilinear", "4x", "8x", "16x"};
static const int k_aniso_n[] = {0, 4, 8, 16};
static const char *const k_draw[] = {"Normal 1x", "Far 1.5x", "Maximum 2x"};
static const float k_draw_mul[] = {1.0f, 1.5f, 2.0f};
static const char *const k_lod[] = {"100%", "125%", "150%", "175%", "200%", "225%", "250%", "275%", "300%"};
static const char *const k_shadowq[] = {"Original", "High", "Ultra"};
/* RECOMP_FPS, same order as the launcher's Frame rate list (launcher.ini) */
static const char *const k_frate[] = {"60", "120", "144", "165", "240", "Unlimited"};
static const int k_frate_n[] = {60, 120, 144, 165, 240, 0};
static const char *const k_audio[] = {"Stereo", "5.1 surround"};
static const char *const k_log[] = {"Errors", "Warnings", "Normal", "Detailed", "Everything"};

static const struct item {
    const char *label, *ini;            /* ini: launcher.ini key, NULL = not saved */
    const char *const *values;
    int count, next_start;
    int def;                            /* the launcher's default (its k_settings) */
} k_items[I_COUNT] = {
    [I_RES]     = {"Resolution", "resolution", k_res, 6, 0},
    [I_MSAA]    = {"Anti-aliasing", "msaa", k_msaa, 4, 0, 2},
    [I_ANISO]   = {"Texture filtering", "aniso", k_aniso, 4, 0, 3},
    [I_DRAW]    = {"Draw distance", "draw_distance", k_draw, 3, 0, 1},
    [I_LOD]     = {"LOD distance", "lod_distance", k_lod, 9, 0},
    [I_SHADOWS] = {"Rider shadows", NULL, k_onoff, 2, 0},
    [I_SHADOWQ] = {"Shadow quality", "shadows", k_shadowq, 3, 1, 1},
    [I_HDTEX]   = {"HD textures", "hd_textures", k_onoff, 2, 0, 1},
    [I_MBLUR]   = {"Motion blur", "motion_blur", k_onoff, 2, 0},
    [I_CRT]     = {"CRT filter", "crt", k_onoff, 2, 0},
    [I_CAM]     = {"Modern camera", "modern_camera", k_onoff, 2, 0},
    [I_HUD]     = {"HUD at screen edges", "hud_edges", k_onoff, 2, 0, 1},
    [I_MENUS]   = {"Menus fill screen", "menu_stretch", k_onoff, 2, 0},
    [I_FPS]     = {"FPS counter", "fps_counter", k_onoff, 2, 0},
    [I_FULL]    = {"Fullscreen", "fullscreen", k_onoff, 2, 0},
    [I_FRATE]   = {"Frame rate", "frame_rate", k_frate, 6, 1},
    [I_AUDIO]   = {"Audio output", "audio_output", k_audio, 2, 1},
    [I_LOG]     = {"Log detail", "log_level", k_log, 5, 0, 2},
    [I_BOOST]   = {"Boost cheat", NULL, k_onoff, 2, 0},
    [I_AUTO]    = {"Autopilot", NULL, k_onoff, 2, 0},
    [I_ACHPOP]  = {"Achievement pop-ups", "ach_popups", k_onoff, 2, 0, 1},
    [I_ACH]     = {"Achievements", NULL, NULL, 0, 0},
    [I_SAVE]    = {"Save as launcher defaults", NULL, NULL, 0, 0},
    [I_CLOSE]   = {"Close", NULL, NULL, 0, 0},
};

/* Rows that do something on this system: images between the game's frames
 * need the Windows presenter's shared textures, 5.1 needs XAudio2. */
static int row_works(int i)
{
    if (i == I_ACHPOP || i == I_ACH)
        return ssx3_AchOn();
#ifdef _WIN32
    (void)i;
    return 1;
#else
    return i != I_FRATE && i != I_AUDIO;
#endif
}

/* The same settings in RecompLauncher's file (settings_file.c): the values as
 * recomplauncher.json has them, in the order of k_items[].values. A default is
 * written as "auto". Keep the two in step. */
static const struct { const char *name, *values[9]; } k_file[I_COUNT] = {
    [I_RES]     = {"RECOMP_RES", {"auto", "480", "720", "1080", "1440", "2160"}},
    [I_MSAA]    = {"RECOMP_MSAA", {"0", "2", "4", "8"}},
    [I_ANISO]   = {"RECOMP_ANISO", {"0", "4", "8", "16"}},
    [I_DRAW]    = {"RECOMP_DRAW_DIST", {"1", "1.5", "2"}},
    [I_LOD]     = {"RECOMP_LOD_DIST", {"1", "1.25", "1.5", "1.75", "2", "2.25", "2.5", "2.75", "3"}},
    [I_SHADOWQ] = {"RECOMP_SHADOW_RES", {"1", "4", "8"}},
    [I_HDTEX]   = {"RECOMP_HDTEX", {"0", "1"}},
    [I_MBLUR]   = {"RECOMP_MBLUR", {"0", "0.5"}},
    [I_CRT]     = {"RECOMP_CRT", {"0", "1"}},
    [I_CAM]     = {"RECOMP_CAM", {"0", "1"}},
    [I_HUD]     = {"RECOMP_HUD_EDGES", {"0", "1"}},
    [I_MENUS]   = {"RECOMP_MENU_STRETCH", {"0", "1"}},
    [I_FPS]     = {"RECOMP_FPS_OVERLAY", {"0", "1"}},
    [I_FULL]    = {"RECOMP_FULLSCREEN", {"0", "1"}},
    [I_FRATE]   = {"RECOMP_FPS", {"60", "120", "144", "165", "240", "0"}},
    [I_AUDIO]   = {"RECOMP_AUDIO_CHANNELS", {"2", "6"}},
    [I_LOG]     = {"RECOMP_LOG_LEVEL", {"error", "warn", "info", "debug", "trace"}},
    [I_ACHPOP]  = {"RECOMP_ACH_POPUPS", {"0", "1"}},
};

static int s_val[I_COUNT];
static int s_touched[I_COUNT];          /* changed in the menu since the last save */
static int s_def[I_COUNT];              /* what the launcher's defaults come out as on this PC */
static int s_inited, s_open, s_sel, s_release_wait;
static int s_list = -1;                 /* the achievements page: the entry chosen, -1 = not up */
static uint32_t s_pause_at;             /* tick to pause a live race at, 0 = none */
static char s_status[64];

#ifdef SSX3_AUTO_QUALITY
extern int ssx3_AutoPicked(const char *name);        /* auto_quality.c */
#else
static int ssx3_AutoPicked(const char *name) { (void)name; return 0; }
#endif

static int monitor_height(void)
{
#ifdef _WIN32
    int cy = GetSystemMetrics(SM_CYSCREEN);
    return cy >= 480 ? cy : 1080;
#else
    extern int xbox_FramebufferDisplaySize(int *w, int *h);     /* toolkit fb_present_sdl.c */
    int cx = 0, cy = 0;
    xbox_FramebufferDisplaySize(&cx, &cy);
    return cy >= 480 ? cy : 1080;
#endif
}

#ifdef _WIN32
#define PATH_SEP '\\'
#else
#define PATH_SEP '/'

/* The program's own path, 0 = unknown (as GetModuleFileNameA). */
static DWORD GetModuleFileNameA(void *module, char *out, DWORD n)
{
    (void)module;
#if defined(__linux__)
    {
        ssize_t r = readlink("/proc/self/exe", out, n - 1);
        if (r <= 0)
            return 0;
        out[r] = 0;
        return (DWORD)r;
    }
#elif defined(__APPLE__)
    {
        extern int _NSGetExecutablePath(char *buf, uint32_t *size);
        uint32_t sz = n;
        return _NSGetExecutablePath(out, &sz) == 0 ? (DWORD)strlen(out) : 0;
    }
#else
    (void)out; (void)n;
    return 0;
#endif
}

/* launcher.ini as launcher_sdl.c writes it: one section, key=value. The
 * value's place in a line that has this key, NULL otherwise. */
static char *ini_value(char *line, const char *key)
{
    size_t n = strlen(key);
    return strncasecmp(line, key, n) == 0 && line[n] == '=' ? line + n + 1 : NULL;
}

static int GetPrivateProfileIntA(const char *section, const char *key, int def, const char *path)
{
    char line[4096], *v;
    FILE *f = fopen(path, "r");
    (void)section;
    while (f && fgets(line, sizeof line, f))
        if ((v = ini_value(line, key)) != NULL && *v != '\n')
            def = atoi(v);
    if (f)
        fclose(f);
    return def;
}

static void WritePrivateProfileStringA(const char *section, const char *key, const char *val, const char *path)
{
    char line[4096], tmp[MAX_PATH + 8];
    FILE *in = fopen(path, "r"), *out;
    int done = 0, any = 0;
    snprintf(tmp, sizeof tmp, "%s.new", path);
    if ((out = fopen(tmp, "w")) != NULL) {
        while (in && fgets(line, sizeof line, in)) {
            any = 1;
            if (!ini_value(line, key))
                fputs(line, out);
            else if (!done++)
                fprintf(out, "%s=%s\n", key, val);
        }
        if (!any)
            fprintf(out, "[%s]\n", section);
        if (!done)
            fprintf(out, "%s=%s\n", key, val);
        if (fclose(out) == 0)
            rename(tmp, path);
    }
    if (in)
        fclose(in);
}
#endif

static void ini_path(char *out, size_t n)
{
    char exe[MAX_PATH], *s;
    const char *data = getenv("SSX3_DATA_DIR");     /* the SDL launcher's data folder, when it has one */
    DWORD len;
    if (data && *data) {
        snprintf(out, n, "%s/launcher.ini", data);
        return;
    }
    len = GetModuleFileNameA(NULL, exe, sizeof exe);
    if (!len || len >= sizeof exe) {
        snprintf(out, n, "launcher.ini");
        return;
    }
    s = strrchr(exe, PATH_SEP);
    if (s)
        s[1] = 0;
    snprintf(out, n, "%slauncher.ini", s ? exe : "");
}

static int env_int(const char *k, int d)
{
    const char *e = getenv(k);
    return e && *e ? atoi(e) : d;
}

static int env_on(const char *k, int d)
{
    const char *e = getenv(k);
    return e && *e ? e[0] != '0' : d;
}

static int pick(const int *list, int n, int v)
{
    int i, best = 0;
    for (i = 0; i < n; i++)
        if (list[i] <= v)
            best = i;
    return best;
}

/* What a setting is when the file says "auto". */
static int file_default(int i)
{
    const char *e;
    float d;
    switch (i) {
    case I_RES:  return 0;
    case I_FULL: return (e = getenv("RECOMPLAUNCHER_MODE")) != NULL && !strcmp(e, "bigpicture");
    case I_MSAA: return ssx3_AutoPicked("RECOMP_MSAA") ? pick(k_msaa_n, 4, env_int("RECOMP_MSAA", 4)) : k_items[i].def;
    case I_DRAW:
        if (!ssx3_AutoPicked("RECOMP_DRAW_DIST") || !(e = getenv("RECOMP_DRAW_DIST")))
            return k_items[i].def;
        d = (float)atof(e);
        return d < 1.25f ? 0 : d < 1.75f ? 1 : 2;
    default:     return k_items[i].def;
    }
}

/* What the file says a setting is, -1 = a value the menu does not have. */
static int file_index(int i)
{
    char v[64];
    int k;
    ssx3_SettingsFileGet(k_file[i].name, v, sizeof v);
    if (!strcmp(v, "auto") || (i == I_RES && !strcmp(v, "monitor")))
        return file_default(i);
    for (k = 0; k < k_items[i].count; k++)
        if (!strcmp(v, k_file[i].values[k]))
            return k;
    return -1;
}

/* The values in use now: what the launcher passed, or the live state. */
static void read_current(void)
{
    char ini[MAX_PATH];
    int h = env_int("RECOMP_RES", 0), i;
    float dd, dd_now;
    ini_path(ini, sizeof ini);
    s_val[I_RES] = 0;
    for (i = 1; i < 6; i++)
        if (h == k_res_h[i])
            s_val[I_RES] = i;
    /* the monitor's height is also what Auto picked */
    if (h == monitor_height() && (GetPrivateProfileIntA("launcher", "resolution", 0, ini) == 0
                                  /* launcher.exe's simple window: always Auto */
                                  || GetPrivateProfileIntA("launcher", "advanced", 1, ini) == 0))
        s_val[I_RES] = 0;
    if (ssx3_SettingsFileOn() && (i = file_index(I_RES)) >= 0)
        s_val[I_RES] = i;
    s_val[I_MSAA] = pick(k_msaa_n, 4, env_int("RECOMP_MSAA", 4));
    s_val[I_ANISO] = pick(k_aniso_n, 4, env_int("RECOMP_ANISO", 16));
    ssx3_DrawDist(&dd, &dd_now);
    s_val[I_DRAW] = dd < 1.25f ? 0 : dd < 1.75f ? 1 : 2;
    s_val[I_LOD] = (int)((ssx3_LodDist() - 1.0f) * 4.0f + 0.5f);
    s_val[I_SHADOWS] = ssx3_LiveShadowsOn();
    {
        const char *e = getenv("RECOMP_SHADOW_RES");
        float sc = e && *e ? (float)atof(e) : 4.0f;
        s_val[I_SHADOWQ] = sc < 2.0f ? 0 : sc < 6.0f ? 1 : 2;
    }
    s_val[I_HDTEX] = ssx3_LiveHdTexturesOn();
    s_val[I_MBLUR] = env_on("RECOMP_MBLUR", 0);
    s_val[I_CRT] = env_on("RECOMP_CRT", 0);
    s_val[I_CAM] = ssx3_LiveCameraOn();
    s_val[I_HUD] = ssx3_LiveHudEdgesOn();
    s_val[I_MENUS] = ssx3_LiveMenuStretchOn();
    s_val[I_FPS] = xbox_FramebufferFpsOverlayOn();
    s_val[I_FULL] = xbox_FramebufferIsFullscreen();
    s_val[I_AUDIO] = env_int("RECOMP_AUDIO_CHANNELS", 2) >= 6;
    {
        int f = env_int("RECOMP_FPS", 60);
        s_val[I_FRATE] = 0;
        for (i = 0; i < 6; i++)
            if (f == k_frate_n[i])
                s_val[I_FRATE] = i;
    }
    i = log_level();                    /* LOG_TRACE 0 .. LOG_ERROR 4 */
    s_val[I_LOG] = i > LOG_ERROR ? 0 : LOG_ERROR - i;
    s_val[I_BOOST] = ssx3_BoostCheatKept();
    s_val[I_AUTO] = ssx3_AutopilotOn();
    s_val[I_ACHPOP] = ssx3_AchPopupsOn();
    for (i = 0; i < I_COUNT; i++)
        s_def[i] = k_items[i].def;
    /* a setting nobody chose is the default, also where a slow PC got less */
    if (ssx3_AutoPicked("RECOMP_RES")) s_def[I_RES] = s_val[I_RES];
    if (ssx3_AutoPicked("RECOMP_MSAA")) s_def[I_MSAA] = s_val[I_MSAA];
    if (ssx3_AutoPicked("RECOMP_DRAW_DIST")) s_def[I_DRAW] = s_val[I_DRAW];
}

/* The live toggles may have changed from their keys (F3/F4/F6-F8, F11)
 * since the menu was last open. */
static void refresh_live(void)
{
    s_val[I_SHADOWS] = ssx3_LiveShadowsOn();
    s_val[I_HDTEX] = ssx3_LiveHdTexturesOn();
    s_val[I_FPS] = xbox_FramebufferFpsOverlayOn();
    s_val[I_FULL] = xbox_FramebufferIsFullscreen();
    s_val[I_BOOST] = ssx3_BoostCheatKept();
    s_val[I_AUTO] = ssx3_AutopilotOn();
    {
        float dd, dd_now;
        ssx3_DrawDist(&dd, &dd_now);
        s_val[I_DRAW] = dd < 1.25f ? 0 : dd < 1.75f ? 1 : 2;
    }
}

/* Started by RecompLauncher: into the file its game page shows. Only what is
 * not already so there, so a "monitor" or a value of the player's own stays. */
static void save_to_file(void)
{
    const char *names[I_COUNT], *values[I_COUNT];
    int i, k, n = 0;
    for (i = 0; i < I_COUNT; i++) {
        if (!k_file[i].name || !row_works(i))
            continue;
        k = file_index(i);
        if (!s_touched[i] && (k < 0 || k == s_val[i]))
            continue;
        names[n] = k_file[i].name;
        values[n++] = s_val[i] == file_default(i) ? "auto" : k_file[i].values[s_val[i]];
    }
    if (n && !ssx3_SettingsFileSet(names, values, n)) {
        snprintf(s_status, sizeof s_status, "Could not save the settings");
        log_msg(LOG_WARN, "SETTINGS", "menu: %s could not be written", getenv("RECOMP_SETTINGS"));
        return;
    }
    memset(s_touched, 0, sizeof s_touched);
    snprintf(s_status, sizeof s_status, "Saved to your launcher's settings");
    for (i = 0; i < n; i++)
        log_msg(LOG_INFO, "SETTINGS", "menu: saved %s=%s for RecompLauncher", names[i], values[i]);
}

static void save_defaults(void)
{
    char ini[MAX_PATH], b[16];
    int i, custom = 0;
    if (ssx3_SettingsFileOn()) {
        save_to_file();
        return;
    }
    ini_path(ini, sizeof ini);
    for (i = 0; i < I_COUNT; i++)
        if (k_items[i].ini && row_works(i) && i != I_HDTEX && s_val[i] != s_def[i])
            custom = 1;
    for (i = 0; i < I_COUNT; i++) {
        if (!k_items[i].ini || !row_works(i))
            continue;
        /* all on their defaults: as defaults, so they stay automatic */
        snprintf(b, sizeof b, "%d", custom || i == I_HDTEX ? s_val[i] : k_items[i].def);
        WritePrivateProfileStringA("launcher", k_items[i].ini, b, ini);
    }
    /* launcher.exe plays on the defaults for everything its simple window
     * does not show (all but the HD textures): with anything else saved it
     * has to open with the advanced settings, or the save would do nothing. */
    if (custom)
        WritePrivateProfileStringA("launcher", "advanced", "1", ini);
    snprintf(s_status, sizeof s_status, "Saved to launcher.ini");
    log_msg(LOG_INFO, "SETTINGS", "menu: saved as the launcher's defaults (%s)", ini);
}

static void apply(int i)
{
    int v = s_val[i];
    switch (i) {
    case I_RES:    ssx3_LiveRender(0, v ? k_res_h[v] : monitor_height()); break;
    case I_MSAA:   ssx3_LiveRender(1, k_msaa_n[v]); break;
    case I_ANISO:  ssx3_LiveRender(2, k_aniso_n[v]); break;
    case I_DRAW:   ssx3_LiveDrawDistSet(k_draw_mul[v]); break;
    case I_LOD:    ssx3_LiveLodDistSet(1.0f + 0.25f * v); break;
    case I_SHADOWS: ssx3_LiveShadows(v); break;
    case I_HDTEX:  s_val[i] = ssx3_LiveHdTextures(v); break;
    case I_MBLUR:
        if (v && env_int("RECOMP_FPS", 60) != 60) {     /* not with frames between the game's */
            s_val[i] = 0;
            snprintf(s_status, sizeof s_status, "Motion blur needs frame rate 60");
            return;
        }
        ssx3_LiveRender(3, v ? 50 : 0);
        break;
    case I_CRT:    ssx3_LiveRender(4, v); break;
    case I_CAM:    ssx3_LiveCamera(v); break;
    case I_HUD:    ssx3_LiveHudEdges(v); break;
    case I_MENUS:  ssx3_LiveMenuStretch(v); break;
    case I_FPS:    xbox_FramebufferSetFpsOverlay(v); break;
    case I_FULL:   xbox_FramebufferSetFullscreen(v); break;
    case I_LOG:    log_set_level(LOG_ERROR - v); break;
    case I_BOOST:  if (ssx3_BoostCheatKept() != v) s_val[i] = ssx3_BoostCheatToggle(); break;
    case I_AUTO:   if (ssx3_AutopilotOn() != v) s_val[i] = ssx3_AutopilotToggle(); break;
    case I_ACHPOP: ssx3_AchPopupsSet(v); break;
    default:       return;
    }
    log_msg(LOG_INFO, "SETTINGS", "menu: %s %s%s", k_items[i].label, k_items[i].values[s_val[i]],
            k_items[i].next_start ? " (from the next start)" : "");
}

/* The achievements page: the unlocked ones first, each with its title and points and what to do
 * for it, the locked ones grey; when it was unlocked at the bottom for the chosen one. */
#define LIST_ROWS 8
static int list_count(void)
{
    int total;
    ssx3_AchCount(&total, NULL, NULL);
    return total;
}

static void show_list(void)
{
    char text[2048], note[64] = "";
    struct ssx3_ach_info a;
    int total, points, all, have = ssx3_AchCount(&total, &points, &all), first, row, i, k;
    size_t n = (size_t)snprintf(text, sizeof text, "ACHIEVEMENTS: %d of %d, %d of %d points\n", have, total, points, all);
    first = s_list - LIST_ROWS / 2;
    if (first > total - LIST_ROWS)
        first = total - LIST_ROWS;
    if (first < 0)
        first = 0;
    for (row = k = 0; k < 2; k++)               /* the unlocked, then the locked */
        for (i = 0; ssx3_AchInfo(i, &a); i++) {
            const char *mark = row == s_list ? ">" : "", *grey = a.have ? "" : "~";
            if (a.have == k)
                continue;
            if (row >= first && row < first + LIST_ROWS && n < sizeof text) {
                n += (size_t)snprintf(text + n, sizeof text - n, "%s%s %-54s %3d\n%s%s   %s\n", mark, grey,
                                      a.title, a.points, mark, grey, a.description);
                if (row == s_list)
                    snprintf(note, sizeof note, "%s", a.have ? a.note : "Not unlocked yet");
            }
            row++;
        }
    if (n < sizeof text)
        snprintf(text + n, sizeof text - n, " \n%d of %d   %s\nUp/Down  Left/Right page  B or Esc back", s_list + 1, total, note);
    xbox_FramebufferMenu(text);
}

static void show(void)
{
    char text[2048];
    size_t n = 0;
    int i;
    if (s_list >= 0) {
        show_list();
        return;
    }
    n += (size_t)snprintf(text + n, sizeof text - n, "SETTINGS\n");
    for (i = 0; i < I_COUNT && n < sizeof text - 80; i++) {
        const struct item *it = &k_items[i];
        const char *mark = i == s_sel ? ">" : "";
        if (!row_works(i))
            continue;
        if (i == I_SAVE)
            n += (size_t)snprintf(text + n, sizeof text - n, " \n");
        if (it->values)
            n += (size_t)snprintf(text + n, sizeof text - n, "%s %-20s < %s >%s\n", mark, it->label,
                                  it->values[s_val[i]], it->next_start ? " (next start)" : "");
        else if (i == I_ACH)
            n += (size_t)snprintf(text + n, sizeof text - n, "%s %s: %d of %d\n", mark, it->label,
                                  ssx3_AchCount(NULL, NULL, NULL), list_count());
        else
            n += (size_t)snprintf(text + n, sizeof text - n, "%s %s\n", mark, it->label);
    }
    snprintf(text + n, sizeof text - n, " \n%s",
             s_status[0] ? s_status : "Up/Down choose  Left/Right change  F1 or B close");
    xbox_FramebufferMenu(text);
}

static void change(int dir)
{
    const struct item *it = &k_items[s_sel];
    s_status[0] = 0;
    if (!it->values) {
        if (dir == 0 && s_sel == I_SAVE)
            save_defaults();
        else if (dir == 0 && s_sel == I_ACH)
            s_list = 0;
        else if (dir == 0 && s_sel == I_CLOSE)
            s_open = -1;                /* closed by the caller */
        return;
    }
    s_val[s_sel] = (s_val[s_sel] + (dir < 0 ? it->count - 1 : 1)) % it->count;
    s_touched[s_sel] = 1;
    apply(s_sel);
}

static void set_open(int on)
{
    int k;
    if (on) {
        if (!s_inited) {
            read_current();
            s_inited = 1;
        } else {
            refresh_live();
        }
        s_open = 1;
        s_list = -1;
        s_status[0] = 0;
        xbox_InputSetBlocked(1);
        /* presses made while it was closed are not for the menu */
        for (k = 0; k < 2; k++) {
            xbox_FramebufferKeyPresses(K_UP); xbox_FramebufferKeyPresses(K_DOWN);
            xbox_FramebufferKeyPresses(K_LEFT); xbox_FramebufferKeyPresses(K_RIGHT);
            xbox_FramebufferKeyPresses(K_RETURN); xbox_FramebufferKeyPresses(K_ESCAPE);
        }
        /* A race keeps running under it: pause it once the game has seen
         * the pad at rest (a press while held would not register). */
        s_pause_at = ssx3_InGameNow() && !ssx3_InGameMenuUp() ? xbox_TickCountMs() + 300 : 0;
        log_msg(LOG_INFO, "SETTINGS", "menu: opened");
        show();
    } else {
        s_open = 0;
        s_pause_at = 0;
        xbox_FramebufferMenu(NULL);
        s_release_wait = 1;             /* the game gets the pad back once released */
        log_msg(LOG_INFO, "SETTINGS", "menu: closed");
    }
}

#ifdef _WIN32
typedef DWORD (WINAPI *XInputGetState_t)(DWORD, XINPUT_STATE *);

/* Every connected controller's buttons together, the stick as the d-pad.
 * Not with RECOMP_NO_HOST_PAD (scripted runs). */
static unsigned pad_buttons(void)
{
    static XInputGetState_t get;
    static int tried, no_host = -1;
    unsigned b = 0;
    DWORD i;
    if (no_host < 0)
        no_host = env_on("RECOMP_NO_HOST_PAD", 0);
    if (no_host)
        return 0;
    if (!tried) {
        HMODULE m = LoadLibraryA("xinput1_4.dll");
        if (!m)
            m = LoadLibraryA("xinput9_1_0.dll");
        if (m)
            get = (XInputGetState_t)(void *)GetProcAddress(m, "XInputGetState");
        tried = 1;
    }
    if (!get)
        return 0;
    for (i = 0; i < 4; i++) {
        XINPUT_STATE xs;
        if (get(i, &xs) != ERROR_SUCCESS)
            continue;
        b |= xs.Gamepad.wButtons;
        if (xs.Gamepad.sThumbLY > 20000) b |= XINPUT_GAMEPAD_DPAD_UP;
        if (xs.Gamepad.sThumbLY < -20000) b |= XINPUT_GAMEPAD_DPAD_DOWN;
        if (xs.Gamepad.sThumbLX < -20000) b |= XINPUT_GAMEPAD_DPAD_LEFT;
        if (xs.Gamepad.sThumbLX > 20000) b |= XINPUT_GAMEPAD_DPAD_RIGHT;
    }
    return b;
}
#else
#define XINPUT_GAMEPAD_DPAD_UP    0x0001
#define XINPUT_GAMEPAD_DPAD_DOWN  0x0002
#define XINPUT_GAMEPAD_DPAD_LEFT  0x0004
#define XINPUT_GAMEPAD_DPAD_RIGHT 0x0008
#define XINPUT_GAMEPAD_START      0x0010
#define XINPUT_GAMEPAD_BACK       0x0020
#define XINPUT_GAMEPAD_A          0x1000
#define XINPUT_GAMEPAD_B          0x2000
extern unsigned xbox_InputHostButtons(void);         /* toolkit xinput_device.c */
static unsigned pad_buttons(void) { return xbox_InputHostButtons(); }
#endif

#define PAD_COMBO (XINPUT_GAMEPAD_BACK | XINPUT_GAMEPAD_START)

/* The first 10 s of every start: how to open the menu. RECOMP_MENU_HINT=0 =
 * not (live.ps1: scripted runs compare pictures). */
static void start_hint(void)
{
    static int done;
    if (done || !ssx3_PastBoot())
        return;
    done = 1;
    if (env_on("RECOMP_MENU_HINT", 1))
        xbox_FramebufferHint("Press F1 for settings\nController: Back + Start", 10000);
}

/* Up, or on its way: achievements.c keeps its pop-ups back. */
int ssx3_SettingsMenuOpen(void) { return s_open; }

/* From mark.c's input thread, every 50 ms. */
void ssx3_SettingsMenuPoll(void)
{
    static unsigned prev;
    static uint32_t held_since, last_rep;
    unsigned b = pad_buttons(), press = b & ~prev;
    int toggle = xbox_FramebufferKeyPresses(K_F1) > 0;
    uint32_t now = xbox_TickCountMs();

    if ((b & PAD_COMBO) == PAD_COMBO && (prev & PAD_COMBO) != PAD_COMBO)
        toggle = 1;
    prev = b;

    if (s_release_wait && !s_open) {
        /* keep the pad from the game until the closing press is let go */
        if (!b && !xbox_FramebufferKeyDown(K_ESCAPE) && !xbox_FramebufferKeyDown(K_RETURN)
            && !xbox_FramebufferKeyDown(K_F1)) {
            s_release_wait = 0;
            xbox_InputSetBlocked(0);
        }
    }
    start_hint();
    if (toggle) {
        xbox_FramebufferHint(NULL, 0);          /* found it */
        set_open(!s_open);
        return;
    }
    if (!s_open)
        return;

    if (s_pause_at && (int32_t)(now - s_pause_at) >= 0) {
        s_pause_at = 0;
        if (ssx3_InGameNow() && !ssx3_InGameMenuUp()) {
            xbox_PadInject("start:100");
            log_msg(LOG_INFO, "SETTINGS", "menu: race paused");
        }
    }

    {
        int up = xbox_FramebufferKeyPresses(K_UP), down = xbox_FramebufferKeyPresses(K_DOWN);
        int left = xbox_FramebufferKeyPresses(K_LEFT), right = xbox_FramebufferKeyPresses(K_RIGHT);
        int enter = xbox_FramebufferKeyPresses(K_RETURN), esc = xbox_FramebufferKeyPresses(K_ESCAPE);
        unsigned dirs = XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN | XINPUT_GAMEPAD_DPAD_LEFT
                        | XINPUT_GAMEPAD_DPAD_RIGHT;
        unsigned rep = 0;
        /* a held direction repeats after 400 ms, every 120 ms */
        if (press & dirs)
            held_since = last_rep = now;
        else if ((b & dirs) && now - held_since >= 400 && now - last_rep >= 120) {
            rep = b & dirs;
            last_rep = now;
        }
        press |= rep;
        up += !!(press & XINPUT_GAMEPAD_DPAD_UP);
        down += !!(press & XINPUT_GAMEPAD_DPAD_DOWN);
        left += !!(press & XINPUT_GAMEPAD_DPAD_LEFT);
        right += !!(press & XINPUT_GAMEPAD_DPAD_RIGHT);
        enter += !!(press & XINPUT_GAMEPAD_A);
        esc += !!(press & XINPUT_GAMEPAD_B);
        if (!(up | down | left | right | enter | esc))
            return;
        if (s_list >= 0) {
            int last = list_count() - 1;
            s_list += down - up + (right - left) * LIST_ROWS;
            s_list = esc ? -1 : s_list < 0 ? 0 : s_list > last ? last : s_list;
            show();
            return;
        }
        if (esc) {
            set_open(0);
            return;
        }
        for (; down > up; down--)
            do s_sel = (s_sel + 1) % I_COUNT; while (!row_works(s_sel));
        for (; up > down; up--)
            do s_sel = (s_sel + I_COUNT - 1) % I_COUNT; while (!row_works(s_sel));
        while (left-- > 0)
            change(-1);
        while (right-- > 0)
            change(1);
        while (enter-- > 0)
            change(k_items[s_sel].values ? 1 : 0);
        if (s_open < 0) {
            s_open = 1;
            set_open(0);
            return;
        }
        show();
    }
}
