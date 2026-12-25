/* Small flocks that peck in the grass of Konquest by day and fly off when the hero comes near, and at night a single cricket somewhere close by, which
   falls silent as he walks up. All of this is ours, and on purpose there is little of it. The realms' own calls and their bed of insects are the
   disc's and stay as they are. Nothing here can be felt by the game, and its own chance is not touched. */
#include "game/game_info.h"
#include "game/konquest.h"
#include "game/konquest_pdata.h"
#include "game/konquest_region.h"
#include "runtime/mk_obj.h"
#include "runtime/outlive.h"
#include "scene.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern MkObj* konquest_hero(void);
extern float konquest_hour(void);
extern int native_birds(void);
extern unsigned int pan_vol_pitch_snd_req(int sound, float pan, float volume, float pitch);
extern void sound_short(int rises, int lasts, int falls);


enum { FLOCKS = 3, MOST = 6, SIDE = 64, AWAY = 24 };
#define CELL 30.0f          /* metres: one flock at most in each such square, in few of them */
#define COMMON 0.34f
typedef struct Flock {
    int on, count, kind, i, j, up, flaps; unsigned who;
    float shown, gone, at[MOST][3], turn[MOST], away;       /* gone: how long ago they took off */
} Flock;
static OUTLIVES Flock flocks[FLOCKS];
static OUTLIVES struct { int i, j; float until; } empty[AWAY];     /* where one has left */
static OUTLIVES int next_empty;
static OUTLIVES float clock_of;
static OUTLIVES struct { float at[3], next; int there; } cricket;

static float chance(unsigned a, unsigned b) { unsigned h = a * 73856093u ^ b * 19349663u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; return (h & 0xFFFF) / 65536.0f; }
static float smooth(float from, float to, float v) { v = (v - from) / (to - from); v = v < 0 ? 0 : v > 1 ? 1 : v; return v * v * (3 - 2 * v); }

/* The pictures: from the side standing, pecking and flying, and a wing from above. The colours are white here, darker where a bird is. */
static unsigned char standing[SIDE * SIDE * 4], pecking[SIDE * SIDE * 4], flying[SIDE * SIDE * 4], wing[SIDE * SIDE * 4];
static float blob(float x, float y, float cx, float cy, float a, float b, float turn) {      /* about 1 at its middle, 0 at its edge */
    float c = cosf(turn), s = sinf(turn), u = ((x - cx) * c + (y - cy) * s) / a, v = ((y - cy) * c - (x - cx) * s) / b;
    return (1 - sqrtf(u * u + v * v)) * fminf(a, b) * SIDE;
}
static float stroke(float x, float y, float x0, float y0, float x1, float y1, float w0, float w1) {
    float dx = x1 - x0, dy = y1 - y0, t = ((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy); t = t < 0 ? 0 : t > 1 ? 1 : t;
    return (w0 + (w1 - w0) * t - hypotf(x - x0 - t * dx, y - y0 - t * dy)) * SIDE;
}
static void dot(unsigned char* p, float in, float shade, float red) {
    float a = in + 0.5f; a = a < 0 ? 0 : a > 1 ? 1 : a;
    float under = p[3] / 255.0f, whole = a + under * (1 - a), color[3] = {fminf(1, shade * (1 + red)), shade, shade * (1 - red)};
    if (a <= 0) return;
    for (int c = 0; c < 3; c++) p[c] = (unsigned char)(255 * (color[c] * a + p[c] / 255.0f * under * (1 - a)) / whole);
    p[3] = (unsigned char)(255 * whole);
}
static void make_pictures(void) {
    for (int k = 0; k < 3; k++) for (int j = 0; j < SIDE; j++) for (int i = 0; i < SIDE; i++) {     /* it looks to the right; y goes up */
        unsigned char* p = &(k == 0 ? standing : k == 1 ? pecking : flying)[(j * SIDE + i) * 4];
        float x = (i + 0.5f) / SIDE, y = 1 - (j + 0.5f) / SIDE, lean = k == 0 ? 0.42f : k == 1 ? -0.30f : 0.05f, cx = 0.47f, cy = k == 2 ? 0.5f : 0.40f;
        float hx = k == 0 ? 0.68f : k == 1 ? 0.76f : 0.77f, hy = k == 0 ? 0.63f : k == 1 ? 0.20f : 0.55f;
        p[0] = p[1] = p[2] = 120; p[3] = 0;
        if (k < 2) { dot(p, stroke(x, y, 0.47f, 0.28f, 0.48f, 0.05f, 0.014f, 0.012f), 0.55f, 0.35f); dot(p, stroke(x, y, 0.54f, 0.28f, 0.56f, 0.05f, 0.014f, 0.012f), 0.55f, 0.35f); }
        dot(p, stroke(x, y, cx - 0.12f, cy - 0.12f * lean, cx - 0.42f, cy - 0.42f * lean + (k == 1 ? 0.03f : 0), 0.07f, 0.045f), 0.45f, 0.02f);       /* tail */
        dot(p, stroke(x, y, hx + 0.05f, hy, hx + 0.14f, hy - (k == 1 ? 0.09f : 0.015f), 0.022f, 0.006f), 0.40f, 0.30f);                            /* beak */
        float body = blob(x, y, cx, cy, 0.25f, 0.145f, lean), up = ((y - cy) * cosf(lean) - (x - cx) * sinf(lean)) / 0.145f;
        dot(p, body, 0.80f - 0.28f * smooth(-0.5f, 0.5f, up), 0.03f);
        dot(p, stroke(x, y, cx + 0.12f, cy + 0.12f * lean, hx, hy, 0.09f, 0.075f), 0.62f, 0.02f);
        dot(p, blob(x, y, hx, hy, 0.09f, 0.082f, 0), 0.55f, 0);
        if (k < 2) dot(p, blob(x, y, cx - 0.06f, cy + 0.02f, 0.20f, 0.085f, lean - 0.05f), 0.50f - 0.12f * smooth(cx, cx - 0.2f, x), 0.03f);          /* the folded wing */
        if (hypotf(x - hx - 0.03f, y - hy - 0.015f) < 0.016f) p[0] = p[1] = p[2] = 20;
    }
    for (int j = 0; j < SIDE; j++) for (int i = 0; i < SIDE; i++) {       /* from the body on the left to the tip; forward is up */
        unsigned char* p = &wing[(j * SIDE + i) * 4]; float x = (i + 0.5f) / SIDE, y = 1 - (j + 0.5f) / SIDE;
        float front = 0.80f + 0.16f * sinf(x * 2.6f) - 0.42f * x * x, back = 0.18f + 0.34f * x * x + 0.028f * fabsf(sinf(x * 22)) * smooth(0.2f, 0.6f, x), in = fminf(fminf(front - y, y - back), 0.985f - x) * SIDE;
        p[0] = p[1] = p[2] = 90; p[3] = 0;
        dot(p, in, 0.66f - 0.30f * smooth(0.55f, 0.2f, y) - 0.12f * x, 0.02f);
    }
}

static void quad(const unsigned char* picture, float corners[4][3], const float color[3], float strength, int mirrored) {
    static const float uv[4][2] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};
    SpriteVertex v[4]; memset(v, 0, sizeof v);
    if (strength <= 0.01f) return;
    for (int i = 0; i < 4; i++) {
        for (int c = 0; c < 3; c++) { v[i].pos[c] = corners[i][c]; v[i].color[c] = (unsigned char)(255 * fminf(1, color[c])); }
        v[i].uv[0] = mirrored ? 1 - uv[i][0] : uv[i][0]; v[i].uv[1] = uv[i][1]; v[i].color[3] = (unsigned char)(255 * fminf(1, strength));
    }
    sprite_pixels(0, picture, SIDE, SIDE, 0x3300, 5, 6, v);
}

static int was_left(int i, int j) { for (int k = 0; k < AWAY; k++) if (empty[k].until > clock_of && empty[k].i == i && empty[k].j == j) return 1; return 0; }
/* A few squares have a flock, always the same ones on the same day. They land where grass grows, out of the hero's reach. */
static void settle(const float hero[3], int day) {
    int mi = (int)floorf(hero[0] / CELL), mj = (int)floorf(hero[2] / CELL);
    for (int j = mj - 1; j <= mj + 1; j++) for (int i = mi - 1; i <= mi + 1; i++) {
        unsigned who = (unsigned)(i + 500) * 977u + (unsigned)(j + 500) * 31u + (unsigned)day * 7u + (unsigned)konquest_pdata->region_index * 131u; int there = 0; Flock* f = 0;
        if (chance(who, 1) > COMMON || was_left(i, j)) continue;
        for (int k = 0; k < FLOCKS; k++) if (flocks[k].on && flocks[k].i == i && flocks[k].j == j) there = 1; else if (!flocks[k].on) f = &flocks[k];
        if (there || !f) continue;
        float x = (i + 0.2f + 0.6f * chance(who, 2)) * CELL, z = (j + 0.2f + 0.6f * chance(who, 3)) * CELL, places[MOST][3];
        static int close = -1; if (close < 0) close = getenv("MKD_BIRDS") && getenv("MKD_BIRDS")[0] == '3';      /* a test: as near as they stay */
        if (hypotf(x - hero[0], z - hero[2]) < (close ? 6.5f : 11)) continue;
        int n = grass_places(places, 3 + (int)(4 * chance(who, 4)), x, z, 2.4f, 0.75f);
        if (n < 3) continue;
        memset(f, 0, sizeof *f); f->on = 1; f->i = i; f->j = j; f->who = who; f->count = n; f->kind = chance(who, 5) > 0.55f; memcpy(f->at, places, sizeof places);
        for (int k = 0; k < n; k++) f->turn[k] = 6.283f * chance(who, 10 + k);
        if (getenv("MKD_AIR_SAY")) printf("birds: %d at %.0f %.1f %.0f\n", n, x, places[0][1], z);
    }
}

static void side_of(const float at[3], const float eye[3], const float right[3], float* pan, float* far) {
    float d[3] = {at[0] - eye[0], at[1] - eye[1], at[2] - eye[2]};
    *far = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]); *pan = 0.8f * (d[0] * right[0] + d[1] * right[1] + d[2] * right[2]) / fmaxf(1, *far);
}

static void bird(const Flock* f, int k, const float right[3], const float up[3], const float eye[3], const float ahead[3], float light, float night_blue) {
    static const float kinds[2][3] = {{0.72f, 0.56f, 0.42f}, {0.74f, 0.77f, 0.84f}};
    unsigned me = f->who + k * 101u; float size = 0.13f + 0.02f * chance(me, 1), color[3], at[3], t = clock_of, wait = 0.32f * chance(me, 2), q = f->up ? f->gone - wait : -1;
    memcpy(at, f->at[k], 12);
    for (int c = 0; c < 3; c++) color[c] = kinds[f->kind][c] * (0.9f + 0.2f * chance(me, 3)) * light * 0.92f * (c == 2 ? night_blue : 1);
    float corners[4][3], shown = f->shown;
    if (q < 0) {            /* on the ground: looks about, pecks, and hops on now and then */
        float beat = t / (1.7f + 1.6f * chance(me, 4)) + chance(me, 5), n = floorf(beat), p = beat - n, what = chance(me + (unsigned)n, 6), turn = f->turn[k] + 0.9f * sinf(n * 2.1f + k), hop = 0;
        int pecks = !f->up && what < 0.45f && fmodf(p * 6, 2) < 1 && p < 0.84f;
        if (what > 0.8f && p < 0.12f) hop = 0.05f * sinf(p / 0.12f * 3.1416f);
        at[0] += 0.12f * sinf(n * 1.3f + k); at[2] += 0.12f * cosf(n * 1.9f + k);
        float dir[3] = {cosf(turn), 0, sinf(turn)}, s = dir[0] * right[0] + dir[2] * right[2]; float wide = size * fmaxf(0.55f, fabsf(s));
        for (int i = 0; i < 4; i++) for (int c = 0; c < 3; c++) corners[i][c] = at[c] + right[c] * wide * (i == 1 || i == 2 ? 1 : -1) + (c == 1 ? hop - 0.05f * 2 * size + (i >= 2 ? 2 * size : 0) : 0);
        quad(pecks ? pecking : standing, corners, color, shown, s < 0);
        return;
    }
    /* Off: up and away from him, each a little to its own side, with quick beats at first and longer ones later */
    float way = f->away + 1.1f * (chance(me, 7) - 0.5f) + 0.25f * sinf(q * 1.1f + k), speed = 6.2f + 1.6f * chance(me, 8), run = speed * (q - 0.35f * (1 - expf(-q / 0.35f)));
    float climb = 2.9f * q * smooth(-0.1f, 0.5f, q) - 0.12f * q * q, dir[3] = {cosf(way), 0, sinf(way)}, steep = 0.55f * expf(-q * 0.5f), beat = q * (8.5f - 1.2f * smooth(0.5f, 2, q)) + chance(me, 9), flap = sinf(beat * 6.283f);
    at[0] += dir[0] * run; at[1] += 0.12f + climb + 0.03f * flap; at[2] += dir[2] * run;
    float d = 0; for (int c = 0; c < 3; c++) d += (at[c] - eye[c]) * ahead[c];
    shown *= smooth(5.5f, 4, q) * smooth(1, 2.2f, d);
    if (shown < 0.01f) return;
    float nose[3] = {dir[0] * cosf(steep), sinf(steep), dir[2] * cosf(steep)}, out[3] = {-dir[2], 0, dir[0]}, top[3] = {-dir[0] * sinf(steep), cosf(steep), -dir[2] * sinf(steep)};
    float s = nose[0] * right[0] + nose[1] * right[1] + nose[2] * right[2], r = nose[0] * up[0] + nose[1] * up[1] + nose[2] * up[2], l = sqrtf(s * s + r * r), wide = size * fmaxf(0.5f, l);
    if (l < 0.05f) { s = 1; r = 0; l = 1; }
    float along[3], over[3]; for (int c = 0; c < 3; c++) { along[c] = (right[c] * s + up[c] * r) / l; over[c] = (up[c] * s - right[c] * r) / l * (s < 0 ? -1 : 1); }
    for (int i = 0; i < 4; i++) for (int c = 0; c < 3; c++) corners[i][c] = at[c] + along[c] * wide * (i == 1 || i == 2 ? 1 : -1) + over[c] * size * (i >= 2 ? 1 : -1);
    quad(flying, corners, color, shown, 0);
    float raise = 0.25f + 0.95f * flap, span = size * 1.75f, chord = size * 0.62f;
    for (int w = -1; w <= 1; w += 2) {
        for (int i = 0; i < 4; i++) { float o = i == 1 || i == 2 ? span : 0.02f, b = i >= 2 ? chord : -chord; for (int c = 0; c < 3; c++) corners[i][c] = at[c] + w * out[c] * o * cosf(raise) + top[c] * (o * sinf(raise) + 0.15f * size) + nose[c] * (b + 0.1f * size); }
        float shade[3]; for (int c = 0; c < 3; c++) shade[c] = color[c] * (0.92f + 0.12f * flap * w);
        quad(wing, corners, shade, shown, 0);
    }
}

static void sing(const float hero[3], const float eye[3], const float right[3], float night, int dry) {
    float d = hypotf(cricket.at[0] - hero[0], cricket.at[2] - hero[2]), pan, far;
    if (night < 0.9f || !dry) { cricket.there = 0; cricket.next = clock_of + 4; return; }
    if (cricket.there && (d < 3.2f || d > 17)) { cricket.there = 0; cricket.next = clock_of + 7; return; }       /* he heard you */
    if (clock_of < cricket.next) return;
    unsigned n = (unsigned)(clock_of * 60);
    if (!cricket.there) {
        float a = 6.283f * chance(n, 1), r = 6 + 6 * chance(n, 2);
        cricket.there = grass_places(&cricket.at, 1, hero[0] + r * cosf(a), hero[2] + r * sinf(a), 1.5f, 0) == 1; cricket.next = clock_of + 1.5f;
        return;
    }
    side_of(cricket.at, eye, right, &pan, &far);
    int sound = 0x10000 | konquest_pdata->region_table->ambient_sound_b /* the disc's own number */, lasts = 900 + (int)(1500 * chance(n, 3));
    sound_short(250, lasts, 350);
    pan_vol_pitch_snd_req(sound, pan, smooth(20, 4, far), 1.08f + 0.08f * chance((unsigned)(int)(cricket.at[0] * 7), 4));
    sound_short(0, 0, 0);
    if (getenv("MKD_AIR_SAY")) printf("cricket at %.0f %.0f, %.1f m, %d ms\n", cricket.at[0], cricket.at[2], far, lasts);
    cricket.next = clock_of + lasts / 1000.0f + 3.5f + 6 * chance(n, 5);
}

void birds_forget(void) { memset(flocks, 0, sizeof flocks); memset(empty, 0, sizeof empty); memset(&cricket, 0, sizeof cricket); }
/* passed: seconds since the last picture; nothing while the game rests */
void birds_draw(const float right[3], const float up[3], const float eye[3], const float ahead[3], float passed, float day, float night) {
    static OUTLIVES int realm;
    float hour = konquest_hour(), hero[3]; int dry = konquest_pdata->weather_type == 0, region = konquest_pdata->region_index;
    memcpy(hero, &konquest_hero()->pos.value, 12);
    if (region != realm) { birds_forget(); realm = region; }
    if (!native_birds()) { if (flocks[0].on || flocks[1].on || flocks[2].on) birds_forget(); return; }
    if (!standing[(SIDE * 38 + 30) * 4 + 3]) make_pictures();
    clock_of += passed; if (clock_of > 36000) { clock_of = 0; birds_forget(); }
    if (dry && hour > 6.5f && hour < 18.5f) settle(hero, 0);
    if (passed > 0) sing(hero, eye, right, night, dry);
    for (int n = 0; n < FLOCKS; n++) {
        Flock* f = &flocks[n]; float d = 1e9f, away = 0, pan, far; if (!f->on) continue;
        for (int k = 0; k < f->count; k++) { float e = hypotf(f->at[k][0] - hero[0], f->at[k][2] - hero[2]); if (e < d) { d = e; away = atan2f(f->at[k][2] - hero[2], f->at[k][0] - hero[0]); } }
        f->shown = fminf(1, f->shown + passed);
        if (!f->up && (d < 5.2f || (f->shown >= 1 && getenv("MKD_BIRDS_OFF")) || !dry || hour < 6 || hour > 19)) {
            f->up = 1; f->away = away; empty[next_empty].i = f->i; empty[next_empty].j = f->j; empty[next_empty].until = clock_of + 240; next_empty = (next_empty + 1) % AWAY;
            if (getenv("MKD_AIR_SAY")) printf("birds: off, %.1f m\n", d);
        }
        if (f->up) {
            f->gone += passed;
            while (f->flaps < 9 && f->gone > 0.06f + f->flaps * 0.085f) {       /* wings: the softest of the disc's steps, quick and high */
                side_of(f->at[f->flaps % f->count], eye, right, &pan, &far);
                pan_vol_pitch_snd_req(0x15BE + f->flaps % 4, pan, (0.5f - 0.035f * f->flaps) * smooth(26, 5, far), 1.75f + 0.25f * chance(f->who, f->flaps + 40)); f->flaps++;
            }
            if (f->gone > 6.2f) { f->on = 0; continue; }
        } else if (d > CELL * 1.7f) { f->on = 0; continue; }
        if (getenv("MKD_AIR_SAY") && ((int)(clock_of * 60)) % 30 == 0) printf("  flock %d: shown %.2f up %d nearest %.1f at %.1f %.2f %.1f eye %.1f %.1f %.1f ahead %.2f %.2f\n", n, f->shown, f->up, d, f->at[0][0], f->at[0][1], f->at[0][2], eye[0], eye[1], eye[2], ahead[0], ahead[2]);
        for (int k = 0; k < f->count; k++) bird(f, k, right, up, eye, ahead, 0.35f + 0.65f * day, 1 + 0.2f * (1 - day));
    }
}
