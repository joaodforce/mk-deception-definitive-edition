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
enum { RATE = 32000, HUM_RATE = 16000, WAVE = 1024 };
static uint32_t seed;
static float hiss(void) { seed = seed * 1664525u + 1013904223u; return (float)(int32_t)seed / 2147483648.0f; }
static float up(float t, float from, float until) { const float k = t <= from ? 0 : t >= until ? 1 : (t - from) / (until - from); return k * k * (3 - 2 * k); }
typedef struct Filter { float low, band; } Filter;                                  /* what passes below, around and above a pitch */
static float passes(Filter* f, float in, float turn, float width, float* above) {
    const float k = 2 * sinf(fminf(turn, 0.16f) * TURN / 2); f->low += k * f->band; const float high = in - f->low - width * f->band; f->band += k * high; if (above) *above = high; return f->band;
}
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
static float then(const float* s, int n, float at) { if (at < 0 || at >= n - 1) return 0; const int i = (int)at; return s[i] + (s[i + 1] - s[i]) * (at - i); }
/* it passes at `mid` seconds, near for about `width`, `far` seconds of sound away: the shorter and the farther, the more its pitch bends */
static float passing(const float* s, int n, float t, float mid, float width, float far, float higher) {
    const float x = (t - mid) / width, away = sqrtf(1 + x * x); return then(s, n, (0.10f + t * higher - far * (away - 1)) * RATE) / (away * sqrtf(away));
}
static void makes(int which, float* out, int n, const float* s, int count, int dark) {
    Filter f = {0}, g = {0}, h = {0}; float turn = 0, crack = 0; Drift fast = {0}, arc = {0}; const float lasts = (float)n / RATE, step = 1.0f / RATE, low = dark ? 0.84f : 1;
    for (int i = 0; i < n; i++) {
        const float t = i * step, end = 1 - up(t, lasts * 0.7f, lasts); float v = 0, above = 0;
        if (which == BLADES_LIGHT) {                /* a snap, and the hum climbs to its pitch and past it */
            const float at = 0.42f * t + 0.9f * t * t - 0.33f * t * t * t, grows = up(t, 0.02f, 0.22f); passes(&f, hiss(), (700 + 5200 * up(t, 0, 0.2f)) * step, 0.35f, &above);
            v = 1.15f * then(s, count, at * RATE * 1.25f) * grows * (1 + 0.9f * expf(-(t - 0.24f) * (t - 0.24f) * 160)) + 0.55f * above * expf(-t * 70) + 0.42f * f.band * up(t, 0, 0.03f) * expf(-t * 8.5f);
            turn += low * (120 + 760 * up(t, 0, 0.24f)) * step; v += 0.20f * sinf(TURN * turn + 1.6f * sinf(TURN * turn * 0.5f)) * up(t, 0, 0.04f) * (1 - up(t, 0.16f, 0.36f)); v = tanhf(1.3f * v);
        } else if (which < BLADE_CUT) {
            static const float way[3][4] = {{0.23f, 0.075f, 0.017f, 1.10f}, {0.28f, 0.095f, 0.024f, 1.0f}, {0.20f, 0.060f, 0.015f, 1.2f}}; const float* w = way[which - BLADE_SWING]; const float x = (t - w[0]) / w[1], near = 1 / (1 + x * x);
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
void* blade_sounds(int dark) {
    static void* bank[2]; static const float lasts[BLADE_SOUNDS] = {0.95f, 15, 0.62f, 0.72f, 0.56f, 0.95f, 1.15f, 1.6f, 1.5f}; short* made[BLADE_SOUNDS]; int counts[BLADE_SOUNDS], rates[BLADE_SOUNDS]; dark = dark != 0;
    if (bank[dark]) return bank[dark];
    seed = 4711; motors(); const int count = 3 * RATE; float* still = hums(count, RATE, dark);
    for (int i = 0; i < BLADE_SOUNDS; i++) {
        const int rate = rates[i] = i == BLADES_HUM ? HUM_RATE : RATE, n = counts[i] = (int)(lasts[i] * rate); float *raw, most = 0.001f; seed = 77 + i;
        if (i == BLADES_HUM) { raw = hums(n, rate, dark); for (int k = 0; k < n; k++) raw[k] *= up((float)k / rate, 0.05f, 0.5f) * (1 - up((float)k / rate, lasts[i] - 2, lasts[i])); }
        else makes(i, raw = malloc(n * sizeof *raw), n, still, count, dark);
        for (int k = 0; k < n; k++) most = fmaxf(most, fabsf(raw[k]));
        made[i] = malloc(n * 2); for (int k = 0; k < n; k++) made[i][k] = (short)(raw[k] / most * 29000);        /* all as loud as can be: how loud each is played says src/saber.h */
        free(raw);
    }
    bank[dark] = sound_bank_made(dark ? "dark blades" : "pulse blades", made, counts, rates, BLADE_SOUNDS);
    for (int i = 0; i < BLADE_SOUNDS; i++) free(made[i]);
    free(still); return bank[dark];
}
int blades_by_turns(void) { static int turn; return turn++ & 1; }
