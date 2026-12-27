/* What Cyrax's two Pulse Blades sound like in his second fatality (src/saber.h). No disc has such sounds, so they are worked out here the first time they are wanted, the way the blades of light
   in films were once made: two motors that hum a little apart (90 to 100 Hz), a deeper hum of 35 Hz, and the buzz of an old television that flickers. A swing is no sound of its own: it is that
   same hum, heard by an ear that the blade passes, so its pitch rises and falls, and the wall behind sends it back a moment later. In a cut the hum is driven too hard and flesh sizzles. */
#include "host_data.h"        /* going back to a moment before leaves all of this as it is */
#include "blade_sounds.h"
#include "msl.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define TURN 6.2831853f
enum { RATE = 32000, HUM_RATE = 16000, FIRST_RATE = 22050, WAVE = 1024 };
static uint32_t seed;
static float hiss(void) { seed = seed * 1664525u + 1013904223u; return (float)(int32_t)seed / 2147483648.0f; }
static float up(float t, float from, float until) { const float k = t <= from ? 0 : t >= until ? 1 : (t - from) / (until - from); return k * k * (3 - 2 * k); }
#define MID1 0.144f        /* seconds into each swing when the blade is nearest */
#define MID2 0.189f
#define MID3 0.239f
static const float MIDS[3] = {MID1, MID2, MID3};
typedef struct Filter { float low, band; } Filter;                                  /* what passes below, around and above a pitch */
static float passed(Filter* f, float in, float turn, float width, float* above) {
    const float k = 2 * sinf(turn * TURN / 2); f->low += k * f->band; const float high = in - f->low - width * f->band; f->band += k * high; if (above) *above = high; return f->band;
}
static float passes(Filter* f, float in, float turn, float width, float* above) { return passed(f, in, fminf(turn, 0.16f), width, above); }
/* goes to a new place at random so many times a second, smoothly */
typedef struct Drift { float from, to, at; } Drift;
static float drifts(Drift* d, float step) { d->at += step; if (d->at >= 1) { d->at -= 1; d->from = d->to; d->to = hiss(); } const float k = d->at * d->at * (3 - 2 * d->at); return d->from + (d->to - d->from) * k; }
/* one turn of a motor: many tones over the first, those round the 4th and the 11th stronger */
static float motor[2][WAVE + 1];
static void motors(void) {
    memset(motor, 0, sizeof motor);
    for (int m = 0; m < 2; m++) for (int n = 1; n < 34; n++) {
        const float a = (n - 4 - m) / 2.2f, b = (n - 11 + 2 * m) / 3.5f, loud = powf(n, -1.15f) + 0.20f * expf(-a * a) + 0.055f * expf(-b * b), turn = hiss();
        for (int i = 0; i <= WAVE; i++) motor[m][i] += loud * sinf(TURN * (n * (float)i / WAVE + turn));
    }
}
static float wave(int m, float at) { const float x = at * WAVE; const int i = (int)x; return motor[m][i] + (motor[m][i + 1] - motor[m][i]) * (x - i); }
static float turns(float* at, float by) { *at += by; *at -= floorf(*at); return *at; }
/* the blade, held still */
static float* hums(int n, int rate, int dark) {
    float* out = malloc(n * sizeof *out); float at[4] = {0, 0.37f, 0, 0}; Drift one = {0}, two = {0, 0.5f}, flicker = {0}, slow = {0}; Filter tv = {0}, body = {0}; const float low = dark ? 0.84f : 1, step = 1.0f / rate; float spark = 0;
    for (int i = 0; i < n; i++) {
        const float a = wave(0, turns(&at[0], low * (91 + 0.7f * drifts(&one, 1.3f * step)) * step)), b = wave(1, turns(&at[1], low * (96.5f + 1.1f * drifts(&two, 0.9f * step)) * step));
        const float deep = sinf(TURN * turns(&at[2], 35 * low * step)), unsteady = 1 + 0.13f * drifts(&flicker, 19 * step) + 0.08f * drifts(&slow, 2.3f * step); float above;
        const float line = 2 * turns(&at[3], 2 * 60 * low * step) - 1; passes(&tv, line * (0.8f + 0.5f * hiss()), 2900 * step, 0.8f, &above);          /* the television: the mains in it, torn by noise */
        float v = (0.62f * a + 0.5f * b) * (1 + 0.24f * deep) * unsteady + 0.30f * deep + (dark ? 0.34f : 0.17f) * tv.band * unsteady;
        if (dark) { if (hiss() > 0.9996f) spark = 1; spark *= 1 - 260 * step; v = tanhf(1.7f * v) * 0.8f + 0.7f * spark * hiss(); }
        passes(&body, v, (dark ? 2500 : 3400) * step, 1.1f, 0); out[i] = body.low;
    }
    return out;
}
/* ---- the first way: the blade as a voice of saw teeth, and a swing as that voice getting brighter and higher ---- */
static const float rate = FIRST_RATE;               /* their hiss sounds otherwise at another */
static float saw(float* at, float pitch) { *at += pitch / rate; *at -= floorf(*at); return 2 * *at - 1; }
/* the voice of the blade itself, at so many times its own pitch */
typedef struct Blade { float at[4], slow; Filter soft; } Blade;
static float blade(Blade* b, float times, float bright) {
    b->slow += 1.0f / rate; const float beat = 1 + 0.12f * sinf(TURN * 7 * b->slow);
    const float raw = 0.4f * saw(&b->at[0], 92 * times) + 0.4f * saw(&b->at[1], 93 * times) + 0.25f * saw(&b->at[2], 184 * times) + 0.3f * sinf(TURN * (b->at[3] += 46 * times / rate));
    if (b->at[3] > 1) b->at[3] -= 1;
    passed(&b->soft, raw, fminf(bright, 3400) / rate, 0.7f, 0); return beat * b->soft.low;
}
static float first(int which, float t, float lasts, Blade* a, Blade* b, Filter* f, float* turn) {
    float above, v = 0; const float n = hiss();
    if (which == BLADES_LIGHT) {                    /* a spark, a tone that shoots up, and the hum is there */
        const float rise = up(t, 0, 0.32f); passed(f, n, (900 + 3200 * rise) / rate, 0.5f, &above); *turn += (160 + 900 * rise * rise) / rate;
        v = 0.55f * above * expf(-t * 26) + 0.5f * f->band * expf(-t * 7) + 0.32f * sinf(TURN * *turn + 2.2f * sinf(TURN * *turn * 0.5f)) * up(t, 0, 0.05f) * (1 - up(t, 0.2f, 0.48f))
          + 0.9f * blade(a, 0.45f + 0.55f * rise + 0.25f * expf(-(t - 0.3f) * (t - 0.3f) * 90), 500 + 1500 * rise) * up(t, 0.02f, 0.25f) * (1 - up(t, 0.45f, lasts));
    } else if (which == BLADES_HUM) v = 0.6f * blade(a, 1, 620) + 0.45f * blade(b, 1.505f, 520);
    else if (which < BLADE_CUT) {                   /* it comes by: louder and higher, then lower and gone */
        const int w = which - BLADE_SWING; const float mid = lasts * (0.36f + 0.05f * w), d = (t - mid) / (lasts * 0.24f), near = expf(-d * d), tone = 1.25f + 0.17f * w + 0.75f * near - 0.35f * up(t, mid, lasts);
        passed(f, n, (700 + (1900 + 350 * w) * near) / rate, 0.55f, 0);
        v = (1.35f * blade(a, tone, 450 + 2600 * near) + 0.55f * blade(b, tone * 1.51f, 400 + 2200 * near) + 0.34f * f->band) * near;
    } else if (which < BLADES_DIE) {                /* a snap, a buzz that dives, and it goes on burning */
        const int w = which - BLADE_CUT; const float fall = expf(-t * (9 - w)); *turn += (110 + (1500 - 260 * w) * fall) / rate;
        passed(f, n, (2600 + 2200 * fall) / rate, 0.45f, &above); const float spits = fabsf(hiss()) > 0.985f - 0.02f * fall ? 1 : 0; a->soft.band += (spits - a->soft.band) * 0.09f;
        v = 0.75f * above * expf(-t * 60) + 0.62f * sinf(TURN * *turn + (1.5f + 5 * fall) * sinf(TURN * *turn * 1.41f)) * expf(-t * 6.5f)
          + (0.16f + 1.5f * a->soft.band) * f->band * expf(-t * (3.4f - 0.5f * w)) + 0.85f * sinf(TURN * (54 * t + 5.5f * (1 - expf(-t * 22)))) * expf(-t * 9);
        v = tanhf(1.5f * v) * 0.8f;
    } else {                                        /* the power goes: a long way down */
        const float down = expf(-t * 2.6f); *turn += (34 + 420 * down) / rate; passed(f, n, (300 + 1500 * down) / rate, 0.6f, 0);
        v = tanhf(1.4f * (0.6f * sinf(TURN * *turn + 2.4f * down * sinf(TURN * *turn * 0.5f)) + 0.45f * blade(a, 0.25f + 1.6f * down, 300 + 1700 * down) + 0.12f * f->band)) * 0.8f;
    }
    return v * up(t, 0, 0.004f) * (1 - up(t, lasts - (which == BLADES_HUM ? 1.6f : lasts * 0.35f), lasts)) * (which == BLADES_HUM ? up(t, 0, 0.5f) : 1);
}
/* ---- the second way: as it was done for films ---- */
static float then(const float* s, int n, float at) { if (at < 0 || at >= n - 1) return 0; const int i = (int)at; return s[i] + (s[i + 1] - s[i]) * (at - i); }
/* it passes at `mid` seconds, near for about `width`, `far` seconds of sound away: the shorter and the farther, the more its pitch bends */
static float passing(const float* s, int n, float t, float mid, float width, float far, float higher) {
    const float x = (t - mid) / width, away = sqrtf(1 + x * x); return then(s, n, (0.10f + t * higher - far * (away - 1)) * RATE) / (away * sqrtf(away));
}
static void makes(int which, float* out, int n, const float* s, int count, int dark) {
    Filter f = {0}, g = {0}; float turn = 0, crack = 0; Drift fast = {0}, arc = {0}; const float lasts = (float)n / RATE, step = 1.0f / RATE, low = dark ? 0.84f : 1;
    for (int i = 0; i < n; i++) {
        const float t = i * step, end = 1 - up(t, lasts * 0.7f, lasts); float v = 0, above = 0;
        if (which == BLADES_LIGHT) {                /* a snap, and the hum climbs to its pitch and past it */
            const float at = 0.42f * t + 0.9f * t * t - 0.33f * t * t * t, grows = up(t, 0.02f, 0.22f); passes(&f, hiss(), (700 + 5200 * up(t, 0, 0.2f)) * step, 0.35f, &above);
            v = 1.15f * then(s, count, at * RATE * 1.25f) * grows * (1 + 0.9f * expf(-(t - 0.24f) * (t - 0.24f) * 160)) + 0.55f * above * expf(-t * 70) + 0.42f * f.band * up(t, 0, 0.03f) * expf(-t * 8.5f);
            turn += low * (120 + 760 * up(t, 0, 0.24f)) * step; v += 0.20f * sinf(TURN * turn + 1.6f * sinf(TURN * turn * 0.5f)) * up(t, 0, 0.04f) * (1 - up(t, 0.16f, 0.36f)); v = tanhf(1.3f * v);
        } else if (which < BLADE_CUT) {
            static const float way[3][4] = {{MID1, 0.075f, 0.017f, 1.10f}, {MID2, 0.095f, 0.024f, 1.0f}, {MID3, 0.060f, 0.015f, 1.2f}}; const float* w = way[which - BLADE_SWING]; const float x = (t - w[0]) / w[1], near = 1 / (1 + x * x);
            const float dry = passing(s, count, t, w[0], w[1], w[2], w[3]) + 0.55f * passing(s, count, t - 0.021f, w[0] + 0.035f, w[1] * 1.35f, w[2] * 0.7f, w[3]);        /* and from the wall */
            passes(&f, dry, (420 + 5200 * near) * step, 0.55f, 0); passes(&g, hiss(), (900 + 1500 * near) * step, 0.7f, 0); v = f.low + 0.35f * f.band + 0.10f * near * near * g.band;
        } else if (which < BLADES_DIE) {
            const int w = which - BLADE_CUT; const float hard = expf(-t * (4.6f - 0.9f * w)), jump = 0.10f + t * 1.0f + 0.055f * (1 - expf(-t * 14)); if (fabsf(hiss()) > 0.9990f - 0.004f * hard) crack = 1; crack *= 1 - 420 * step;
            passes(&f, hiss(), (4300 + 1500 * drifts(&arc, 23 * step)) * step, 0.5f, &above); const float shakes = 0.62f + 0.55f * drifts(&fast, 47 * step);
            passes(&g, tanhf((2.6f + 3.4f * hard) * then(s, count, jump * RATE)), (900 + 5200 * hard) * step, 0.5f, 0);
            v = 0.95f * above * expf(-t * 85) + (0.75f * g.low + 0.45f * g.band) * shakes * hard + (0.30f * shakes + 0.95f * crack) * f.band * expf(-t * (3.0f - 0.5f * w)) + 0.75f * sinf(TURN * (50 * t + 4.5f * (1 - expf(-t * 24)))) * expf(-t * 11);
            v = tanhf(1.25f * v);
        } else {                                    /* what the blades burnt goes out: steam, and the hum lower for a moment */
            passes(&f, hiss(), (5200 - 3600 * up(t, 0, lasts)) * step, 0.9f, 0); if (fabsf(hiss()) > 0.9994f) crack = 1; crack *= 1 - 380 * step;
            v = (0.22f + 0.8f * crack) * f.band * up(t, 0, 0.12f) * expf(-t * 2.2f) + 0.8f * then(s, count, (0.1f + 0.62f * t) * RATE) * up(t, 0, 0.08f) * expf(-t * 1.9f);
        }
        out[i] = v * up(t, 0, 0.003f) * end;
    }
    if (which < BLADES_DIE) for (int i = 0; i < n; i++) {        /* a room, small and hard */
        static const float back[3][2] = {{0.0297f, 0.20f}, {0.0411f, 0.15f}, {0.0673f, 0.09f}};
        for (int k = 0; k < 3; k++) { const int j = i - (int)(back[k][0] * RATE); if (j >= 0) out[i] += back[k][1] * out[j]; }
        out[i] *= 1 - up(i * step, lasts * 0.85f, lasts);
    }
}
/* ---- and the two together ---- */
/* as a throat says it: a hollow that opens as the blade is near, and a copy so close behind that they cancel here and there, wandering */
static void says(int which, float* out, int n) {
    if (which < BLADE_SWING || which >= BLADES_DIE) return;
    const float mid = which < BLADE_CUT ? MIDS[which - BLADE_SWING] : 0.05f, wide = which < BLADE_CUT ? 0.085f : 0.16f; float* was = malloc(n * sizeof *was); memcpy(was, out, n * sizeof *was); Filter one = {0}, two = {0}, three = {0};
    for (int i = 0; i < n; i++) {
        const float t = (float)i / RATE, x = (t - mid) / wide, near = expf(-x * x), late = (0.0009f + 0.0052f * (1 - near)) * RATE, v = was[i] + 0.75f * then(was, n, i - late);
        out[i] = 0.42f * v + 0.95f * passes(&one, v, (290 + 520 * near) / RATE, 0.16f, 0) + 0.60f * passes(&two, v, (720 + 1250 * near) / RATE, 0.14f, 0) + 0.20f * passes(&three, v, (2300 + 700 * near) / RATE, 0.15f, 0);
    }
    free(was);
}
/* a steel cable that is struck: the high tones run along it faster than the low ones, so each blow arrives as a dive */
static float cable(float t) {
    float v = 0;
    for (int k = 0; k < 4; k++) { const float s = t - 0.052f * k, far = 1 + 1.7f * k; if (s > 0.0008f) v += sinf(TURN * 2 * 58 * sqrtf(s * far)* 1.9f) * expf(-s * 9) * up(s, 0.0008f, 0.004f) / far; }
    return v;
}
static const float LASTS[BLADE_SOUNDS] = {0.95f, 15, 0.62f, 0.72f, 0.56f, 0.95f, 1.15f, 1.6f, 1.7f, 0.75f, 0.85f, 1.3f, 0.22f}, FIRST[BLADE_SOUNDS] = {0.85f, 11.5f, 0.40f, 0.46f, 0.52f, 0.85f, 1.0f, 1.25f, 1.7f};
/* what gives a cut its weight, played under it: a crack, a fist that dives from 330 to 58 (a small loudspeaker plays its overtones), and a rumble; the last one is the heaviest */
static void blows(int which, float* out, int n) {
    Filter f = {0}, g = {0}, deep = {0}; float turn = 0;
    for (int i = 0; i < n; i++) {
        const float t = (float)i / RATE; float v, above;
        if (which == BLADES_DRAW) {                 /* the air drawn in before it: a hiss that swells and is cut off */
            const float k = t / LASTS[BLADES_DRAW]; v = 0.8f * passes(&f, hiss(), (500 + 3600 * k * k) / RATE, 0.5f, 0) * k * k * k; out[i] = v * (1 - up(k, 0.94f, 1)); continue;
        }
        const int w = which - BLADE_BLOW; const float h = hiss(); turn += (58 - 5 * w + (270 + 30 * w) * expf(-t * 27)) / RATE;
        const float fist = tanhf(3.2f * sinf(TURN * turn) * expf(-t * (7.5f - 1.9f * w))); passes(&f, h, 2400.0f / RATE, 0.5f, &above); passes(&g, h, 210.0f / RATE, 0.4f, 0);
        v = 1.0f * fist + 0.85f * above * expf(-t * 150) + 0.9f * f.band * expf(-t * 42) + 0.9f * g.band * expf(-t * 13);
        passes(&deep, tanhf(1.5f * v), (1500 + 9000 * expf(-t * 30)) / RATE, 1.1f, 0); out[i] = (0.75f * v + 0.6f * deep.low) * up(t, 0, 0.001f) * (1 - up(t, LASTS[which] * 0.6f, LASTS[which]));
    }
}
static void evens(float* s, int n, float loud) {    /* by how loud it is at its loudest tenth of a second, not by its highest tip */
    float most = 1e-6f; const int part = RATE / 10; for (int i = 0; i + part <= n; i += part / 2) { float sum = 0; for (int k = 0; k < part; k++) sum += s[i + k] * s[i + k]; most = fmaxf(most, sqrtf(sum / part)); }
    for (int i = 0; i < n; i++) s[i] *= loud / most;
}
void* blade_sounds(int kind) {
    static void* bank[BLADE_KINDS]; static const char* const names[] = {"first blades", "both blades", "vwoom blades"}; short* made[BLADE_SOUNDS]; int counts[BLADE_SOUNDS], rates[BLADE_SOUNDS];
    if (bank[kind]) return bank[kind];
    seed = 4711; motors(); const int count = 3 * RATE; float* still = hums(count, RATE, 0);
    for (int i = 0; i < BLADE_SOUNDS; i++) {
        if (i >= BLADE_BLOW) {
            const int n = counts[i] = (int)(LASTS[i] * RATE); float *raw = malloc(n * sizeof *raw), most = 0.001f; rates[i] = RATE; seed = 277 + i; blows(i, raw, n); made[i] = malloc(n * 2);
            for (int k = 0; k < n; k++) most = fmaxf(most, fabsf(raw[k])); for (int k = 0; k < n; k++) made[i][k] = (short)(tanhf(1.6f * raw[k] / most) / tanhf(1.6f) * 29000);
            free(raw); continue;
        }
        const int hum = i == BLADES_HUM, r = rates[i] = kind == 0 ? FIRST_RATE : hum ? HUM_RATE : RATE; const float lasts = hum && kind ? LASTS[i] : FIRST[i]; const int early = (int)(lasts * FIRST_RATE), n = counts[i] = kind ? (int)(LASTS[i] * r) : early;
        float *old = malloc(early * sizeof *old), *raw = malloc(n * sizeof *raw), *film = 0, most = 0.001f, turn = 0; Blade a = {{0}}, b = {{0, 0.3f, 0.6f}}; Filter f = {0};
        seed = 77 + i; for (int k = 0; k < early; k++) old[k] = first(i, (float)k / FIRST_RATE, lasts, &a, &b, &f, &turn);
        for (int k = 0; k < n; k++) raw[k] = kind ? then(old, early, (float)k * FIRST_RATE / r) : old[k];
        free(old); if (kind) evens(raw, n, 1);
        if (kind) {
            seed = 177 + i; if (hum) film = hums(n, r, 0); else makes(i, film = malloc(n * sizeof *film), n, still, count, 0);
            static const float share[BLADE_SOUNDS] = {0.7f, 0.8f, 0.75f, 0.75f, 0.75f, 0.6f, 0.6f, 0.6f, 0.35f}; evens(film, n, share[i]);
            for (int k = 0; k < n; k++) raw[k] += film[k] * (hum ? up((float)k / r, 0.05f, 0.5f) * (1 - up((float)k / r, LASTS[i] - 2, LASTS[i])) : 1);
            free(film);
        }
        if (kind == 2) { says(i, raw, n); evens(raw, n, 1); if (i >= BLADE_CUT && i < BLADES_DIE) for (int k = 0; k < n; k++) raw[k] += 0.9f * cable((float)k / r); }
        for (int k = 0; k < n; k++) most = fmaxf(most, fabsf(raw[k]));
        const float push = hum ? 1 : 1.5f; made[i] = malloc(n * 2); for (int k = 0; k < n; k++) made[i][k] = (short)((kind ? tanhf(push * raw[k] / most) / tanhf(push) : raw[k] / most) * 29000);       /* all as loud as can be: how loud each is played says src/saber.h */
        free(raw);
    }
    bank[kind] = sound_bank_made(names[kind], made, counts, rates, BLADE_SOUNDS);
    for (int i = 0; i < BLADE_SOUNDS; i++) free(made[i]);
    free(still); return bank[kind];
}
int blades_by_turns(void) { static int turn; return (turn++ + 2) % 3; }
