/* Flesh where a limb of a body from Deadly Alliance came off. Nobody is torn apart in that game, so its bodies are cut into parts by tools/deadly_outfits.py, triangle by triangle,
   and one could look into them along the edge. Here the edge of each cut is followed round and closed with flesh, on the part that flies off and on the one it leaves.
   Where the triangles lie across the cut, as on Sub-Zero's thighs, its edge was a row of long points. Those are first cut off straight and given to the other part. */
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

/* ---- making the edge even ---- */
typedef struct Piece { unsigned int v[3]; int sub, done; } Piece;            /* a triangle */
typedef struct Work { NativeMesh* mesh; const RpGeometry* g; const RpHAnimHierarchy* bones; Piece* list; int count, room; unsigned int space; } Work;
static int part_of(const Work* w, int sub) { return number(w->g->matList.materials[w->mesh->subs[sub].material]) / 10 - 1; }

static unsigned int keep_corner(Work* w, const NativeVertex* v) {
    if (w->mesh->vertex_count == w->space) w->mesh->vertices = realloc(w->mesh->vertices, (w->space = w->space * 5 / 4 + 64) * sizeof *w->mesh->vertices);
    return add_corner(w->mesh, v);
}
static void keep_piece(Work* w, unsigned int a, unsigned int b, unsigned int c, int sub) {
    if (w->count == w->room) w->list = realloc(w->list, (w->room = w->room * 5 / 4 + 64) * sizeof *w->list);
    w->list[w->count++] = (Piece){{a, b, c}, sub, 1};
}
/* The same cloth or skin on the other part, or -1 */
static int same_on(const Work* w, int sub, int part, int subs) {
    const RpMaterial* m = w->g->matList.materials[w->mesh->subs[sub].material];
    for (int i = 0; i < subs; i++) {
        const RpMaterial* o = w->g->matList.materials[w->mesh->subs[i].material];
        if (part_of(w, i) == part && m->texture && o->texture && (m->texture == o->texture || !strcmp(m->texture->name, o->texture->name))) return i;
    }
    return -1;
}
static int can_move(const Work* w, const NativeVertex* v, int part) { for (int k = 0; k < 3; k++) if (v->weight[k] > 0 && own_copy(w->bones, v->bone[k], part) < 0) return 0; return 1; }
static NativeVertex moved(const Work* w, const NativeVertex* v, int part) { NativeVertex o = *v; for (int k = 0; k < 3; k++) o.bone[k] = v->weight[k] > 0 ? own_copy(w->bones, v->bone[k], part) : 0; return o; }
static NativeVertex between(const Work* w, const NativeVertex* a, const NativeVertex* b, float t, int part) {
    NativeVertex o = *a; float l = 0;
    for (int k = 0; k < 3; k++) { o.pos[k] = a->pos[k] + (b->pos[k] - a->pos[k]) * t; o.normal[k] = a->normal[k] + (b->normal[k] - a->normal[k]) * t; l += o.normal[k] * o.normal[k]; }
    if (l > 0) for (int k = 0; k < 3; k++) o.normal[k] /= sqrtf(l);
    for (int k = 0; k < 2; k++) { o.uv[k] = a->uv[k] + (b->uv[k] - a->uv[k]) * t; o.uv2[k] = a->uv2[k] + (b->uv2[k] - a->uv2[k]) * t; }
    for (int k = 0; k < 4; k++) o.color[k] = (unsigned char)(a->color[k] + (b->color[k] - a->color[k]) * t + 0.5f);
    /* By the bones' own numbers, so that it comes out the same whichever parts the triangles on both sides of it are in. */
    int id[6], n = 0; float much[6], whole = 0;
    for (int k = 0; k < 6; k++) {
        const NativeVertex* v = k < 3 ? a : b; const float add = v->weight[k % 3] * (k < 3 ? 1 - t : t); if (add <= 0) continue;
        const int is = w->bones->pNodeInfo[v->bone[k % 3]].nodeID & 0x7FFF; int i = 0; while (i < n && id[i] != is) i++;
        if (i == n) { id[n] = is; much[n++] = 0; } much[i] += add;
    }
    for (int i = 0; i < n; i++) for (int k = i + 1; k < n; k++) if (much[k] > much[i] + 1e-5f || (fabsf(much[k] - much[i]) <= 1e-5f && id[k] < id[i])) { const float f = much[i]; const int d = id[i]; much[i] = much[k]; id[i] = id[k]; much[k] = f; id[k] = d; }
    if (n > 3) n = 3; for (int i = 0; i < n; i++) whole += much[i];
    for (int k = 0; k < 3; k++) {
        o.weight[k] = k < n ? much[k] / whole : 0; o.bone[k] = 0;
        if (k < n) for (int i = 0; i < w->bones->numNodes; i++) if ((w->bones->pNodeInfo[i].nodeID & 0x7FFF) == id[k] && w->bones->pNodeInfo[i].nodeID >> 16 == part) { o.bone[k] = i; break; }
    }
    return o;
}

/* One way round one cut. What of each side lies beyond the plane through the middle of the edge goes to the other side. */
static void even_out(Work* w, const int* place, unsigned int corners, int top, const unsigned int* rim, int n, int subs, int say) {
    const NativeVertex* at = w->mesh->vertices; float mid[3] = {0}, out[3] = {0}, round = 0, low = 0, high = 0, far2 = 0; int split = 0, left = 0;
    for (int j = 0; j < n; j++) {
        const float *p = at[rim[j]].pos, *q = at[rim[(j + 1) % n]].pos; float l = 0;
        for (int a = 0; a < 3; a++) l += (p[a] - q[a]) * (p[a] - q[a]);
        l = sqrtf(l); round += l; for (int a = 0; a < 3; a++) mid[a] += (p[a] + q[a]) / 2 * l;
    }
    for (int a = 0; a < 3; a++) mid[a] /= round;
    for (int j = 0; j < n; j++) {
        const float *p = at[rim[j]].pos, *q = at[rim[(j + 1) % n]].pos; float u[3], v[3]; for (int a = 0; a < 3; a++) { u[a] = p[a] - mid[a]; v[a] = q[a] - mid[a]; }
        for (int a = 0; a < 3; a++) out[a] += u[(a + 1) % 3] * v[(a + 2) % 3] - u[(a + 2) % 3] * v[(a + 1) % 3];
    }
    float l = sqrtf(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]); if (l == 0) return; for (int a = 0; a < 3; a++) out[a] /= l;
    float* h = malloc(corners * sizeof *h); unsigned char* reached = calloc(corners, 1);
    for (unsigned int i = 0; i < corners; i++) { h[i] = 0; for (int a = 0; a < 3; a++) h[i] += (at[i].pos[a] - mid[a]) * out[a]; if (fabsf(h[i]) < 0.004f) h[i] = 0; }
    for (int j = 0; j < n; j++) {
        float d = 0; for (int a = 0; a < 3; a++) d += (at[rim[j]].pos[a] - mid[a]) * (at[rim[j]].pos[a] - mid[a]);
        low = fminf(low, h[place[rim[j]]]); high = fmaxf(high, h[place[rim[j]]]); far2 = fmaxf(far2, d); reached[place[rim[j]]] = 3;
    }
    const int before = w->count;
    for (int i = 0; i < before; i++) w->list[i].done = 0;
    for (int again = 1; again;) {
        again = 0;
        for (int i = 0; i < before; i++) {
            Piece* t = &w->list[i]; if (t->done || t->sub < 0 || t->sub >= subs || t->v[0] >= corners || t->v[1] >= corners || t->v[2] >= corners) continue;
            const int part = part_of(w, t->sub), off = goes_with(part, top), side = off ? 1 : 2; float s[3]; int touches = 0, inside = 1;
            for (int k = 0; k < 3; k++) {       /* s: how far beyond */
                const int v = place[t->v[k]]; s[k] = off ? -h[v] : h[v]; if (s[k] <= 0) continue;
                float d = 0; for (int a = 0; a < 3; a++) d += (at[v].pos[a] - mid[a]) * (at[v].pos[a] - mid[a]);
                if (reached[v] & side) touches = 1;
                if (s[k] > (off ? -low : high) + 0.004f || d > far2 * 1.1f) inside = 0;
            }
            if (!touches || !inside) continue;
            t->done = 1; again = 1; for (int k = 0; k < 3; k++) if (s[k] > 0) reached[place[t->v[k]]] |= side;
            t->done = 2;
        }
    }
    int seams = 0; Edge* seam = malloc((before * 3 + 1) * sizeof *seam);
    for (int i = 0; i < before; i++) if (w->list[i].done == 2) {
        const Piece t = w->list[i]; const int part = part_of(w, t.sub), off = goes_with(part, top); int to = off ? hangs_on[top] : top, sub = same_on(w, t.sub, to, subs); NativeVertex c[3]; float s[3]; int good = sub >= 0;
        for (int k = 0; k < 3; k++) { c[k] = w->mesh->vertices[t.v[k]]; s[k] = h[place[t.v[k]]] * (off ? -1 : 1); good = good && can_move(w, &c[k], to); }
        if (!good) { if (say) printf("  left: part %d to %d, %s\n", part, to, sub < 0 ? "no such picture there" : "a bone is missing there"); left++; to = part; sub = t.sub; }      /* cut as well, so that no gap opens beside it */
        unsigned int stays[4], goes[4]; int ns = 0, ng = 0;
        for (int k = 0; k < 3; k++) {
            const int o = (k + 1) % 3;
            if (s[k] <= 0) stays[ns++] = t.v[k];
            if (s[k] >= 0) { NativeVertex v = moved(w, &c[k], to); goes[ng++] = keep_corner(w, &v); }
            if (s[k] * s[o] < 0) {              /* the same from both triangles that share this side */
                const int first = place[t.v[k]] < place[t.v[o]] ? k : o, last = first == k ? o : k; const float m = s[first] / (s[first] - s[last]);
                seam[seams++] = (Edge){place[t.v[first]], place[t.v[last]]};
                NativeVertex v = between(w, &c[first], &c[last], m, part); stays[ns++] = keep_corner(w, &v); v = between(w, &c[first], &c[last], m, to); goes[ng++] = keep_corner(w, &v);
            }
        }
        for (int k = 2; k < ng; k++) keep_piece(w, goes[0], goes[k - 1], goes[k], sub);
        for (int k = 2; k < ns; k++) keep_piece(w, stays[0], stays[k - 1], stays[k], t.sub);
        w->list[i].sub = -1; split++;
    }
    /* Neighbours that were not cut get the new points along their sides too, or hairlines open there when the body bends. */
    qsort(seam, seams, sizeof *seam, by_place); int mended = 0;
    for (int i = 0; i < before; i++) {
        const Piece t = w->list[i]; if (t.sub < 0 || t.sub >= subs || t.v[0] >= corners || t.v[1] >= corners || t.v[2] >= corners) continue;
        unsigned int round_it[6]; int count = 0, from = -1; const int part = part_of(w, t.sub);
        for (int k = 0; k < 3; k++) {
            const int a = place[t.v[k]], b = place[t.v[(k + 1) % 3]], turned = a > b; round_it[count++] = t.v[k];
            if (edge_there(seam, seams, turned ? b : a, turned ? a : b) == 0) continue;
            const unsigned int one = t.v[turned ? (k + 1) % 3 : k], two = t.v[turned ? k : (k + 1) % 3]; const NativeVertex p = w->mesh->vertices[one], q = w->mesh->vertices[two];
            NativeVertex v = between(w, &p, &q, h[place[one]] / (h[place[one]] - h[place[two]]), part); from = count; round_it[count++] = keep_corner(w, &v);
        }
        if (from < 0) continue;
        for (int k = 2; k < count; k++) keep_piece(w, round_it[from], round_it[(from + k - 1) % count], round_it[(from + k) % count], t.sub);
        w->list[i].sub = -1; mended++;
    }
    free(seam);
    if (say) printf("even %d: %d corners from %.3f to %.3f, %d triangles cut, %d left, %d beside them\n", top, n, low, high, split, left, mended);
    free(h); free(reached);
}

/* The edges where what hangs on this part meets the rest */
static int edges_of(const Work* w, const int* place, int top, int subs, Edge* cut, Edge* rest) {
    int n = 0, others = 0, kept = 0;
    for (int i = 0; i < w->count; i++) {
        const Piece* t = &w->list[i]; if (t->sub < 0 || t->sub >= subs) continue;
        const int part = part_of(w, t->sub); if (part < 0 || part >= PARTS) continue;
        const int off = goes_with(part, top);
        for (int k = 0; k < 3; k++) {
            const unsigned int a = t->v[k], b = t->v[(k + 1) % 3]; if (place[a] == place[b]) continue;
            if (off) cut[n++] = (Edge){place[a], place[b], a, b}; else rest[others++] = (Edge){place[a], place[b], a, b};
        }
    }
    qsort(rest, others, sizeof *rest, by_place);
    for (int i = 0; i < n; i++) if (edge_there(rest, others, cut[i].b, cut[i].a)) cut[kept++] = cut[i];
    return kept;
}

static void even_cuts(const RpGeometry* g, NativeMesh* m, const RpHAnimHierarchy* bones, int subs, int say) {
    Work w = {m, g, bones, malloc((m->index_count / 3 + 1) * sizeof(Piece)), 0, (int)(m->index_count / 3 + 1), m->vertex_count};
    for (int s = 0; s < m->sub_count; s++) for (unsigned int i = 0; i + 2 < m->subs[s].index_count; i += 3) { const unsigned int* t = &m->indices[m->subs[s].first_index + i]; keep_piece(&w, t[0], t[1], t[2], s); }
    for (int top = 1; top < PELVIS; top++) {           /* not the head, as the face moves by its own corners, and not the waist, where belts lie over the clothes in an order of their own */
        int* place = places_of(m); const unsigned int corners = m->vertex_count; const size_t room = (size_t)w.count * 3 + 1;
        Edge *cut = malloc(room * sizeof *cut), *rest = malloc(room * sizeof *rest); unsigned int* rim = malloc(room * sizeof *rim);
        int kept = edges_of(&w, place, top, subs, cut, rest);
        for (int i = 0; i < kept; i++) if (!cut[i].used) {
            const int k = loop_from(cut, kept, i, rim); if (k < 6) continue;         /* only whole ways round */
            float area[3] = {0}, round = 0; const float* o = m->vertices[rim[0]].pos;
            for (int j = 0; j < k; j++) {
                const float *p = m->vertices[rim[j]].pos, *q = m->vertices[rim[(j + 1) % k]].pos; float l = 0;
                for (int a = 0; a < 3; a++) { l += (p[a] - q[a]) * (p[a] - q[a]); area[a] += ((p[(a + 1) % 3] - o[(a + 1) % 3]) * (q[(a + 2) % 3] - o[(a + 2) % 3]) - (p[(a + 2) % 3] - o[(a + 2) % 3]) * (q[(a + 1) % 3] - o[(a + 1) % 3])) / 2; }
                round += sqrtf(l);
            }
            if (sqrtf(area[0] * area[0] + area[1] * area[1] + area[2] * area[2]) > 0.004f * round * round) even_out(&w, place, corners, top, rim, k, subs, say);
        }
        free(place); free(cut); free(rest); free(rim);
    }
    unsigned int total = 0; for (int i = 0; i < w.count; i++) total += w.list[i].sub >= 0;
    m->indices = realloc(m->indices, (total * 3 + 1) * sizeof *m->indices); m->index_count = 0;
    for (int s = 0; s < m->sub_count; s++) {
        m->subs[s].first_index = m->index_count;
        for (int i = 0; i < w.count; i++) if (w.list[i].sub == s) add_triangle(m, w.list[i].v[0], w.list[i].v[1], w.list[i].v[2]);
        m->subs[s].index_count = m->index_count - m->subs[s].first_index;
    }
    free(w.list);
}

/* wounds: for each number of a wound the place in the list of materials, or 0 */
void close_cuts(RpGeometry* g, NativeMesh* m, const RpHAnimHierarchy* bones, const int* wounds) {
    const int subs = m->sub_count, say = getenv("MKD_CUTS") != 0;
    if (bones->numNodes > 256) return;
    if (!getenv("MKD_JAGGED")) even_cuts(g, m, bones, m->wounds, say);
    Cut c = {m, bones}; int* place = places_of(m); unsigned int total = m->index_count;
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
