/* Rounder shapes for Konquest's people. Their models have few triangles, so shoulders, arms and robes have corners. Each triangle becomes a small
   curved patch that goes through the same three corners and follows their normals ("PN triangles", Vlachos and others, 2001). Nothing on the disc
   changes, and the pictures, the bones and the original corners stay where they were. */
#include "native.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void* game_alloc_in(int pool, size_t size);
enum { POOL = 15, PIECES = 3 };        /* the parts an edge is cut into; a pool of its own, as for the copies in arena.c */
static const float MOST = 0.12f;       /* a patch never leaves its flat edge by more than this share of the edge's length */

typedef struct Smoother {
    const NativeMesh* from; NativeMesh* to;
    int* first;                         /* for each vertex, the first one at the same place */
    float (*normal)[3];                 /* there: the direction of all the faces that meet, whichever side they show */
    struct Cut { int a, b, made; }* cuts; unsigned int room;       /* edges that were cut already */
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

/* A new vertex between three, with the shares given. Only the place is not settled here. */
static NativeVertex between(const NativeVertex* const v[3], const float share[3]) {
    NativeVertex n = *v[0];
    float color[4] = {0}, uv[4] = {0}, weights[9]; int bones[9], count = 0;
    memset(n.normal, 0, 12); memset(n.pos, 0, 12);
    for (int i = 0; i < 3; i++) if (share[i] > 0) {
        for (int k = 0; k < 3; k++) { n.pos[k] += share[i] * v[i]->pos[k]; n.normal[k] += share[i] * v[i]->normal[k]; }
        for (int k = 0; k < 2; k++) { uv[k] += share[i] * v[i]->uv[k]; uv[k + 2] += share[i] * v[i]->uv2[k]; }
        for (int k = 0; k < 4; k++) color[k] += share[i] * v[i]->color[k];
        for (int w = 0; w < 3; w++) if (v[i]->weight[w] > 0) {
            int b = 0;
            while (b < count && bones[b] != v[i]->bone[w]) b++;
            if (b == count) { bones[count] = v[i]->bone[w]; weights[count++] = 0; }
            weights[b] += share[i] * v[i]->weight[w];
        }
    }
    memcpy(n.uv, uv, 8); memcpy(n.uv2, uv + 2, 8);
    for (int k = 0; k < 4; k++) n.color[k] = (unsigned char)(color[k] + 0.5f);
    unit(n.normal);
    for (int i = 1; i < count; i++) for (int k = i; k > 0 && (weights[k] > weights[k - 1] + 1e-5f || fabsf(weights[k] - weights[k - 1]) <= 1e-5f && bones[k] < bones[k - 1]); k--) {
        float w = weights[k]; int b = bones[k]; weights[k] = weights[k - 1]; bones[k] = bones[k - 1]; weights[k - 1] = w; bones[k - 1] = b;
    }
    float sum = 0;
    for (int k = 0; k < 3; k++) { n.bone[k] = k < count ? bones[k] : 0; n.weight[k] = k < count ? weights[k] : 0; sum += n.weight[k]; }
    if (sum > 0) for (int k = 0; k < 3; k++) n.weight[k] /= sum;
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

/* The first of the new vertices on an edge, which run from its lower corner to its higher one. */
static int cut(Smoother* s, int a, int b) {
    if (a > b) { int t = a; a = b; b = t; }
    unsigned int at = (a * 73856093u ^ b * 19349663u) & (s->room - 1);
    for (; s->cuts[at].made; at = (at + 1) & (s->room - 1)) if (s->cuts[at].a == a && s->cuts[at].b == b) return s->cuts[at].made - 1;
    const NativeVertex *p = &s->from->vertices[a], *q = &s->from->vertices[b];
    float near_a[3], near_b[3]; int first = s->to->vertex_count;
    pull(s, a, b, near_a); pull(s, b, a, near_b);
    for (int i = 1; i < PIECES; i++) {
        float t = (float)i / PIECES, u = 1 - t;
        NativeVertex v = between((const NativeVertex*[]){p, q, q}, (float[]){u, t, 0});
        for (int k = 0; k < 3; k++) v.pos[k] = u * u * u * p->pos[k] + 3 * u * u * t * near_a[k] + 3 * u * t * t * near_b[k] + t * t * t * q->pos[k];
        add(s->to, &v);
    }
    s->cuts[at] = (struct Cut){a, b, first + 1};
    return first;
}
static int on_edge(int first, int a, int b, int i) { return first + (a < b ? i - 1 : PIECES - 1 - i); }      /* the ith from a */

static void bend(Smoother* s, const unsigned int c[3]) {
    int grid[PIECES + 1][PIECES + 1], edge[3];
    const NativeVertex* v[3] = {&s->from->vertices[c[0]], &s->from->vertices[c[1]], &s->from->vertices[c[2]]};
    float arm[6][3], middle[3];         /* the six inner points on the edges, and the one in the middle */
    for (int i = 0; i < 3; i++) { edge[i] = cut(s, c[i], c[(i + 1) % 3]); pull(s, c[i], c[(i + 1) % 3], arm[i * 2]); pull(s, c[(i + 1) % 3], c[i], arm[i * 2 + 1]); }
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
            for (int k = 0; k < 3; k++) n.pos[k] = a * a * a * v[0]->pos[k] + b * b * b * v[1]->pos[k] + d * d * d * v[2]->pos[k]
                + 3 * (a * a * b * arm[0][k] + a * b * b * arm[1][k] + b * b * d * arm[2][k] + b * d * d * arm[3][k] + d * d * a * arm[4][k] + d * a * a * arm[5][k]) + 6 * a * b * d * middle[k];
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

/* The rounder twin of a model, made when it is first asked for and kept with it. */
NativeMesh* native_smooth_mesh(NativeMesh* m) {
    if (m->smooth) return m->smooth;
    unsigned int triangles = m->index_count / 3, edges = m->index_count;
    if (triangles == 0 || triangles > 20000 || m->plain) return m;
    NativeMesh* to = m->smooth = game_alloc_in(POOL, sizeof *to);
    Smoother s = {m, to};
    s.first = malloc(m->vertex_count * sizeof *s.first); s.normal = calloc(m->vertex_count, sizeof *s.normal);
    for (s.room = 64; s.room < edges * 2; s.room *= 2) {}
    s.cuts = calloc(s.room, sizeof *s.cuts);
    unsigned int most = m->vertex_count + edges * (PIECES - 1) + triangles * (PIECES - 1) * (PIECES - 2) / 2;
    NativeVertex* all = malloc(most * sizeof *all);
    to->vertices = all;
    memcpy(all, m->vertices, m->vertex_count * sizeof *all); to->vertex_count = m->vertex_count;
    to->indices = game_alloc_in(POOL, m->index_count * PIECES * PIECES * sizeof *to->indices);
    to->subs = game_alloc_in(POOL, m->sub_count * sizeof *to->subs); to->sub_count = m->sub_count;
    to->from_gamecube = m->from_gamecube; to->halved = m->halved;
    join_corners(&s);
    for (int i = 0; i < m->sub_count; i++) {
        to->subs[i] = m->subs[i]; to->subs[i].first_index = to->index_count;
        for (unsigned int k = 0; k + 2 < m->subs[i].index_count; k += 3) bend(&s, &m->indices[m->subs[i].first_index + k]);
        to->subs[i].index_count = to->index_count - to->subs[i].first_index;
    }
    to->vertices = game_alloc_in(POOL, to->vertex_count * sizeof *all);       /* no more room than it needs */
    memcpy(to->vertices, all, to->vertex_count * sizeof *all);
    free(all); free(s.first); free(s.normal); free(s.cuts);
    if (getenv("MKD_SMOOTH_SAY")) printf("smooth: %u triangles to %u, %u KB\n", triangles, to->index_count / 3, (unsigned)((to->vertex_count * sizeof *all + to->index_count * 4) >> 10));
    return to;
}

void native_smooth_free(NativeMesh* m) {
    if (m->smooth == 0) return;
    free(m->smooth->vertices); free(m->smooth->indices); free(m->smooth->subs); free(m->smooth); m->smooth = 0;
}
