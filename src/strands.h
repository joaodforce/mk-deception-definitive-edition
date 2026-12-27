/* Strands of light drawn by ourselves: for Frost's ball of ice (src/iceball.c) and the rings of Kung Lao's hat (src/hat_rings.c) */
#include "scene.h"
#include <math.h>
#include <string.h>
typedef struct V { float x, y, z; } V;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
static V add(V a, V b, float k) { return (V){a.x + b.x * k, a.y + b.y * k, a.z + b.z * k}; }
static float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V cross(V a, V b) { return (V){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static V unit(V a) { float l = sqrtf(dot(a, a)); return l > 1e-6f ? (V){a.x / l, a.y / l, a.z / l} : (V){0, 1, 0}; }
static float smooth(float from, float to, float x) { x = (x - from) / (to - from); x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
static float chance(unsigned a, unsigned b) { unsigned h = a * 73856093u ^ b * 19349663u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; return (h & 0xFFFF) / 65536.0f; }
static V anywhere(unsigned a) { float y = chance(a, 1) * 2 - 1, t = chance(a, 2) * 6.2831853f, r = sqrtf(1 - y * y); return (V){r * cosf(t), y, r * sinf(t)}; }
static V spun(V p, V axis, float angle) { float c = cosf(angle), s = sinf(angle); return add(add((V){p.x * c, p.y * c, p.z * c}, cross(axis, p), s), axis, dot(axis, p) * (1 - c)); }
typedef struct Dye { V color; float much; } Dye;
static void put(SpriteVertex* v, V at, float u, float w, Dye d) {
    memset(v, 0, sizeof *v); v->pos[0] = at.x; v->pos[1] = at.y; v->pos[2] = at.z; v->uv[0] = u; v->uv[1] = w;
    v->color[0] = 255 * fminf(1, fmaxf(0, d.color.x)); v->color[1] = 255 * fminf(1, fmaxf(0, d.color.y)); v->color[2] = 255 * fminf(1, fmaxf(0, d.color.z)); v->color[3] = 255 * fminf(1, fmaxf(0, d.much));
}
static void line(V a, V b, V eye, float wide, Dye one, Dye two) {      /* bright in the middle, nothing at its sides */
    V side = unit(cross(add(b, a, -1), add(eye, a, -1))); SpriteVertex v[4]; Dye none[2] = {{one.color, 0}, {two.color, 0}};
    for (int s = -1; s <= 1; s += 2) { put(&v[0], a, 0, 0, one); put(&v[1], add(a, side, s * wide), 0, 0, none[0]); put(&v[2], add(b, side, s * wide), 0, 0, none[1]); put(&v[3], b, 0, 0, two); sprite_pixels(0, 0, 0, 0, 0x3300, 5, 2, v); }
}
#pragma clang diagnostic pop
