/*
 * Which edge of the screen a HUD element belongs to, from the game's own
 * layout (HUD at the screen edges, RECOMP_HUD_EDGES; the renderer's half is
 * in vk/vkr_backend.c).
 *
 * The whole in-game HUD is drawn by sub_000AE9E0, and every element of it is
 * placed by an entry of a layout table: 80 entries of 36 bytes, +0/+2 the
 * anchor x/y (s16, 640x480), +8/+0xC scale, +0x20/+0x21 alignment. One table
 * is for one player, one for split screen. The anchor does not depend on
 * what the element shows: the leaderboard's is at x 20, the score's at 620
 * (right-aligned), timer, combo and trick names at 320 -- so the side does
 * not either. (Before, the renderer guessed the side from the boxes of the
 * draws, joined into groups where they touched: a value that got wider, or
 * two elements that touched for a while, changed sides -- issue #51.)
 *
 * The renderer queues, sorts and batches the HUD's draws, so the side cannot
 * go along as a draw state: one batch of glyphs can hold text of both edges.
 * It goes with the vertices, in their z: 0 for the whole HUD, and put back
 * to 0 by the renderer's backend when it takes the mark out. An element reads its anchor (sub_000A6370) and then
 * draws; the vertices taken from the renderer's pool ([0x369528]+0x7834,
 * 24 bytes each, +0x7830 used) up to the next anchor are its own.
 */
#include "recomp/gen/recomp_types.h"
#include "hud_place.h"
#include <math.h>

#define LAYOUT_1P   VA(0x002914A0)
#define LAYOUT_MP   VA(0x00291FE0)
#define ENTRY_SIZE  36u
#define ENTRIES     80u
#define RENDERER    VA(0x00369528)
#define VERTS_USED  0x7830u
#define VERTS       0x7834u
#define VERT_SIZE   24u

extern int ssx3_HudEdgesActive(void);             /* vk/vkr_backend.c */

static int      s_on;                             /* inside the HUD's draw, layout on */
static int      s_hold;                           /* the element in hand keeps its place */
static int      s_id, s_multi;
static float    s_x0, s_x1, s_t;                  /* anchor (two: on its way between them) */
static uint32_t s_first;                          /* first vertex of the element in hand */

/* An anchor's side: -1 left edge, 0 middle, 1 right edge. */
static float side_of(float x)
{
    return x < 640.0f / 3.0f ? -1.0f : x > 640.0f * 2.0f / 3.0f ? 1.0f : 0.0f;
}

/* Mark the vertices drawn since the last anchor with its element and side. */
static void mark_element(void)
{
    uint32_t ren = MEM32(RENDERER), used = MEM32(ren + VERTS_USED);
    uint32_t v = MEM32(ren + VERTS) + s_first * VERT_SIZE, i;
    float lo = 1e9f, hi = -1e9f, a = s_x0, b = s_x1, side, z;
    if (s_id < 0 || used <= s_first) {
        s_first = used;
        return;
    }
    for (i = s_first; i < used; i++, v += VERT_SIZE) {
        float x = MEMF(v);
        if (x < lo) lo = x;
        if (x > hi) hi = x;
    }
    if (s_id == HUD_ID_COURSE)                    /* no anchor: where it is */
        a = b = (lo + hi) * 0.5f;
    /* Split screen: the table is player 1's half; the game mirrors it for
     * player 2 (sub_000A67A0: 640 - x). */
    else if (s_multi && (lo + hi > 640.0f) != (a > 320.0f)) {
        a = 640.0f - a;
        b = 640.0f - b;
    }
    side = side_of(a) + (side_of(b) - side_of(a)) * s_t;
    z = HUD_MARK(s_id, side);
    v = MEM32(ren + VERTS) + s_first * VERT_SIZE;
    /* A pass over the whole screen has no side. (The sign's snowflake is a
     * billboard, see ssx3_LensEnd: read as these vertices, no box.) */
    if (hi - lo <= 640.0f * 0.9f || s_id == HUD_ID_LOADING)
        for (i = s_first; i < used; i++, v += VERT_SIZE)
            MEMF(v + 8) = z;
    s_first = used;
}

static int entry_index(uint32_t e)
{
    uint32_t base = e >= LAYOUT_MP ? LAYOUT_MP : LAYOUT_1P;
    return e >= base && (e - base) / ENTRY_SIZE < ENTRIES ? (int)((e - base) / ENTRY_SIZE) : -1;
}

static float entry_x(uint32_t e) { return (float)(int16_t)MEM16(e); }

void ssx3_HudBegin(void)
{
    uint32_t ren = MEM32(RENDERER);
    if (s_on)                                     /* the sign's text inside the sign */
        mark_element();
    s_on = ren >= 0x10000u && ssx3_HudEdgesActive();
    s_hold = 0;
    s_id = -1;
    if (s_on)
        s_first = MEM32(ren + VERTS_USED);
}

void ssx3_HudEnd(void)
{
    if (s_on)
        mark_element();
    s_on = 0;
}

/* An element reads its anchor: what follows is drawn there. */
void ssx3_HudAnchor(uint32_t entry)
{
    if (!s_on || s_hold)
        return;
    mark_element();
    s_id = entry_index(entry);
    s_multi = entry >= LAYOUT_MP;
    s_x0 = s_x1 = entry_x(entry);
    s_t = 0.0f;
}

/* The "Loading..." sign, bottom right: not of the HUD, and with no layout
 * entry, but part of the same picture. Ends with ssx3_HudEnd as well. */
void ssx3_HudBeginLoading(void)
{
    ssx3_HudBegin();
    s_multi = 0;
    s_id = HUD_ID_LOADING;
    s_x0 = s_x1 = 640.0f;
    s_t = 0.0f;
    s_hold = 1;
}

/* The drops and ice crystals on the camera lens ("Camera Splash",
 * sub_0014E520) lie anywhere on the picture: each one's side goes with its
 * own place, so together they cover the wide picture as they did the 4:3
 * one. (By thirds, one sliding down the lens jumped as it crossed a line.)
 * They are billboards (sub_001FF300) of four 48-byte vertices, two entries
 * of the pool each, +0/+8 the centre's x/z; after one that starts at an odd
 * entry the game skips an entry. */
void ssx3_LensBegin(void)
{
    ssx3_HudBegin();
    s_hold = 1;
}

void ssx3_LensEnd(void)
{
    uint32_t ren = MEM32(RENDERER), used, i, k;
    if (!s_on)
        return;
    used = MEM32(ren + VERTS_USED);
    for (i = s_first; i + 8 <= used; i += 8 + (i & 1)) {
        uint32_t v = MEM32(ren + VERTS) + i * VERT_SIZE;
        float side = MEMF(v) / 320.0f - 1.0f;
        side = side < -1.0f ? -1.0f : side > 1.0f ? 1.0f : side;
        for (k = 0; k < 4; k++, v += 2 * VERT_SIZE)
            MEMF(v + 8) = HUD_MARK(HUD_ID_LENS, side);
    }
    s_on = 0;
}

/* The course meter (how far along the riders are): drawn within the HUD at
 * places of its own code, the only element that reads no anchor. It is
 * narrow and stays where it is, so its own box says which side. */
int ssx3_HudCourseMeter(void)
{
    if (!s_on || s_hold)
        return 0;
    mark_element();
    s_id = HUD_ID_COURSE;
    s_multi = 0;
    s_x0 = s_x1 = s_t = 0.0f;
    return s_hold = 1;
}

/* An element on its way from one anchor to another (the points that fly
 * from the middle to the score), t = 0..1: its side goes along. The reads
 * inside do not count; returns what ssx3_HudRelease takes. */
int ssx3_HudMove(uint32_t from, uint32_t to, float t)
{
    if (!s_on || s_hold)
        return 0;
    ssx3_HudAnchor(from);
    if (s_id >= 0)
        s_id = HUD_ID_MOVING + (s_id & 0x1F);
    s_x1 = entry_x(to);
    s_t = t > 0.0f ? t < 1.0f ? t : 1.0f : 0.0f;
    return s_hold = 1;
}

void ssx3_HudCourseMeterEnd(int held)
{
    if (!held)
        return;
    mark_element();
    s_id = -1;
    s_hold = 0;
}

/* A part drawn at a place it is given (the stars under those points): it
 * belongs to the element in hand. */
int ssx3_HudHold(void) { return !s_on || s_hold ? 0 : (s_hold = 1); }

void ssx3_HudRelease(int held)
{
    if (held)
        s_hold = 0;
}
