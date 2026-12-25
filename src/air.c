/* What drifts through the air in Konquest: leaves below trees, fireflies around them on dry nights, embers over fires and all over
   Netherrealm. All of this is ours. Every place is worked out from the time alone, so nothing is kept, the game's own chance is not
   touched, and nothing of it can be felt by the game. The two small pictures are made here. */
#include "game/game_info.h"
#include "game/konquest.h"
#include "game/konquest_pdata.h"
#include "runtime/mk_obj.h"
#include "runtime/outlive.h"
#include "scene.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>

extern int mode_of_play, exec_tick_ctr;
extern int native_full_air(void), fight_paused(void), get_game_state(void);
extern float konquest_hour(void);
extern MkObj* konquest_hero(void);

/* Trees that lose leaves, by the picture of their branches, and the colour of what falls; and what fireflies like. */
static const struct { const char* picture; unsigned char color[3], leaves, flies; } plants[] = {
    {"KON_Branch", {74, 92, 48}, 20, 8}, {"KON_branches2", {196, 140, 156}, 18, 5}, {"KON_branches3", {132, 72, 42}, 15, 5}, {"KON_branches4", {78, 96, 58}, 20, 8},
    {"KON_ed_branch", {84, 112, 44}, 20, 8}, {"KON_ed_branch2", {140, 146, 70}, 20, 8}, {"KON_ed_branch3", {70, 108, 66}, 20, 8}, {"KON_ed_branch4", {92, 106, 76}, 20, 8},
    {"KON_ed_branch_willow", {82, 112, 72}, 20, 8}, {"KON_bush", {0}, 0, 5}, {"KON_flowers_blue", {0}, 0, 5}, {"KON_flowers_pink", {0}, 0, 5},
    {"ord_treetall", {120, 128, 52}, 16, 0}, {"ord_sweptleaves", {76, 104, 58}, 16, 0}};
enum { SOURCES = 64, FIRE = -1 };
static struct { float at[3], wide, high; int kind; } sources[SOURCES];
static int source_count;

int air_plant(const char* picture) { for (size_t i = 0; i < sizeof plants / sizeof *plants; i++) if (!strcasecmp(picture, plants[i].picture)) return (int)i + 1; return 0; }
void air_begin(void) { source_count = 0; }
/* A tree with its crown from there up to high, wide to each side; or a fire (kind 0). */
void air_source(int kind, const float at[3], float wide, float high, const float eye[3]) {
    float x = at[0] - eye[0], z = at[2] - eye[2], reach = kind ? 38 : 32;
    if (source_count == SOURCES || x * x + z * z > reach * reach) return;
    memcpy(sources[source_count].at, at, 12); sources[source_count].wide = wide; sources[source_count].high = high; sources[source_count++].kind = kind - 1;
}

static float chance(unsigned a, unsigned b) { unsigned h = a * 73856093u ^ b * 19349663u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; return (h & 0xFFFF) / 65536.0f; }
static float smooth(float from, float to, float v) { v = (v - from) / (to - from); v = v < 0 ? 0 : v > 1 ? 1 : v; return v * v * (3 - 2 * v); }

static unsigned char leaf[32 * 32 * 4], spark[32 * 32 * 4];
static void make_pictures(void) {
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
        float u = (x - 15.5f) / 15.5f, v = (y - 15.5f) / 15.5f, d = sqrtf(u * u + v * v), side = 0.6f * (1 - v * v) * (1 - 0.25f * v);
        unsigned char *l = &leaf[(y * 32 + x) * 4], *s = &spark[(y * 32 + x) * 4];
        int shade = (int)(255 - 60 * smooth(0.12f, 0, fabsf(u)) - 30 * smooth(0, 0.5f, u));
        l[0] = l[1] = l[2] = (unsigned char)shade; l[3] = (unsigned char)(255 * smooth(side + 0.03f, side - 0.07f, fabsf(u)));
        float glow = smooth(0.34f, 0.10f, d) * 0.75f + 0.25f * powf(fmaxf(0, 1 - d), 2);
        s[0] = s[1] = s[2] = 255; s[3] = (unsigned char)(255 * glow);
    }
}

typedef struct Frame { float right[3], up[3], eye[3], ahead[3]; } Frame;
static void put(const unsigned char* picture, int to, const float at[3], const float right[3], const float up[3], float half, const float color[3], float strength) {
    static const float sides[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    SpriteVertex v[4]; memset(v, 0, sizeof v);
    if (strength <= 0.01f) return;
    for (int i = 0; i < 4; i++) {
        for (int c = 0; c < 3; c++) { v[i].pos[c] = at[c] + half * (right[c] * sides[i][0] + up[c] * sides[i][1]); v[i].color[c] = (unsigned char)(255 * fminf(1, fmaxf(0, color[c]))); }
        v[i].uv[0] = sides[i][0] > 0; v[i].uv[1] = sides[i][1] < 0; v[i].color[3] = (unsigned char)(255 * fminf(1, strength));
    }
    sprite_pixels(0, picture, 32, 32, 0x3300, 5, to, v);
}
/* How well it shows from here: not right before the camera, and gone before the end. */
static float seen(const Frame* f, const float at[3], float far) {
    float d = 0; for (int c = 0; c < 3; c++) d += (at[c] - f->eye[c]) * f->ahead[c];
    return smooth(0.8f, 2, d) * smooth(far, far * 0.7f, d);
}

static void fall(const Frame* f, int s, float t, float day) {
    const float* tree = sources[s].at; unsigned who = (unsigned)(int)(tree[0] * 8) * 31u + (unsigned)(int)(tree[2] * 8);
    for (int i = 0; i < plants[sources[s].kind].leaves; i++) {
        float lasts = 9 + 5 * chance(who, i), p = t / lasts + chance(who, i + 50), turn = floorf(p); p -= turn;
        unsigned me = who + i * 101u + (unsigned)turn * 7919u;
        float around = 6.283f * chance(me, 1), off = sources[s].wide * sqrtf(chance(me, 2)), q = p * lasts, a = 6.283f * chance(me, 3), top = fminf(sources[s].high, 7) * (0.1f + 0.5f * chance(me, 4));
        float sway = 0.35f * sinf(q * 1.5f + a), at[3] = {tree[0] + cosf(around) * off + 0.28f * q + sway * cosf(a), tree[1] + top - q * (0.62f + 0.08f * sinf(q * 3 + a)), tree[2] + sinf(around) * off + 0.12f * q + sway * sinf(a)};
        float tilt = 0.9f * sinf(q * 1.5f + a + 1.2f) + 0.4f, spin = a + q * 0.8f, c = cosf(spin), n = sinf(spin);
        float right[3] = {c * cosf(tilt), sinf(tilt), n * cosf(tilt)}, up[3] = {-n, 0.35f * sinf(q * 2.1f), c}, color[3];
        for (int k = 0; k < 3; k++) color[k] = plants[sources[s].kind].color[k] / 255.0f * (0.8f + 0.35f * chance(me, 5)) * (0.35f + 0.65f * day) * (k == 2 ? 1 + 0.35f * (1 - day) : 1);
        put(leaf, 6, at, right, up, 0.08f + 0.045f * chance(me, 6), color, seen(f, at, 34) * smooth(0, 0.06f, p) * smooth(1, 0.9f, p));
    }
}
static void fly(const Frame* f, int s, float t, float night, float ground) {
    const float* tree = sources[s].at; unsigned who = (unsigned)(int)(tree[0] * 8) * 37u + (unsigned)(int)(tree[2] * 8);
    static const float color[3] = {0.78f, 0.95f, 0.32f};
    for (int i = 0; i < plants[sources[s].kind].flies; i++) {
        float a = 6.283f * chance(who, i), b = 6.283f * chance(who, i + 9), r = 3 + 6 * chance(who, i + 20), w = 0.16f + 0.1f * chance(who, i + 30);
        float at[3] = {tree[0] + r * cosf(a + t * w * 0.6f) + 0.7f * sinf(t * w * 3.1f + b), ground + 0.9f + 0.45f * sinf(t * w * 2.3f + a) + 0.5f * chance(who, i + 40), tree[2] + r * sinf(a + t * w * 0.6f) + 0.7f * sinf(t * w * 2.7f + a)};
        float beat = t / (3.2f + 2.5f * chance(who, i + 60)) + b, on; beat -= floorf(beat); on = smooth(0, 0.12f, beat) * smooth(0.75f, 0.35f, beat);      /* lit for a moment, then dark */
        put(spark, 2, at, f->right, f->up, 0.22f, color, 0.9f * on * night * seen(f, at, 32));
    }
}
static void ember(const Frame* f, const float at[3], unsigned who, float t, float p, float strength, float far) {
    float a = 6.283f * chance(who, 11), flicker = 0.7f + 0.3f * sinf(t * (7 + 5 * chance(who, 12)) + a), color[3] = {1, 0.62f - 0.3f * p, 0.22f - 0.15f * p};
    put(spark, 2, at, f->right, f->up, 0.08f + 0.06f * chance(who, 13), color, strength * flicker * smooth(0, 0.1f, p) * smooth(1, 0.55f, p) * seen(f, at, far));
}
static void sparks(const Frame* f, int s, float t) {
    const float* fire = sources[s].at; unsigned who = (unsigned)(int)(fire[0] * 8) * 41u + (unsigned)(int)(fire[2] * 8);
    for (int i = 0; i < 4; i++) {
        float lasts = 1.6f + 1.4f * chance(who, i), p = t / lasts + chance(who, i + 50), turn = floorf(p); p -= turn;
        unsigned me = who + i * 101u + (unsigned)turn * 7919u; float a = 6.283f * chance(me, 1), q = p * lasts;
        float at[3] = {fire[0] + 0.15f * cosf(a) + 0.12f * sinf(q * 3 + a) + 0.1f * q, fire[1] + 0.1f + q * (0.5f + 0.3f * chance(me, 2)), fire[2] + 0.15f * sinf(a) + 0.12f * cosf(q * 2.6f + a)};
        ember(f, at, me, t, p, 0.8f, 20);
    }
}
/* Netherrealm: from the lava below, everywhere around the camera. They stay where they are in the world as it moves. */
static void rise(const Frame* f, float t, float ground) {
    enum { WIDE = 28 };
    for (int i = 0; i < 140; i++) {
        float lasts = 7 + 5 * chance(i, 1), p = t / lasts + chance(i, 2), turn = floorf(p); p -= turn;
        unsigned me = i * 101u + (unsigned)turn * 7919u; float q = p * lasts, a = 6.283f * chance(me, 1), at[3];
        for (int c = 0; c < 3; c += 2) { float w = WIDE * chance(me, 3 + c) + (c ? 0.10f : 0.22f) * q + 0.3f * sinf(q * 1.3f + a + c), middle = f->eye[c] + f->ahead[c] * WIDE * 0.4f; at[c] = w - WIDE * floorf((w - middle) / WIDE + 0.5f); }
        at[1] = ground - 0.3f + 3.5f * chance(me, 6) * chance(me, 7) + q * (0.35f + 0.25f * chance(me, 8));
        ember(f, at, me, t, p, 1, 18);
    }
}

void air_draw(const float right[3], const float up[3], const float eye[3], const float ahead[3]) {
    static OUTLIVES int before; static OUTLIVES float t;
    int gone = exec_tick_ctr - before; before = exec_tick_ctr;
    if (mode_of_play != 7 || !konquest_pdata || !konquest_hero() || get_game_state() == 0x14 || !native_full_air()) return;
    if (gone > 0 && gone < 60 && !fight_paused()) t += gone / 60.0f;
    if (t > 7200) t = 0;
    if (!leaf[16 * 128 + 66]) make_pictures();
    Frame f; memcpy(f.right, right, 12); memcpy(f.up, up, 12); memcpy(f.eye, eye, 12); memcpy(f.ahead, ahead, 12);
    float hour = konquest_hour(), day = hour < 12 ? smooth(5.5f, 7.5f, hour) : smooth(19.5f, 17.5f, hour), night = hour < 12 ? smooth(5, 4, hour) : smooth(19, 20, hour), ground = konquest_hero()->pos.value.y;
    for (int s = 0; s < source_count; s++) if (sources[s].kind >= 0) fall(&f, s, t, day);
    if (night > 0 && konquest_pdata->weather_type == 0) for (int s = 0; s < source_count; s++) if (sources[s].kind >= 0) fly(&f, s, t, night, ground);
    for (int s = 0; s < source_count; s++) if (sources[s].kind < 0) sparks(&f, s, t);
    if (konquest_pdata->region_index == 3) rise(&f, t, ground);
    if (getenv("MKD_AIR_SAY")) { printf("air: %d sources, ground %.1f, %d quads\n", source_count, ground, sprites(0)->quad_count); for (int s = 0; s < source_count; s++) printf("  %d at %.0f %.1f %.0f wide %.1f high %.1f\n", sources[s].kind, sources[s].at[0], sources[s].at[1], sources[s].at[2], sources[s].wide, sources[s].high); }
}
