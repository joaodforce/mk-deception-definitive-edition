/* What Cyrax's two Pulse Blades sound like in his second fatality (src/saber.h). No disc has such sounds, so they are worked out here the first time they are wanted: a hum of slightly
   different tones that beat against each other, a swing in which that hum rises and falls as it passes, a cut that crackles and burns, and a machine that loses its power as he falls apart. Under each cut lies a blow, and before it the air is drawn in: João's choice of several (2026-12-27).
   The blades made as film sounds were, from motors and a television, had less of a voice of their own. */
#include "host_data.h"        /* going back to a moment before leaves all of this as it is */
#include "blade_sounds.h"
#include "msl.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define TURN 6.2831853f
enum { RATE = 22050, BLOW_RATE = 32000 };
static uint32_t seed;
static float hiss(void) { seed = seed * 1664525u + 1013904223u; return (float)(int32_t)seed / 2147483648.0f; }
static float up(float t, float from, float until) { const float k = t <= from ? 0 : t >= until ? 1 : (t - from) / (until - from); return k * k * (3 - 2 * k); }
typedef struct Filter { float low, band; } Filter;                                  /* what passes below, around and above a pitch */
/* `turn` is the pitch as a share of the rate */
static float passes(Filter* f, float in, float turn, float width, float* above) {
    const float k = 2 * sinf(turn * TURN / 2); f->low += k * f->band; const float high = in - f->low - width * f->band; f->band += k * high; if (above) *above = high; return f->band;
}
static float saw(float* at, float pitch) { *at += pitch / RATE; *at -= floorf(*at); return 2 * *at - 1; }
/* the voice of the blade itself, at so many times its own pitch */
typedef struct Blade { float at[4], slow; Filter soft; } Blade;
static float blade(Blade* b, float times, float bright) {
    b->slow += 1.0f / RATE; const float beat = 1 + 0.12f * sinf(TURN * 7 * b->slow);
    const float raw = 0.4f * saw(&b->at[0], 92 * times) + 0.4f * saw(&b->at[1], 93 * times) + 0.25f * saw(&b->at[2], 184 * times) + 0.3f * sinf(TURN * (b->at[3] += 46 * times / RATE));
    if (b->at[3] > 1) b->at[3] -= 1;
    passes(&b->soft, raw, fminf(bright, 3400) / RATE, 0.7f, 0); return beat * b->soft.low;
}
static float one(int which, float t, float lasts, Blade* a, Blade* b, Filter* f, float* turn) {
    float above, v = 0; const float n = hiss();
    if (which == BLADES_LIGHT) {                    /* a spark, a tone that shoots up, and the hum is there */
        const float rise = up(t, 0, 0.32f); passes(f, n, (900 + 3200 * rise) / RATE, 0.5f, &above); *turn += (160 + 900 * rise * rise) / RATE;
        v = 0.55f * above * expf(-t * 26) + 0.5f * f->band * expf(-t * 7) + 0.32f * sinf(TURN * *turn + 2.2f * sinf(TURN * *turn * 0.5f)) * up(t, 0, 0.05f) * (1 - up(t, 0.2f, 0.48f))
          + 0.9f * blade(a, 0.45f + 0.55f * rise + 0.25f * expf(-(t - 0.3f) * (t - 0.3f) * 90), 500 + 1500 * rise) * up(t, 0.02f, 0.25f) * (1 - up(t, 0.45f, lasts));
    } else if (which == BLADES_HUM) v = 0.6f * blade(a, 1, 620) + 0.45f * blade(b, 1.505f, 520);
    else if (which < BLADE_CUT) {                   /* it comes by: louder and higher, then lower and gone */
        const int w = which - BLADE_SWING; const float mid = lasts * (0.36f + 0.05f * w), d = (t - mid) / (lasts * 0.24f), near = expf(-d * d), tone = 1.25f + 0.17f * w + 0.75f * near - 0.35f * up(t, mid, lasts);
        passes(f, n, (700 + (1900 + 350 * w) * near) / RATE, 0.55f, 0);
        v = (1.35f * blade(a, tone, 450 + 2600 * near) + 0.55f * blade(b, tone * 1.51f, 400 + 2200 * near) + 0.34f * f->band) * near;
    } else if (which < BLADES_DIE) {                /* a snap, a buzz that dives, and it goes on burning */
        const int w = which - BLADE_CUT; const float fall = expf(-t * (9 - w)); *turn += (110 + (1500 - 260 * w) * fall) / RATE;
        passes(f, n, (2600 + 2200 * fall) / RATE, 0.45f, &above); const float spits = fabsf(hiss()) > 0.985f - 0.02f * fall ? 1 : 0; a->soft.band += (spits - a->soft.band) * 0.09f;
        v = 0.75f * above * expf(-t * 60) + 0.62f * sinf(TURN * *turn + (1.5f + 5 * fall) * sinf(TURN * *turn * 1.41f)) * expf(-t * 6.5f)
          + (0.16f + 1.5f * a->soft.band) * f->band * expf(-t * (3.4f - 0.5f * w)) + 0.85f * sinf(TURN * (54 * t + 5.5f * (1 - expf(-t * 22)))) * expf(-t * 9);
        v = tanhf(1.5f * v) * 0.8f;
    } else {                                        /* the power goes: a long way down */
        const float down = expf(-t * 2.6f); *turn += (34 + 420 * down) / RATE; passes(f, n, (300 + 1500 * down) / RATE, 0.6f, 0);
        v = tanhf(1.4f * (0.6f * sinf(TURN * *turn + 2.4f * down * sinf(TURN * *turn * 0.5f)) + 0.45f * blade(a, 0.25f + 1.6f * down, 300 + 1700 * down) + 0.12f * f->band)) * 0.8f;
    }
    return v * up(t, 0, 0.004f) * (1 - up(t, lasts - (which == BLADES_HUM ? 1.6f : lasts * 0.35f), lasts)) * (which == BLADES_HUM ? up(t, 0, 0.5f) : 1);
}
static const float LASTS[BLADE_SOUNDS] = {0.85f, 11.5f, 0.40f, 0.46f, 0.52f, 0.85f, 1.0f, 1.25f, 1.7f, 0.75f, 0.85f, 1.3f, 0.22f};
/* what gives a cut its weight, played under it: a crack, a fist that dives from 330 to 58 (a small loudspeaker plays its overtones), and a rumble; the last one is the heaviest */
static void blows(int which, float* out, int n) {
    Filter f = {0}, g = {0}, deep = {0}; float turn = 0;
    for (int i = 0; i < n; i++) {
        const float t = (float)i / BLOW_RATE; float v, above;
        if (which == BLADES_DRAW) {                 /* the air drawn in before it: a hiss that swells and is cut off */
            const float k = t / LASTS[BLADES_DRAW]; v = 0.8f * passes(&f, hiss(), (500 + 3600 * k * k) / BLOW_RATE, 0.5f, 0) * k * k * k; out[i] = v * (1 - up(k, 0.94f, 1)); continue;
        }
        const int w = which - BLADE_BLOW; const float h = hiss(); turn += (58 - 5 * w + (270 + 30 * w) * expf(-t * 27)) / BLOW_RATE;
        const float fist = tanhf(3.2f * sinf(TURN * turn) * expf(-t * (7.5f - 1.9f * w))); passes(&f, h, 2400.0f / BLOW_RATE, 0.5f, &above); passes(&g, h, 210.0f / BLOW_RATE, 0.4f, 0);
        v = 1.0f * fist + 0.85f * above * expf(-t * 150) + 0.9f * f.band * expf(-t * 42) + 0.9f * g.band * expf(-t * 13);
        passes(&deep, tanhf(1.5f * v), fminf(0.16f, (1500 + 9000 * expf(-t * 30)) / BLOW_RATE), 1.1f, 0); out[i] = (0.75f * v + 0.6f * deep.low) * up(t, 0, 0.001f) * (1 - up(t, LASTS[which] * 0.6f, LASTS[which]));
    }
}
void* blade_sounds(void) {
    static void* bank; short* made[BLADE_SOUNDS]; int counts[BLADE_SOUNDS], rates[BLADE_SOUNDS]; if (bank) return bank;
    for (int i = 0; i < BLADE_SOUNDS; i++) {
        const int blow = i >= BLADE_BLOW, rate = rates[i] = blow ? BLOW_RATE : RATE, n = counts[i] = (int)(LASTS[i] * rate); float *raw = malloc(n * sizeof *raw), most = 0.001f, turn = 0; Blade a = {{0}}, b = {{0, 0.3f, 0.6f}}; Filter f = {0};
        seed = blow ? 277 + i : 77 + i; if (blow) blows(i, raw, n); else for (int k = 0; k < n; k++) raw[k] = one(i, (float)k / RATE, LASTS[i], &a, &b, &f, &turn);
        for (int k = 0; k < n; k++) most = fmaxf(most, fabsf(raw[k]));
        made[i] = malloc(n * 2); for (int k = 0; k < n; k++) made[i][k] = (short)((blow ? tanhf(1.6f * raw[k] / most) / tanhf(1.6f) : raw[k] / most) * 29000);        /* all as loud as can be: how loud each is played says src/saber.h */
        free(raw);
    }
    bank = sound_bank_made("pulse blades", made, counts, rates, BLADE_SOUNDS);
    for (int i = 0; i < BLADE_SOUNDS; i++) free(made[i]);
    return bank;
}
