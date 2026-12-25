/* Tufts of grass on the lawns and meadows of Konquest. Ours: on the discs the ground is a flat picture of grass.
   They grow only around the camera, always the same ones at the same place, where the ground's own picture is green, and take the
   colour it has there. They are drawn as scenery, so the hour, the lamps and the haze reach them as they reach the ground. */
#include "scene.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { ROOM = 2600, CORNERS = 8, GROUNDS = 768 };
#define CELL 0.62f      /* metres between two places where one may grow */
#define FAR 21.0f

int grass_ground(const char* picture) {
    static const char* const lawns[] = {"KON_Grass128", "KON_dirt_grass128", "KON_dirt_grass2", "KON_ed_dirtgrass_trans", "KON_lush", "KON_lush_trans", "KON_mud_grass"};
    for (size_t i = 0; i < sizeof lawns / sizeof *lawns; i++) if (!strcasecmp(picture, lawns[i])) return 1;
    return 0;
}

static struct { const SceneModel* model; float world[4][4]; } grounds[GROUNDS];
static int ground_count, lawns_near;
static NativeVertex vertices[ROOM * CORNERS];
static unsigned int indices[ROOM * 12];
static NativeSubMesh sub;
static NativeMesh mesh = {vertices, ROOM * CORNERS, indices, ROOM * 12, &sub, 1};
static SceneMaterial material;
static SceneModel tufts;
static unsigned char picture[64 * 64 * 4];

extern int native_tall_grass(void);
SceneModel* grass_model(void) { return native_tall_grass() && lawns_near && sub.index_count ? &tufts : 0; }

static float chance(unsigned a, unsigned b) { unsigned h = a * 73856093u ^ b * 19349663u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; return (h & 0xFFFF) / 65536.0f; }

/* Fifteen blades that bend, darker at the root */
static void start(void) {
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
        float up = (63.5f - y) / 64, best = 0, shade = 0;
        for (int b = 0; b < 15; b++) {
            float tall = 0.45f + 0.53f * chance(b, 3), root = 0.2f + 0.6f * (b + 0.5f) / 15, lean = (root - 0.5f) * 0.9f + 0.16f * (chance(b, 5) - 0.5f), p = up / tall;
            if (p >= 1) continue;
            float middle = root + lean * p * p * 0.75f, half = 0.021f * (1 - p * p) + 0.004f, in = (half - fabsf((x + 0.5f) / 64 - middle)) * 64 + 0.5f;
            in = in < 0 ? 0 : in > 1 ? 1 : in;
            if (in > best) { best = in; shade = 0.72f + 0.28f * chance(b, 7); }
        }
        unsigned char* p = &picture[(y * 64 + x) * 4];
        p[0] = p[1] = p[2] = (unsigned char)(255 * (shade > 0 ? shade : 0.85f)); p[3] = (unsigned char)(255 * best);
    }
    for (int i = 0; i < ROOM * 2; i++) { static const int q[6] = {0, 1, 2, 0, 2, 3}; for (int k = 0; k < 6; k++) indices[i * 6 + k] = i * 4 + q[k]; }
    tufts.mesh = &mesh; tufts.materials = &material; tufts.material_count = 1; tufts.scenery = 1; tufts.two_sided = 1; tufts.order = 0x11; tufts.cutoff = 0.3f;
    for (int i = 0; i < 4; i++) tufts.world[i][i] = 1;
}

void grass_begin(void) { ground_count = lawns_near = 0; }
void grass_add(const SceneModel* m, const float right[3], const float up[3], const float at[3], const float pos[3]) {
    if (ground_count == GROUNDS) return;
    grounds[ground_count].model = m; lawns_near += m->grass;
    float (*w)[4] = grounds[ground_count++].world; memcpy(w[0], right, 12); memcpy(w[1], up, 12); memcpy(w[2], at, 12); memcpy(w[3], pos, 12);
}

/* The ground's picture around there: is it green (1), or not (0), or not there at all (-1), and what colour? */
static int green(const SceneMaterial* m, float u, float v, float out[3]) {
    int x = (int)floorf((u - floorf(u)) * m->width), y = (int)floorf((v - floorf(v)) * m->height); float sum[3] = {0};
    if (!m->pixels) return -1;
    for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) {
        const unsigned char* p = m->pixels + (((y + j * 3 + m->height) % m->height) * m->width + (x + i * 3 + m->width) % m->width) * 4;
        if (p[3] < 100) return -1;
        for (int c = 0; c < 3; c++) sum[c] += p[c] / 25.0f / 255.0f;
    }
    memcpy(out, sum, 12);
    return sum[1] > sum[0] * 1.12f && sum[1] > sum[2];
}

static int grown;
static void grow(const float at[3], const float painted[3], const float color[3], unsigned x, unsigned z, float distance) {
    float near = (distance - 1.2f) / 1.5f, far = (FAR - distance) / (FAR * 0.35f), tall = (0.15f + 0.13f * chance(x, z + 5)) * fminf(1, fmaxf(0, near)) * fminf(1, fmaxf(0, far));
    if (tall < 0.02f || grown == ROOM) return;
    float turn = 3.1416f * chance(x + 9, z), wide = 0.17f + 0.08f * chance(x, z + 11), lean = 0.05f * (chance(x + 3, z) - 0.5f);
    for (int k = 0; k < 2; k++, turn += 1.5708f) for (int i = 0; i < 4; i++) {
        static const float corner[4][2] = {{-1, 0}, {1, 0}, {1, 1}, {-1, 1}};
        NativeVertex* v = &vertices[grown * CORNERS + k * 4 + i]; float side = corner[i][0] * wide, top = corner[i][1];
        v->pos[0] = at[0] + cosf(turn) * side + top * lean; v->pos[1] = at[1] - 0.015f + tall * top; v->pos[2] = at[2] + sinf(turn) * side + top * lean;
        for (int c = 0; c < 3; c++) v->normal[c] = color[c] * (top > 0 ? 1.5f : 0.95f);
        v->uv[0] = corner[i][0] > 0; v->uv[1] = 1 - corner[i][1] * 0.985f;
        for (int c = 0; c < 3; c++) v->color[c] = (unsigned char)painted[c];
        v->color[3] = 255;
    }
    grown++;
}

/* What wants to grow, one at most in each cell of each piece, before we know whether something lies on it */
enum { WIDE = 72 };
static struct Seed { float at[3], painted[3], color[3], distance; unsigned x, z; int next, covered, under; } seeds[ROOM];
static int seed_count, cells[WIDE][WIDE];       /* one more than the first of each cell */
#define CELL_OF(x, z) cells[(unsigned)(z) % WIDE][(unsigned)(x) % WIDE]

/* Every place inside the triangles of a piece: sown where its picture is green (sow), or covered by what is not */
static void cover(const SceneModel* m, const float w[4][4], const float eye[3], int sow) {
    if (m->mesh->size > 0) {       /* the renderer has measured it */
        float d = 0, reach = FAR + m->mesh->size * 1.5f;
        for (int c = 0; c < 3; c += 2) { float at = w[0][c] * m->mesh->middle[0] + w[1][c] * m->mesh->middle[1] + w[2][c] * m->mesh->middle[2] + w[3][c] - eye[c]; d += at * at; }
        if (d > reach * reach) return;
    }
    for (int s = 0; s < m->mesh->sub_count; s++) {
        const NativeSubMesh* part = &m->mesh->subs[s]; const SceneMaterial* a = &m->materials[part->material];
        if (a->hidden || (sow && !a->grass)) continue;
        for (unsigned t = 0; t + 2 < part->index_count; t += 3) {
            const NativeVertex* v[3]; float p[3][3], low[3] = {1e9f, 1e9f, 1e9f}, high[3] = {-1e9f, -1e9f, -1e9f};
            for (int i = 0; i < 3; i++) {
                v[i] = &m->mesh->vertices[m->mesh->indices[part->first_index + t + i]];
                for (int c = 0; c < 3; c++) { p[i][c] = w[0][c] * v[i]->pos[0] + w[1][c] * v[i]->pos[1] + w[2][c] * v[i]->pos[2] + w[3][c]; low[c] = fminf(low[c], p[i][c]); high[c] = fmaxf(high[c], p[i][c]); }
            }
            for (int c = 0; c < 3; c += 2) { low[c] = fmaxf(low[c], eye[c] - FAR); high[c] = fminf(high[c], eye[c] + FAR); }
            if (low[0] > high[0] || low[2] > high[2] || low[1] > eye[1] + 8) continue;
            float whole = (p[1][0] - p[0][0]) * (p[2][2] - p[0][2]) - (p[2][0] - p[0][0]) * (p[1][2] - p[0][2]);
            if (fabsf(whole) < 1e-5f) continue;
            for (int z = (int)floorf(low[2] / CELL); z <= (int)floorf(high[2] / CELL); z++) for (int x = (int)floorf(low[0] / CELL); x <= (int)floorf(high[0] / CELL); x++) {
                unsigned X = (unsigned)(x + 7200), Z = (unsigned)(z + 7200);
                if (sow) {
                    float patch = 0.5f + 0.5f * sinf(x * 0.23f + 1.7f * sinf(z * 0.11f)) * sinf(z * 0.19f + 1.3f * sinf(x * 0.13f));      /* thicker here, thinner there */
                    if (seed_count == ROOM || chance(X + 77, Z) > 0.25f + 0.6f * patch) continue;
                } else if (!CELL_OF(X, Z)) continue;
                float px = (x + chance(X, Z)) * CELL, pz = (z + chance(X, Z + 31)) * CELL;
                float b = ((px - p[0][0]) * (p[2][2] - p[0][2]) - (p[2][0] - p[0][0]) * (pz - p[0][2])) / whole, c = ((p[1][0] - p[0][0]) * (pz - p[0][2]) - (px - p[0][0]) * (p[1][2] - p[0][2])) / whole, k[3] = {1 - b - c, b, c};
                if (b < 0 || c < 0 || k[0] < 0) continue;
                float y = k[0] * p[0][1] + k[1] * p[1][1] + k[2] * p[2][1], d = hypotf(px - eye[0], pz - eye[2]), uv[2] = {0}, color[3];
                if (d > FAR) continue;
                for (int i = 0; i < 3; i++) for (int j = 0; j < 2; j++) uv[j] += k[i] * v[i]->uv[j];
                if (!sow) {
                    int is = -1;
                    for (int i = CELL_OF(X, Z); i; i = seeds[i - 1].next) {
                        if (y > seeds[i - 1].at[1] + 0.8f && y < seeds[i - 1].at[1] + 12) seeds[i - 1].under = 1;       /* a roof, a porch, a crown */
                        if (seeds[i - 1].covered || y < seeds[i - 1].at[1] - 0.12f || y > seeds[i - 1].at[1] + 0.8f) continue;
                        if (is < 0) is = a->grass ? green(a, uv[0], uv[1], color) == 0 : 1;
                        seeds[i - 1].covered = is;
                    }
                    continue;
                }
                if (green(a, uv[0], uv[1], color) <= 0) continue;
                struct Seed* n = &seeds[seed_count]; memset(n, 0, sizeof *n);
                n->at[0] = px; n->at[1] = y; n->at[2] = pz; n->distance = d; n->x = X; n->z = Z; memcpy(n->color, color, 12);
                for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) n->painted[j] += k[i] * v[i]->color[j];
                n->next = CELL_OF(X, Z); CELL_OF(X, Z) = ++seed_count;
                memcpy(material.color, a->color, sizeof material.color); memcpy(material.ambient, a->ambient, sizeof material.ambient); material.full_at_255 = a->full_at_255; material.unlit = a->unlit;
            }
        }
    }
}

/* The ground under a foot, which is moved down to it: 0 none, 1 hard, 2 takes a print, 3 grown over. Its slope and colour, and is there a roof over it? steps.c */
int grass_ground_at(float at[3], float up[3], float color[3], int* under) {
    int is = 0; float best = -1e9f, foot = at[1]; *under = 0;
    for (int i = 0; i < ground_count; i++) {
        const SceneModel* m = grounds[i].model; const float (*w)[4] = (const float (*)[4])grounds[i].world;
        if (m->mesh->size > 0) {
            float d = 0, reach = m->mesh->size * 1.5f;
            for (int c = 0; c < 3; c += 2) { float is_at = w[0][c] * m->mesh->middle[0] + w[1][c] * m->mesh->middle[1] + w[2][c] * m->mesh->middle[2] + w[3][c] - at[c]; d += is_at * is_at; }
            if (d > reach * reach) continue;
        }
        for (int s = 0; s < m->mesh->sub_count; s++) {
            const NativeSubMesh* part = &m->mesh->subs[s]; const SceneMaterial* a = &m->materials[part->material];
            if (!a->hidden) for (unsigned t = 0; t + 2 < part->index_count; t += 3) {
                const NativeVertex* v[3]; float p[3][3];
                for (int k = 0; k < 3; k++) { v[k] = &m->mesh->vertices[m->mesh->indices[part->first_index + t + k]]; for (int c = 0; c < 3; c++) p[k][c] = w[0][c] * v[k]->pos[0] + w[1][c] * v[k]->pos[1] + w[2][c] * v[k]->pos[2] + w[3][c]; }
                float whole = (p[1][0] - p[0][0]) * (p[2][2] - p[0][2]) - (p[2][0] - p[0][0]) * (p[1][2] - p[0][2]);
                if (fabsf(whole) < 1e-5f) continue;
                float b = ((at[0] - p[0][0]) * (p[2][2] - p[0][2]) - (p[2][0] - p[0][0]) * (at[2] - p[0][2])) / whole, c = ((p[1][0] - p[0][0]) * (at[2] - p[0][2]) - (at[0] - p[0][0]) * (p[1][2] - p[0][2])) / whole, k[3] = {1 - b - c, b, c};
                if (b < 0 || c < 0 || k[0] < 0) continue;
                float y = k[0] * p[0][1] + k[1] * p[1][1] + k[2] * p[2][1], uv[2] = {0}, shade[3] = {0.5f, 0.5f, 0.5f};
                if (y > foot + 1.6f && y < foot + 14) *under = 1;
                if (y > foot + 0.25f || y < foot - 0.45f || y < best) continue;
                for (int i = 0; i < 3; i++) for (int j = 0; j < 2; j++) uv[j] += k[i] * v[i]->uv[j];
                int grown_over = green(a, uv[0], uv[1], shade);
                if (grown_over < 0 && a->pixels) continue;      /* a hole in the picture */
                float x1 = p[1][0] - p[0][0], y1 = p[1][1] - p[0][1], z1 = p[1][2] - p[0][2], x2 = p[2][0] - p[0][0], y2 = p[2][1] - p[0][1], z2 = p[2][2] - p[0][2], n[3] = {y1 * z2 - z1 * y2, z1 * x2 - x1 * z2, x1 * y2 - y1 * x2};
                float l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) * (n[1] < 0 ? -1 : 1);
                for (int j = 0; j < 3; j++) up[j] = n[j] / l;
                best = y; is = grown_over == 1 ? 3 : a->soft ? 2 : 1; memcpy(color, shade, 12);
            }
        }
    }
    if (is) at[1] = best;
    return is;
}

/* Up to so many places near one under the open sky where grass grows, so far apart from each other: birds.c (0: not only under the sky) */
int grass_places(float (*out)[3], int most, float x, float z, float reach, float apart) {
    int n = 0;
    for (int i = 0; lawns_near && i < seed_count && n < most; i++) {
        int near = 0;
        if (seeds[i].covered || (seeds[i].under && apart > 0) || hypotf(seeds[i].at[0] - x, seeds[i].at[2] - z) > reach) continue;
        for (int k = 0; k < n; k++) near |= hypotf(seeds[i].at[0] - out[k][0], seeds[i].at[2] - out[k][2]) < apart;
        if (!near) memcpy(out[n++], seeds[i].at, 12);
    }
    return n;
}

/* After all pieces of the ground are known: new ones when the camera has moved, or other pieces have come. */
void grass_end(const float eye[3]) {
    extern unsigned long long SDL_GetTicksNS(void);
    static float from[3]; static unsigned long long was; static int count_was;
    unsigned long long is = 0;
    if (!lawns_near) return;
    if (!tufts.mesh) start();
    for (int i = 0; i < ground_count; i++) if (grounds[i].model->grass) is = is * 31 + (unsigned long long)(size_t)grounds[i].model->mesh;
    if (is == was && lawns_near == count_was && hypotf(eye[0] - from[0], eye[2] - from[2]) < 0.6f) return;
    was = is; count_was = lawns_near; memcpy(from, eye, 12);
    unsigned long long began = SDL_GetTicksNS();
    grown = seed_count = 0; memset(cells, 0, sizeof cells); memset(&material, 0, sizeof material);
    material.pixels = picture; material.width = material.height = 64; material.sampling = 0x3300; material.upright = 1;
    for (int i = 0; i < 4; i++) material.color[i] = material.ambient[i] = 1;
    for (int i = 0; i < ground_count; i++) if (grounds[i].model->grass) cover(grounds[i].model, grounds[i].world, eye, 1);
    for (int i = 0; i < ground_count && seed_count; i++) cover(grounds[i].model, grounds[i].world, eye, 0);
    for (int i = 0; i < seed_count; i++) if (!seeds[i].covered) grow(seeds[i].at, seeds[i].painted, seeds[i].color, seeds[i].x, seeds[i].z, seeds[i].distance);
    sub.index_count = grown * 12; mesh.moved = 1; mesh.size = 0;
    if (getenv("MKD_AIR_SAY")) printf("grass: %d tufts of %d on %d pieces, %.2f ms\n", grown, seed_count, ground_count, (SDL_GetTicksNS() - began) / 1e6);
}
