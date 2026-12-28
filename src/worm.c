#include "worm.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { SKULL, JAW, RINGS = 44, AROUND = 40 };
#define SCALE 0.52f             /* so that it fits between the ice and the walk along the wall */
#define SNOUT 7.64f             /* the model's highest point */
#define NECK (-6.3f)            /* where the model ends */
#define RING 1.5f               /* from one ring of the body to the next */
static const float hinge[2] = {0.3f, -0.6f};
static struct { NativeMesh* mesh; float up; } part[2];

/* The model is open at the neck. Its edge goes on downwards, ring after ring, up to 66 of its metres. */
static void grow_body(NativeMesh* m, float up) {
    int edge[AROUND], edges = 0;
    for (unsigned int i = 0; i < m->vertex_count; i++) {
        if (m->vertices[i].pos[1] + up > NECK + 0.32f) continue;
        int same = 0;           /* one point can be there twice, for the picture's sake */
        for (int e = 0; e < edges; e++) { const float* p = m->vertices[edge[e]].pos; same |= fabsf(p[0] - m->vertices[i].pos[0]) + fabsf(p[2] - m->vertices[i].pos[2]) < 0.01f; }
        if (!same && edges < AROUND) edge[edges++] = (int)i;
    }
    if (edges < 8) return;
    float mx = 0, mz = 0; for (int e = 0; e < edges; e++) { mx += m->vertices[edge[e]].pos[0] / edges; mz += m->vertices[edge[e]].pos[2] / edges; }
    for (int a = 1; a < edges; a++) for (int b = a; b > 0; b--) {      /* in order round the middle */
        const float *p = m->vertices[edge[b]].pos, *q = m->vertices[edge[b - 1]].pos;
        if (atan2f(p[2] - mz, p[0] - mx) >= atan2f(q[2] - mz, q[0] - mx)) break;
        int swap = edge[b]; edge[b] = edge[b - 1]; edge[b - 1] = swap;
    }
    int round = edges + 1, first = (int)m->vertex_count, points = (RINGS + 1) * round + edges + 1, corners = RINGS * edges * 6 + edges * 3;
    m->vertices = realloc(m->vertices, (first + points) * sizeof *m->vertices);
    /* the triangles of the one material are all in a row */
    m->indices = realloc(m->indices, (m->index_count + corners) * sizeof *m->indices);
    for (int r = 0; r <= RINGS; r++) for (int e = 0; e < round; e++) {
        const NativeVertex* from = &m->vertices[edge[e % edges]]; NativeVertex* v = &m->vertices[first + r * round + e];
        *v = *from;
        float x = from->pos[0] - mx, z = from->pos[2] - mz, down = (float)r / RINGS;
        float thick = (r == 0 ? 1 : (r & 1 ? 1.05f : 0.98f)) * (1 - 0.75f * down * down * down);        /* folds, and a tail */
        v->pos[0] = mx + x * thick; v->pos[2] = mz + z * thick; v->pos[1] = from->pos[1] - r * RING;
        float l = sqrtf(x * x + z * z) + 0.001f; v->normal[0] = x / l; v->normal[1] = 0; v->normal[2] = z / l;
        float u = (float)(e % 12) / 12; u = 0.04f + 0.5f * (e / 12 & 1 ? 1 - u : u);     /* its rough back, there and back again */
        v->uv[0] = u; v->uv[1] = r & 1 ? 0.55f : 0.76f;
        for (int c = 0; c < 3; c++) v->color[c] = r & 1 ? 30 : 13;
    }
    unsigned int* to = m->indices + m->index_count;
    for (int r = 0; r < RINGS; r++) for (int e = 0; e < edges; e++) {
        unsigned int a = first + r * round + e, b = a + 1, c = a + round, d = c + 1;
        *to++ = a; *to++ = b; *to++ = c; *to++ = b; *to++ = d; *to++ = c;
    }
    /* and a floor to the mouth, or one sees through between the two halves of the palate when it is wide open */
    int gullet = first + (RINGS + 1) * round;
    for (int e = 0; e <= edges; e++) {
        const NativeVertex* from = &m->vertices[edge[e % edges]]; NativeVertex* v = &m->vertices[gullet + e]; float wide = e < edges ? 0.93f : 0;
        *v = *from; v->pos[0] = mx + (from->pos[0] - mx) * wide; v->pos[2] = mz + (from->pos[2] - mz) * wide; v->pos[1] = -1.1f - up;
        v->normal[0] = v->normal[2] = 0; v->normal[1] = 1; v->uv[0] = 0.8f + (e < edges ? 0.1f * cosf(e * 6.2832f / edges) : 0); v->uv[1] = 0.45f + (e < edges ? 0.07f * sinf(e * 6.2832f / edges) : 0);
        for (int c = 0; c < 3; c++) v->color[c] = 10;
    }
    for (int e = 0; e < edges; e++) { *to++ = gullet + edges; *to++ = gullet + (e + 1) % edges; *to++ = gullet + e; }
    m->vertex_count += points; m->index_count += corners;
    m->subs[m->sub_count - 1].index_count += corners;
}

void worm_part(NativeMesh* m, int jaw, float up) {
    if (m == 0) return;
    part[jaw].mesh = m; part[jaw].up = up;
    if (m->rest) return;        /* the same stage once more */
    if (!jaw) grow_body(m, up);
    m->rest = malloc(m->vertex_count * sizeof *m->rest); memcpy(m->rest, m->vertices, m->vertex_count * sizeof *m->rest);
}

static float soft(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }

/* Its line at a height: how far beside the shaft, and the slope of that. */
static void line(const WormPose* w, float y, float off[2], float slope[2]) {
    for (int k = 0; k < 2; k++) {
        float lean = k ? w->lean_z : w->lean_x, far = (y - (w->top - 16)) / 16, wave = k ? 1.9f : 0, deep = soft((w->top - y - 2) / 10);
        if (far < 0) far = 0;
        off[k] = lean * far * far + 0.8f * deep * sinf(y * 0.22f + w->wave + wave);
        slope[k] = lean * 2 * far / 16 + 0.8f * deep * 0.22f * cosf(y * 0.22f + w->wave + wave);
    }
}
static void place(const WormPose* w, const float p[3], const float n[3], float at[3], float normal[3]) {
    float c = cosf(w->turn), s = sinf(w->turn), y = w->top + (p[1] - SNOUT) * SCALE, off[2], slope[2];
    float x = (p[0] + 2) * SCALE, z = p[2] * SCALE, side[2] = {x * c - z * s, x * s + z * c}, around[2] = {n[0] * c - n[2] * s, n[0] * s + n[2] * c};
    line(w, y, off, slope);
    float l = 1 / sqrtf(1 + slope[0] * slope[0] + slope[1] * slope[1]), up[3] = {slope[0] * l, l, slope[1] * l};
    float ex[3] = {1 - up[0] * up[0], -up[0] * up[1], -up[0] * up[2]}; l = 1 / sqrtf(ex[0] * ex[0] + ex[1] * ex[1] + ex[2] * ex[2]); for (int k = 0; k < 3; k++) ex[k] *= l;
    float ez[3] = {ex[1] * up[2] - ex[2] * up[1], ex[2] * up[0] - ex[0] * up[2], ex[0] * up[1] - ex[1] * up[0]};
    at[0] = w->x + off[0]; at[1] = y; at[2] = w->z + off[1];
    for (int k = 0; k < 3; k++) { at[k] += side[0] * ex[k] + side[1] * ez[k]; normal[k] = around[0] * ex[k] + n[1] * up[k] + around[1] * ez[k]; }
}
static void jaws(const WormPose* w, int jaw, float p[3], float n[3]) {
    float angle = jaw ? -0.95f * w->open * (1 - 0.85f * w->back) : (0.5f + 0.4f * w->back) * w->open * soft((p[1] + 1) / 3.5f);
    if (angle == 0) return;
    float c = cosf(angle), s = sinf(angle), x = p[0] - hinge[0], y = p[1] - hinge[1], nx = n[0];
    p[0] = hinge[0] + x * c - y * s; p[1] = hinge[1] + x * s + y * c; n[0] = nx * c - n[1] * s; n[1] = nx * s + n[1] * c;
}
static float moved[2][3];
void worm_frame(int jaw, const float at[3]) { memcpy(moved[jaw], at, 12); }
void worm_pose(const WormPose* w) {
    for (int j = 0; j < 2; j++) { NativeMesh* m = part[j].mesh; if (m == 0) continue;
        for (unsigned int i = 0; i < m->vertex_count; i++) {
            const NativeVertex* r = &m->rest[i]; NativeVertex* v = &m->vertices[i];
            float p[3] = {r->pos[0], r->pos[1] + part[j].up, r->pos[2]}, n[3] = {r->normal[0], r->normal[1], r->normal[2]};
            jaws(w, j, p, n); place(w, p, n, v->pos, v->normal);
            /* its own colours are those of the depths; further up the lanterns reach it */
            float high = soft((v->pos[1] + 40) / 20), in = v->normal[0] * (w->x > 0 ? -1 : 1), light = high * 34 * (0.3f + 0.7f * fmaxf(0, 0.55f * v->normal[1] + 0.75f * in));
            for (int k = 0; k < 3; k++) { float c = r->color[k] * (1 + 0.6f * high) + light * (k == 2 ? 1.1f : 1); v->color[k] = c > 200 ? 200 : (unsigned char)c; }
            for (int k = 0; k < 3; k++) v->pos[k] -= moved[j][k];
        }
        m->size = 0; m->moved = 1;
    }
}
void worm_mouth(const WormPose* w, float at[3]) {
    float n[3] = {0, 1, 0}, p[3] = {0.05f + 1.6f * w->open, 3.2f, 0}, none[3];
    place(w, p, n, at, none);
}
void worm_lip(const WormPose* w, float along, float at[3]) {        /* between its shut jaws, from one corner (-1) over the top (0) to the other */
    float n[3] = {0, 1, 0}, p[3] = {0.1f, 6.7f - 3.2f * along * along * fabsf(along), 4.6f * along}, none[3];
    place(w, p, n, at, none);
}
