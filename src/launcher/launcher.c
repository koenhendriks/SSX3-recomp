/*
 * launcher.exe -- pick the game files and settings, then start the game.
 *
 * The onboarding path: unpack the release, run launcher.exe, point it at
 * the folder of your SSX 3 rip (default.xbe + data\), choose display
 * options, press Play. The choices are kept in launcher.ini next to the
 * launcher and passed to ssx3_recomp.exe as its RECOMP_* settings (the
 * game reads nothing else), so everything here can also be set by hand.
 *
 * Two windows: the simple one (the game folder, controllers, HD textures and
 * Play, everything else on its default) and, behind "Show advanced", the one
 * with every setting, whose Play warns first.
 *
 * Plain Win32 (no runtime to install). Controllers are listed from XInput,
 * refreshed every second; player N is XInput slot N-1, which is how the
 * game assigns them. With "Check for updates" on, one request at start asks
 * GitHub for the latest release and says when it is newer than this one.
 */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#define COBJMACROS
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <xinput.h>
#include <winhttp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' " \
                        "version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

#include "build_info.h"           /* SSX3_BUILD_COMMIT: v0.2.4, or a commit */

#define GAME_EXE   "ssx3_recomp.exe"
#define TITLE_ID   0x4541003Cu      /* SSX 3: PAL and NTSC-U share it (regen picks the build) */
#define XBE_ENTRY_KEY_RETAIL 0xA8FC57ABu   /* the header's entry point is XORed with one */
#define XBE_ENTRY_KEY_DEBUG  0x94859D4Bu
#define RELEASES   "https://github.com/koenhendriks/SSX3-recomp/releases/latest"
#define WM_UPDATE  (WM_APP + 1)      /* the update check's answer (lParam: malloc'd tag) */
#define WM_MODE    (WM_APP + 2)      /* rebuild the window: wParam 1 = advanced, 0 = simple */

enum {
    ID_PATH = 100, ID_BROWSE, ID_STATUS,
    ID_RES, ID_ASPECT, ID_MSAA, ID_ANISO, ID_DRAWDIST, ID_LODDIST, ID_SHADOWS, ID_AUDIO, ID_PACING, ID_PACENOTE, ID_FRAMERATE, ID_HUDEDGES, ID_MENUSTRETCH, ID_FULLSCREEN, ID_CRT,
    ID_MBLUR, ID_CAM, ID_FPS, ID_HDTEX,
    ID_SKIPINTRO, ID_FASTBOOT, ID_DEBUGMENU, ID_MONEY, ID_UPDATES, ID_LOGLEVEL, ID_ACHPOPUPS,
    ID_PAD0, ID_PAD1, ID_PAD2, ID_PAD3, ID_KEYS,
    ID_LOGS, ID_RESET, ID_PLAY, ID_UPDATE, ID_CONTROLS, ID_ADVANCED, ID_SAVES,
    ID_TIMER = 1
};

static const struct { const char *label, *value; } k_res[] = {
    {"Auto (your monitor's height)", ""},
    {"480p (original, sharp pixels)", "480"},
    {"720p", "720"},
    {"1080p", "1080"},
    {"1440p", "1440"},
    {"2160p (4K)", "2160"},
};
static const struct { const char *label, *value; } k_aspect[] = {
    {"Auto (follows the window)", "auto"},
    {"16:9", "16:9"},
    {"21:9", "21:9"},
    {"32:9", "32:9"},
    {"4:3 (original)", "0"},
};
static const struct { const char *label, *value; } k_aniso[] = {
    {"Trilinear", "0"},
    {"4x anisotropic", "4"},
    {"8x anisotropic", "8"},
    {"16x anisotropic (sharpest)", "16"},
};
static const struct { const char *label, *value; } k_drawdist[] = {
    {"Original", "1"},
    {"Far (1.5x)", "1.5"},
    {"Maximum (2x)", "2"},
};
static const struct { const char *label, *value; } k_loddist[] = {
    {"Original (100%)", "1"},
    {"125%", "1.25"},
    {"150%", "1.5"},
    {"175%", "1.75"},
    {"200%", "2"},
    {"225%", "2.25"},
    {"250%", "2.5"},
    {"275%", "2.75"},
    {"Maximum (300%)", "3"},
};
static const struct { const char *label, *value; } k_shadows[] = {
    {"Original (128x128)", "1"},
    {"High (512x512)", "4"},
    {"Ultra (1024x1024)", "8"},
};
static const struct { const char *label, *value; } k_audio[] = {
    {"Stereo", "2"},
    {"5.1 surround", "6"},
};
static const struct { const char *label, *value; } k_loglevel[] = {
    {"Errors only", "error"},
    {"Warnings and errors", "warn"},
    {"Normal (what you did, and problems)", "info"},
    {"Detailed (for bug reports)", "debug"},
    {"Everything (large logs)", "trace"},
};
/* Frame pacing (RECOMP_PRESENT_TIMING): auto paces each frame to the
 * display (even on 60/120/240 Hz and under G-Sync/FreeSync); "variable
 * refresh" always spaces frames 1/60 s apart and never locks to the
 * display -- for a VRR display run at 60 Hz, which auto cannot tell from a
 * fixed 60 Hz one; legacy shows each frame as soon as it is ready. */
static const struct { const char *label, *value; } k_pacing[] = {
    {"Auto: paced to the display (recommended)", "auto"},
    {"Variable refresh display (G-Sync/FreeSync)", "timed"},
    {"Legacy: show frames when ready", "legacy"},
};
/* Frame rate (docs/HIGH-FPS.md): the game keeps running at its own 60;
 * above that, frames are rendered between the game's frames (blended), one
 * game frame of extra latency. RECOMP_FPS. */
static const struct { const char *label, *value; } k_framerate[] = {
    {"60 (the game's own)", "60"},
    {"120 (smoothed)", "120"},
    {"144 (smoothed)", "144"},
    {"165 (smoothed)", "165"},
    {"240 (smoothed, needs a fast CPU)", "240"},
    {"Unlimited (smoothed, as fast as it can)", "0"},
};
static const struct { const char *label, *value; } k_msaa[] = {
    {"Off", "0"},
    {"2x MSAA", "2"},
    {"4x MSAA (smooth edges)", "4"},
    {"8x MSAA", "8"},
};

static HINSTANCE s_inst;
static HWND s_wnd;
static HFONT s_font, s_bold, s_title, s_play;
static int s_dpi = 96;
static char s_dir[MAX_PATH];        /* the launcher's folder */
static char s_ini[MAX_PATH];
static int s_game_ok;
static int s_advanced;              /* every setting shown and used (launcher.ini advanced) */
static char s_update_text[128];     /* the update line, kept over a rebuild */
static HBRUSH s_bg;

static int S(int v) { return MulDiv(v, s_dpi, 96); }

/* ---- game folder check -------------------------------------------------- */

static int file_exists(const char *p)
{
    DWORD a = GetFileAttributesA(p);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static int dir_exists(const char *p)
{
    DWORD a = GetFileAttributesA(p);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

/* Reads the XBE certificate (title id, name) and the entry point, which tells
 * builds with one title id apart. 0 = not an XBE. */
static int read_xbe(const char *path, unsigned *title_id, unsigned *entry, char *name, size_t name_size)
{
    unsigned char hdr[0x180], cert[0xA0];
    unsigned base, cert_va;
    FILE *f = fopen(path, "rb");
    int i;
    if (!f)
        return 0;
    if (fread(hdr, 1, sizeof hdr, f) != sizeof hdr || memcmp(hdr, "XBEH", 4)) {
        fclose(f);
        return 0;
    }
    memcpy(&base, hdr + 0x104, 4);
    memcpy(&cert_va, hdr + 0x118, 4);
    memcpy(entry, hdr + 0x128, 4);
    if (cert_va < base || fseek(f, (long)(cert_va - base), SEEK_SET)
        || fread(cert, 1, sizeof cert, f) != sizeof cert) {
        fclose(f);
        return 0;
    }
    fclose(f);
    memcpy(title_id, cert + 8, 4);
    for (i = 0; i < 40 && (size_t)i + 1 < name_size; i++) {    /* UTF-16 title name */
        unsigned short c = (unsigned short)(cert[0xC + i * 2] | cert[0xD + i * 2] << 8);
        if (!c)
            break;
        name[i] = c < 128 ? (char)c : '?';
    }
    name[i] = 0;
    return 1;
}

/* Fills the status line; returns 1 when the folder can be played. */
static int check_game(const char *dir, char *msg, size_t n)
{
    char xbe[MAX_PATH], data[MAX_PATH], name[48];
    unsigned id = 0, entry = 0;
    if (!*dir) {
        snprintf(msg, n, "Choose the folder of your SSX 3 game files (the one with default.xbe).");
        return 0;
    }
    snprintf(xbe, sizeof xbe, "%s\\default.xbe", dir);
    snprintf(data, sizeof data, "%s\\data", dir);
    if (!file_exists(xbe)) {
        snprintf(msg, n, "No default.xbe in this folder. Pick the folder that holds default.xbe and data\\.");
        return 0;
    }
    if (!read_xbe(xbe, &id, &entry, name, sizeof name)) {
        snprintf(msg, n, "default.xbe could not be read (not an Xbox executable?).");
        return 0;
    }
    if (!dir_exists(data)) {
        snprintf(msg, n, "Found %s, but the data\\ folder next to it is missing.", name);
        return 0;
    }
    if (id != TITLE_ID) {
        snprintf(msg, n, "This is %s (title %08X). This build needs SSX 3 (4541003C).",
                 *name ? name : "another game", id);
        return 0;
    }
    if ((entry ^ XBE_ENTRY_KEY_RETAIL) != VA(0x00181AD2) && (entry ^ XBE_ENTRY_KEY_DEBUG) != VA(0x00181AD2)) {
        /* Another version of the disc (they share the title id). A release
         * has one program per version: GAME_EXE hands over to the one for
         * this disc when it is there (main.c run_other_build). */
        unsigned e = (unsigned)(entry ^ XBE_ENTRY_KEY_RETAIL);
        const char *ver = e == 0x00181A22u ? "NTSC-U" : e == 0x00181AD2u ? "PAL" : NULL;
        const char *other = e == 0x00181A22u ? "ssx3_recomp_ntsc.exe" : e == 0x00181AD2u ? "ssx3_recomp.exe" : NULL;
        char op[MAX_PATH];
        if (other && _stricmp(other, GAME_EXE)) {
            snprintf(op, sizeof op, "%s\\%s", s_dir, other);
            if (file_exists(op)) {
                /* the other disc than the one this is developed on: say so */
                snprintf(msg, n, "Found %s (%s, beta support: PAL is the best tested). Ready to play.", name, ver);
                return 1;
            }
        }
        if (other)
            snprintf(msg, n, "This is the %s version of SSX 3, but %s is not next to the launcher: unzip the "
                     "whole download again.", ver, other);
        else
            snprintf(msg, n, "This is another version of SSX 3 than this download plays (PAL and NTSC-U).");
        return 0;
    }
    snprintf(msg, n, "Found %s (" SSX3_BUILD_NAME "). Ready to play.", name);
    return 1;
}

static void update_status(void)
{
    char dir[MAX_PATH], msg[256];
    GetDlgItemTextA(s_wnd, ID_PATH, dir, sizeof dir);
    s_game_ok = check_game(dir, msg, sizeof msg);
    SetDlgItemTextA(s_wnd, ID_STATUS, msg);
    EnableWindow(GetDlgItem(s_wnd, ID_PLAY), s_game_ok);
    InvalidateRect(GetDlgItem(s_wnd, ID_STATUS), NULL, TRUE);
}

static void browse(void)
{
    IFileOpenDialog *dlg = NULL;
    if (FAILED(CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER,
                                &IID_IFileOpenDialog, (void **)&dlg)))
        return;
    {
        DWORD opt = 0;
        IFileOpenDialog_GetOptions(dlg, &opt);
        IFileOpenDialog_SetOptions(dlg, opt | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
        IFileOpenDialog_SetTitle(dlg, L"Choose the SSX 3 game folder (with default.xbe and data)");
    }
    if (SUCCEEDED(IFileOpenDialog_Show(dlg, s_wnd))) {
        IShellItem *it = NULL;
        if (SUCCEEDED(IFileOpenDialog_GetResult(dlg, &it))) {
            PWSTR p = NULL;
            if (SUCCEEDED(IShellItem_GetDisplayName(it, SIGDN_FILESYSPATH, &p))) {
                char dir[MAX_PATH], xbe[MAX_PATH];
                WideCharToMultiByte(CP_ACP, 0, p, -1, dir, sizeof dir, NULL, NULL);
                CoTaskMemFree(p);
                /* Picked the disc's root with the game one level down? Use it. */
                snprintf(xbe, sizeof xbe, "%s\\default.xbe", dir);
                if (!file_exists(xbe)) {
                    char sub[MAX_PATH];
                    snprintf(sub, sizeof sub, "%s\\game\\default.xbe", dir);
                    if (file_exists(sub))
                        strncat(dir, "\\game", sizeof dir - strlen(dir) - 1);
                }
                SetDlgItemTextA(s_wnd, ID_PATH, dir);
                update_status();
            }
            IShellItem_Release(it);
        }
    }
    IFileOpenDialog_Release(dlg);
}

/* ---- controllers --------------------------------------------------------- */

static void update_pads(void)
{
    DWORD i;
    for (i = 0; i < 4; i++) {
        XINPUT_STATE xs;
        char t[160];
        if (XInputGetState(i, &xs) == ERROR_SUCCESS) {
            XINPUT_CAPABILITIES cap;
            XINPUT_BATTERY_INFORMATION bat;
            const char *kind = "Controller", *power = "";
            if (XInputGetCapabilities(i, 0, &cap) == ERROR_SUCCESS) {
                switch (cap.SubType) {
                case XINPUT_DEVSUBTYPE_WHEEL:        kind = "Wheel"; break;
                case XINPUT_DEVSUBTYPE_ARCADE_STICK: kind = "Arcade stick"; break;
                case XINPUT_DEVSUBTYPE_FLIGHT_STICK: kind = "Flight stick"; break;
                case XINPUT_DEVSUBTYPE_DANCE_PAD:    kind = "Dance pad"; break;
                case XINPUT_DEVSUBTYPE_GUITAR:
                case XINPUT_DEVSUBTYPE_GUITAR_ALTERNATE:
                case XINPUT_DEVSUBTYPE_GUITAR_BASS:  kind = "Guitar"; break;
                case XINPUT_DEVSUBTYPE_DRUM_KIT:     kind = "Drum kit"; break;
                default: break;
                }
            }
            if (XInputGetBatteryInformation(i, BATTERY_DEVTYPE_GAMEPAD, &bat) == ERROR_SUCCESS) {
                if (bat.BatteryType == BATTERY_TYPE_WIRED)
                    power = ", wired";
                else if (bat.BatteryType != BATTERY_TYPE_DISCONNECTED && bat.BatteryType != BATTERY_TYPE_UNKNOWN)
                    power = bat.BatteryLevel == BATTERY_LEVEL_FULL ? ", battery full"
                          : bat.BatteryLevel == BATTERY_LEVEL_MEDIUM ? ", battery medium"
                          : bat.BatteryLevel == BATTERY_LEVEL_LOW ? ", battery low" : ", battery empty";
            }
            snprintf(t, sizeof t, "Player %lu:  %s connected%s", (unsigned long)i + 1, kind, power);
        } else if (i == 0) {
            snprintf(t, sizeof t, "Player 1:  keyboard (no controller connected)");
        } else {
            snprintf(t, sizeof t, "Player %lu:  -", (unsigned long)i + 1);
        }
        SetDlgItemTextA(s_wnd, ID_PAD0 + i, t);
    }
}

/* ---- settings ------------------------------------------------------------ */

/* Every setting with its launcher.ini key and default: load, save and
 * "Reset to defaults" all go through this table. */
static const struct { int id, combo; const char *key; int def; } k_settings[] = {
    {ID_RES, 1, "resolution", 0},       {ID_ASPECT, 1, "aspect", 0},
    {ID_MSAA, 1, "msaa", 2},            {ID_ANISO, 1, "aniso", 3},
    {ID_DRAWDIST, 1, "draw_distance", 1}, {ID_LODDIST, 1, "lod_distance", 0},
    {ID_SHADOWS, 1, "shadows", 1},
    {ID_AUDIO, 1, "audio_output", 0},   {ID_PACING, 1, "pacing", 0},   {ID_LOGLEVEL, 1, "log_level", 2},
    {ID_FRAMERATE, 1, "frame_rate", 0},
    {ID_FULLSCREEN, 0, "fullscreen", 0}, {ID_CRT, 0, "crt", 0},
    {ID_MBLUR, 0, "motion_blur", 0},    {ID_CAM, 0, "modern_camera", 0},
    {ID_FPS, 0, "fps_counter", 0},      {ID_HDTEX, 0, "hd_textures", 1},
    {ID_HUDEDGES, 0, "hud_edges", 1},   {ID_MENUSTRETCH, 0, "menu_stretch", 0},
    {ID_SKIPINTRO, 0, "skip_intro", 1},
    {ID_FASTBOOT, 0, "fast_boot", 1},   {ID_DEBUGMENU, 0, "debug_menu", 0},
    {ID_MONEY, 0, "money_cheat", 0},    {ID_UPDATES, 0, "check_updates", 1},
    {ID_ACHPOPUPS, 0, "ach_popups", 1},
};
#define NSETTINGS ((int)(sizeof k_settings / sizeof k_settings[0]))

/* The values, also of the settings the simple window does not show. */
static int s_val[NSETTINGS];

static void set_control(int i, int v)
{
    s_val[i] = v;
    if (k_settings[i].combo)
        SendDlgItemMessageA(s_wnd, k_settings[i].id, CB_SETCURSEL, (WPARAM)v, 0);
    else
        CheckDlgButton(s_wnd, k_settings[i].id, v ? BST_CHECKED : BST_UNCHECKED);
}

static int get_control(int i)
{
    if (!GetDlgItem(s_wnd, k_settings[i].id))
        return s_val[i];
    if (k_settings[i].combo)
        return (int)SendDlgItemMessageA(s_wnd, k_settings[i].id, CB_GETCURSEL, 0, 0);
    return IsDlgButtonChecked(s_wnd, k_settings[i].id) == BST_CHECKED;
}

/* What Play uses for a setting. The simple window plays on the defaults (the
 * combination that is tested; resolution, anti-aliasing and draw distance are
 * left to the game, which lowers them on a slow PC: play(), src/
 * auto_quality.c) for everything it does not show; the saved
 * values are left alone and come back with "Show advanced". */
static int setting(int id)
{
    int i;
    for (i = 0; i < NSETTINGS; i++)
        if (k_settings[i].id == id)
            return s_advanced || id == ID_HDTEX ? get_control(i) : k_settings[i].def;
    return 0;
}

static void load_settings(void)
{
    char dir[MAX_PATH] = "";
    int i;
    GetPrivateProfileStringA("launcher", "game_dir", "", dir, sizeof dir, s_ini);
    if (!*dir) {
        /* First run: a game\ folder next to the launcher, if there is one. */
        char cand[MAX_PATH];
        snprintf(cand, sizeof cand, "%s\\game\\default.xbe", s_dir);
        if (file_exists(cand))
            snprintf(dir, sizeof dir, "%s\\game", s_dir);
    }
    SetDlgItemTextA(s_wnd, ID_PATH, dir);
    for (i = 0; i < NSETTINGS; i++)
        set_control(i, (int)GetPrivateProfileIntA("launcher", k_settings[i].key, k_settings[i].def, s_ini));
    update_status();
}

static void save_settings(void)
{
    char dir[MAX_PATH], b[16];
    int i;
    GetDlgItemTextA(s_wnd, ID_PATH, dir, sizeof dir);
    WritePrivateProfileStringA("launcher", "game_dir", dir, s_ini);
    WritePrivateProfileStringA("launcher", "advanced", s_advanced ? "1" : "0", s_ini);
    for (i = 0; i < NSETTINGS; i++) {
        snprintf(b, sizeof b, "%d", get_control(i));
        WritePrivateProfileStringA("launcher", k_settings[i].key, b, s_ini);
    }
}

/* Every option back to its default; the game folder stays. */
static void reset_settings(void)
{
    int i;
    if (MessageBoxA(s_wnd, "Put every setting back to its default? The game folder is kept.", "SSX 3",
                    MB_OKCANCEL | MB_ICONQUESTION) != IDOK)
        return;
    for (i = 0; i < NSETTINGS; i++)
        set_control(i, k_settings[i].def);
    save_settings();
}

/* ---- update check -------------------------------------------------------- */

/* "v0.2.4", "v0.2.4-3-gabc1234-dirty" -> 0x000204; 0 when not a version */
static unsigned version_of(const char *s)
{
    unsigned a, b, c;
    if (!s || (*s != 'v' && *s != 'V') || sscanf(s + 1, "%u.%u.%u", &a, &b, &c) != 3)
        return 0;
    return a << 16 | b << 8 | c;
}

/* The latest release's tag from GitHub's API (one small request, on its
 * own thread so the window never waits; any failure says nothing). */
static DWORD WINAPI update_thread(LPVOID unused)
{
    HINTERNET ses = NULL, con = NULL, req = NULL;
    char *body = NULL, *tag = NULL;
    DWORD got = 0, n;
    (void)unused;
    ses = WinHttpOpen(L"SSX3-recomp-launcher", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
                      WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses)
        goto out;
    WinHttpSetTimeouts(ses, 5000, 5000, 5000, 5000);
    con = WinHttpConnect(ses, L"api.github.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!con)
        goto out;
    req = WinHttpOpenRequest(con, L"GET", L"/repos/koenhendriks/SSX3-recomp/releases/latest", NULL,
                             WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!req || !WinHttpSendRequest(req, L"Accept: application/vnd.github+json\r\n", (DWORD)-1L,
                                    WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
        || !WinHttpReceiveResponse(req, NULL))
        goto out;
    if (!(body = (char *)malloc(65536)))
        goto out;
    while (got < 65535 && WinHttpReadData(req, body + got, 65535 - got, &n) && n)
        got += n;
    body[got] = 0;
    {
        const char *t = strstr(body, "\"tag_name\""), *q, *e;
        if (t && (q = strchr(t + 10, '"')) != NULL && (e = strchr(q + 1, '"')) != NULL && e - q < 32) {
            if ((tag = (char *)malloc((size_t)(e - q))) != NULL) {
                memcpy(tag, q + 1, (size_t)(e - q - 1));
                tag[e - q - 1] = 0;
            }
        }
    }
out:
    free(body);
    if (req) WinHttpCloseHandle(req);
    if (con) WinHttpCloseHandle(con);
    if (ses) WinHttpCloseHandle(ses);
    if (!tag || !PostMessageA(s_wnd, WM_UPDATE, 0, (LPARAM)tag))
        free(tag);
    return 0;
}

static int s_update_newer;

static void set_update_text(const char *t)
{
    snprintf(s_update_text, sizeof s_update_text, "%s", t);
    SetDlgItemTextA(s_wnd, ID_UPDATE, s_update_text);
    InvalidateRect(GetDlgItem(s_wnd, ID_UPDATE), NULL, TRUE);
}

static void update_answer(char *tag)
{
    char t[128];
    unsigned mine = version_of(SSX3_BUILD_COMMIT), latest = version_of(tag);
    s_update_newer = latest && latest > mine;
    if (s_update_newer && mine)
        snprintf(t, sizeof t, "%s is available: click to download", tag);
    else if (s_update_newer)
        snprintf(t, sizeof t, "Latest release: %s (click to open)", tag);
    else
        snprintf(t, sizeof t, "Up to date");
    set_update_text(t);
    free(tag);
}

/* ---- launch -------------------------------------------------------------- */

static void play(void)
{
    char exe[MAX_PATH], dir[MAX_PATH], cmd[MAX_PATH + 2];
    int res = setting(ID_RES);
    int asp = setting(ID_ASPECT);
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;

    snprintf(exe, sizeof exe, "%s\\%s", s_dir, GAME_EXE);
    if (!file_exists(exe)) {
        MessageBoxA(s_wnd, GAME_EXE " was not found next to the launcher.\n"
                    "Keep launcher.exe in the same folder as " GAME_EXE ".",
                    "SSX 3", MB_ICONERROR);
        return;
    }
    save_settings();
    if (s_advanced
        && MessageBoxA(s_wnd, "You are about to play with the advanced settings.\n\n"
                       "With these, everything can be unstable or flickery, or the game can even crash. "
                       "For a stable experience use the normal, default play: press Cancel, then "
                       "\"Hide advanced\", then Play.\n\n"
                       "Play with the advanced settings anyway?",
                       "SSX 3 - advanced settings", MB_OKCANCEL | MB_ICONWARNING) != IDOK)
        return;
    GetDlgItemTextA(s_wnd, ID_PATH, dir, sizeof dir);
    /* The game's settings, inherited through the environment: these, not the
     * file of RecompLauncher's game page (settings_file.c). */
    SetEnvironmentVariableA("RECOMP_SETTINGS", NULL);
    SetEnvironmentVariableA("RECOMP_GAME_DIR", dir);
    SetEnvironmentVariableA("RECOMP_KEYBOARD", "1");
    /* unset = nobody chose it: the simple window */
    SetEnvironmentVariableA("RECOMP_RES", res > 0 && res < (int)(sizeof k_res / sizeof k_res[0])
                                          ? k_res[res].value : s_advanced ? "monitor" : NULL);
    SetEnvironmentVariableA("RECOMP_WIDESCREEN", asp >= 0 && asp < (int)(sizeof k_aspect / sizeof k_aspect[0])
                                                 ? k_aspect[asp].value : "auto");
    {
        int pc = setting(ID_PACING);
        SetEnvironmentVariableA("RECOMP_PRESENT_TIMING", pc >= 0 && pc < (int)(sizeof k_pacing / sizeof k_pacing[0])
                                                         ? k_pacing[pc].value : "auto");
        int aa = setting(ID_MSAA);
        SetEnvironmentVariableA("RECOMP_MSAA", s_advanced && aa >= 0 && aa < (int)(sizeof k_msaa / sizeof k_msaa[0])
                                               ? k_msaa[aa].value : NULL);
        aa = setting(ID_ANISO);
        SetEnvironmentVariableA("RECOMP_ANISO", aa >= 0 && aa < (int)(sizeof k_aniso / sizeof k_aniso[0])
                                                ? k_aniso[aa].value : NULL);
        aa = setting(ID_DRAWDIST);
        SetEnvironmentVariableA("RECOMP_DRAW_DIST", s_advanced && aa >= 0 && aa < (int)(sizeof k_drawdist / sizeof k_drawdist[0])
                                                    ? k_drawdist[aa].value : NULL);
        aa = setting(ID_LODDIST);
        SetEnvironmentVariableA("RECOMP_LOD_DIST", aa >= 0 && aa < (int)(sizeof k_loddist / sizeof k_loddist[0])
                                                   ? k_loddist[aa].value : NULL);
        aa = setting(ID_SHADOWS);
        SetEnvironmentVariableA("RECOMP_SHADOW_RES", aa >= 0 && aa < (int)(sizeof k_shadows / sizeof k_shadows[0])
                                                     ? k_shadows[aa].value : NULL);
        aa = setting(ID_AUDIO);
        SetEnvironmentVariableA("RECOMP_AUDIO_CHANNELS", aa >= 0 && aa < (int)(sizeof k_audio / sizeof k_audio[0])
                                                         ? k_audio[aa].value : NULL);
    }
    SetEnvironmentVariableA("RECOMP_FULLSCREEN", setting(ID_FULLSCREEN) ? "1" : NULL);
    SetEnvironmentVariableA("RECOMP_CRT", setting(ID_CRT) ? "1" : NULL);
    {
        /* Frame rate above 60: frames are rendered between the game's;
         * motion blur is not applied to those and would flicker: off. */
        int fr = setting(ID_FRAMERATE);
        const char *fv = fr > 0 && fr < (int)(sizeof k_framerate / sizeof k_framerate[0]) ? k_framerate[fr].value : NULL;
        SetEnvironmentVariableA("RECOMP_FPS", fv);
        SetEnvironmentVariableA("RECOMP_MBLUR", setting(ID_MBLUR) && !fv ? "0.5" : NULL);
    }
    SetEnvironmentVariableA("RECOMP_CAM", setting(ID_CAM) ? "1" : NULL);
    SetEnvironmentVariableA("RECOMP_FPS_OVERLAY", setting(ID_FPS) ? "1" : NULL);
    SetEnvironmentVariableA("RECOMP_HDTEX", setting(ID_HDTEX) ? NULL : "0");
    SetEnvironmentVariableA("RECOMP_HUD_EDGES", setting(ID_HUDEDGES) ? NULL : "0");
    SetEnvironmentVariableA("RECOMP_MENU_STRETCH", setting(ID_MENUSTRETCH) ? "1" : NULL);
    SetEnvironmentVariableA("RECOMP_SKIP_INTRO", setting(ID_SKIPINTRO) ? "1" : "0");
    SetEnvironmentVariableA("RECOMP_FAST_BOOT", setting(ID_FASTBOOT) ? NULL : "0");
    SetEnvironmentVariableA("RECOMP_DEBUG_MENU", setting(ID_DEBUGMENU) ? "1" : NULL);
    SetEnvironmentVariableA("RECOMP_MONEY_CHEAT", setting(ID_MONEY) ? "1" : NULL);
    SetEnvironmentVariableA("RECOMP_ACH_POPUPS", setting(ID_ACHPOPUPS) ? NULL : "0");
    {
        int ll = setting(ID_LOGLEVEL);
        SetEnvironmentVariableA("RECOMP_LOG_LEVEL", ll >= 0 && ll < (int)(sizeof k_loglevel / sizeof k_loglevel[0])
                                                    ? k_loglevel[ll].value : NULL);
    }

    ZeroMemory(&si, sizeof si);
    si.cb = sizeof si;
    snprintf(cmd, sizeof cmd, "\"%s\"", exe);
    if (!CreateProcessA(exe, cmd, NULL, NULL, FALSE, 0, NULL, s_dir, &si, &pi)) {
        char m[256];
        snprintf(m, sizeof m, "Could not start " GAME_EXE " (error %lu).", GetLastError());
        MessageBoxA(s_wnd, m, "SSX 3", MB_ICONERROR);
        return;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    DestroyWindow(s_wnd);
}

static void open_logs(void)
{
    /* The game writes its log to logs\ in RecompLauncher's data folder, the
     * portable folder or beside the game folder (main.c session_log_open). */
    char dir[MAX_PATH], logs[MAX_PATH], port[MAX_PATH + 16], *slash;
    const char *rl = getenv("RECOMPLAUNCHER_DATA");
    GetDlgItemTextA(s_wnd, ID_PATH, dir, sizeof dir);
    snprintf(port, sizeof port, "%s\\portable", s_dir);
    if (rl && *rl) {
        GetFullPathNameA(rl, sizeof logs, logs, NULL);
    } else if (dir_exists(port)) {
        snprintf(logs, sizeof logs, "%s", port);
    } else {
        GetFullPathNameA(*dir ? dir : s_dir, sizeof logs, logs, NULL);
        if (*dir && (slash = strrchr(logs, '\\')) != NULL)
            *slash = 0;
    }
    strncat(logs, "\\logs", sizeof logs - strlen(logs) - 1);
    if (!dir_exists(logs)) {
        MessageBoxA(s_wnd, "No logs yet: they appear after the game has run once.", "SSX 3",
                    MB_ICONINFORMATION);
        return;
    }
    {
        /* the folder with this session's file selected (logs\latest.txt) */
        char lp[MAX_PATH + 16], name[MAX_PATH], arg[2 * MAX_PATH];
        FILE *f;
        size_t n = 0;
        snprintf(lp, sizeof lp, "%s\\latest.txt", logs);
        if ((f = fopen(lp, "r")) != NULL) {
            if (fgets(name, sizeof name, f))
                n = strcspn(name, "\r\n");
            fclose(f);
        }
        if (n) {
            name[n] = 0;
            snprintf(arg, sizeof arg, "/select,\"%s\\%s\"", logs, name);
            if ((INT_PTR)ShellExecuteA(s_wnd, "open", "explorer.exe", arg, NULL, SW_SHOWNORMAL) > 32)
                return;
        }
    }
    ShellExecuteA(s_wnd, "open", logs, NULL, NULL, SW_SHOWNORMAL);
}

/* The folder with the saves the game will load: `root`\\UDATA, and in it this
 * game's own folder once there is one. 0 = no UDATA there. */
static int saves_in(const WCHAR *root, WCHAR *out)
{
    WCHAR p[MAX_PATH], own[MAX_PATH];
    DWORD a;
    if (!*root || wcslen(root) > MAX_PATH - 24)
        return 0;
    swprintf(p, MAX_PATH, L"%ls\\UDATA", root);
    a = GetFileAttributesW(p);
    if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY))
        return 0;
    swprintf(own, MAX_PATH, L"%ls\\4541003c", p);
    a = GetFileAttributesW(own);
    if (!GetFullPathNameW(a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) ? own : p,
                          MAX_PATH, out, NULL))
        return 0;
    return 1;
}

/* Where the game looks, in its order (toolkit xbox_path_init, portable.c):
 * RECOMP_SAVE_DIR; else the first with a UDATA folder of RECOMP_SYSTEM_DIR or
 * the portable folder or %LOCALAPPDATA%\xboxrecomp, and the game folder. A
 * portable folder without one gets a copy of the others' at the first start. */
static void open_saves(void)
{
    WCHAR root[4][MAX_PATH], dir[MAX_PATH];
    char game[MAX_PATH], port[MAX_PATH + 16];
    DWORD n;
    int i, own;
    memset(root, 0, sizeof root);
    n = GetEnvironmentVariableW(L"RECOMP_SAVE_DIR", root[0], MAX_PATH);
    own = n > 0 && n < MAX_PATH;
    if (!own) {
        root[0][0] = 0;
        n = GetEnvironmentVariableW(L"RECOMP_SYSTEM_DIR", root[1], MAX_PATH);
        if (!n || n >= MAX_PATH) {
            root[1][0] = 0;
            snprintf(port, sizeof port, "%s\\portable", s_dir);
            if (dir_exists(port))
                MultiByteToWideChar(CP_ACP, 0, port, -1, root[1], MAX_PATH);
            if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, root[2]))
                    && wcslen(root[2]) < MAX_PATH - 16)
                wcscat(root[2], L"\\xboxrecomp");
            else
                root[2][0] = 0;
        }
        GetDlgItemTextA(s_wnd, ID_PATH, game, sizeof game);
        MultiByteToWideChar(CP_ACP, 0, game, -1, root[3], MAX_PATH);
    }
    for (i = 0; i < 4; i++)
        if (saves_in(root[i], dir)) {
            ShellExecuteW(s_wnd, L"open", dir, NULL, NULL, SW_SHOWNORMAL);
            return;
        }
    MessageBoxA(s_wnd, "No save files yet: the folder appears after the game has run once.", "SSX 3",
                MB_ICONINFORMATION);
}

/* ---- controls (keys.ini) ------------------------------------------------- */

/* The Controls window: every Xbox control gets a keyboard key and a
 * controller input. Click a box, then press the key or the controller
 * button / trigger / stick direction to use; click it again while it waits
 * to leave it unbound. Saved as keys.ini next to the game, which reads it at
 * start (the toolkit's src/input/xinput_device.c -- same names, same
 * defaults as here). */
#define NCTL 24
static const char *const k_ctl_name[NCTL] = {
    "up", "down", "left", "right", "start", "back", "ls", "rs",
    "a", "b", "x", "y", "black", "white", "lt", "rt",
    "lstick_left", "lstick_right", "lstick_down", "lstick_up",
    "rstick_left", "rstick_right", "rstick_down", "rstick_up" };
static const char *const k_ctl_label[NCTL] = {
    "D-pad up", "D-pad down", "D-pad left", "D-pad right", "Start", "Back",
    "Left stick click", "Right stick click", "A", "B", "X", "Y", "Black", "White",
    "Left trigger", "Right trigger", "Left stick left", "Left stick right",
    "Left stick down", "Left stick up", "Right stick left", "Right stick right",
    "Right stick down", "Right stick up" };
static const int k_key_def[NCTL] = {
    0x26, 0x28, 0x25, 0x27, 0x0D, 0x08, 0x10, 0x11,
    'Z', 'X', 'A', 'S', 'E', 'Q', '1', '3',
    0x64, 0x66, 0x62, 0x68, 'J', 'L', 'K', 'I' };
#define NSRC 25                     /* controller inputs; the last is none */
static const char *const k_src_name[NSRC] = {
    "up", "down", "left", "right", "start", "back", "ls", "rs",
    "a", "b", "x", "y", "lb", "rb", "lt", "rt",
    "lstick_left", "lstick_right", "lstick_down", "lstick_up",
    "rstick_left", "rstick_right", "rstick_down", "rstick_up", "none" };
static const char *const k_src_label[NSRC] = {
    "D-pad up", "D-pad down", "D-pad left", "D-pad right", "Start", "Back",
    "Left stick click", "Right stick click", "A", "B", "X", "Y", "LB", "RB", "LT", "RT",
    "Left stick left", "Left stick right", "Left stick down", "Left stick up",
    "Right stick left", "Right stick right", "Right stick down", "Right stick up", "(none)" };
static const int k_src_def[NCTL] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 23 };
static const struct { const char *n; int vk; } k_keynames[] = {
    {"enter", 0x0D}, {"space", 0x20}, {"backspace", 0x08}, {"tab", 0x09},
    {"shift", 0x10}, {"ctrl", 0x11}, {"alt", 0x12}, {"esc", 0x1B}, {"up", 0x26},
    {"down", 0x28}, {"left", 0x25}, {"right", 0x27}, {"home", 0x24}, {"end", 0x23},
    {"pageup", 0x21}, {"pagedown", 0x22}, {"insert", 0x2D}, {"delete", 0x2E},
    {"capslock", 0x14}, {"pause", 0x13}, {"comma", 0xBC}, {"period", 0xBE},
    {"minus", 0xBD}, {"equals", 0xBB}, {"semicolon", 0xBA}, {"slash", 0xBF},
    {"backslash", 0xDC}, {"quote", 0xDE}, {"grave", 0xC0}, {"lbracket", 0xDB},
    {"rbracket", 0xDD}, {"multiply", 0x6A}, {"add", 0x6B}, {"subtract", 0x6D},
    {"decimal", 0x6E}, {"divide", 0x6F},
    /* accepted when reading only */
    {"return", 0x0D}, {"control", 0x11}, {"escape", 0x1B}, {"plus", 0xBB},
};
#define NKEYNAMES_WRITE 36

enum { ID_CTL_KEY = 2000, ID_CTL_PAD = 2100, ID_CTL_SAVE = 2200, ID_CTL_CANCEL, ID_CTL_DEFAULTS,
       ID_CTL_HINT, ID_CTL_TIMER = 7 };
static HWND s_ctl;                  /* the Controls window, while open */
static int s_bind_key[NCTL], s_bind_pad[NCTL];
static int s_cap_row = -1, s_cap_pad;   /* waiting for input: row, 1 = controller */
static DWORD s_cap_t0;
static int s_cap_base[4][NSRC];

static void key_token(int vk, char *out, size_t n)
{
    size_t i;
    if (!vk) { snprintf(out, n, "none"); return; }
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) { snprintf(out, n, "%c", vk >= 'A' && vk <= 'Z' ? vk - 'A' + 'a' : vk); return; }
    if (vk >= 0x60 && vk <= 0x69) { snprintf(out, n, "numpad%d", vk - 0x60); return; }
    if (vk >= 0x70 && vk <= 0x87) { snprintf(out, n, "f%d", vk - 0x6F); return; }
    for (i = 0; i < NKEYNAMES_WRITE; i++)
        if (k_keynames[i].vk == vk) { snprintf(out, n, "%s", k_keynames[i].n); return; }
    snprintf(out, n, "0x%02X", vk);
}

static int key_parse(const char *t)
{
    size_t i;
    if (!strcmp(t, "none")) return 0;
    if (t[0] && !t[1]) {
        if (t[0] >= 'a' && t[0] <= 'z') return t[0] - 'a' + 'A';
        if (t[0] >= '0' && t[0] <= '9') return t[0];
        return -1;
    }
    if (t[0] == '0' && t[1] == 'x') return (int)strtol(t, NULL, 16) & 0xFF;
    if (!strncmp(t, "numpad", 6) && t[6] >= '0' && t[6] <= '9' && !t[7]) return 0x60 + t[6] - '0';
    if (t[0] == 'f' && t[1] >= '1' && t[1] <= '9') {
        int k = atoi(t + 1);
        if (k >= 1 && k <= 24) return 0x6F + k;
    }
    for (i = 0; i < sizeof k_keynames / sizeof k_keynames[0]; i++)
        if (!strcmp(t, k_keynames[i].n)) return k_keynames[i].vk;
    return -1;
}

static void key_label(int vk, char *out, size_t n)
{
    char t[32];
    key_token(vk, t, sizeof t);
    if (!vk)
        snprintf(out, n, "(none)");
    else if (t[0] == '0' && t[1] == 'x')
        snprintf(out, n, "Key %s", t);
    else {
        snprintf(out, n, "%s", t);
        out[0] = (char)toupper((unsigned char)out[0]);
        if (!strncmp(out, "Numpad", 6) || out[1] == 0 || (out[0] == 'F' && isdigit((unsigned char)out[1])))
            ;
        else if (!strcmp(out, "Pageup")) snprintf(out, n, "Page Up");
        else if (!strcmp(out, "Pagedown")) snprintf(out, n, "Page Down");
        else if (!strcmp(out, "Capslock")) snprintf(out, n, "Caps Lock");
        else if (!strcmp(out, "Lbracket")) snprintf(out, n, "[");
        else if (!strcmp(out, "Rbracket")) snprintf(out, n, "]");
        else if (!strcmp(out, "Comma")) snprintf(out, n, ",");
        else if (!strcmp(out, "Period")) snprintf(out, n, ".");
        else if (!strcmp(out, "Minus")) snprintf(out, n, "-");
        else if (!strcmp(out, "Equals")) snprintf(out, n, "=");
        else if (!strcmp(out, "Semicolon")) snprintf(out, n, ";");
        else if (!strcmp(out, "Slash")) snprintf(out, n, "/");
        else if (!strcmp(out, "Backslash")) snprintf(out, n, "\\");
        else if (!strcmp(out, "Quote")) snprintf(out, n, "'");
        else if (!strcmp(out, "Grave")) snprintf(out, n, "`");
    }
}

static void keys_path(char *p, size_t n)
{
    snprintf(p, n, "%s\\keys.ini", s_dir);
}

static void controls_defaults(void)
{
    int i;
    for (i = 0; i < NCTL; i++) {
        s_bind_key[i] = k_key_def[i];
        s_bind_pad[i] = k_src_def[i];
    }
}

static void controls_load(void)
{
    char path[MAX_PATH], line[256];
    FILE *f;
    controls_defaults();
    keys_path(path, sizeof path);
    if (!(f = fopen(path, "r")))
        return;
    while (fgets(line, sizeof line, f)) {
        char *p, *name, *val, *e;
        int i, pad = 0;
        for (p = line; *p; p++) {
            if (*p == '#' || *p == ';' || *p == '\r' || *p == '\n') { *p = 0; break; }
            *p = (char)tolower((unsigned char)*p);
        }
        if (!(e = strchr(line, '=')))
            continue;
        *e = 0;
        name = line; val = e + 1;
        while (*name == ' ' || *name == '\t') name++;
        while (*val == ' ' || *val == '\t') val++;
        for (e = name + strlen(name); e > name && (e[-1] == ' ' || e[-1] == '\t'); ) *--e = 0;
        for (e = val + strlen(val); e > val && (e[-1] == ' ' || e[-1] == '\t'); ) *--e = 0;
        if (!strncmp(name, "pad.", 4)) { pad = 1; name += 4; }
        for (i = 0; i < NCTL; i++) {
            if (strcmp(name, k_ctl_name[i]))
                continue;
            if (pad) {
                int s;
                for (s = 0; s < NSRC; s++)
                    if (!strcmp(val, k_src_name[s])) { s_bind_pad[i] = s; break; }
            } else {
                int vk = key_parse(val);
                if (vk >= 0)
                    s_bind_key[i] = vk;
            }
        }
    }
    fclose(f);
}

static int controls_save(void)
{
    char path[MAX_PATH], t[32];
    FILE *f;
    int i;
    keys_path(path, sizeof path);
    if (!(f = fopen(path, "w")))
        return 0;
    fprintf(f, "# SSX 3 controls, written by the launcher's Controls window (it reads this\n"
               "# file back, so editing by hand works too). <control> = keyboard key,\n"
               "# pad.<control> = controller input; none = unbound. See keys.example.ini.\n\n");
    for (i = 0; i < NCTL; i++) {
        key_token(s_bind_key[i], t, sizeof t);
        fprintf(f, "%s = %s\n", k_ctl_name[i], t);
    }
    fprintf(f, "\n");
    for (i = 0; i < NCTL; i++)
        fprintf(f, "pad.%s = %s\n", k_ctl_name[i], k_src_name[s_bind_pad[i]]);
    fclose(f);
    return 1;
}

static void controls_show(void)
{
    char t[64];
    int i;
    for (i = 0; i < NCTL; i++) {
        if (s_cap_row == i && !s_cap_pad)
            snprintf(t, sizeof t, "press a key...");
        else
            key_label(s_bind_key[i], t, sizeof t);
        SetDlgItemTextA(s_ctl, ID_CTL_KEY + i, t);
        SetDlgItemTextA(s_ctl, ID_CTL_PAD + i, s_cap_row == i && s_cap_pad
                        ? "press on the controller..." : k_src_label[s_bind_pad[i]]);
    }
}

/* Every controller input of pad p as 0..32767 (k_src_name order). */
static int pad_raw(DWORD p, int *raw)
{
    static const WORD bit[14] = {
        XINPUT_GAMEPAD_DPAD_UP, XINPUT_GAMEPAD_DPAD_DOWN, XINPUT_GAMEPAD_DPAD_LEFT,
        XINPUT_GAMEPAD_DPAD_RIGHT, XINPUT_GAMEPAD_START, XINPUT_GAMEPAD_BACK,
        XINPUT_GAMEPAD_LEFT_THUMB, XINPUT_GAMEPAD_RIGHT_THUMB, XINPUT_GAMEPAD_A,
        XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X, XINPUT_GAMEPAD_Y,
        XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER };
    XINPUT_STATE xs;
    int i;
    memset(raw, 0, NSRC * sizeof *raw);
    if (XInputGetState(p, &xs) != ERROR_SUCCESS)
        return 0;
    for (i = 0; i < 14; i++)
        raw[i] = (xs.Gamepad.wButtons & bit[i]) ? 32767 : 0;
    raw[14] = xs.Gamepad.bLeftTrigger * 128;
    raw[15] = xs.Gamepad.bRightTrigger * 128;
#define HALF(n, ps, v) do { int v_ = (v); raw[n] = v_ < 0 ? -v_ : 0; raw[ps] = v_ > 0 ? v_ : 0; } while (0)
    HALF(16, 17, xs.Gamepad.sThumbLX);
    HALF(18, 19, xs.Gamepad.sThumbLY);
    HALF(20, 21, xs.Gamepad.sThumbRX);
    HALF(22, 23, xs.Gamepad.sThumbRY);
#undef HALF
    return 1;
}

static void capture_end(void)
{
    s_cap_row = -1;
    KillTimer(s_ctl, ID_CTL_TIMER);
    controls_show();
}

static void capture_start(int row, int pad)
{
    DWORD p;
    if (s_cap_row == row && s_cap_pad == pad) {    /* clicked again: unbind */
        if (pad)
            s_bind_pad[row] = NSRC - 1;
        else
            s_bind_key[row] = 0;
        capture_end();
        return;
    }
    s_cap_row = row;
    s_cap_pad = pad;
    s_cap_t0 = GetTickCount();
    for (p = 0; p < 4; p++)
        pad_raw(p, s_cap_base[p]);
    SetTimer(s_ctl, ID_CTL_TIMER, 30, NULL);
    controls_show();
}

/* From the message loop: a key while waiting for one. */
static void capture_key(int vk)
{
    if (vk == VK_LSHIFT || vk == VK_RSHIFT) vk = VK_SHIFT;
    if (vk == VK_LCONTROL || vk == VK_RCONTROL) vk = VK_CONTROL;
    if (vk == VK_LMENU || vk == VK_RMENU) vk = VK_MENU;
    s_bind_key[s_cap_row] = vk & 0xFF;
    capture_end();
}

static void capture_poll(void)
{
    DWORD p;
    if (GetTickCount() - s_cap_t0 > 6000) {       /* nothing pressed: leave it */
        capture_end();
        return;
    }
    if (!s_cap_pad)
        return;
    for (p = 0; p < 4; p++) {
        int raw[NSRC], s;
        if (!pad_raw(p, raw))
            continue;
        for (s = 0; s < NSRC - 1; s++) {
            int thr = s >= 16 ? 24000 : s >= 14 ? 20000 : 16000;
            if (raw[s] > thr && s_cap_base[p][s] <= thr) {
                s_bind_pad[s_cap_row] = s;
                capture_end();
                return;
            }
            if (raw[s] <= thr)
                s_cap_base[p][s] = raw[s];       /* released: may fire later */
        }
    }
}

static HWND ctl_add(const char *cls, const char *text, DWORD style, int id, int x, int y, int w, int h, HFONT f)
{
    HWND c = CreateWindowExA(0, cls, text, WS_CHILD | WS_VISIBLE | style, S(x), S(y), S(w), S(h),
                             s_ctl, (HMENU)(INT_PTR)id, s_inst, NULL);
    SendMessageA(c, WM_SETFONT, (WPARAM)f, TRUE);
    return c;
}

static void controls_close(int save)
{
    if (save && !controls_save()) {
        MessageBoxA(s_ctl, "keys.ini could not be written next to the launcher.", "SSX 3 Controls", MB_ICONERROR);
        return;
    }
    s_cap_row = -1;
    EnableWindow(s_wnd, TRUE);
    DestroyWindow(s_ctl);
    s_ctl = NULL;
    SetForegroundWindow(s_wnd);
}

static LRESULT CALLBACK ctl_proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_COMMAND: {
        int id = LOWORD(w);
        if (id >= ID_CTL_KEY && id < ID_CTL_KEY + NCTL) { capture_start(id - ID_CTL_KEY, 0); return 0; }
        if (id >= ID_CTL_PAD && id < ID_CTL_PAD + NCTL) { capture_start(id - ID_CTL_PAD, 1); return 0; }
        if (id == ID_CTL_SAVE) { controls_close(1); return 0; }
        if (id == ID_CTL_CANCEL) { controls_close(0); return 0; }
        if (id == ID_CTL_DEFAULTS) { s_cap_row = -1; controls_defaults(); controls_show(); return 0; }
        break;
    }
    case WM_TIMER:
        if (w == ID_CTL_TIMER && s_cap_row >= 0)
            capture_poll();
        return 0;
    case WM_CTLCOLORSTATIC:
        SetBkMode((HDC)w, TRANSPARENT);
        return (LRESULT)s_bg;
    case WM_CLOSE:
        controls_close(0);
        return 0;
    }
    return DefWindowProcA(h, m, w, l);
}

static void controls_open(void)
{
    static int registered;
    int i, y0 = 64, row = 27, x;
    RECT r, pr;
    if (s_ctl) {
        SetForegroundWindow(s_ctl);
        return;
    }
    if (!registered) {
        WNDCLASSA wc;
        ZeroMemory(&wc, sizeof wc);
        wc.lpfnWndProc = ctl_proc;
        wc.hInstance = s_inst;
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
        wc.hbrBackground = s_bg;
        wc.lpszClassName = "SSX3Controls";
        RegisterClassA(&wc);
        registered = 1;
    }
    controls_load();
    s_ctl = CreateWindowExA(0, "SSX3Controls", "SSX 3 Controls", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                            CW_USEDEFAULT, CW_USEDEFAULT, 100, 100, s_wnd, NULL, s_inst, NULL);
    ctl_add("STATIC", "Click a box, then press the key or the controller button, trigger or stick "
            "direction to use for it (any of them, for any control). Click a box again while it "
            "waits to leave it unbound. Controller changes apply to every controller.",
            0, ID_CTL_HINT, 20, 12, 800, 40, s_font);
    for (x = 0; x < 2; x++) {
        int cx = 20 + x * 410;
        ctl_add("STATIC", "Xbox control", 0, -1, cx, y0, 130, 18, s_bold);
        ctl_add("STATIC", "Keyboard", 0, -1, cx + 134, y0, 110, 18, s_bold);
        ctl_add("STATIC", "Controller", 0, -1, cx + 252, y0, 140, 18, s_bold);
    }
    for (i = 0; i < NCTL; i++) {
        int cx = 20 + (i / 12) * 410, cy = y0 + 24 + (i % 12) * row;
        ctl_add("STATIC", k_ctl_label[i], 0, -1, cx, cy + 4, 130, 20, s_font);
        ctl_add("BUTTON", "", BS_PUSHBUTTON | WS_TABSTOP, ID_CTL_KEY + i, cx + 134, cy, 110, 24, s_font);
        ctl_add("BUTTON", "", BS_PUSHBUTTON | WS_TABSTOP, ID_CTL_PAD + i, cx + 252, cy, 140, 24, s_font);
    }
    i = y0 + 24 + 12 * row + 6;
    ctl_add("STATIC", "F1, F3-F8, F11 and F12 keep their in-game jobs (settings, FPS, ...) even when bound. "
            "The keyboard plays as player 1.", 0, -1, 20, i, 800, 20, s_font);
    i += 30;
    ctl_add("BUTTON", "Reset to defaults", BS_PUSHBUTTON | WS_TABSTOP, ID_CTL_DEFAULTS, 20, i, 130, 30, s_font);
    ctl_add("BUTTON", "Cancel", BS_PUSHBUTTON | WS_TABSTOP, ID_CTL_CANCEL, 590, i, 110, 30, s_font);
    ctl_add("BUTTON", "Save", BS_DEFPUSHBUTTON | WS_TABSTOP, ID_CTL_SAVE, 710, i, 110, 30, s_bold);
    i += 46;
    r.left = 0; r.top = 0; r.right = S(840); r.bottom = S(i);
    AdjustWindowRectEx(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, FALSE, 0);
    GetWindowRect(s_wnd, &pr);
    {
        /* centred on the launcher, which can be the narrower one: kept on
         * its display */
        MONITORINFO mi;
        int x = pr.left + ((pr.right - pr.left) - (r.right - r.left)) / 2, y = pr.top + 30;
        mi.cbSize = sizeof mi;
        if (GetMonitorInfoA(MonitorFromWindow(s_wnd, MONITOR_DEFAULTTOPRIMARY), &mi)) {
            if (x + (r.right - r.left) > mi.rcWork.right) x = mi.rcWork.right - (r.right - r.left);
            if (y + (r.bottom - r.top) > mi.rcWork.bottom) y = mi.rcWork.bottom - (r.bottom - r.top);
            if (x < mi.rcWork.left) x = mi.rcWork.left;
            if (y < mi.rcWork.top) y = mi.rcWork.top;
        }
        SetWindowPos(s_ctl, NULL, x, y, r.right - r.left, r.bottom - r.top, SWP_NOZORDER);
    }
    s_cap_row = -1;
    controls_show();
    EnableWindow(s_wnd, FALSE);
    ShowWindow(s_ctl, SW_SHOW);
}

/* ---- window -------------------------------------------------------------- */

static HWND add(const char *cls, const char *text, DWORD style, int id, int x, int y, int w, int h, HFONT f)
{
    HWND c = CreateWindowExA(0, cls, text, WS_CHILD | WS_VISIBLE | style, S(x), S(y), S(w), S(h),
                             s_wnd, (HMENU)(INT_PTR)id, s_inst, NULL);
    SendMessageA(c, WM_SETFONT, (WPARAM)f, TRUE);
    return c;
}

static void make_fonts(void)
{
    NONCLIENTMETRICSA m;
    LOGFONTA lf;
    m.cbSize = sizeof m;
    SystemParametersInfoA(SPI_GETNONCLIENTMETRICS, sizeof m, &m, 0);
    lf = m.lfMessageFont;
    lf.lfHeight = -MulDiv(9, s_dpi, 72);
    s_font = CreateFontIndirectA(&lf);
    lf.lfWeight = FW_SEMIBOLD;
    s_bold = CreateFontIndirectA(&lf);
    lf.lfHeight = -MulDiv(16, s_dpi, 72);
    lf.lfWeight = FW_BOLD;
    s_title = CreateFontIndirectA(&lf);
    lf.lfHeight = -MulDiv(14, s_dpi, 72);
    lf.lfWeight = FW_SEMIBOLD;
    s_play = CreateFontIndirectA(&lf);
}

/* A label and a dropdown filled from a table, one row. */
#define LCOMBO(text, id, table, x, y) do { \
        HWND cb_; int i_; \
        add("STATIC", text, 0, -1, (x), (y) + 4, 115, 20, s_font); \
        cb_ = add("COMBOBOX", "", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, id, (x) + 120, (y), 270, 200, s_font); \
        for (i_ = 0; i_ < (int)(sizeof table / sizeof table[0]); i_++) \
            SendMessageA(cb_, CB_ADDSTRING, 0, (LPARAM)table[i_].label); \
    } while (0)
#define LCHECK(text, id, x, y) add("BUTTON", text, BS_AUTOCHECKBOX | WS_TABSTOP, id, (x), (y), 390, 22, s_font)

/* What the display the launcher is on means for 60 FPS: even on a multiple
 * of 60 Hz; uneven on other rates unless variable refresh is on (the
 * launcher cannot see whether it is). */
static void pacing_note(void)
{
    DEVMODEA dm;
    MONITORINFOEXA mi;
    char text[200];
    int hz = 0, mult;
    memset(&mi, 0, sizeof mi);
    mi.cbSize = sizeof mi;
    memset(&dm, 0, sizeof dm);
    dm.dmSize = sizeof dm;
    if (GetMonitorInfoA(MonitorFromWindow(s_wnd, MONITOR_DEFAULTTOPRIMARY), (MONITORINFO *)&mi)
        && EnumDisplaySettingsA(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm))
        hz = (int)dm.dmDisplayFrequency;
    mult = hz > 0 ? (hz + 30) / 60 : 0;
    if (hz <= 0)
        text[0] = 0;
    else if (mult >= 1 && abs(hz - mult * 60) <= hz / 100 + 1)
        snprintf(text, sizeof text, "This display runs at %d Hz: 60 FPS is shown evenly.%s", hz,
                 hz <= 61 ? " With G-Sync/FreeSync on, pick Variable refresh display." : "");
    else
        snprintf(text, sizeof text, "This display runs at %d Hz: 60 FPS is shown unevenly unless "
                 "G-Sync/FreeSync is on. Otherwise use 60 or 120 Hz.", hz);
    SetDlgItemTextA(s_wnd, ID_PACENOTE, text);
}

/* The window's client area to w x h (96-DPI units): around its own centre,
 * inside the work area of the display it is on. */
static void fit_window(int w, int h)
{
    RECT r = {0, 0, S(w), S(h)}, o;
    MONITORINFO mi;
    int x, y;
    AdjustWindowRectEx(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE, 0);
    w = r.right - r.left;
    h = r.bottom - r.top;
    GetWindowRect(s_wnd, &o);
    x = (o.left + o.right - w) / 2;
    y = (o.top + o.bottom - h) / 2;
    mi.cbSize = sizeof mi;
    if (GetMonitorInfoA(MonitorFromWindow(s_wnd, MONITOR_DEFAULTTOPRIMARY), &mi)) {
        if (x + w > mi.rcWork.right) x = mi.rcWork.right - w;
        if (y + h > mi.rcWork.bottom) y = mi.rcWork.bottom - h;
        if (x < mi.rcWork.left) x = mi.rcWork.left;
        if (y < mi.rcWork.top) y = mi.rcWork.top;
    }
    SetWindowPos(s_wnd, NULL, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
}

/* The window players get: the game folder, the controllers and their
 * bindings, the HD textures and Play. Everything else is on its default. */
static void build_simple(void)
{
    int y = 16, i, x = 24, w = 472;
    add("STATIC", "SSX 3", 0, -1, x, y, 84, 30, s_title);
    add("STATIC", SSX3_BUILD_COMMIT, 0, -1, x + 88, y + 11, 150, 18, s_font);
    add("STATIC", "", SS_NOTIFY | SS_RIGHT, ID_UPDATE, x + w - 232, y + 11, 232, 18, s_font);
    y += 48;

    add("STATIC", "Game files", 0, -1, x, y, w, 18, s_bold);
    y += 22;
    add("EDIT", "", WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, ID_PATH, x, y, w - 98, 24, s_font);
    add("BUTTON", "Browse...", BS_PUSHBUTTON | WS_TABSTOP, ID_BROWSE, x + w - 90, y - 1, 90, 26, s_font);
    y += 30;
    add("STATIC", "", 0, ID_STATUS, x, y, w, 34, s_font);   /* two lines: the messages are long */
    y += 44;

    add("STATIC", "Controllers", 0, -1, x, y, w, 18, s_bold);
    y += 22;
    for (i = 0; i < 4; i++, y += 21)
        add("STATIC", "", 0, ID_PAD0 + i, x, y, w, 20, s_font);
    y += 6;
    add("BUTTON", "Controls...", BS_PUSHBUTTON | WS_TABSTOP, ID_CONTROLS, x, y, 100, 28, s_font);
    add("STATIC", "Bind any key or controller input to any button.", 0, -1, x + 112, y + 6, w - 112, 20, s_font);
    y += 44;

    add("BUTTON", "HD textures (Bl4ckH4nd's HD texture pack)", BS_AUTOCHECKBOX | WS_TABSTOP, ID_HDTEX,
        x, y, w, 22, s_font);
    y += 38;

    add("BUTTON", "Play", BS_DEFPUSHBUTTON | WS_TABSTOP, ID_PLAY, x, y, w, 52, s_play);
    y += 66;
    add("BUTTON", "Show advanced", BS_PUSHBUTTON | WS_TABSTOP, ID_ADVANCED, x, y, 120, 28, s_font);
    add("BUTTON", "Open save file folder", BS_PUSHBUTTON | WS_TABSTOP, ID_SAVES, x + w - 160, y, 160, 28, s_font);
    y += 38;
    add("STATIC", "In game:  F1 settings   F11 fullscreen", SS_CENTER, -1, x, y, w, 20, s_font);
    y += 32;
    fit_window(w + 2 * x, y);
}

/* The window with every setting. */
static void build_advanced(void)
{
    int y = 14, ya, yb, i, xa = 20, xb = 450;
    HWND cb;
    char auto_res[96], sub[128];
    add("STATIC", "SSX 3", 0, -1, 20, y, 300, 30, s_title);
    snprintf(sub, sizeof sub, "static recompilation for Windows   %s", SSX3_BUILD_COMMIT);
    add("STATIC", sub, 0, -1, 104, y + 11, 330, 18, s_font);
    add("STATIC", "", SS_NOTIFY | SS_RIGHT, ID_UPDATE, 440, y + 11, 400, 18, s_font);
    y += 44;

    add("STATIC", "Game files", 0, -1, 20, y, 400, 18, s_bold);
    y += 22;
    add("EDIT", "", WS_BORDER | ES_AUTOHSCROLL, ID_PATH, 20, y, 722, 24, s_font);
    add("BUTTON", "Browse...", BS_PUSHBUTTON | WS_TABSTOP, ID_BROWSE, 750, y - 1, 90, 26, s_font);
    y += 30;
    add("STATIC", "", 0, ID_STATUS, 20, y, 820, 20, s_font);
    y += 30;

    /* left column: how it looks */
    ya = y;
    add("STATIC", "Display", 0, -1, xa, ya, 400, 18, s_bold);
    ya += 24;
    LCOMBO("Resolution", ID_RES, k_res, xa, ya);
    cb = GetDlgItem(s_wnd, ID_RES);
    snprintf(auto_res, sizeof auto_res, "Auto (your monitor: %dp)", GetSystemMetrics(SM_CYSCREEN));
    SendMessageA(cb, CB_DELETESTRING, 0, 0);
    SendMessageA(cb, CB_INSERTSTRING, 0, (LPARAM)auto_res);
    ya += 30;
    LCOMBO("Aspect ratio", ID_ASPECT, k_aspect, xa, ya);
    ya += 30;
    LCOMBO("Frame pacing", ID_PACING, k_pacing, xa, ya);
    ya += 28;
    add("STATIC", "", 0, ID_PACENOTE, xa + 120, ya, 270, 34, s_font);
    pacing_note();
    ya += 38;
    LCOMBO("Frame rate", ID_FRAMERATE, k_framerate, xa, ya);
    ya += 32;
    LCHECK("Fullscreen (F11 toggles in game)", ID_FULLSCREEN, xa, ya);
    ya += 24;
    LCHECK("HUD at the screen edges (widescreen)", ID_HUDEDGES, xa, ya);
    ya += 24;
    LCHECK("Menus fill the screen (stretched, no black bars)", ID_MENUSTRETCH, xa, ya);
    ya += 24;
    LCHECK("FPS counter (F3 toggles in game)", ID_FPS, xa, ya);
    ya += 24;
    LCHECK("CRT TV shader (needs a resolution above 480p)", ID_CRT, xa, ya);
    ya += 34;

    add("STATIC", "Graphics", 0, -1, xa, ya, 400, 18, s_bold);
    ya += 24;
    LCOMBO("Anti-aliasing", ID_MSAA, k_msaa, xa, ya);
    ya += 30;
    LCOMBO("Texture filtering", ID_ANISO, k_aniso, xa, ya);
    ya += 30;
    LCOMBO("Draw distance", ID_DRAWDIST, k_drawdist, xa, ya);
    ya += 30;
    LCOMBO("LOD distance", ID_LODDIST, k_loddist, xa, ya);
    ya += 30;
    LCOMBO("Shadow quality", ID_SHADOWS, k_shadows, xa, ya);
    ya += 32;
    LCHECK("HD textures (Bl4ckH4nd's HD texture pack)", ID_HDTEX, xa, ya);
    ya += 24;
    LCHECK("Motion blur (riders stay sharp)", ID_MBLUR, xa, ya);
    ya += 24;
    LCHECK("Modern camera (smoother follow, speed FOV, shake)", ID_CAM, xa, ya);
    ya += 24;

    /* right column: sound, game, logs, controllers */
    yb = y;
    add("STATIC", "Audio", 0, -1, xb, yb, 380, 18, s_bold);
    yb += 24;
    LCOMBO("Audio output", ID_AUDIO, k_audio, xb, yb);
    yb += 40;

    add("STATIC", "Game", 0, -1, xb, yb, 380, 18, s_bold);
    yb += 24;
    LCHECK("Skip the intro movies", ID_SKIPINTRO, xb, yb);
    yb += 24;
    LCHECK("Fast boot (shorter title and hard-disk waits)", ID_FASTBOOT, xb, yb);
    yb += 24;
    LCHECK("Achievement pop-ups (F1 in game has the list)", ID_ACHPOPUPS, xb, yb);
    yb += 24;
    LCHECK("Debug mode: EA's quick-start menu", ID_DEBUGMENU, xb, yb);
    yb += 24;
    LCHECK("Testing: Home key gives 200,000 money", ID_MONEY, xb, yb);
    yb += 24;
    LCHECK("Check for updates at start (asks GitHub)", ID_UPDATES, xb, yb);
    yb += 34;

    add("STATIC", "Logs", 0, -1, xb, yb, 380, 18, s_bold);
    yb += 24;
    LCOMBO("Log detail", ID_LOGLEVEL, k_loglevel, xb, yb);
    yb += 32;
    add("BUTTON", "Open logs", BS_PUSHBUTTON | WS_TABSTOP, ID_LOGS, xb, yb, 100, 28, s_font);
    add("STATIC", "Saw a problem? Press F12 in game to mark it, then send the newest log.", 0, -1,
        xb + 112, yb - 2, 278, 36, s_font);
    yb += 44;

    add("STATIC", "Controllers", 0, -1, xb, yb, 380, 18, s_bold);
    yb += 22;
    for (i = 0; i < 4; i++, yb += 21)
        add("STATIC", "", 0, ID_PAD0 + i, xb, yb, 390, 20, s_font);
    add("STATIC", "Plug in controllers before pressing Play; two or more enable Multi Play. "
        "The keyboard always works as player 1.", 0, ID_KEYS, xb, yb + 2, 390, 34, s_font);
    yb += 40;
    add("BUTTON", "Controls...", BS_PUSHBUTTON | WS_TABSTOP, ID_CONTROLS, xb, yb, 100, 28, s_font);
    add("STATIC", "Bind any key or controller input to any button.", 0, -1, xb + 112, yb + 5, 278, 20, s_font);
    yb += 36;

    y = (ya > yb ? ya : yb) + 8;
    add("STATIC", "In game:  F1 settings   F3 FPS   F4 HD textures   F5 draw distance   F6 shadows   F7 boost   "
        "F8 autopilot   F11 fullscreen   F12 mark a problem", 0, -1, 20, y, 820, 20, s_font);
    y += 30;
    add("BUTTON", "Hide advanced", BS_PUSHBUTTON | WS_TABSTOP, ID_ADVANCED, 20, y, 130, 30, s_font);
    add("BUTTON", "Reset to defaults", BS_PUSHBUTTON | WS_TABSTOP, ID_RESET, 160, y, 130, 30, s_font);
    add("BUTTON", "Open save file folder", BS_PUSHBUTTON | WS_TABSTOP, ID_SAVES, 300, y, 160, 30, s_font);
    add("BUTTON", "Play", BS_DEFPUSHBUTTON | WS_TABSTOP, ID_PLAY, 720, y, 120, 30, s_bold);
    y += 46;
    fit_window(860, y);
}

/* Installed by RecompLauncher (it sets RECOMPLAUNCHER=1): it brings every
 * release itself, so no update check of our own. */
static int under_recomplauncher(void)
{
    const char *rl = getenv("RECOMPLAUNCHER");
    return rl && *rl && *rl != '0';
}

static void build(void)
{
    if (s_advanced)
        build_advanced();
    else
        build_simple();
    SetDlgItemTextA(s_wnd, ID_UPDATE, s_update_text);
    if (under_recomplauncher())
        EnableWindow(GetDlgItem(s_wnd, ID_UPDATES), FALSE);
}

/* "Show advanced" / "Hide advanced": the other window's controls in place of
 * these, with the same values. */
static void set_mode(int advanced)
{
    char dir[MAX_PATH];
    HWND c;
    int i;
    GetDlgItemTextA(s_wnd, ID_PATH, dir, sizeof dir);
    for (i = 0; i < NSETTINGS; i++)
        s_val[i] = get_control(i);
    while ((c = GetWindow(s_wnd, GW_CHILD)) != NULL)
        DestroyWindow(c);
    s_advanced = advanced;
    build();
    for (i = 0; i < NSETTINGS; i++)
        set_control(i, s_val[i]);
    SetDlgItemTextA(s_wnd, ID_PATH, dir);
    update_status();
    update_pads();
    save_settings();
    RedrawWindow(s_wnd, NULL, NULL, RDW_ERASE | RDW_INVALIDATE | RDW_ALLCHILDREN);
    SetFocus(GetDlgItem(s_wnd, ID_ADVANCED));
}

static LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_COMMAND:
        switch (LOWORD(w)) {
        case ID_BROWSE: browse(); return 0;
        case ID_PATH:
            if (HIWORD(w) == EN_CHANGE)
                update_status();
            return 0;
        case ID_PLAY: if (s_game_ok) play(); return 0;
        case ID_LOGS: open_logs(); return 0;
        case ID_SAVES: open_saves(); return 0;
        case ID_RESET: reset_settings(); return 0;
        case ID_CONTROLS: controls_open(); return 0;
        case ID_ADVANCED:       /* posted: the button is still in its click */
            PostMessageA(h, WM_MODE, !s_advanced, 0);
            return 0;
        case ID_UPDATE:
            if (s_update_newer && HIWORD(w) == STN_CLICKED)
                ShellExecuteA(h, "open", RELEASES, NULL, NULL, SW_SHOWNORMAL);
            return 0;
        }
        break;
    case WM_UPDATE:
        update_answer((char *)l);
        return 0;
    case WM_MODE:
        if ((int)w != s_advanced)       /* two clicks queued: one change */
            set_mode((int)w);
        return 0;
    case WM_SETCURSOR:
        if ((HWND)w == GetDlgItem(h, ID_UPDATE) && s_update_newer) {
            SetCursor(LoadCursor(NULL, IDC_HAND));
            return TRUE;
        }
        break;
    case WM_TIMER:
        update_pads();
        return 0;
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)w;
        SetBkMode(dc, TRANSPARENT);
        if ((HWND)l == GetDlgItem(h, ID_STATUS))
            SetTextColor(dc, s_game_ok ? RGB(0, 120, 40) : RGB(190, 40, 30));
        else if ((HWND)l == GetDlgItem(h, ID_UPDATE))
            SetTextColor(dc, s_update_newer ? RGB(0, 90, 200) : RGB(110, 110, 110));
        return (LRESULT)s_bg;
    }
    case WM_CLOSE:
        save_settings();
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(h, m, w, l);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmdline, int show)
{
    WNDCLASSA wc;
    MSG msg;
    char *slash;
    HDC dc;
    (void)prev; (void)cmdline;

    s_inst = inst;
    {
        /* Sharp text on high-DPI screens. */
        typedef BOOL (WINAPI *sdpi_t)(HANDLE);
        sdpi_t f = (sdpi_t)GetProcAddress(GetModuleHandleA("user32.dll"), "SetProcessDpiAwarenessContext");
        if (!f || !f((HANDLE)-4))       /* DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 */
            SetProcessDPIAware();
    }
    dc = GetDC(NULL);
    s_dpi = GetDeviceCaps(dc, LOGPIXELSY);
    ReleaseDC(NULL, dc);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    InitCommonControls();

    GetModuleFileNameA(NULL, s_dir, sizeof s_dir);
    if ((slash = strrchr(s_dir, '\\')) != NULL)
        *slash = 0;
    snprintf(s_ini, sizeof s_ini, "%s\\launcher.ini", s_dir);

    s_bg = GetSysColorBrush(COLOR_WINDOW);
    make_fonts();
    ZeroMemory(&wc, sizeof wc);
    wc.lpfnWndProc = wndproc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.hbrBackground = s_bg;
    wc.lpszClassName = "SSX3Launcher";
    RegisterClassA(&wc);
    s_wnd = CreateWindowExA(0, wc.lpszClassName, "SSX 3 Launcher",
                            WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                            CW_USEDEFAULT, CW_USEDEFAULT, S(860), S(600), NULL, NULL, inst, NULL);
    if (!s_wnd)
        return 1;
    s_advanced = GetPrivateProfileIntA("launcher", "advanced", 0, s_ini) != 0;
    build();
    load_settings();
    update_pads();
    SetTimer(s_wnd, ID_TIMER, 1000, NULL);
    if (under_recomplauncher()) {
        set_update_text("RecompLauncher keeps this up to date");
    } else {
        /* the player's own choice also counts in the simple window */
        int i;
        for (i = 0; i < NSETTINGS; i++)
            if (k_settings[i].id == ID_UPDATES && get_control(i))
                CloseHandle(CreateThread(NULL, 0, update_thread, NULL, 0, NULL));
    }
    {
        /* centre on the screen */
        RECT r, wa;
        GetWindowRect(s_wnd, &r);
        SystemParametersInfoA(SPI_GETWORKAREA, 0, &wa, 0);
        SetWindowPos(s_wnd, NULL, wa.left + ((wa.right - wa.left) - (r.right - r.left)) / 2,
                     wa.top + ((wa.bottom - wa.top) - (r.bottom - r.top)) / 2, 0, 0,
                     SWP_NOSIZE | SWP_NOZORDER);
    }
    ShowWindow(s_wnd, show);
    SetFocus(GetDlgItem(s_wnd, s_game_ok ? ID_PLAY : ID_BROWSE));
    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        HWND root;
        /* The Controls window waiting for a key: any key binds, Enter, Tab,
         * Space and Alt included, so it is taken before dialog navigation. */
        if (s_ctl && s_cap_row >= 0 && !s_cap_pad
            && (msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN)) {
            capture_key((int)msg.wParam);
            continue;
        }
        if (s_ctl && s_cap_row >= 0 && !s_cap_pad
            && (msg.message == WM_KEYUP || msg.message == WM_SYSKEYUP || msg.message == WM_CHAR
                || msg.message == WM_SYSCHAR))
            continue;
        root = GetAncestor(msg.hwnd, GA_ROOT);
        if (!root || !IsDialogMessageA(root, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
    }
    CoUninitialize();
    return 0;
}
