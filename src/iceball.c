/* The ball of ice in Frost's second fatality (src/ice_grenade.h), drawn by ourselves: the discs only have Sub-Zero's flying freeze, a smooth capsule that is open behind, and
   up close that looks like snow. This one is a cut lump of clear ice. The facets on its far side are seen through it, cracks run through the middle, and splinters gather round it.
   Everything here follows from where the ball is and how old it is, so nothing has to be kept for the next picture. */
#include "assets.h"
#include "iceball.h"
#include "scene.h"
#include <math.h>
#include <string.h>

enum { FACETS = 26, CORNERS = 14, SIDE = 128, SPLINTERS = 34, TRAIL = 14 };
typedef struct V { float x, y, z; } V;
static struct { V out, middle, corner[CORNERS]; int count; float dull; } facet[FACETS];
static unsigned char cracks[SIDE * SIDE * 4], soft[32 * 32 * 4]; static int made;

static V add(V a, V b, float k) { return (V){a.x + b.x * k, a.y + b.y * k, a.z + b.z * k}; }
static float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V cross(V a, V b) { return (V){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static V unit(V a) { float l = sqrtf(dot(a, a)); return l > 1e-6f ? (V){a.x / l, a.y / l, a.z / l} : (V){0, 1, 0}; }
static float smooth(float from, float to, float x) { x = (x - from) / (to - from); x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
static float chance(unsigned a, unsigned b) { unsigned h = a * 73856093u ^ b * 19349663u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; return (h & 0xFFFF) / 65536.0f; }
static V anywhere(unsigned a) { float y = chance(a, 1) * 2 - 1, t = chance(a, 2) * 6.2831853f, r = sqrtf(1 - y * y); return (V){r * cosf(t), y, r * sinf(t)}; }
static V spun(V p, V axis, float angle) { float c = cosf(angle), s = sinf(angle); return add(add((V){p.x * c, p.y * c, p.z * c}, cross(axis, p), s), axis, dot(axis, p) * (1 - c)); }

/* Planes all round a middle point; what is inside all of them is the lump, and each facet is what the others leave of its plane. */
static void cut(void) {
    float far[FACETS];
    for (int i = 0; i < FACETS; i++) {
        float y = 1 - (i + 0.5f) * 2 / FACETS, r = sqrtf(1 - y * y), t = i * 2.3999632f;
        facet[i].out = unit(add((V){r * cosf(t), y, r * sinf(t)}, anywhere(i + 90), 0.30f)); far[i] = 0.84f + 0.15f * chance(i, 7); facet[i].dull = chance(i, 8);
    }
    for (int i = 0; i < FACETS; i++) {
        V n = facet[i].out, a = unit(cross(n, fabsf(n.y) < 0.8f ? (V){0, 1, 0} : (V){1, 0, 0})), b = cross(n, a), p[CORNERS + 2], q[CORNERS + 2]; int count = 4;
        for (int c = 0; c < 4; c++) p[c] = add(add((V){n.x * far[i], n.y * far[i], n.z * far[i]}, a, c == 0 || c == 3 ? -3 : 3), b, c < 2 ? -3 : 3);
        for (int j = 0; j < FACETS && count; j++) if (j != i) {
            int left = 0;
            for (int c = 0; c < count; c++) {
                V one = p[c], two = p[(c + 1) % count]; float in = far[j] - dot(one, facet[j].out), next = far[j] - dot(two, facet[j].out);
                if (in >= 0 && left < CORNERS) q[left++] = one;
                if ((in >= 0) != (next >= 0) && left < CORNERS) q[left++] = add(one, add(two, one, -1), in / (in - next));
            }
            memcpy(p, q, sizeof p); count = left;
        }
        facet[i].count = count; facet[i].middle = (V){0}; memcpy(facet[i].corner, p, count * sizeof *p);
        for (int c = 0; c < count; c++) facet[i].middle = add(facet[i].middle, p[c], 1.0f / count);
    }
}
static void pictures(void) {
    enum { SEEDS = 22 };
    for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) {        /* thin white lines between cells, some much fainter than others, and a few trapped bubbles */
        float one = 9, two = 9, bubble = 0; int a = 0, b = 0;
        float px = (x + 0.5f) / SIDE + 0.025f * sinf(y * 0.21f), py = (y + 0.5f) / SIDE + 0.025f * sinf(x * 0.17f + 1);
        for (int i = 0; i < SEEDS; i++) {
            float dx = fabsf(px - chance(i, 21)), dy = fabsf(py - chance(i, 22)); dx = fminf(dx, fabsf(1 - dx)); dy = fminf(dy, fabsf(1 - dy)); float d = sqrtf(dx * dx + dy * dy);
            if (d < one) two = one, b = a, one = d, a = i; else if (d < two) two = d, b = i;
        }
        for (int i = 0; i < 26; i++) { float dx = (x + 0.5f) / SIDE - chance(i, 23), dy = (y + 0.5f) / SIDE - chance(i, 24), r = 0.006f + 0.012f * chance(i, 25); bubble += 0.6f * smooth(r, r * 0.4f, sqrtf(dx * dx + dy * dy)); }
        float line = two - one, much = chance(a * b, a + b), v = (0.25f + 0.75f * much) * expf(-line * line * 9000) + 0.16f * much * expf(-line * 22) + bubble;
        unsigned char* p = &cracks[(y * SIDE + x) * 4]; p[0] = p[1] = p[2] = 255; p[3] = 255 * fminf(v, 1);
    }
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
        float dx = (x + 0.5f) / 16 - 1, dy = (y + 0.5f) / 16 - 1, left = 1 - sqrtf(dx * dx + dy * dy); unsigned char* p = &soft[(y * 32 + x) * 4];
        p[0] = p[1] = p[2] = 255; p[3] = left > 0 ? 255 * left * left * (3 - 2 * left) : 0;
    }
}

typedef struct Dye { V color; float much; } Dye;
static void put(SpriteVertex* v, V at, float u, float w, Dye d) {
    memset(v, 0, sizeof *v); v->pos[0] = at.x; v->pos[1] = at.y; v->pos[2] = at.z; v->uv[0] = u; v->uv[1] = w;
    v->color[0] = 255 * fminf(1, fmaxf(0, d.color.x)); v->color[1] = 255 * fminf(1, fmaxf(0, d.color.y)); v->color[2] = 255 * fminf(1, fmaxf(0, d.color.z)); v->color[3] = 255 * fminf(1, fmaxf(0, d.much));
}
static void draw(const unsigned char* picture, int side, int light, const SpriteVertex v[4]) { sprite_pixels(0, picture, side, side, 0x3300, 5, light ? 2 : 6, v); }
static void spot(V at, V right, V up, float wide, float high, V color, float much) {
    SpriteVertex v[4]; Dye d = {color, much}; if (much < 0.004f) return;
    put(&v[0], add(add(at, right, -wide), up, -high), 0, 1, d); put(&v[1], add(add(at, right, -wide), up, high), 0, 0, d); put(&v[2], add(add(at, right, wide), up, high), 1, 0, d); put(&v[3], add(add(at, right, wide), up, -high), 1, 1, d);
    draw(soft, 32, 1, v);
}
static void line(V a, V b, V eye, float wide, Dye one, Dye two) {      /* bright in the middle, nothing at its sides */
    V side = unit(cross(add(b, a, -1), add(eye, a, -1))); SpriteVertex v[4]; Dye none[2] = {{one.color, 0}, {two.color, 0}};
    for (int s = -1; s <= 1; s += 2) { put(&v[0], a, 0, 0, one); put(&v[1], add(a, side, s * wide), 0, 0, none[0]); put(&v[2], add(b, side, s * wide), 0, 0, none[1]); put(&v[3], b, 0, 0, two); draw(0, 0, 1, v); }
}
static void splinter(V at, V along, V eye, float length, float wide, V color, float much) {      /* a sliver of ice: a long diamond, one half in the light */
    V side = unit(cross(along, add(eye, at, -1))); SpriteVertex v[4]; Dye lit = {color, much}, dim = {{color.x * 0.35f, color.y * 0.6f, color.z * 0.8f}, much * 0.8f};
    for (int s = -1; s <= 1; s += 2) { Dye d = s < 0 ? lit : dim; put(&v[0], add(at, along, -length), 0, 0, d); put(&v[1], add(add(at, along, length * 0.2f), side, s * wide), 0, 0, d); put(&v[2], add(at, along, length), 0, 0, d); put(&v[3], add(at, along, length * 0.2f), 0, 0, d); draw(0, 0, 0, v); }
}

static const V pale = {0.80f, 0.95f, 1}, cold = {0.22f, 0.62f, 1};
/* What the ice mirrors: dark water below, a cold sky above, a bright band between, and a lamp */
static V around(V way, V lamp, float* gleam) {
    float up = smooth(-0.35f, 0.95f, way.y), band = expf(-40 * (way.y - 0.22f) * (way.y - 0.22f)), l = dot(way, lamp);
    *gleam = l > 0 ? powf(l, 26) : 0;
    return (V){0.03f + 0.42f * up + 0.35f * band, 0.17f + 0.55f * up + 0.32f * band, 0.34f + 0.56f * up + 0.22f * band};
}

void ice_ball_draw(const float r[3], const float u[3], const float e[3]) {
    IceBall ball; if (!ice_ball_now(&ball)) return;
    if (!made) cut(), pictures(), made = 1;
    const V right = {r[0], r[1], r[2]}, up = {u[0], u[1], u[2]}, eye = {e[0], e[1], e[2]}, at = {ball.at[0], ball.at[1], ball.at[2]}, from = {ball.from[0], ball.from[1], ball.from[2]}, axis = unit((V){ball.axis[0], ball.axis[1], ball.axis[2]});
    const V sight = unit(add(eye, at, -1)), lamp = unit(add(add(sight, up, 1.1f), right, -0.7f)); const float size = ball.size, here = ball.fade;
    /* behind it in the air: a thin cold streak that thins out, and splinters that fall from it */
    if (ball.flown > 0) {
        V way = add(at, from, -1); float reach = sqrtf(dot(way, way));
        for (int i = 0; i < TRAIL; i++) {
            float a = i / (float)TRAIL, b = (i + 1) / (float)TRAIL; Dye one = {cold, 0.55f * a * a * here}, two = {cold, 0.55f * b * b * here}; V drop = {0, -0.0022f * (1 - here) * 30, 0};
            line(add(add(from, way, a), drop, 1 - a), add(add(from, way, b), drop, 1 - b), eye, size * (0.25f + 0.65f * b) * (2 - here), one, two);
            one.color = two.color = pale; one.much *= 0.8f; two.much *= 0.8f; line(add(from, way, a), add(from, way, b), eye, size * 0.22f * b, one, two);
        }
        for (int i = 0; i < 30; i++) {
            float place = chance(i, 41), age = (ball.flown - place) * 18 + (ball.gone); if (age < 0 || age > 34) continue;
            V p = add(add(from, way, place), anywhere(i + 300), size * (0.3f + 0.9f * chance(i, 44)) + 0.004f * age); p.y -= 0.00035f * age * age;
            splinter(p, spun(unit(add(way, anywhere(i + 400), reach * 0.8f)), anywhere(i + 500), age * 0.12f), eye, 0.018f + 0.03f * chance(i, 42), 0.004f + 0.005f * chance(i, 43), pale, 0.9f * smooth(34, 18, age));
        }
    }
    if (ball.gone > 0 || size < 0.004f) return;
    spot(at, right, up, size * 2.6f, size * 2.6f, cold, 0.42f);
    /* while it grows, splinters come in from all sides and turn round it faster the closer they are */
    for (int i = 0; i < SPLINTERS && ball.draws > 0; i++) {
        float life = 26 + 16 * chance(i, 31), t = ball.age / life + chance(i, 32), k = t - floorf(t); unsigned who = i + 64 * (int)floorf(t); V start = anywhere(who + 700);
        if (ball.age / life < k) continue;       /* it would have set out before there was a ball */
        float far = size + (0.16f + 0.34f * chance(who, 33)) * (1 - k) * (1 - k * k); V p = spun(start, unit(add((V){0, 1, 0}, anywhere(who), 0.4f)), 3.2f * k * k), q = spun(start, unit(add((V){0, 1, 0}, anywhere(who), 0.4f)), 3.2f * k * k + 0.15f);
        splinter(add(at, p, far), unit(add(q, p, -0.98f)), eye, 0.014f + 0.022f * chance(who, 34), 0.0035f + 0.004f * chance(who, 35), pale, ball.draws * smooth(0, 0.25f, k) * smooth(1, 0.9f, k));
    }
    V c[FACETS][CORNERS], m[FACETS], n[FACETS];
    for (int i = 0; i < FACETS; i++) {
        n[i] = spun(facet[i].out, axis, ball.turn); m[i] = add(at, spun(facet[i].middle, axis, ball.turn), size);
        for (int k = 0; k < facet[i].count; k++) c[i][k] = add(at, spun(facet[i].corner[k], axis, ball.turn), size);
    }
    for (int near = 0; near < 2; near++) {
        for (int pass = 0; pass < 3; pass++) for (int i = 0; i < FACETS; i++) {         /* the ice itself, the cracks in it, its edges */
            V look = unit(add(eye, m[i], -1)); int count = facet[i].count; if ((dot(n[i], look) > 0) != near || count < 3) continue;
            Dye d[CORNERS + 1];
            for (int k = 0; k <= count; k++) {
                V p = k < count ? c[i][k] : m[i], round = unit(add(p, at, -1)), bent = unit(add(n[i], round, near ? 0.55f : 0.9f)), sees = unit(add(eye, p, -1)); if (!near) bent = (V){-bent.x, -bent.y, -bent.z};
                float facing = fmaxf(0, dot(bent, sees)), rim = (1 - facing) * (1 - facing), gleam; V back = add((V){-sees.x, -sees.y, -sees.z}, bent, 2 * dot(bent, sees)), color = around(back, lamp, &gleam);
                float cut_light = 0.75f + 0.5f * facet[i].dull;
                d[k].color = add((V){color.x * cut_light, color.y * cut_light, color.z * cut_light}, (V){1, 1, 1}, gleam * 0.9f + 0.25f * rim);
                d[k].much = near ? 0.26f + 0.22f * facet[i].dull + 0.55f * rim + gleam : 0.88f;
            }
            for (int k = 0; k < count; k++) {
                int next = (k + 1) % count; SpriteVertex v[4];
                if (pass == 0) { put(&v[0], m[i], 0, 0, d[count]); put(&v[1], c[i][k], 0, 0, d[k]); put(&v[2], c[i][next], 0, 0, d[next]); v[3] = v[2]; draw(0, 0, 0, v); }
                if (pass == 1) {
                    Dye w = {pale, (near ? 0.30f : 0.40f) + 0.6f * ball.cracked}; V a = unit(cross(facet[i].out, (V){0.3f, 1, 0.2f})), b = cross(facet[i].out, a); float off = facet[i].dull;
#define ON(p) 0.5f + off + 0.42f * dot(p, a), 0.5f + off * 3 + 0.42f * dot(p, b)
                    put(&v[0], m[i], ON(facet[i].middle), w); put(&v[1], c[i][k], ON(facet[i].corner[k]), w); put(&v[2], c[i][next], ON(facet[i].corner[next]), w); v[3] = v[2]; draw(cracks, SIDE, 1, v);
                }
                if (pass == 2) {        /* an edge glints where it turns to the lamp, and is hardly there elsewhere */
                    V one = unit(add(c[i][k], at, -1)), two = unit(add(c[i][next], at, -1)); float a = fmaxf(0, dot(one, lamp)), b = fmaxf(0, dot(two, lamp)), all = near ? 0.10f : 0.05f, more = near ? 0.55f : 0.15f;
                    line(c[i][k], c[i][next], eye, size * 0.022f, (Dye){pale, all + more * a * a * a}, (Dye){pale, all + more * b * b * b}); }
            }
        }
        if (!near) {          /* the cold light in the middle, brighter once she has pressed it together */
            spot(at, right, up, size * 0.8f, size * 0.8f, cold, 0.45f + 0.4f * ball.cracked); spot(at, right, up, size * 0.35f, size * 0.35f, pale, 0.3f + 0.5f * ball.cracked);
        }
    }
    /* a corner that comes past the lamp flashes */
    for (int i = 0; i < FACETS; i++) if (facet[i].count) {
        V p = c[i][0], out = unit(add(p, at, -1)); float flash = powf(fmaxf(0, dot(out, lamp)), 24) * (0.6f + 0.4f * sinf(ball.age * 0.5f + i));
        if (flash < 0.05f) continue;
        spot(p, right, up, size * 0.9f * flash, size * 0.035f, pale, flash); spot(p, right, up, size * 0.035f, size * 0.9f * flash, pale, flash); spot(p, right, up, size * 0.16f, size * 0.16f, pale, flash);
    }
}
