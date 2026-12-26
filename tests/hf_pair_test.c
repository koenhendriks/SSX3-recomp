/* src/vk/hf_pair.c: a game frame's draws are paired with the previous frame's
 * draws of the same thing (high frame rates, docs/HIGH-FPS.md). */
#include "../src/vk/hf_pair.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

/* A draw as the game's programs take them: per vertex a position (slot 0)
 * and a colour (slot 1), and the instance's place in a slot that is the
 * same on every vertex (slot 2), as the terrain program's transform is. */
enum { NV = 8, NIN = 3, POSIN = 1 | 4, MAXD = 640 };

static float s_in[2][MAXD][NV * NIN * 4];
static HfDraw s_draw[2][MAXD];
static int s_match[MAXD], s_used[MAXD];
static HfPairStats s_st;

/* frame f (0 this one, 1 the previous), draw i: mesh number `mesh` (meshes
 * differ in shape and stand 1000 apart), lit by `light`, placed at x. */
static void draw(int f, int i, int mesh, float light, float x)
{
    float *in = s_in[f][i];
    HfDraw *d = &s_draw[f][i];
    int v;
    for (v = 0; v < NV; v++) {
        float *p = in + v * NIN * 4;
        p[0] = (float)mesh * 1000.0f + (float)(v % 4) * (10.0f + (float)mesh);
        p[1] = (float)(v / 4) * 10.0f + (float)((v * (mesh + 3)) % 5);
        p[2] = (float)((v * 7 + mesh) % 3);
        p[3] = 1.0f;
        p[4] = light * (0.2f + 0.1f * (float)v); p[5] = light * 0.5f; p[6] = light * (1.0f - 0.1f * (float)v); p[7] = 1.0f;
        p[8] = x; p[9] = 0.0f; p[10] = 0.0f; p[11] = 0.0f;
    }
    d->key = 0x1234; d->n = NV; d->nin = NIN; d->posin = POSIN; d->in = in;
    d->shape = hf_shape(in, NV, NIN, &d->vary);
}

static int pair(int nc, int np)
{
    return hf_pair_draws(s_draw[0], nc, s_draw[1], np, 1.0f, s_match, s_used, &s_st);
}

int main(void)
{
    int i;

    /* Slot 2 is a per-draw value, and a relit mesh is not the same shape. */
    draw(1, 0, 0, 1.0f, 100.0f);
    draw(0, 0, 0, 0.9f, 100.0f);
    CHECK(s_draw[1][0].vary == 3);
    CHECK(s_draw[1][0].shape != s_draw[0][0].shape);

    /* The original fault: the terrain's pieces share a key. A piece new this
     * frame, drawn first, must not take another piece's partner. */
    for (i = 0; i < 5; i++) draw(1, i, i + 1, 1.0f, 0.0f);          /* pieces 1..5 */
    draw(0, 0, 9, 1.0f, 0.0f);                                      /* a new piece */
    for (i = 1; i < 5; i++) draw(0, i, i + 1, 1.0f, 0.0f);          /* pieces 2..5 */
    CHECK(pair(5, 5));
    CHECK(s_match[0] == -1);
    for (i = 1; i < 5; i++) CHECK(s_match[i] == i);
    CHECK(s_st.same == 4 && s_st.alike == 0);

    /* Two instances of one mesh, both relit since the previous frame (so
     * neither is "the same shape" as before) and drawn in the other order:
     * each pairs with the instance at its own place, not by draw order --
     * the mesh comparison alone cannot tell them apart. */
    draw(1, 0, 0, 1.0f, 100.0f);
    draw(1, 1, 0, 1.0f, 110.0f);
    draw(0, 0, 0, 0.9f, 110.0f);
    draw(0, 1, 0, 0.9f, 100.0f);
    CHECK(pair(2, 2));
    CHECK(s_match[0] == 1);
    CHECK(s_match[1] == 0);
    CHECK(s_st.same == 0 && s_st.alike == 2);
    /* and with more of them, in an order of their own, each lit its own way */
    for (i = 0; i < 12; i++) draw(1, i, 0, 1.0f - 0.004f * (float)i, 100.0f + 10.0f * (float)i);
    for (i = 0; i < 12; i++) {
        int from = (i * 5 + 3) % 12;
        draw(0, i, 0, 0.93f + 0.003f * (float)((from * 7) % 12), 100.0f + 10.0f * (float)from + 0.5f);
    }
    CHECK(pair(12, 12));
    for (i = 0; i < 12; i++) CHECK(s_match[i] == (i * 5 + 3) % 12);

    /* More draws of a key than a draw weighs candidates at a time (32 for
     * nearly equal meshes): 33 pieces, all relit. Every draw starts on the
     * same 32 candidates; the 33rd previous draw must still be reached. */
    for (i = 0; i < 33; i++) draw(1, i, i, 1.0f, 0.0f);
    for (i = 0; i < 33; i++) draw(0, i, i, 0.9f, 0.0f);
    CHECK(pair(33, 33));
    for (i = 0; i < 33; i++) CHECK(s_match[i] == i);
    CHECK(s_st.alike == 33);
    /* the same in the other order, and with twice as many */
    for (i = 0; i < 70; i++) draw(1, i, i, 1.0f, 0.0f);
    for (i = 0; i < 70; i++) draw(0, i, 69 - i, 0.9f, 0.0f);
    CHECK(pair(70, 70));
    for (i = 0; i < 70; i++) CHECK(s_match[i] == 69 - i);

    /* The same for identical meshes (256 at a time): 300 instances of one
     * mesh, drawn in the other order. */
    for (i = 0; i < 300; i++) draw(1, i, 0, 1.0f, 10.0f * (float)i);
    for (i = 0; i < 300; i++) draw(0, i, 0, 1.0f, 10.0f * (float)(299 - i) + 1.0f);
    CHECK(pair(300, 300));
    for (i = 0; i < 300; i++) CHECK(s_match[i] == 299 - i);
    CHECK(s_st.same == 300);

    /* Draws that pair with nothing (a cloud of particles, every one a mesh
     * of its own) stay unpaired, and the search for them is bounded. */
    for (i = 0; i < 600; i++) draw(1, i, i, 1.0f, 0.0f);
    for (i = 0; i < 600; i++) draw(0, i, i + 600, 1.0f, 0.0f);
    CHECK(pair(600, 600));
    for (i = 0; i < 600; i++) CHECK(s_match[i] == -1);
    CHECK(s_st.weighed == 0);

    /* Not a draw to pair (a clear, a CPU-vertex draw), and empty frames. */
    for (i = 0; i < 3; i++) { draw(1, i, i, 1.0f, 0.0f); draw(0, i, i, 1.0f, 0.0f); }
    s_draw[0][1].in = NULL;
    s_draw[1][2].in = NULL;
    CHECK(pair(3, 3));
    CHECK(s_match[0] == 0 && s_match[1] == -1 && s_match[2] == -1);
    CHECK(s_used[0] == 1 && s_used[1] == 0 && s_used[2] == 0);
    CHECK(pair(0, 3));
    CHECK(pair(3, 0));
    CHECK(s_match[0] == -1);

    if (fails) { fprintf(stderr, "%d failed\n", fails); return 1; }
    printf("hf_pair_test: ok\n");
    return 0;
}
