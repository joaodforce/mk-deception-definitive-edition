/* Rounder shapes for Konquest's people. Their models have few triangles, so shoulders, arms and robes have corners. Each triangle becomes a small
   curved patch that goes through the same three corners and follows their normals ("PN triangles", Vlachos and others, 2001). Nothing on the disc
   changes, and the pictures, the bones and the original corners stay where they were. */
#include "native.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void* game_alloc_in(int pool, size_t size);
unsigned long long SDL_GetTicksNS(void);
enum { POOL = 15, PIECES = 3, CELLS = 32 };        /* the parts an edge is cut into; a pool of its own, as for the copies in arena.c */
static const float OFF = 0.5f;         /* the longest way that is kept, in metres; the shader has the same */
static const float MOST = 0.12f;       /* a patch never leaves its flat edge by more than this share of the edge's length */

typedef struct Smoother {
    const NativeMesh* from; NativeMesh* to;
    int* first;                         /* for each vertex, the first one at the same place */
    float (*normal)[3];                 /* there: the direction of all the faces that meet, whichever side they show */
    unsigned char* held_thing;          /* there: 1 for a corner of a spear, a sword or a shield, which stays as it is */
    struct Cut { int a, b, made; }* cuts; unsigned int room;       /* edges that were cut already */
    int *cell, *next, *held, held_count, held_room; float low[3], step[3];       /* which triangles are in each cell of a grid around the model */
} Smoother;

static float dot(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void unit(float* v) { float l = sqrtf(dot(v, v)); if (l > 1e-6f) for (int k = 0; k < 3; k++) v[k] /= l; }

static unsigned int hash_place(const float* p) {
    unsigned int w[3], h = 2166136261u;
    for (int k = 0; k < 3; k++) { float f = p[k] + 0.0f; memcpy(&w[k], &f, 4); h = (h ^ w[k]) * 16777619u; h ^= h >> 15; }
    return h;
}

/* Pieces meet where their corners share a place, though each has its own copy: they must bend alike, or gaps would open. */
static int join_corners(Smoother* s) {
    const NativeMesh* m = s->from;
    unsigned int room = 64;
    while (room < m->vertex_count * 2) room *= 2;
    int* table = malloc(room * sizeof *table);
    memset(table, -1, room * sizeof *table);
    for (unsigned int i = 0; i < m->vertex_count; i++) {
        const NativeVertex* v = &m->vertices[i];
        unsigned int at = hash_place(v->pos) & (room - 1);
        while (table[at] >= 0 && memcmp(m->vertices[table[at]].pos, v->pos, 12)) at = (at + 1) & (room - 1);
        if (table[at] < 0) table[at] = i;
        int f = s->first[i] = table[at];
        float way = dot(s->normal[f], v->normal) < 0 ? -1 : 1;        /* the inside of a sleeve has the same place and the opposite normal; the curve is the same for both */
        for (int k = 0; k < 3; k++) s->normal[f][k] += way * v->normal[k];
    }
    free(table);
    for (unsigned int i = 0; i < m->vertex_count; i++) if (s->first[i] == (int)i) unit(s->normal[i]);
    return 1;
}

/* The parts past the 64th are flesh out of a wound (see below), which stays as it is. */
static int rounded(unsigned long long seen, int part) { return part < 64 && (seen >> part & 1); }

/* Spears, swords and shields swelled up like loaves. They are the pieces that touch nothing else, follow a single bone (but for two corners of an axe), and have
   edges longer than any on a head or a hat. */
static int top_of(int* up, int i) { while (up[i] != i) i = up[i] = up[up[i]]; return i; }
static void find_things(Smoother* s, unsigned long long seen) {
    static const float LONG = 0.3f;
    const NativeMesh* m = s->from; int n = m->vertex_count;
    int *up = malloc(n * sizeof *up), *bone = calloc(n, sizeof *bone); float *longest = calloc(n, sizeof *longest), *whole = calloc(n, sizeof *whole), *its = calloc(n, sizeof *its), *lead = calloc(n, sizeof *lead);
    for (int i = 0; i < n; i++) up[i] = i;
    for (int turn = 0; turn < 3; turn++)        /* joined; its bone, by majority; how much hangs on that one */
        for (int i = 0; i < m->sub_count; i++) if (rounded(seen, i)) for (unsigned int t = m->subs[i].first_index, end = t + m->subs[i].index_count; t + 2 < end; t += 3) for (int k = 0; k < 3; k++) {
            int a = m->indices[t + k], b = m->indices[t + (k + 1) % 3], top = top_of(up, s->first[a]);
            if (turn == 0) { up[top] = top_of(up, s->first[b]); continue; }
            const NativeVertex *p = &m->vertices[a], *q = &m->vertices[b];
            float d[3] = {q->pos[0] - p->pos[0], q->pos[1] - p->pos[1], q->pos[2] - p->pos[2]};
            longest[top] = fmaxf(longest[top], sqrtf(dot(d, d)));
            for (int w = 0; w < 3; w++) {
                float much = p->weight[w];
                if (turn == 2) { whole[top] += much; if (p->bone[w] == bone[top]) its[top] += much; }
                else if (p->bone[w] == bone[top]) lead[top] += much;
                else if ((lead[top] -= much) < 0) { bone[top] = p->bone[w]; lead[top] = -lead[top]; }
            }
        }
    for (int i = 0; i < n; i++) { int top = top_of(up, s->first[i]); s->held_thing[i] = longest[top] > LONG && its[top] > 0.9f * whole[top]; }
    free(up); free(bone); free(longest); free(whole); free(its); free(lead);
}

/* ---- layers: a mouth lies on a face and a robe on a chest, and neither may come through the other ---- */
static int cell_of(const Smoother* s, float at, int k) { int c = (int)floorf((at - s->low[k]) * s->step[k]); return c < 0 ? 0 : c >= CELLS ? CELLS - 1 : c; }
static void fill_grid(Smoother* s, unsigned long long seen) {
    const NativeMesh* m = s->from; float high[3];
    for (int k = 0; k < 3; k++) { s->low[k] = 1e9f; high[k] = -1e9f; }
    for (unsigned int i = 0; i < m->vertex_count; i++) for (int k = 0; k < 3; k++) { s->low[k] = fminf(s->low[k], m->vertices[i].pos[k]); high[k] = fmaxf(high[k], m->vertices[i].pos[k]); }
    for (int k = 0; k < 3; k++) s->step[k] = CELLS / fmaxf(high[k] - s->low[k], 0.001f);
    s->cell = malloc(CELLS * CELLS * CELLS * sizeof *s->cell); memset(s->cell, -1, CELLS * CELLS * CELLS * sizeof *s->cell);
    for (int turn = 0; turn < 2; turn++) {      /* counted, then noted */
        for (int i = 0; i < m->sub_count; i++) if (rounded(seen, i)) for (unsigned int t = m->subs[i].first_index, end = t + m->subs[i].index_count; t + 2 < end; t += 3) {
            int from[3], to[3];
            for (int k = 0; k < 3; k++) {
                float a = m->vertices[m->indices[t]].pos[k], b = m->vertices[m->indices[t + 1]].pos[k], c = m->vertices[m->indices[t + 2]].pos[k];
                from[k] = cell_of(s, fminf(a, fminf(b, c)), k); to[k] = cell_of(s, fmaxf(a, fmaxf(b, c)), k);
            }
            for (int x = from[0]; x <= to[0]; x++) for (int y = from[1]; y <= to[1]; y++) for (int z = from[2]; z <= to[2]; z++) {
                if (turn) { int c = (x * CELLS + y) * CELLS + z; s->held[s->held_count] = t; s->next[s->held_count] = s->cell[c]; s->cell[c] = s->held_count; }
                s->held_count++;
            }
        }
        if (turn == 0) { s->held = malloc((s->held_count + 1) * sizeof *s->held); s->next = malloc((s->held_count + 1) * sizeof *s->next); s->held_count = 0; }
    }
}

/* A point leaves the flat piece for the curve: only half of the way to the next layer. corners: of the piece or edge it belongs to. */
static void stay_apart(const Smoother* s, const float flat[3], float pos[3], const float* normal, const unsigned int* corners, int count) {
    static const float SKIN = 0.0015f, CLOSE = 0.03f;
    const NativeMesh* m = s->from;
    float way[3] = {pos[0] - flat[0], pos[1] - flat[1], pos[2] - flat[2]}, far = sqrtf(dot(way, way)), free_way = 1;
    int from[3], to[3];
    if (far < 0.0001f) return;
    int sinks = dot(way, normal) < 0;           /* then nothing at all may lie close below: its corners would come through between these points */
    float reach = sinks ? 2 + CLOSE / far : 2;
    for (int k = 0; k < 3; k++) {
        float a = flat[k] - way[k] / far * SKIN, b = flat[k] + way[k] * reach + way[k] / far * SKIN;
        from[k] = cell_of(s, fminf(a, b), k); to[k] = cell_of(s, fmaxf(a, b), k);
    }
    for (int x = from[0]; x <= to[0]; x++) for (int y = from[1]; y <= to[1]; y++) for (int z = from[2]; z <= to[2]; z++)
        for (int h = s->cell[(x * CELLS + y) * CELLS + z]; h >= 0; h = s->next[h]) {
            const unsigned int* t = &m->indices[s->held[h]];
            int shared = 0;
            for (int c = 0; c < count; c++) for (int k = 0; k < 3; k++) shared += s->first[t[k]] == s->first[corners[c]];
            if (shared >= 2) continue;          /* its own, or the one across the edge */
            const float *p = m->vertices[t[0]].pos, *q = m->vertices[t[1]].pos, *r = m->vertices[t[2]].pos;
            float e[3] = {q[0] - p[0], q[1] - p[1], q[2] - p[2]}, f[3] = {r[0] - p[0], r[1] - p[1], r[2] - p[2]}, o[3] = {flat[0] - p[0], flat[1] - p[1], flat[2] - p[2]};
            float a[3] = {way[1] * f[2] - way[2] * f[1], way[2] * f[0] - way[0] * f[2], way[0] * f[1] - way[1] * f[0]}, det = dot(e, a);
            if (fabsf(det) < 1e-12f) continue;
            float u = dot(o, a) / det, b[3] = {o[1] * e[2] - o[2] * e[1], o[2] * e[0] - o[0] * e[2], o[0] * e[1] - o[1] * e[0]}, v = dot(way, b) / det, at = dot(f, b) / det;
            if (u < -0.02f || v < -0.02f || u + v > 1.02f || at < -SKIN / far || at > reach + SKIN / far) continue;
            free_way = sinks ? 0 : fminf(free_way, fmaxf(0, at / 2));
        }
    for (int k = 0; k < 3; k++) pos[k] = flat[k] + way[k] * free_way;
}

/* A vertex has room for three bones. Between corners that hang on more there is no new point: it could not stay on their triangle. */
static int few_bones(const NativeVertex* const v[3]) {
    int bones[9], count = 0;
    for (int i = 0; i < 3; i++) for (int w = 0; w < 3; w++) if (v[i]->weight[w] > 0) {
        int b = 0;
        while (b < count && bones[b] != v[i]->bone[w]) b++;
        if (b == count) bones[count++] = v[i]->bone[w];
    }
    return count <= 3;
}

/* A new vertex between three, with the shares given. Only the place is not settled here. With nothing but a mix of the three corners' bones it would
   leave their triangle as soon as a joint bends: elbows became hoses, and shoulders sank in. So it also keeps where each bone's share of the corners
   lies, seen from the vertex, and stays on the triangle in every pose (posed() in shaders.glsl). That takes the places of uv2, which people
   have no use for, and of the third weight, which is what the others leave. */
static NativeVertex between(const NativeVertex* const v[3], const float share[3]) {
    NativeVertex n = *v[0];
    float color[4] = {0}, uv[2] = {0}, weights[9], of[9][3]; int bones[9], count = 0;
    memset(n.normal, 0, 12); memset(n.pos, 0, 12);
    for (int i = 0; i < 3; i++) if (share[i] > 0) {
        for (int k = 0; k < 3; k++) { n.pos[k] += share[i] * v[i]->pos[k]; n.normal[k] += share[i] * v[i]->normal[k]; }
        for (int k = 0; k < 2; k++) uv[k] += share[i] * v[i]->uv[k];
        for (int k = 0; k < 4; k++) color[k] += share[i] * v[i]->color[k];
        for (int w = 0; w < 3; w++) if (v[i]->weight[w] > 0) {
            int b = 0;
            while (b < count && bones[b] != v[i]->bone[w]) b++;
            if (b == count) { bones[count] = v[i]->bone[w]; memset(of[count], 0, 12); weights[count++] = 0; }
            weights[b] += share[i] * v[i]->weight[w];
            for (int k = 0; k < 3; k++) of[b][k] += share[i] * v[i]->weight[w] * v[i]->pos[k];
        }
    }
    memcpy(n.uv, uv, 8);
    for (int k = 0; k < 4; k++) n.color[k] = (unsigned char)(color[k] + 0.5f);
    unit(n.normal);
    for (int i = 1; i < count; i++) for (int k = i; k > 0 && (weights[k] > weights[k - 1] + 1e-5f || fabsf(weights[k] - weights[k - 1]) <= 1e-5f && bones[k] < bones[k - 1]); k--) {
        float w = weights[k]; int b = bones[k]; weights[k] = weights[k - 1]; bones[k] = bones[k - 1]; weights[k - 1] = w; bones[k - 1] = b;
        for (int c = 0; c < 3; c++) { float t = of[k][c]; of[k][c] = of[k - 1][c]; of[k - 1][c] = t; }
    }
    float sum = 0;
    for (int k = 0; k < 3; k++) { n.bone[k] = k < count ? bones[k] : 0; n.weight[k] = k < count ? weights[k] : 0; sum += n.weight[k]; }
    if (sum > 0) for (int k = 0; k < 3; k++) n.weight[k] /= sum;
    short off[6] = {0};
    for (int b = 0; b < 2 && b < count && sum > 0; b++) for (int k = 0; k < 3; k++) off[b * 3 + k] = lroundf(fmaxf(-1, fminf(1, (of[b][k] / sum - n.weight[b] * n.pos[k]) / OFF)) * 32767);
    memcpy(n.uv2, off, 8); memcpy(&n.weight[2], off + 4, 4); n.bone[3] = ROUNDED;
    return n;
}

static int add(NativeMesh* m, const NativeVertex* v) { m->vertices[m->vertex_count] = *v; return m->vertex_count++; }

/* The curve's inner point that belongs to corner a, on the way to corner b. */
static void pull(const Smoother* s, int a, int b, float out[3]) {
    const float *p = s->from->vertices[a].pos, *q = s->from->vertices[b].pos, *n = s->normal[s->first[a]];
    float way[3] = {q[0] - p[0], q[1] - p[1], q[2] - p[2]}, off = dot(way, n), most = MOST * 3 * sqrtf(dot(way, way));
    off = fmaxf(-most, fminf(most, off));
    for (int k = 0; k < 3; k++) out[k] = p[k] + (way[k] - off * n[k]) / 3;
}

/* The first of the new vertices on an edge, which run from its lower corner to its higher one; -1: it has none. */
static int cut(Smoother* s, int a, int b) {
    if (a > b) { int t = a; a = b; b = t; }
    unsigned int at = (a * 73856093u ^ b * 19349663u) & (s->room - 1);
    for (; s->cuts[at].made; at = (at + 1) & (s->room - 1)) if (s->cuts[at].a == a && s->cuts[at].b == b) return s->cuts[at].made < 0 ? -1 : s->cuts[at].made - 1;
    const NativeVertex *p = &s->from->vertices[a], *q = &s->from->vertices[b];
    float near_a[3], near_b[3]; int first = s->to->vertex_count;
    if (s->held_thing[s->first[a]] || !few_bones((const NativeVertex*[]){p, q, q})) { s->cuts[at] = (struct Cut){a, b, -1}; return -1; }
    pull(s, a, b, near_a); pull(s, b, a, near_b);
    for (int i = 1; i < PIECES; i++) {
        float t = (float)i / PIECES, u = 1 - t;
        NativeVertex v = between((const NativeVertex*[]){p, q, q}, (float[]){u, t, 0});
        for (int k = 0; k < 3; k++) v.pos[k] = u * u * u * p->pos[k] + 3 * u * u * t * near_a[k] + 3 * u * t * t * near_b[k] + t * t * t * q->pos[k];
        float flat[3] = {u * p->pos[0] + t * q->pos[0], u * p->pos[1] + t * q->pos[1], u * p->pos[2] + t * q->pos[2]};
        stay_apart(s, flat, v.pos, v.normal, (unsigned int[]){a, b}, 2);
        add(s->to, &v);
    }
    s->cuts[at] = (struct Cut){a, b, first + 1};
    return first;
}
static int on_edge(int first, int a, int b, int i) { return first + (a < b ? i - 1 : PIECES - 1 - i); }      /* the ith from a */

/* Triangles between the points around a patch that has none in its middle, or not on every edge. Always as many as others have; what is too much is empty. */
static void fill(Smoother* s, const unsigned int c[3], const int edge[3]) {
    int ring[3 * PIECES], n = 0, made = 0;
    unsigned int* out = s->to->indices + s->to->index_count;
    for (int i = 0; i < 3; i++) { ring[n++] = c[i]; for (int k = 1; k < PIECES && edge[i] >= 0; k++) ring[n++] = on_edge(edge[i], c[i], c[(i + 1) % 3], k); }
    for (; n >= 3; made++) {       /* the shortest cut that leaves a real triangle */
        int best = 0; float least = 1e9f;
        for (int i = 0; i < n && n > 3; i++) {
            const float *p = s->to->vertices[ring[(i + n - 1) % n]].pos, *q = s->to->vertices[ring[i]].pos, *r = s->to->vertices[ring[(i + 1) % n]].pos;
            float a[3] = {q[0] - p[0], q[1] - p[1], q[2] - p[2]}, b[3] = {r[0] - q[0], r[1] - q[1], r[2] - q[2]}, d[3] = {r[0] - p[0], r[1] - p[1], r[2] - p[2]};
            float l = dot(d, d), straight = dot(a, b) / sqrtf(dot(a, a) * dot(b, b) + 1e-20f);
            if (straight > 0.9f) l += 1e6f;        /* along an edge */
            if (l < least) { least = l; best = i; }
        }
        *out++ = ring[(best + n - 1) % n]; *out++ = ring[best]; *out++ = ring[(best + 1) % n];
        for (n--; best < n; best++) ring[best] = ring[best + 1];
    }
    for (; made < PIECES * PIECES; made++) for (int k = 0; k < 3; k++) *out++ = c[0];
    s->to->index_count = out - s->to->indices;
}

static void bend(Smoother* s, const unsigned int c[3]) {
    int grid[PIECES + 1][PIECES + 1], edge[3];
    const NativeVertex* v[3] = {&s->from->vertices[c[0]], &s->from->vertices[c[1]], &s->from->vertices[c[2]]};
    float arm[6][3], middle[3];         /* the six inner points on the edges, and the one in the middle */
    for (int i = 0; i < 3; i++) { edge[i] = cut(s, c[i], c[(i + 1) % 3]); pull(s, c[i], c[(i + 1) % 3], arm[i * 2]); pull(s, c[(i + 1) % 3], c[i], arm[i * 2 + 1]); }
    if (s->held_thing[s->first[c[0]]] || !few_bones(v)) { fill(s, c, edge); return; }
    for (int k = 0; k < 3; k++) {
        float e = 0, flat = (v[0]->pos[k] + v[1]->pos[k] + v[2]->pos[k]) / 3;
        for (int i = 0; i < 6; i++) e += arm[i][k] / 6;
        middle[k] = e + (e - flat) / 2;
    }
    for (int i = 0; i <= PIECES; i++) for (int j = 0; i + j <= PIECES; j++) {       /* i steps towards the second corner, j towards the third */
        int h = PIECES - i - j;
        if (h == PIECES) grid[i][j] = c[0]; else if (i == PIECES) grid[i][j] = c[1]; else if (j == PIECES) grid[i][j] = c[2];
        else if (j == 0) grid[i][j] = on_edge(edge[0], c[0], c[1], i);
        else if (h == 0) grid[i][j] = on_edge(edge[1], c[1], c[2], j);
        else if (i == 0) grid[i][j] = on_edge(edge[2], c[2], c[0], h);
        else {
            float a = (float)h / PIECES, b = (float)i / PIECES, d = (float)j / PIECES;
            NativeVertex n = between(v, (float[]){a, b, d});
            float flat[3]; memcpy(flat, n.pos, sizeof flat);
            for (int k = 0; k < 3; k++) n.pos[k] = a * a * a * v[0]->pos[k] + b * b * b * v[1]->pos[k] + d * d * d * v[2]->pos[k]
                + 3 * (a * a * b * arm[0][k] + a * b * b * arm[1][k] + b * b * d * arm[2][k] + b * d * d * arm[3][k] + d * d * a * arm[4][k] + d * a * a * arm[5][k]) + 6 * a * b * d * middle[k];
            stay_apart(s, flat, n.pos, n.normal, c, 3);
            grid[i][j] = add(s->to, &n);
        }
    }
    unsigned int* out = s->to->indices + s->to->index_count;
    for (int i = 0; i < PIECES; i++) for (int j = 0; i + j < PIECES; j++) {
        *out++ = grid[i][j]; *out++ = grid[i + 1][j]; *out++ = grid[i][j + 1];
        if (i + j + 1 < PIECES) { *out++ = grid[i + 1][j]; *out++ = grid[i + 1][j + 1]; *out++ = grid[i][j + 1]; }
    }
    s->to->index_count = out - s->to->indices;
}

/* MKD_SMOOTH_CHECK: how far the new points are from the original triangles in the pose of the moment, and how far they would be with mixed bones alone. */
static void pose(const NativeVertex* v, const float (*bones)[4][4], int exact, float out[3]) {
    float w[3] = {v->weight[0], v->weight[1], v->weight[2]}, e[3][3] = {0}; short off[6];
    if (v->bone[3] == ROUNDED) {
        w[2] = 1 - w[0] - w[1]; memcpy(off, v->uv2, 8); memcpy(off + 4, &v->weight[2], 4);
        for (int k = 0; k < 3 && exact; k++) { e[0][k] = off[k] * OFF / 32767; e[1][k] = off[k + 3] * OFF / 32767; e[2][k] = -e[0][k] - e[1][k]; }
    }
    memset(out, 0, 12);
    for (int b = 0; b < 3; b++) for (int k = 0; k < 3; k++) for (int c = 0; c < 4; c++) out[k] += bones[v->bone[b]][c][k] * (c == 3 ? w[b] : w[b] * v->pos[c] + e[b][c]);
}
void native_smooth_check(const NativeMesh* m, const float (*bones)[4][4], const char* who) {
    const NativeMesh* to = m->smooth; float far[2] = {0}, share[2] = {0}, at[3] = {0};
    if (!to) return;
    for (int i = 0; i < m->sub_count; i++) if (rounded(to->parts, i)) for (unsigned int t = 0; t + 2 < m->subs[i].index_count; t += 3) {
        const unsigned int* in = &m->indices[m->subs[i].first_index + t], *out = &to->indices[to->subs[i].first_index + t * PIECES * PIECES];
        float c[3][3], longest = 0;
        for (int k = 0; k < 3; k++) pose(&m->vertices[in[k]], bones, 1, c[k]);
        for (int k = 0; k < 3; k++) { float d[3]; for (int x = 0; x < 3; x++) d[x] = c[k][x] - c[(k + 1) % 3][x]; longest = fmaxf(longest, sqrtf(dot(d, d))); }
        const unsigned int* last = out + PIECES * PIECES * 3 - 3;
        if (last[0] == last[1]) {       /* made by fill(): every point is on an edge */
            for (const unsigned int* o = out; o < last; o++) for (int exact = 0; exact < 2; exact++) {
                float p[3], near = 1e9f; pose(&to->vertices[*o], bones, exact, p);
                for (int k = 0; k < 3; k++) {
                    float e[3], d[3]; for (int x = 0; x < 3; x++) { e[x] = c[(k + 1) % 3][x] - c[k][x]; d[x] = p[x] - c[k][x]; }
                    float along = fmaxf(0, fminf(1, dot(d, e) / fmaxf(dot(e, e), 1e-9f))); for (int x = 0; x < 3; x++) d[x] -= along * e[x];
                    near = fminf(near, sqrtf(dot(d, d)));
                }
                if (near > far[exact]) { far[exact] = near; if (exact) memcpy(at, to->vertices[*o].pos, 12); }
                if (longest > 0.02f) share[exact] = fmaxf(share[exact], near / longest);
            }
            continue;
        }
        for (int a = 0; a < PIECES; a++) for (int b = 0; a + b < PIECES; b++) {
            for (int exact = 0; exact < 2; exact++) {
                float p[3], d[3]; pose(&to->vertices[out[0]], bones, exact, p);
                for (int x = 0; x < 3; x++) d[x] = p[x] - ((PIECES - a - b) * c[0][x] + a * c[1][x] + b * c[2][x]) / PIECES;
                float l = sqrtf(dot(d, d));
                if (l > far[exact]) { far[exact] = l; if (exact) memcpy(at, to->vertices[out[0]].pos, 12); }
                if (longest > 0.02f) share[exact] = fmaxf(share[exact], l / longest);
            }
            out += a + b + 1 < PIECES ? 6 : 3;
        }
    }
    printf("smooth check: %s mixed %.4f (%.2f of the edge), kept %.4f (%.2f) at %.2f %.2f %.2f\n", who, far[0], share[0], far[1], share[1], at[0], at[1], at[2]);
}

/* The rounder twin of a model, kept with it. seen: one bit for each part that shows. These models carry heads and clothes for many people, of
   which most are hidden; they are left empty, and all is made anew when the figure is dressed as somebody else. */
NativeMesh* native_smooth_mesh(NativeMesh* m, unsigned long long seen) {
    if ((m->wounds ? m->wounds : m->sub_count) > 64 || m->plain || seen == 0) return m;
    if (m->smooth && m->smooth->parts == seen) return m->smooth;
    native_smooth_free(m);
    unsigned int triangles = 0;
    for (int i = 0; i < m->sub_count; i++) if (rounded(seen, i)) triangles += m->subs[i].index_count / 3;
    unsigned int edges = triangles * 3;
    if (triangles == 0 || triangles > 20000) return m;
    unsigned long long began = SDL_GetTicksNS();
    NativeMesh* to = m->smooth = game_alloc_in(POOL, sizeof *to);
    Smoother s = {m, to};
    s.first = malloc(m->vertex_count * sizeof *s.first); s.normal = calloc(m->vertex_count, sizeof *s.normal);
    for (s.room = 64; s.room < edges * 2; s.room *= 2) {}
    s.held_thing = malloc(m->vertex_count);
    s.cuts = calloc(s.room, sizeof *s.cuts);
    unsigned int most = m->vertex_count + edges * (PIECES - 1) + triangles * (PIECES - 1) * (PIECES - 2) / 2;
    NativeVertex* all = malloc(most * sizeof *all);
    to->vertices = all;
    memcpy(all, m->vertices, m->vertex_count * sizeof *all); to->vertex_count = m->vertex_count;
    unsigned int flesh = 0; for (int i = 64; i < m->sub_count; i++) flesh += m->subs[i].index_count;
    to->indices = game_alloc_in(POOL, (edges * PIECES * PIECES + flesh) * sizeof *to->indices);
    to->subs = game_alloc_in(POOL, m->sub_count * sizeof *to->subs); to->sub_count = m->sub_count;
    to->parts = seen; to->from_gamecube = m->from_gamecube; to->halved = m->halved;
    join_corners(&s); find_things(&s, seen); fill_grid(&s, seen);
    for (int i = 0; i < m->sub_count; i++) {
        to->subs[i] = m->subs[i]; to->subs[i].first_index = to->index_count;
        if (rounded(seen, i)) for (unsigned int k = 0; k + 2 < m->subs[i].index_count; k += 3) bend(&s, &m->indices[m->subs[i].first_index + k]);
        else if (i >= 64) for (unsigned int k = 0; k < m->subs[i].index_count; k++) to->indices[to->index_count++] = m->indices[m->subs[i].first_index + k];
        to->subs[i].index_count = to->index_count - to->subs[i].first_index;
    }
    to->vertices = game_alloc_in(POOL, to->vertex_count * sizeof *all);       /* no more room than it needs */
    memcpy(to->vertices, all, to->vertex_count * sizeof *all);
    free(all); free(s.first); free(s.normal); free(s.held_thing); free(s.cuts); free(s.cell); free(s.next); free(s.held);
    if (getenv("MKD_SMOOTH_SAY")) printf("smooth: %u triangles to %u, %u KB in %.1f ms\n", triangles, to->index_count / 3, (unsigned)((to->vertex_count * sizeof *all + to->index_count * 4) >> 10), (SDL_GetTicksNS() - began) / 1e6);
    return to;
}

void native_smooth_free(NativeMesh* m) {
    if (m->smooth == 0) return;
    renderer_let_go(m->smooth);
    free(m->smooth->vertices); free(m->smooth->indices); free(m->smooth->subs); free(m->smooth); m->smooth = 0;
}
