/* What Shujinko's feet do to the ground of Konquest: faint prints in earth, sand and mud, a little dust as he walks where it is dry, and small
   splashes where the rain has made it wet. Ours, and kept faint. The sounds of his steps and the puffs under a running foot are the original's; on wet
   ground the puff makes way for the splash. Nothing here can be felt by the game. */
#include "game/game_info.h"
#include "game/konquest_pdata.h"
#include "runtime/mk_obj.h"
#include "runtime/outlive.h"
#include "scene.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

extern MkObj* konquest_hero(void);
extern int native_steps(void);
extern float ground_wet(void);

int step_ground(const char* picture) {      /* what takes a print; where such a picture is green there is grass, and no print */
    static const char* const soft[] = {"KON_combedsand", "KON_Dirt128", "KON_dirt_grass128", "KON_dirt_grass2", "KON_mulch", "KON_forestfloor", "KON_forestfloor_trans", "KON_mud", "KON_mud_grass", "KON_sand", "KON_dirtpatch",
        "CRACKED_EARTH_01", "TRANSITION_01", "kc_mud1", "GRAVE_SAND", "CR_SAND", "O_Dirt", "ord_villagemuck", "ord_grasstransition",
        "KON_ed_dirtgrass_trans", "KON_ed_path", "KON_ed_path_trans", "KON_ed_dirtmound", "KON_ed_forestfloor", "KON_ed_forestfloor_trans"};
    for (size_t i = 0; i < sizeof soft / sizeof *soft; i++) if (!strcasecmp(picture, soft[i])) return 1;
    return 0;
}

enum { PRINTS = 40, TALL = 64, WIDE = 32 };
#define LASTS 24.0f
typedef struct Print { int fresh, grown, soft, wet, ran, left; float at[3], up[3], way[3], color[3], age; unsigned who; } Print;      /* fresh: not looked up yet */
static OUTLIVES Print prints[PRINTS];       /* age: seconds, or below 0 for none */
static OUTLIVES int next_print, begun, realm;
static OUTLIVES float before[3], way[3];
static OUTLIVES unsigned count;

static float chance(unsigned a, unsigned b) { unsigned h = a * 73856093u ^ b * 19349663u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; return (h & 0xFFFF) / 65536.0f; }
static float smooth(float from, float to, float v) { v = (v - from) / (to - from); v = v < 0 ? 0 : v > 1 ? 1 : v; return v * v * (3 - 2 * v); }
static void forget(void) { for (int i = 0; i < PRINTS; i++) prints[i].age = -1, prints[i].fresh = 0; begun = 1; }

/* A foot comes down there (konquest.c). 1: a splash, so no puff of dust */
int native_foot_down(int ran, const float foot[3]) {
    if (!native_steps() || !konquest_hero()) return 0;
    if (!begun) forget();
    Print* p = &prints[next_print]; next_print = (next_print + 1) % PRINTS;
    memset(p, 0, sizeof *p); p->fresh = 1; p->ran = ran; p->who = ++count; memcpy(p->at, foot, 12); memcpy(p->way, way, 12);
    p->left = (foot[0] - konquest_hero()->pos.value.x) * way[2] - (foot[2] - konquest_hero()->pos.value.z) * way[0] > 0;
    return ground_wet() > 0.35f;
}
/* Once the pieces of the ground are known */
void steps_settle(void) {
    if (begun) for (int i = 0; i < PRINTS; i++) if (prints[i].fresh) {
        Print* p = &prints[i]; int under, is = grass_ground_at(p->at, p->up, p->color, &under);
        p->fresh = 0;
        if (!is) p->age = -1; else { p->soft = is == 2; p->grown = is == 3; p->wet = ground_wet() > 0.35f && !under; }
        if (getenv("MKD_AIR_SAY")) printf("step at %.2f %.2f %.2f: ground %d under %d wet %d ran %d\n", p->at[0], p->at[1], p->at[2], is, under, p->wet, p->ran);
    }
}

static unsigned char sole[TALL * WIDE * 4], puff[32 * 32 * 4], drop[32 * 32 * 4], ring[64 * 64 * 4];
static void make_pictures(void) {
    for (int j = 0; j < TALL; j++) for (int i = 0; i < WIDE; i++) {     /* toes up, a left foot */
        float x = (i + 0.5f) / WIDE * 2 - 1, y = 1 - (j + 0.5f) / TALL * 2, bend = 0.10f * (1 - y * y), u, v, front, heel;
        u = (x - bend) / 0.62f; v = (y - 0.34f) / 0.58f; front = 1 - sqrtf(u * u + v * v); u = (x - bend * 0.4f) / 0.48f; v = (y + 0.62f) / 0.32f; heel = 1 - sqrtf(u * u + v * v);
        float a = fmaxf(smooth(0, 0.35f, front), smooth(0, 0.35f, heel) * 0.95f), mid = smooth(0.42f, 0.2f, fabsf(x - bend)) * smooth(-0.75f, -0.5f, y) * smooth(0.2f, -0.1f, y) * 0.55f;
        sole[(j * WIDE + i) * 4] = sole[(j * WIDE + i) * 4 + 1] = sole[(j * WIDE + i) * 4 + 2] = 255;
        sole[(j * WIDE + i) * 4 + 3] = (unsigned char)(255 * fmaxf(a, mid) * (0.82f + 0.18f * chance(i, j)));
    }
    for (int j = 0; j < 32; j++) for (int i = 0; i < 32; i++) {
        float x = (i - 15.5f) / 15.5f, y = (j - 15.5f) / 15.5f, d = sqrtf(x * x + y * y), n = 0.75f + 0.25f * sinf(x * 5 + 1.3f * sinf(y * 4)) * cosf(y * 6 + x * 2);
        unsigned char *p = &puff[(j * 32 + i) * 4], *q = &drop[(j * 32 + i) * 4];
        p[0] = p[1] = p[2] = q[0] = q[1] = q[2] = 255; p[3] = (unsigned char)(255 * smooth(1, 0, d) * n); q[3] = (unsigned char)(255 * smooth(0.8f, 0.45f, d));
    }
    for (int j = 0; j < 64; j++) for (int i = 0; i < 64; i++) {
        float x = (i - 31.5f) / 31.5f, y = (j - 31.5f) / 31.5f, d = sqrtf(x * x + y * y); unsigned char* p = &ring[(j * 64 + i) * 4];
        p[0] = p[1] = p[2] = 255; p[3] = (unsigned char)(255 * smooth(0.70f, 0.86f, d) * smooth(1, 0.90f, d));
    }
}
static void put(const unsigned char* picture, int wide, int tall, const float at[3], const float right[3], const float up[3], float w, float h, const float color[3], float strength, int mirrored) {
    static const float sides[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    SpriteVertex v[4]; memset(v, 0, sizeof v);
    if (strength < 0.012f) return;
    for (int i = 0; i < 4; i++) {
        for (int c = 0; c < 3; c++) { v[i].pos[c] = at[c] + w * right[c] * sides[i][0] + h * up[c] * sides[i][1]; v[i].color[c] = (unsigned char)(255 * fminf(1, fmaxf(0, color[c]))); }
        v[i].uv[0] = (sides[i][0] > 0) ^ mirrored; v[i].uv[1] = sides[i][1] < 0; v[i].color[3] = (unsigned char)(255 * fminf(1, strength));
    }
    sprite_pixels(0, picture, wide, tall, 0x3300, 5, 6, v);
}

void steps_draw(const float right[3], const float up[3], const float eye[3], const float ahead[3], float passed, float day) {
    const float* hero = &konquest_hero()->pos.value.x; float dx = hero[0] - before[0], dz = hero[2] - before[2], l = sqrtf(dx * dx + dz * dz), light = 0.35f + 0.65f * day;
    static const float black[3] = {0, 0, 0};
    if (!begun || !native_steps() || realm != konquest_pdata->region_index) { forget(); realm = konquest_pdata->region_index; }
    if (l > 0.004f && l < 1) { way[0] = dx / l; way[2] = dz / l; }
    memcpy(before, hero, 12);
    if (!native_steps()) return;
    if (!sole[(20 * WIDE + 16) * 4 + 3]) make_pictures();
    for (int i = 0; i < PRINTS; i++) if (prints[i].age >= 0 && !prints[i].fresh) {
        Print* p = &prints[i]; float d = 0, at[3], side[3], along[3], color[3], q = p->age += passed, lasts = p->wet ? LASTS * 0.5f : LASTS;
        for (int c = 0; c < 3; c++) d += (p->at[c] - eye[c]) * ahead[c];
        if (q > lasts) { p->age = -1; continue; }
        if (d < 0.5f || d > 24) continue;
        float seen = smooth(24, 14, d) * smooth(0.5f, 1.5f, d);
        for (int c = 0; c < 3; c++) { along[c] = p->way[c] - p->up[c] * (p->way[0] * p->up[0] + p->way[1] * p->up[1] + p->way[2] * p->up[2]); at[c] = p->at[c] + p->up[c] * (0.014f + 0.0006f * d); }
        l = sqrtf(along[0] * along[0] + along[1] * along[1] + along[2] * along[2]);
        if (l < 0.1f) continue;
        for (int c = 0; c < 3; c++) along[c] /= l;
        side[0] = along[1] * p->up[2] - along[2] * p->up[1]; side[1] = along[2] * p->up[0] - along[0] * p->up[2]; side[2] = along[0] * p->up[1] - along[1] * p->up[0];
        if (p->soft) put(sole, WIDE, TALL, at, side, along, 0.064f, 0.155f, black, (p->wet ? 0.66f : 0.58f) * seen * smooth(0, 0.12f, q) * smooth(lasts, lasts * 0.4f, q), !p->left);
        if (p->wet && q < 0.8f) {           /* a ring, and a few drops */
            float grow = 0.07f + (p->ran ? 0.34f : 0.22f) * sqrtf(q / 0.8f); for (int c = 0; c < 3; c++) color[c] = (c == 2 ? 0.86f : 0.76f) * light;
            if (!p->grown) put(ring, 64, 64, at, side, along, grow, grow, color, 0.15f * seen * smooth(0.8f, 0.15f, q), 0);
            for (int k = 0; k < (p->ran ? 8 : 4); k++) {
                float a = 6.283f * chance(p->who, k), out = (0.35f + 0.55f * chance(p->who, k + 20)) * (p->ran ? 1.4f : 0.8f), rise = (0.9f + 0.7f * chance(p->who, k + 40)) * (p->ran ? 1.25f : 0.8f), y = rise * q - 4.9f * q * q;
                float spot[3] = {p->at[0] + (0.05f + out * q) * cosf(a), p->at[1] + 0.02f + y, p->at[2] + (0.05f + out * q) * sinf(a)}, size = 0.010f + 0.009f * chance(p->who, k + 60);
                if (y > -0.01f) put(drop, 32, 32, spot, right, up, size, size * 1.35f, color, 0.55f * seen, 0);
            }
        } else if (p->soft && !p->wet && !p->ran && q < 1.1f) for (int k = 0; k < 2; k++) {        /* dust in the colour of the ground */
            float a = 6.283f * chance(p->who, k), size = 0.05f + 0.13f * sqrtf(q / 1.1f), spot[3] = {p->at[0] - 0.10f * p->way[0] + (0.04f + 0.12f * q) * cosf(a), p->at[1] + 0.03f + 0.10f * q + 0.5f * size, p->at[2] - 0.10f * p->way[2] + (0.04f + 0.12f * q) * sinf(a)};
            for (int c = 0; c < 3; c++) color[c] = (0.18f + 0.95f * p->color[c]) * light;
            put(puff, 32, 32, spot, right, up, size, size, color, 0.20f * seen * smooth(0, 0.08f, q) * smooth(1.1f, 0.2f, q), 0);
        }
    }
}
