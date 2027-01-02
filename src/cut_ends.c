/* Flesh where a limb of a body from Deadly Alliance came off. Nobody is torn apart in that game, so its bodies are cut into parts by tools/deadly_outfits.py, triangle by triangle,
   and one could look into them along the edge. Here the edge of each cut is followed round and closed with flesh, on the part that flies off and on the one it leaves. */
#include "rw/rphanim.h"
#include "rw/rpskin.h"
#include "rw/rwengine.h"
#include "runtime/mk_obj.h"
#include "assets.h"
#include "outfits.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { PARTS = 15, TORSO = 14, PELVIS = 13 };
static const signed char hangs_on[PARTS] = {TORSO, 2, 3, TORSO, 5, 6, TORSO, 8, 9, PELVIS, 11, 12, PELVIS, TORSO, -1};
extern int* limb_meats_mat_id_tbl[PARTS];       /* for each part first its own wound, then the one on what it came off */

static int number(const RpMaterial* m) { return MK_MATERIAL_PLUGIN(m)->flags & 0xFFF; }
static int goes_with(int part, int top) { while (part >= 0 && part != top) part = hangs_on[part]; return part == top; }

typedef struct Edge { int a, b; unsigned int va, vb; int used; } Edge;         /* places, and the corners there */
typedef struct Cut { NativeMesh* mesh; const RpHAnimHierarchy* bones; } Cut;

static int by_place(const void* x, const void* y) { const Edge *a = x, *b = y; return a->a != b->a ? (a->a > b->a) - (a->a < b->a) : (a->b > b->b) - (a->b < b->b); }
static const Edge* edge_there(const Edge* list, int n, int a, int b) { Edge key = {a, b}; return bsearch(&key, list, n, sizeof *list, by_place); }

/* Corners that lie in the same place get the same number. */
static int* places_of(const NativeMesh* m) {
    unsigned int room = 64; while (room < m->vertex_count * 2) room *= 2;
    int *table = malloc(room * sizeof *table), *place = malloc((m->vertex_count + 1) * sizeof *place); memset(table, -1, room * sizeof *table);
    for (unsigned int i = 0; i < m->vertex_count; i++) {
        const float* p = m->vertices[i].pos; int q[3]; for (int k = 0; k < 3; k++) q[k] = (int)lrintf(p[k] * 20000);
        unsigned int h = ((unsigned)q[0] * 73856093u ^ (unsigned)q[1] * 19349663u ^ (unsigned)q[2] * 83492791u) & (room - 1);
        for (;; h = (h + 1) & (room - 1)) {
            if (table[h] < 0) { table[h] = place[i] = (int)i; break; }
            const float* o = m->vertices[table[h]].pos;
            if (lrintf(o[0] * 20000) == q[0] && lrintf(o[1] * 20000) == q[1] && lrintf(o[2] * 20000) == q[2]) { place[i] = table[h]; break; }
        }
    }
    free(table); return place;
}

/* The same bone as this part has it: each part moves by copies of its own. */
static int own_copy(const RpHAnimHierarchy* h, int bone, int part) {
    int want = h->pNodeInfo[bone].nodeID & 0x7FFF;
    for (int i = 0; i < h->numNodes; i++) if ((h->pNodeInfo[i].nodeID & 0x7FFF) == want && h->pNodeInfo[i].nodeID >> 16 == part) return i;
    return -1;
}

typedef struct Pull { float of[256]; } Pull;
static void add_pull(Pull* p, const Cut* c, const NativeVertex* v, int part, float much) {
    for (int k = 0; k < 3; k++) if (v->weight[k] > 0) { int b = own_copy(c->bones, v->bone[k], part); if (b >= 0) p->of[b] += v->weight[k] * much; }
}
static int follow(const Pull* p, NativeVertex* v) {        /* the three that pull most */
    float whole = 0; int spare = 0;
    for (int k = 0; k < 3; k++) {
        int best = -1;
        for (int i = 0; i < 256; i++) if (p->of[i] > 0.01f && (best < 0 || p->of[i] > p->of[best]) && !(k > 0 && v->bone[0] == i) && !(k > 1 && v->bone[1] == i)) best = i;
        v->bone[k] = best < 0 ? spare : best; v->weight[k] = best < 0 ? 0 : p->of[best]; whole += v->weight[k]; if (k == 0 && best >= 0) spare = best;
    }
    v->bone[3] = 0; for (int k = 0; k < 3; k++) v->weight[k] = whole > 0 ? v->weight[k] / whole : 0;
    return whole > 0;
}

static int by_size(const void* x, const void* y) { float a = *(const float*)x, b = *(const float*)y; return (a > b) - (a < b); }
static unsigned int add_corner(NativeMesh* m, const NativeVertex* v) { m->vertices[m->vertex_count] = *v; return m->vertex_count++; }
static void add_triangle(NativeMesh* m, unsigned int a, unsigned int b, unsigned int c) { m->indices[m->index_count++] = a; m->indices[m->index_count++] = b; m->indices[m->index_count++] = c; }

/* One side of one cut: the edge, a ring at half the way and the middle, which stands out a little. way: 1 as the edge runs, -1 against it. */
static void close_one(const Cut* c, const unsigned int* rim, int n, int part, int way, const float middle[3], const float out[3], float wide) {
    NativeMesh* m = c->mesh; float side[3], up[3]; unsigned int *outer = malloc(n * sizeof *outer), *inner = malloc(n * sizeof *inner);
    int k = fabsf(out[0]) < 0.6f ? 0 : 1; float axis[3] = {k == 0, k == 1, 0};
    for (int i = 0; i < 3; i++) side[i] = axis[i] - out[k] * out[i];
    float l = sqrtf(side[0] * side[0] + side[1] * side[1] + side[2] * side[2]); for (int i = 0; i < 3; i++) side[i] /= l;
    up[0] = out[1] * side[2] - out[2] * side[1]; up[1] = out[2] * side[0] - out[0] * side[2]; up[2] = out[0] * side[1] - out[1] * side[0];
    Pull all = {{0}}; for (int i = 0; i < n; i++) add_pull(&all, c, &m->vertices[rim[i]], part, 1.0f / n);
    /* The edge is torn. Its points and flaps of cloth stand out over the flesh, which lies no higher and no wider than half of the edge does. */
    float *high = malloc(4 * n * sizeof *high), *away = high + n, *sorted = high + 2 * n;
    for (int i = 0; i < n; i++) {
        const float* q = m->vertices[rim[i]].pos; float d[3], all = 0; high[i] = 0;
        for (int a = 0; a < 3; a++) { d[a] = q[a] - middle[a]; high[i] += d[a] * out[a]; all += d[a] * d[a]; }
        away[i] = sqrtf(fmaxf(all - high[i] * high[i], 0)); sorted[i] = high[i]; sorted[n + i] = away[i];
    }
    qsort(sorted, n, sizeof *sorted, by_size); qsort(sorted + n, n, sizeof *sorted, by_size);
    const float level = sorted[n / 2], reach = sorted[n + n / 2] * 1.25f; wide = fminf(wide, reach);
    for (int ring = 0; ring < 2; ring++) for (int i = 0; i < n; i++) {
        const NativeVertex from = m->vertices[rim[i]]; NativeVertex v = {0}; Pull p = {{0}}; float d[3], along = 0;
        add_pull(&p, c, &from, part, ring ? 0.5f : 1); if (ring) for (int b = 0; b < 256; b++) p.of[b] += 0.5f * all.of[b];
        if (!follow(&p, &v)) follow(&all, &v);
        const float low = fminf(high[i], level), in = (away[i] > reach ? reach / away[i] : 1) * (high[i] > level ? 0.97f : 1);
        for (int a = 0; a < 3; a++) d[a] = (from.pos[a] - middle[a] - high[i] * out[a]) * in + low * out[a];
        for (int a = 0; a < 3; a++) along += d[a] * out[a];
        float x = (d[0] * side[0] + d[1] * side[1] + d[2] * side[2]) / wide, y = (d[0] * up[0] + d[1] * up[1] + d[2] * up[2]) / wide, much = ring ? 0.55f : 1;
        for (int a = 0; a < 3; a++) { v.pos[a] = middle[a] + d[a] * much + (ring ? out[a] * (wide * 0.1f - along * 0.4f) : 0); v.normal[a] = out[a] + (d[a] - along * out[a]) / wide * (ring ? 0.4f : 0.8f); }
        l = sqrtf(v.normal[0] * v.normal[0] + v.normal[1] * v.normal[1] + v.normal[2] * v.normal[2]); for (int a = 0; a < 3; a++) v.normal[a] /= l;
        v.uv[0] = 0.5f + 0.45f * x * much; v.uv[1] = 0.5f + 0.45f * y * much; memset(v.color, 255, 4);
        (ring ? inner : outer)[i] = add_corner(m, &v);
    }
    NativeVertex v = {0}; follow(&all, &v); for (int a = 0; a < 3; a++) { v.pos[a] = middle[a] + out[a] * wide * 0.15f; v.normal[a] = out[a]; } v.uv[0] = v.uv[1] = 0.5f; memset(v.color, 255, 4);
    unsigned int top = add_corner(m, &v);
    for (int i = 0; i < n; i++) {
        int a = way > 0 ? i : (i + 1) % n, b = way > 0 ? (i + 1) % n : i;
        add_triangle(m, outer[a], outer[b], inner[b]); add_triangle(m, outer[a], inner[b], inner[a]); add_triangle(m, inner[a], inner[b], top);
    }
    free(outer); free(inner); free(high);
}

static int loop_from(Edge* cut, int n, int start, unsigned int* rim) {          /* the corners of one way round, or 0 when it leads nowhere */
    int count = 0, at = start;
    for (;;) {
        cut[at].used = 1; rim[count++] = cut[at].va;
        if (cut[at].b == cut[start].a) return count;
        int next = -1; for (int i = 0; i < n && next < 0; i++) if (!cut[i].used && cut[i].a == cut[at].b) next = i;
        if (next < 0) { rim[count++] = cut[at].vb; return -count; }
        at = next;
    }
}

/* wounds: for each number of a wound the place in the list of materials, or 0 */
void close_cuts(RpGeometry* g, NativeMesh* m, const RpHAnimHierarchy* bones, const int* wounds) {
    Cut c = {m, bones}; int* place = places_of(m); const int subs = m->sub_count, say = getenv("MKD_CUTS") != 0; unsigned int total = m->index_count;
    if (bones->numNodes > 256) { free(place); return; }
    Edge *cut = malloc((total + 1) * sizeof *cut), *rest = malloc((total + 1) * sizeof *rest); unsigned int* rim = malloc((total + 1) * sizeof *rim);
    for (int top = 0; top < PARTS - 1; top++) {
        int own = wounds[limb_meats_mat_id_tbl[top][0]], left = wounds[limb_meats_mat_id_tbl[top][1]], n = 0, others = 0;
        if (own == 0 || left == 0) continue;
        for (int s = 0; s < subs; s++) {
            int id = number(g->matList.materials[m->subs[s].material]), part = id / 10 - 1;
            if (part < 0 || part >= PARTS || wounds[id]) continue;
            int off = goes_with(part, top);
            for (unsigned int i = m->subs[s].first_index, end = i + m->subs[s].index_count; i + 2 < end; i += 3) for (int k = 0; k < 3; k++) {
                unsigned int a = m->indices[i + k], b = m->indices[i + (k + 1) % 3]; if (place[a] == place[b]) continue;
                if (off) cut[n++] = (Edge){place[a], place[b], a, b}; else rest[others++] = (Edge){place[a], place[b], a, b};
            }
        }
        qsort(rest, others, sizeof *rest, by_place);
        int kept = 0;           /* where one of these has a neighbour that stays */
        for (int i = 0; i < n; i++) if (edge_there(rest, others, cut[i].b, cut[i].a)) cut[kept++] = cut[i];
        unsigned int room = kept * 2 + 1;
        m->vertices = realloc(m->vertices, (m->vertex_count + 2 * (2 * room + 1)) * sizeof *m->vertices); m->indices = realloc(m->indices, (m->index_count + 2 * 9 * room) * sizeof *m->indices);
        m->subs = realloc(m->subs, (m->sub_count + 2) * sizeof *m->subs);
        struct { int from, n; float middle[3], out[3], wide; } loops[32]; int found = 0, filled = 0;
        for (int i = 0; i < kept && found < 32; i++) if (!cut[i].used) {
            unsigned int* r = rim + filled; int k = loop_from(cut, kept, i, r), open = k < 0; if (open) k = -k;
            float mid[3] = {0}, out[3] = {0}, round = 0, last = 0, wide = 0;
            for (int j = 0; j < k; j++) for (int a = 0; a < 3; a++) mid[a] += m->vertices[r[j]].pos[a] / k;
            for (int j = 0; j < k; j++) {
                const float *p = m->vertices[r[j]].pos, *q = m->vertices[r[(j + 1) % k]].pos; float u[3], w[3]; for (int a = 0; a < 3; a++) { u[a] = p[a] - mid[a]; w[a] = q[a] - mid[a]; }
                out[0] += (u[1] * w[2] - u[2] * w[1]) / 2; out[1] += (u[2] * w[0] - u[0] * w[2]) / 2; out[2] += (u[0] * w[1] - u[1] * w[0]) / 2;
                last = sqrtf((p[0] - q[0]) * (p[0] - q[0]) + (p[1] - q[1]) * (p[1] - q[1]) + (p[2] - q[2]) * (p[2] - q[2])); round += last; wide = fmaxf(wide, sqrtf(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]));
            }
            float area = sqrtf(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]); int good = k > 2 && area > 0.004f * round * round && !(open && last > 0.35f * round);      /* not the hem of a single cloth */
            if (say) printf("cut %d: %d corners%s, round %.3f, area %.4f%s\n", top, k, open ? ", open" : "", round, area, good ? "" : ", left alone");
            if (!good) continue;
            loops[found].from = filled; loops[found].n = k; loops[found].wide = wide; for (int a = 0; a < 3; a++) { loops[found].middle[a] = mid[a]; loops[found].out[a] = out[a] / area; }
            filled += k; found++;
        }
        for (int side = 0; side < 2 && found; side++) {     /* what stays looks along the edges as the lost part has them, and that part against them */
            NativeSubMesh* s = &m->subs[m->sub_count++]; *s = (NativeSubMesh){m->index_count, 0, side ? own : left};
            for (int i = 0; i < found; i++) { float out[3]; for (int a = 0; a < 3; a++) out[a] = side ? -loops[i].out[a] : loops[i].out[a]; close_one(&c, rim + loops[i].from, loops[i].n, side ? top : hangs_on[top], side ? -1 : 1, loops[i].middle, out, loops[i].wide); }
            s->index_count = m->index_count - s->first_index;
        }
    }
    if (say) printf("cuts closed: %d pieces from %d, %d corners, %u triangles more\n", m->sub_count, subs, m->vertex_count, (m->index_count - total) / 3);
    free(place); free(cut); free(rest); free(rim);
}
