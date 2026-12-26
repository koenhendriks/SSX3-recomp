/* The mark HUD vertices carry from the game (hud_place.c) to the renderer
 * (vk/vkr_backend.c) in their z: which element of the HUD's layout table,
 * and its side of the screen, -1 (left edge) .. 0 (middle) .. 1 (right). As
 * depth it is next to nothing (under 1/128) and exact through the vertex
 * program, which only multiplies it by the depth range. */
#ifndef HUD_PLACE_H
#define HUD_PLACE_H

#include <stdint.h>

#define HUD_MARK_ONE   (1.0f / 16777216.0f)
#define HUD_MARK_SIDES 512                        /* steps from the middle to an edge */

/* Element ids (for the trace): 00-4F the layout entries, then: */
#define HUD_ID_LOADING 0x50                       /* the "Loading..." sign */
#define HUD_ID_LENS    0x51                       /* drops and crystals on the camera lens */
#define HUD_ID_COURSE  0x52                       /* the course meter */
#define HUD_ID_MOVING  0x60                       /* + the low 5 bits of the entry it left */

#define HUD_MARK(id, side) \
    ((float)(1 + (id) + 128 * (int)floorf(((side) + 1.0f) * HUD_MARK_SIDES + 0.5f)) * HUD_MARK_ONE)
#define HUD_MARK_END       (128.0f * (2 * HUD_MARK_SIDES + 1) + 0.5f)
#define HUD_MARK_ID(n)     (((n) - 1) % 128)
#define HUD_MARK_SIDE(n)   ((float)(((n) - 1) / 128) / HUD_MARK_SIDES - 1.0f)

void ssx3_HudBegin(void);
void ssx3_HudBeginLoading(void);
void ssx3_HudEnd(void);
void ssx3_LensBegin(void);
void ssx3_LensEnd(void);
void ssx3_HudAnchor(uint32_t entry);
int  ssx3_HudMove(uint32_t from, uint32_t to, float t);
int  ssx3_HudCourseMeter(void);
void ssx3_HudCourseMeterEnd(int held);
int  ssx3_HudHold(void);
void ssx3_HudRelease(int held);

#endif
