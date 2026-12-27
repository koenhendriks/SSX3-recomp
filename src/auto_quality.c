/*
 * The default settings for this PC: resolution, anti-aliasing and draw
 * distance, decided once at start from the graphics card (src/vk/vkr_probe.c)
 * and the processor. Only what nobody chose is touched: a RECOMP_* variable
 * that is set stays, and launcher.exe's simple window and RecompLauncher's
 * "Automatic" set none. One [SETTINGS] line says what and why;
 * RECOMP_AUTO_QUALITY=0 = always the usual defaults.
 *
 * The numbers (2026-12-27, Snow Jam's start, the heaviest seconds of a race,
 * GPU ms a frame on a Radeon with 2 compute units, 0.245 ms a test copy):
 *   16:9 lines, MSAA   1440 4x 21.0, off 19.0 | 1080 4x 16.4, 2x 15.9, off 14.9
 *                      720 4x 12.7, off 11.7 | 480 off 9.9
 *   at 1080 4x: draw distance 1 instead of 1.5 -1.6, motion blur +15; 4x
 *   anisotropic -0.5, small shadows -0.4, no HD textures 0: not worth it.
 * That is frame_ms() below; a card is that many times faster as its copy is.
 * An RTX 4080 SUPER (0.0137) comes out at 0.88 ms for 1080 lines; 0.85 there.
 * 60 FPS held at 14.9 ms on average, not quite at 16.
 *
 * The processor: the game's own thread and the one that feeds the graphics
 * card each need about half of a fast core at 1.5x. On two cores shared with
 * as much other work the start of the race ran at 37 FPS, at 1x at 51.
 */
#include "log.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#include <unistd.h>
#define _putenv_s(n, v) setenv((n), (v), 1)
#endif
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vkr.h"

#define BUDGET_MS   13.5                /* a frame's GPU time at a race's start */
#define REF_COPY_MS 0.245               /* the test copy on the card measured above */
#define BIG_CARD_MB 7000u               /* a discrete card from here on: the usual settings, not even measured */
#define SLOW_CPU_MS 1.7                 /* cpu_ms() of a core too slow when there are only four (a 7950X3D: 1.1) */

static double now_ms(void)
{
#ifdef _WIN32
    LARGE_INTEGER f, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1e3 / (double)f.QuadPart;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1e3 + ts.tv_nsec / 1e6;
#endif
}

static int s_picked[3];                 /* k_auto: decided here */
static const char *const k_auto[3] = {"RECOMP_RES", "RECOMP_MSAA", "RECOMP_DRAW_DIST"};

/* 1 = this setting's value is ours, not the player's (settings_menu.c). */
int ssx3_AutoPicked(const char *name)
{
    int i;
    for (i = 0; i < 3; i++)
        if (!strcmp(name, k_auto[i]))
            return s_picked[i];
    return 0;
}

static int is_set(const char *name)
{
    const char *e = getenv(name);
    return e && *e;
}

static double env_num(const char *name, double d)
{
    return is_set(name) ? atof(getenv(name)) : d;
}

/* The processor's cores this process may use. */
static int cpu_cores(void)
{
#ifdef _WIN32
    SYSTEM_LOGICAL_PROCESSOR_INFORMATION *b;
    DWORD_PTR mine = 0, all = 0;
    DWORD len = 0, i;
    int n = 0;
    GetProcessAffinityMask(GetCurrentProcess(), &mine, &all);
    GetLogicalProcessorInformation(NULL, &len);
    if (!mine || !len || !(b = malloc(len)))       /* no mask: more than one processor group */
        return 64;
    if (GetLogicalProcessorInformation(b, &len))
        for (i = 0; i < len / sizeof *b; i++)
            n += b[i].Relationship == RelationProcessorCore && (b[i].ProcessorMask & mine);
    free(b);
    return n ? n : 64;
#else
    return (int)sysconf(_SC_NPROCESSORS_ONLN);
#endif
}

/* How fast one core is: the best of a few runs of work like the game's
 * (memory, integers, floats, branches), in ms. */
static double cpu_ms(void)
{
    static uint32_t m[1 << 15];
    static volatile float sink;
    double best = 1e9;
    uint32_t i, x = 1, k;
    int run;
    for (i = 0; i < 1 << 15; i++)
        m[i] = (x = x * 1664525u + 1013904223u);
    for (run = 0; run < 8; run++) {
        double t0 = now_ms(), t;
        float f = 1.0f;
        for (i = 0, k = 0; i < 230000; i++) {
            uint32_t v = m[k & 0x7FFF];
            k = v >> 7 ^ i;
            if (v & 0x100)
                f = f * 0.75f + (float)(v & 0xFF);
            else
                m[(k + 1) & 0x7FFF] += i;
        }
        sink += f;
        if ((t = now_ms() - t0) < best)
            best = t;
    }
    return best;
}

/* The reference card's ms for a frame at a race's start. */
static double frame_ms(double lines, double aspect, int msaa, double draw_dist, int blur)
{
    double mp = lines * lines * aspect / 1e6;
    return 8.9 - (1.5 - draw_dist) * 2.8 + mp * (2.75 + 0.15 * (msaa > 1 ? msaa : 0) + (blur ? 7.0 : 0.0));
}

void ssx3_AutoQuality(void)
{
    static const struct { int msaa; double dd; } step[] = {{4, 1.5}, {4, 1.0}, {2, 1.0}, {0, 1.0}};
    static const int lower[] = {2160, 1440, 1080, 720, 480};
    int res_free = is_set("SSX3_RES_AUTO"), msaa_free = !is_set("RECOMP_MSAA"), dd_free = !is_set("RECOMP_DRAW_DIST");
    double top = env_num("RECOMP_RES", 1080), aspect = env_num("RECOMP_ASPECT", 4.0 / 3.0), fps = env_num("RECOMP_FPS", 60);
    double lines = top, dd = env_num("RECOMP_DRAW_DIST", 1.5), slow = 0, want = 0, t0 = now_ms(), cpu = 0;
    int msaa = (int)env_num("RECOMP_MSAA", 4), cores, slow_cpu, i, s;
    int blur = env_num("RECOMP_MBLUR", 0) > 0 || env_num("RECOMP_INK", 0) > 0;
    const char *gpu = getenv("RECOMP_GPU"), *on = getenv("RECOMP_AUTO_QUALITY");
    char why[320], b[32];
    VkrProbe pr;
    if ((on && *on == '0') || !(res_free || msaa_free || dd_free) || (gpu && (!strcmp(gpu, "sw") || !strcmp(gpu, "0"))))
        return;
    if (top < 240)                      /* a factor of 480 */
        top = lines = 480.0 * (top < 1 ? 1 : top);
    cores = cpu_cores();
    if (cores <= 4)
        cpu = cpu_ms();
    slow_cpu = cores <= 2 || (cores <= 4 && cpu > SLOW_CPU_MS);
    if (!vkr_probe(&pr, 0, 0))
        return;
#ifndef __APPLE__                       /* MoltenVK's times were never checked */
    if (!pr.discrete || pr.mem_mb < BIG_CARD_MB)
        vkr_probe(&pr, 15.0, 0);
#endif
    slow = pr.copy_ms / REF_COPY_MS;    /* 0: a big card, or not measured */
    want = BUDGET_MS * 60.0 / (fps > 60 ? fps : 60);
    if (slow > 0) {
        /* the first that fits, else the last: of each height, the monitor's
         * first, with the usual settings first */
        double h = top;
        for (i = -1; i < (res_free ? 5 : 0); i++) {
            if (i >= 0 && (lower[i] >= top))
                continue;
            h = i < 0 ? top : lower[i];
            for (s = 0; s < 4; s++) {
                lines = h;
                if (msaa_free) msaa = step[s].msaa;
                if (dd_free) dd = step[s].dd;
                if (slow * frame_ms(lines, aspect, msaa, dd, blur) <= want)
                    goto found;
            }
        }
    }
found:
    s_picked[0] = res_free; s_picked[1] = msaa_free; s_picked[2] = dd_free;
    if (slow_cpu && dd_free)
        dd = 1.0;
    if (res_free && lines != top) {
        snprintf(b, sizeof b, "%.0f", lines);
        _putenv_s("RECOMP_RES", b);
    }
    if (msaa_free) {
        snprintf(b, sizeof b, "%d", msaa);
        _putenv_s("RECOMP_MSAA", b);
    }
    if (dd_free)
        _putenv_s("RECOMP_DRAW_DIST", dd > 1.0 ? "1.5" : "1");
    i = snprintf(why, sizeof why, "%s, %s, %u MB", pr.name, pr.discrete ? "discrete" : pr.integrated ? "integrated"
                 : "other", pr.mem_mb);
    if (slow > 0)
        i += snprintf(why + i, sizeof why - (size_t)i, ", %.3f ms a test copy: ~%.0f ms a frame, ~%.0f on the usual "
                      "settings", pr.copy_ms, slow * frame_ms(lines, aspect, msaa, dd, blur),
                      slow * frame_ms(top, aspect, 4, 1.5, blur));
    if (cores <= 4)
        snprintf(why + i, sizeof why - (size_t)i, "; %d processor cores, %.1f ms a test%s", cores, cpu,
                 slow_cpu ? ": slow" : "");
    log_msg(LOG_INFO, "SETTINGS", "automatic: %s%.0f lines, MSAA %d%s, draw distance %g%s (%s; took %.0f ms)",
            (res_free && lines != top) || (msaa_free && msaa != 4) || (dd_free && dd != 1.5) ? "lowered for this PC: " : "",
            lines, msaa, msaa_free ? "" : " (chosen)", dd, dd_free ? "" : " (chosen)", why, now_ms() - t0);
}
