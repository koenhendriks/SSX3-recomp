/* High frame rates (docs/HIGH-FPS.md): pairing a game frame's draws with the
 * previous frame's. See hf_pair.h. */
#include "hf_pair.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* What a draw's mesh is, apart from where it stands: a hash of the vertex
 * inputs that differ from vertex to vertex (positions, normals, texture
 * coordinates...). An input that is the same on every vertex is a per-draw
 * value (the world transform rides in a2..a5 that way) and is left out: it
 * changes from frame to frame. Two draws with the same key and the same
 * shape are the same mesh, or instances of it; the same key alone is not
 * enough -- the terrain's pieces share program, counts and textures.
 * Up to 32 vertices, evenly spread (a frame's inputs are ~10 MB; the key
 * already holds the counts). *varying: the slots that differ, on those. */
enum { HF_SHAPE_VERTS = 32, HF_DIFF_VERTS = 16 };

uint64_t hf_shape(const float *in, uint32_t n, uint32_t nin, uint32_t *varying)
{
    uint64_t h[16], shape = 1469598103934665603ull;
    uint32_t vary = 0, k, at, stride, ns = n < HF_SHAPE_VERTS ? n : HF_SHAPE_VERTS;
    if (!nin) nin = 1;
    stride = nin * 4;
    if (nin > 16) nin = 16;                     /* the NV2A has 16 inputs */
    for (at = 0; at < nin; at++) h[at] = 1469598103934665603ull;
    for (k = 0; k < ns; k++) {
        const float *x = in + (size_t)((uint64_t)k * n / ns) * stride;
        for (at = 0; at < nin; at++) {
            uint64_t w[2], f[2];
            memcpy(w, x + at * 4, 16);
            memcpy(f, in + at * 4, 16);
            if ((w[0] ^ f[0]) | (w[1] ^ f[1])) vary |= 1u << at;
            h[at] = (h[at] ^ w[0]) * 1099511628211ull;
            h[at] = (h[at] ^ (h[at] >> 29) ^ w[1]) * 1099511628211ull;
        }
    }
    for (at = 0; at < nin; at++)
        if (vary & (1u << at))
            shape = (shape ^ (shape >> 31) ^ h[at] ^ at) * 1099511628211ull;
    *varying = vary;
    return shape ^ vary;
}

/* The input slots a vertex program's output position depends on (bit per
 * slot of the packed inputs): the mesh's positions, and whatever moves them
 * (a transform in vertex attributes, blend weights). Colours, normals and
 * texture coordinates are not among them. NV2A programs run straight through
 * (no branches), so one pass over the exported instructions (the layout in
 * nv2a_vsh_interp.h) is exact per register; components are not told apart. */
uint32_t hf_pos_inputs(const uint32_t *ins, uint32_t nins, uint32_t hash)
{
    static struct { uint32_t hash, nins, mask; } memo[64];
    static const uint8_t mac_b[16] = { 0, 0, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0 };  /* MUL MAD DP3 DPH DP4 DST MIN MAX SLT SGE */
    uint32_t dep[13], a0 = 0, q, s, slot = hash & 63;
    if (memo[slot].nins == nins && memo[slot].hash == hash && nins)
        return memo[slot].mask;
    memset(dep, 0, sizeof dep);
    for (q = 0; q < nins; q++) {
        const uint32_t *w = ins + (size_t)q * 8;
        uint32_t mac = w[0] & 15, ilu = w[0] >> 4 & 15, mac_mask = w[0] >> 8 & 15, ilu_mask = w[0] >> 12 & 15,
                 tdst = w[0] >> 16 & 15, omask = w[0] >> 20 & 15, from_ilu = w[0] >> 24 & 1, to_out = w[0] >> 25 & 1,
                 src[3], md, id;
        for (s = 0; s < 3; s++) {
            uint32_t x = w[2 + s], mux = x & 3, reg = x >> 2 & 15;
            src[s] = mux == 1 ? (reg <= 12 ? dep[reg] : 0) : mux == 2 ? 1u << (x >> 6 & 15)
                   : mux == 3 && (x >> 11 & 1) ? a0 : 0;
        }
        md = mac ? src[0] | (mac_b[mac] ? src[1] : 0) | (mac == 3 || mac == 4 ? src[2] : 0) : 0;   /* ADD, MAD: c */
        id = ilu ? src[2] : 0;
        if (mac == 13) a0 = md;                                  /* ARL */
        if (mac && mac != 13 && mac_mask && tdst <= 12)
            dep[tdst] = (mac_mask == 15 ? 0 : dep[tdst]) | md;
        if (ilu && ilu_mask) {
            uint32_t it = mac ? 1u : tdst;                       /* beside a MAC the ILU writes R1 */
            if (it <= 12) dep[it] = (ilu_mask == 15 ? 0 : dep[it]) | id;
        }
        if (omask && to_out && w[1] == 0)                        /* oPos */
            dep[12] = (omask == 15 ? 0 : dep[12]) | (from_ilu ? id : md);
        if (w[0] >> 26 & 1) break;                               /* final */
    }
    memo[slot].hash = hash; memo[slot].nins = nins; memo[slot].mask = dep[12];
    return dep[12];
}

/* How unlike two draws' meshes are (same key, so same counts and layout),
 * for meshes that are not identical: 0 = the same, up to 1 = one mesh a
 * frame on, above 1 = another mesh. Per input that varies over the mesh:
 *  - a position input (posin, hf_pos_inputs): the two with their common
 *    shift taken out may differ by 0.15 of the mesh's own spread (a mesh
 *    animated on the CPU), and the shift itself may be up to that spread (a
 *    mesh in world space that moves: snow spray behind a rider) -- another
 *    piece of terrain is a piece's width away and shaped differently;
 *  - any other input (colours, normals, texture coordinates: blending them
 *    cannot move a vertex): 0.25 of its spread plus its size, which lets
 *    lighting and scrolling coordinates through but not coordinates that
 *    flip (the board trail's alternate every frame as it moves on a segment).
 * Returns the worst of the position inputs, *other that of the others (the
 * pairing ranks them apart: hf_pair_draws). Up to 16 vertices, evenly
 * spread; stops at the first input above lim (both are 3e38 then). */
float hf_mesh_diff(const float *a, const float *b, uint32_t n, uint32_t nin, uint32_t posin,
                   uint32_t vary, float lim, float *other)
{
    uint32_t ns = n < HF_DIFF_VERTS ? n : HF_DIFF_VERTS, at, k;
    float worst = 0.0f, rest = 0.0f;
    if (!nin) nin = 1;
    for (at = 0; at < nin && at < 16; at++) {
        float ma[4] = { 0, 0, 0, 0 }, sh[4] = { 0, 0, 0, 0 }, ext = 0, mag = 0, dif = 0, shift = 0, r;
        int cc, pos = (int)(posin >> at & 1);
        if (!(vary >> at & 1)) continue;
        for (k = 0; k < ns; k++) {
            size_t v = (size_t)((uint64_t)k * n / ns);
            const float *x = a + (v * nin + at) * 4, *y = b + (v * nin + at) * 4;
            for (cc = 0; cc < 4; cc++) { ma[cc] += x[cc]; sh[cc] += x[cc] - y[cc]; }
        }
        for (cc = 0; cc < 4; cc++) {
            ma[cc] /= (float)ns; sh[cc] /= (float)ns;
            if (!pos) sh[cc] = 0;
            shift += fabsf(sh[cc]) * (float)ns;
        }
        for (k = 0; k < ns; k++) {
            size_t v = (size_t)((uint64_t)k * n / ns);
            const float *x = a + (v * nin + at) * 4, *y = b + (v * nin + at) * 4;
            for (cc = 0; cc < 4; cc++) {
                ext += fabsf(x[cc] - ma[cc]);
                mag += fabsf(x[cc]);
                dif += fabsf(x[cc] - y[cc] - sh[cc]);
            }
        }
        if (pos) {
            float q = dif / (0.15f * ext), sr = shift / ext;
            r = ext > 0.0f ? (q > sr ? q : sr) : (dif > 0.0f || shift > 0.0f ? 3.0e38f : 0.0f);
        } else
            r = ext + mag > 0.0f ? dif / (0.25f * (ext + mag)) : 0.0f;
        if (!(r <= lim)) { *other = 3.0e38f; return 3.0e38f; }   /* also NaN */
        if (pos) { if (r > worst) worst = r; }
        else if (r > rest) rest = r;
    }
    *other = rest;
    return worst;
}

/* A candidate pair. d first, then d2, then d3, then draw order. */
typedef struct { float d, d2, d3; int i, j; } HfEdge;

static int hf_edge_cmp(const void *x, const void *y)
{
    const HfEdge *a = (const HfEdge *)x, *b = (const HfEdge *)y;
    if (a->d != b->d) return a->d < b->d ? -1 : 1;
    if (a->d2 != b->d2) return a->d2 < b->d2 ? -1 : 1;
    if (a->d3 != b->d3) return a->d3 < b->d3 ? -1 : 1;
    if (a->i != b->i) return a->i < b->i ? -1 : 1;
    return a->j < b->j ? -1 : a->j > b->j;
}

/* How far apart two draws' vertex-0 inputs are (squared), over the slots in
 * mask: with the per-draw slots, how far apart two instances stand. */
static float hf_v0_dist(const float *a, const float *b, uint32_t nin, uint32_t mask)
{
    float d = 0.0f;
    uint32_t at, cc;
    if (!nin) nin = 1;
    for (at = 0; at < nin; at++) {
        if (at < 32 && !(mask >> at & 1)) continue;     /* the NV2A has 16 */
        for (cc = 0; cc < 4; cc++) {
            float x = a[at * 4 + cc] - b[at * 4 + cc];
            d += x * x;
        }
    }
    return d >= 0.0f ? d : 3.0e38f;             /* NaN last */
}

/* Each draw of this frame paired with the previous frame's draw of the same
 * thing. A pair is blended vertex by vertex, so it must be the same mesh:
 *  1. same key and same shape (hf_shape): the mesh is identical; among the
 *     instances of one mesh (trees, fence segments, which need not come in
 *     the same order every frame) the closest vertex-0 inputs, i.e. the
 *     closest transform;
 *  2. what is left, same key only: meshes that are rebuilt every frame
 *     (animated on the CPU, relit, scrolling texture coordinates), paired
 *     by how alike the whole meshes are (hf_mesh_diff), and only when they
 *     are one mesh a frame on (mesh_lim scales what passes for that: 1 by
 *     default, 0 = identical meshes only). Ranked by their positions first;
 *     then, positions being as alike (instances of one mesh, relit: all
 *     0), by how close their per-draw inputs are -- the instance's
 *     transform, which hf_mesh_diff does not see -- and only then by the
 *     other inputs. Without the middle one two relit instances that swapped
 *     places in the draw order tied and were paired by that order, each
 *     blended half-way to the other's place.
 * In both the closest pairs are taken first, over the whole frame: taking
 * each draw's closest in draw order let a draw that is new this frame take
 * another's partner, and every later draw with that key then paired with
 * the wrong one -- the terrain's pieces share a key, so in-between images
 * showed pieces blended half-way to their neighbours (slabs flashing in
 * the ground whenever the set of visible pieces changed).
 * A draw weighs CAND (CAND2) candidates at a time, the first of its key in
 * draw order. Every draw of a key starts on the same ones, so with more
 * draws of a key than that the later candidates were out of reach of all of
 * them: a draw still without a partner goes on from where it stopped, round
 * after round, until it has one or has seen them all. Those further rounds
 * share RETRY (RETRY2) comparisons a frame: a cloud of particles that pair
 * with nothing must not cost the frame its time, and a draw left unpaired
 * is drawn as it is, not wrong. */
int hf_pair_draws(const HfDraw *cv, int nc, const HfDraw *pv, int np, float mesh_lim,
                  int *match, int *used, HfPairStats *st)
{
    enum { HB = 16384, CAND = 256, CAND2 = 32, RETRY = 32768, RETRY2 = 4096 };
    static int head[HB], *next, ncap, *at, acap;
    static HfEdge *edge;
    static int ecap;
    int i, pass;
    memset(st, 0, sizeof *st);
    for (i = 0; i < nc; i++) match[i] = -1;
    if (np > 0) memset(used, 0, (size_t)np * sizeof(int));
    if (ncap < np) {
        free(next);
        next = (int *)malloc((size_t)np * sizeof(int));
        ncap = next ? np : 0;
    }
    if (acap < nc) {
        free(at);
        at = (int *)malloc((size_t)nc * sizeof(int));
        acap = at ? nc : 0;
    }
    if ((np > 0 && !next) || (nc > 0 && !at)) return 0;
    for (pass = 0; pass < 2; pass++) {
        int cap = pass ? CAND2 : CAND, left = pass ? RETRY2 : RETRY, round, more = 1;
        for (i = 0; i < HB; i++) head[i] = -1;
        /* chains in reverse so the first occurrence comes first */
        for (i = np - 1; i >= 0; i--) {
            int b;
            if (!pv[i].in || used[i]) continue;
            b = (int)((pass ? pv[i].key : pv[i].key ^ pv[i].shape) % HB);
            next[i] = head[b];
            head[b] = i;
        }
        for (i = 0; i < nc; i++)
            at[i] = cv[i].in && match[i] < 0 ? head[(pass ? cv[i].key : cv[i].key ^ cv[i].shape) % HB] : -1;
        for (round = 0; more; round++) {
            int ne = 0, e;
            more = 0;
            for (i = 0; i < nc && !(round && left <= 0); i++) {
                const float *a = cv[i].in;
                int j, seen = 0;
                if (at[i] < 0 || match[i] >= 0) continue;
                for (j = at[i]; j >= 0 && seen < cap; j = next[j]) {
                    HfEdge x;
                    if (used[j] || pv[j].key != cv[i].key || pv[j].n != cv[i].n || pv[j].nin != cv[i].nin
                        || (!pass && pv[j].shape != cv[i].shape))
                        continue;
                    seen++;
                    x.i = i; x.j = j; x.d2 = x.d3 = 0.0f;
                    if (!pass)
                        x.d = hf_v0_dist(a, pv[j].in, cv[i].nin, 0xFFFFFFFFu);
                    else {
                        uint32_t vary = cv[i].vary | pv[j].vary;
                        x.d = hf_mesh_diff(a, pv[j].in, cv[i].n, cv[i].nin, cv[i].posin, vary, mesh_lim, &x.d3);
                        if (!(x.d <= mesh_lim) || !(x.d3 <= mesh_lim)) continue;
                        x.d2 = hf_v0_dist(a, pv[j].in, cv[i].nin, ~vary);
                    }
                    if (ne == ecap) {
                        int nn = ecap ? ecap * 2 : 8192;
                        HfEdge *t = (HfEdge *)realloc(edge, (size_t)nn * sizeof *t);
                        if (!t) goto fail;
                        edge = t; ecap = nn;
                    }
                    edge[ne++] = x;
                }
                at[i] = j;
                if (j >= 0) more = 1;
                if (round) left -= seen;
                if ((unsigned)seen > st->most) st->most = (unsigned)seen;
            }
            if (round && left <= 0) more = 0;
            /* the closest pairs first */
            if (ne) qsort(edge, (size_t)ne, sizeof *edge, hf_edge_cmp);
            st->weighed += (unsigned)ne;
            for (e = 0; e < ne; e++) {
                if (match[edge[e].i] >= 0 || used[edge[e].j]) continue;
                match[edge[e].i] = edge[e].j;
                used[edge[e].j] = 1;
                if (pass) st->alike++; else st->same++;
            }
        }
    }
    return 1;
fail:
    memset(st, 0, sizeof *st);
    for (i = 0; i < nc; i++) match[i] = -1;
    if (np > 0) memset(used, 0, (size_t)np * sizeof(int));
    return 0;
}
