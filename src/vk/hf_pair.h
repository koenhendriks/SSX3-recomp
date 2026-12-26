/* High frame rates (docs/HIGH-FPS.md): which draw of the previous game frame
 * a draw of this one is, so the two can be blended for the images between.
 * No renderer in here (tests/hf_pair_test.c). */
#ifndef HF_PAIR_H
#define HF_PAIR_H

#include <stdint.h>

/* What the pairing looks at in a recorded draw. */
typedef struct {
    uint64_t key;           /* program, primitive, counts, textures */
    uint64_t shape;         /* hf_shape() of the inputs */
    uint32_t n, nin;        /* vertices; input slots per vertex (0 = 1) */
    uint32_t posin;         /* hf_pos_inputs() of the program */
    uint32_t vary;          /* hf_shape()'s varying */
    const float *in;        /* n * nin * 4 floats; NULL: not a draw to pair */
} HfDraw;

/* same: paired with the identical mesh; alike: with a nearly equal one;
 * weighed: candidate pairs compared; most: for one draw at a time. */
typedef struct { unsigned same, alike, weighed, most; } HfPairStats;

uint64_t hf_shape(const float *in, uint32_t n, uint32_t nin, uint32_t *varying);
uint32_t hf_pos_inputs(const uint32_t *ins, uint32_t nins, uint32_t hash);
float hf_mesh_diff(const float *a, const float *b, uint32_t n, uint32_t nin, uint32_t posin,
                   uint32_t vary, float lim, float *other);

/* match[i] (nc entries) = the index in prev of cur[i]'s partner, -1 none;
 * used[j] (np entries) = prev[j] has one. 0: out of memory, nothing paired. */
int hf_pair_draws(const HfDraw *cur, int nc, const HfDraw *prev, int np, float mesh_lim,
                  int *match, int *used, HfPairStats *st);

#endif
