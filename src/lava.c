/* Where lava is in a realm of Konquest, as a map from above: how much of its glow reaches a place, and how high its surface lies there. Made once,
   when the realm's ground is there. shaders.glsl lights rocks and walls with it (lava_light) and lets the air over it shimmer (haze_fragment). */
#include "scene.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { WIDE = 512, PIECES = 2048 };
#define SPAN 500.0f         /* metres from one side of the map to the other, the realm's middle in its middle */
#define DOT (SPAN / WIDE)

int lava_picture(const char* name) { return !strcasecmp(name, "NR_LAVA_01") || !strcasecmp(name, "O_Lava"); }

static struct { const SceneModel* model; float world[4][4]; } pieces[PIECES];
static int piece_count, flows, flows_were = -1, version;
static unsigned long long are, were;
static float heat[WIDE * WIDE], level[WIDE * WIDE], other[WIDE * WIDE];
static unsigned char map[WIDE * WIDE * 4];

void lava_begin(void) { piece_count = flows = 0; are = 0; }
/* The realm's own pieces, those too far to be seen as well */
void lava_piece(const SceneModel* m, const float right[3], const float up[3], const float at[3], const float pos[3]) {
    if (piece_count == PIECES) return;
    pieces[piece_count].model = m; if (m->lava) { flows++; are = are * 31 + (unsigned long long)(size_t)m->mesh; }
    float (*w)[4] = pieces[piece_count++].world; memcpy(w[0], right, 12); memcpy(w[1], up, 12); memcpy(w[2], at, 12); memcpy(w[3], pos, 12);
}

static int dot_of(float x, float z) { int i = (int)floorf(x / DOT + WIDE / 2), j = (int)floorf(z / DOT + WIDE / 2); return i < 0 || j < 0 || i >= WIDE || j >= WIDE ? -1 : j * WIDE + i; }
/* Lava fills its dots; then what lies over it as ground takes them away again. */
static void mark(const SceneModel* m, const float w[4][4], int lava) {
    for (int s = 0; s < m->mesh->sub_count; s++) {
        const NativeSubMesh* part = &m->mesh->subs[s]; const SceneMaterial* a = &m->materials[part->material];
        if (a->lava != lava || a->hidden || a->blended) continue;
        for (unsigned t = 0; t + 2 < part->index_count; t += 3) {
            float p[3][3], low = 1e9f, high = -1e9f, longest = 0;
            for (int i = 0; i < 3; i++) { const float* v = m->mesh->vertices[m->mesh->indices[part->first_index + t + i]].pos;
                for (int c = 0; c < 3; c++) p[i][c] = w[0][c] * v[0] + w[1][c] * v[1] + w[2][c] * v[2] + w[3][c];
                low = fminf(low, p[i][1]); high = fmaxf(high, p[i][1]); }
            if (!lava && (high < -0.6f || low > 0.6f || high - low > 1.5f)) continue;
            for (int i = 0; i < 3; i++) { float x = p[i][0] - p[(i + 1) % 3][0], y = p[i][1] - p[(i + 1) % 3][1], z = p[i][2] - p[(i + 1) % 3][2]; longest = fmaxf(longest, sqrtf(x * x + y * y + z * z)); }
            int n = (int)(longest / (DOT * 0.6f)) + 1; if (n > 400) n = 400;
            for (int i = 0; i <= n; i++) for (int j = 0; i + j <= n; j++) {
                float b = (i + 0.0f) / n, c = (j + 0.0f) / n, d = 1 - b - c; int to = dot_of(p[0][0] * d + p[1][0] * b + p[2][0] * c, p[0][2] * d + p[1][2] * b + p[2][2] * c);
                if (to < 0) continue;
                float y = p[0][1] * d + p[1][1] * b + p[2][1] * c;
                if (lava) { if (heat[to] == 0 || y > level[to]) level[to] = y; heat[to] = 1; } else if (heat[to] > 0 && y > level[to] + 0.2f && y < level[to] + 3) heat[to] = 0;
            }
        }
    }
}
static void spread(float* v, int reach) {
    static float line[WIDE];
    for (int round = 0; round < 2; round++) for (int way = 0; way < 2; way++) for (int j = 0; j < WIDE; j++) {
        int step = way ? WIDE : 1, from = way ? j : j * WIDE; float sum = 0;
        for (int i = 0; i < WIDE; i++) line[i] = v[from + i * step];
        for (int i = -reach; i < WIDE; i++) { if (i + reach < WIDE) sum += line[i + reach]; if (i - reach - 1 >= 0) sum -= line[i - reach - 1]; if (i >= 0) v[from + i * step] = fmaxf(0, sum) / (2 * reach + 1); }
    }
}

void lava_end(SceneLights* s) {
    extern int native_lava_glow(void), exec_tick_ctr;
    s->lava = 0; s->lava_map = map; s->lava_version = version; s->lava_clock = exec_tick_ctr % 216000 / 60.0f;
    if (!flows) { flows_were = -1; return; }
    if (flows != flows_were || are != were) {
        extern unsigned long long SDL_GetTicksNS(void); unsigned long long began = SDL_GetTicksNS();
        flows_were = flows; were = are;
        memset(heat, 0, sizeof heat); memset(level, 0, sizeof level);
        for (int i = 0; i < piece_count; i++) if (pieces[i].model->lava) mark(pieces[i].model, pieces[i].world, 1);
        for (int i = 0; i < piece_count; i++) mark(pieces[i].model, pieces[i].world, 0);
        for (int i = 0; i < WIDE * WIDE; i++) { other[i] = heat[i]; level[i] = (level[i] + 56) * heat[i]; }
        spread(heat, 2); spread(other, 5); spread(level, 5);
        for (int i = 0; i < WIDE * WIDE; i++) {
            float all = other[i] > 1e-4f ? level[i] / other[i] : 55, h = 0.45f * heat[i] + 0.55f * other[i];
            map[i * 4] = (unsigned char)(255 * fminf(1, h)); map[i * 4 + 1] = (unsigned char)fminf(255, fmaxf(0, all * 4)); map[i * 4 + 2] = 0; map[i * 4 + 3] = 255;
        }
        s->lava_version = ++version;
        if (getenv("MKD_AIR_SAY")) printf("lava: %d flows among %d pieces, %.1f ms\n", flows, piece_count, (SDL_GetTicksNS() - began) / 1e6);
        if (getenv("MKD_LAVA_MAP")) { FILE* f = fopen(getenv("MKD_LAVA_MAP"), "wb"); if (f) { fwrite(map, 4, WIDE * WIDE, f); fclose(f); } }
    }
    if (native_lava_glow()) for (float z = -48; z <= 48; z += 8) for (float x = -48; x <= 48; x += 8) { int at = dot_of(s->eye_from[0] + x, s->eye_from[2] + z); if (at >= 0 && map[at * 4] > 4) { s->lava = 1; return; } }
}

/* How much of it reaches somebody, and from where */
float lava_near(const float at[3], float from[3]) {
    int i = dot_of(at[0], at[2]); if (i < 0) return 0;
    float h = map[i * 4] / 255.0f, y = map[i * 4 + 1] / 4.0f - 56, x = 0, z = 0;
    if (h < 0.02f || at[1] < y - 1 || at[1] > y + 6) return 0;
    for (int k = 0; k < 8; k++) { float a = k * 0.785398f; int j = dot_of(at[0] + 2.5f * cosf(a), at[2] + 2.5f * sinf(a)); if (j >= 0) { x += cosf(a) * map[j * 4]; z += sinf(a) * map[j * 4]; } }
    float l = sqrtf(x * x + z * z) + 1e-3f;
    from[0] = at[0] + x / l * 2; from[1] = y + 0.3f; from[2] = at[2] + z / l * 2;
    return h;
}
