/* Kung Lao's hat does not drop out of nowhere onto his head in Mortal Kombat: Shaolin Monks: a wreath of thin rings lights up where it is going to be, white and then blue, and
   when the hat is there they stay behind in the air and fade. Everything follows from the place and the age, so nothing is kept for the next picture. */
#include "assets.h"
#include "strands.h"
#include "hat_rings.h"

enum { STRANDS = 34, PARTS = 14 };
HatRings hat_rings[MOST_RINGS];
void hat_rings_draw(const float e[3]) {
    const V eye = {e[0], e[1], e[2]}, white = {0.86f, 0.92f, 1}, blue = {0.34f, 0.46f, 1}, violet = {0.36f, 0.30f, 0.86f};
    for (int n = 0; n < MOST_RINGS; n++) {
        const HatRings* h = &hat_rings[n]; const float t = h->age; if (!h->used || t <= 0 || t >= RINGS_LAST) continue;
        const V at = {h->at[0], h->at[1], h->at[2]}, a = {h->right[0], h->right[1], h->right[2]}, b = {h->ahead[0], h->ahead[1], h->ahead[2]}, axis = cross(b, a);
        const float opens = 0.74f + 0.26f * smooth(0, 6, t), left = smooth(0, 3, t) * (1 - smooth(RINGS_LAST * 0.45f, RINGS_LAST, t)), hot = 1 - smooth(5, 19, t), late = smooth(14, 34, t);
        const V glow = add(add((V){0}, blue, 1 - late), violet, late), color = add(add((V){0}, glow, 1 - hot), white, hot);
        for (int i = 0; i < STRANDS; i++) {
            const unsigned who = i + 97 * h->which; const float tip = 0.13f * (chance(who, 1) * 2 - 1), lean = chance(who, 2) * 6.2831853f, far = 0.30f * opens * (0.80f + 0.26f * chance(who, 3)), high = 0.035f * (chance(who, 4) * 2 - 1);
            const float turn = chance(who, 5) * 6.2831853f + 1.5f * (1 - expf(-t / 9)) * (0.6f + 0.8f * chance(who, 6)), length = 1.1f + 2.0f * chance(who, 7), thin = 0.0022f + 0.0026f * chance(who, 8), much = left * (0.45f + 0.55f * chance(who, 9));
            V last = {0}; float before = 0;
            for (int k = 0; k <= PARTS; k++) {
                const float s = k / (float)PARTS, w = turn + length * s, now = much * sinf(3.1415927f * s); const V p = add(add(add(at, a, far * cosf(w)), b, far * sinf(w)), axis, high + far * tip * cosf(w - lean));
                if (k) { line(last, p, eye, thin * 3.2f, (Dye){glow, before * 0.30f}, (Dye){glow, now * 0.30f}); line(last, p, eye, thin, (Dye){color, before}, (Dye){color, now}); }
                last = p; before = now;
            }
        }
    }
}
