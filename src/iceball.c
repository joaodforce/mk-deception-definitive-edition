/* The ball of ice in Frost's second fatality (src/ice_grenade.h), drawn by ourselves: the discs only have Sub-Zero's flying freeze, a smooth capsule that is open behind, and
   up close that looks like snow. This one is small and perfectly round and full of energy: a clear shell round a white core, with strands of light that race about in it every way
   at once, wisps and splinters of ice that are pulled in, and in flight the short pointed tail that it has in Mortal Kombat 2.
   Everything here follows from where the ball is and how old it is, so nothing has to be kept for the next picture. */
#include "assets.h"
#include "iceball.h"
#include "scene.h"
#include <math.h>
#include <string.h>

enum { SIDE = 256, STRANDS = 54, PARTS = 10, WISPS = 7, WISP_PARTS = 16, SPLINTERS = 26, TRAIL = 12 };
typedef struct V { float x, y, z; } V;
static unsigned char shell[SIDE * SIDE * 4], soft[32 * 32 * 4]; static int made;

static V add(V a, V b, float k) { return (V){a.x + b.x * k, a.y + b.y * k, a.z + b.z * k}; }
static float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V cross(V a, V b) { return (V){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static V unit(V a) { float l = sqrtf(dot(a, a)); return l > 1e-6f ? (V){a.x / l, a.y / l, a.z / l} : (V){0, 1, 0}; }
static float smooth(float from, float to, float x) { x = (x - from) / (to - from); x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
static float chance(unsigned a, unsigned b) { unsigned h = a * 73856093u ^ b * 19349663u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; return (h & 0xFFFF) / 65536.0f; }
static V anywhere(unsigned a) { float y = chance(a, 1) * 2 - 1, t = chance(a, 2) * 6.2831853f, r = sqrtf(1 - y * y); return (V){r * cosf(t), y, r * sinf(t)}; }
static V spun(V p, V axis, float angle) { float c = cosf(angle), s = sinf(angle); return add(add((V){p.x * c, p.y * c, p.z * c}, cross(axis, p), s), axis, dot(axis, p) * (1 - c)); }

static void pictures(void) {
    for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) {        /* white in the middle, then pale, then blue, and clear and bright at the very edge */
        float dx = (x + 0.5f) * 2 / SIDE - 1, dy = (y + 0.5f) * 2 / SIDE - 1, r = sqrtf(dx * dx + dy * dy) / 0.94f, white = 1 - smooth(0.05f, 0.62f, r), blue = smooth(0.4f, 0.95f, r), rim = expf(-(r - 0.965f) * (r - 0.965f) * 900);
        unsigned char* p = &shell[(y * SIDE + x) * 4]; const float mid[3] = {0.45f, 0.80f, 1}, edge[3] = {0.10f, 0.42f, 0.88f};
        for (int c = 0; c < 3; c++) { float v = mid[c] + (edge[c] - mid[c]) * blue; v += (1 - v) * fmaxf(white, rim * 0.75f); p[c] = 255 * v; }
        p[3] = 255 * smooth(1.0f, 0.975f, r) * fminf(1, 0.52f + 0.45f * white + 0.4f * rim);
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

static const V pale = {0.80f, 0.95f, 1}, cold = {0.27f, 0.68f, 1};
static V across_of(V axis) { return unit(cross(axis, fabsf(axis.y) < 0.8f ? (V){0, 1, 0} : (V){1, 0, 0})); }

void ice_ball_draw(const float r[3], const float u[3], const float e[3]) {
    IceBall ball; if (!ice_ball_now(&ball)) return;
    if (!made) pictures(), made = 1;
    const V right = {r[0], r[1], r[2]}, up = {u[0], u[1], u[2]}, eye = {e[0], e[1], e[2]}, at = {ball.at[0], ball.at[1], ball.at[2]}, from = {ball.from[0], ball.from[1], ball.from[2]};
    const V sight = unit(add(eye, at, -1)); const float size = ball.size, here = ball.fade, clock = ball.turn, tight = ball.tight;
    if (ball.flown > 0) {
        V way = add(at, from, -1), ahead = unit(way); float reach = sqrtf(dot(way, way)), tail = fminf(reach, 0.95f);
        for (int i = 0; i < TRAIL; i++) {       /* a thin cold line stays in the air for a moment */
            float a = i / (float)TRAIL, b = (i + 1) / (float)TRAIL; line(add(from, way, a), add(from, way, b), eye, size * 0.5f * (2 - here), (Dye){cold, 0.30f * a * here}, (Dye){cold, 0.30f * b * here});
        }
        for (int i = 0; i < 30; i++) {
            float place = chance(i, 41), age = (ball.flown - place) * 18 + ball.gone; if (age < 0 || age > 34) continue;
            V p = add(add(from, way, place), anywhere(i + 300), size * (0.3f + 0.9f * chance(i, 44)) + 0.004f * age); p.y -= 0.00035f * age * age;
            splinter(p, spun(unit(add(way, anywhere(i + 400), reach * 0.8f)), anywhere(i + 500), age * 0.12f), eye, 0.015f + 0.024f * chance(i, 42), 0.0035f + 0.004f * chance(i, 43), pale, 0.9f * smooth(34, 18, age));
        }
        if (ball.gone == 0) {       /* and the tail: a flame of cold that comes to a point, with strands wound round it */
            V a = across_of(ahead), b = cross(ahead, a);
            for (int i = 0; i < TRAIL; i++) {
                float s = i / (float)TRAIL, t = (i + 1) / (float)TRAIL; V p = add(at, ahead, -tail * s), q = add(at, ahead, -tail * t);
                line(p, q, eye, size * 1.7f * (1 - s), (Dye){cold, 0.75f * (1 - s)}, (Dye){cold, 0.75f * (1 - t)}); line(p, q, eye, size * 0.75f * (1 - s) * (1 - s), (Dye){pale, 1 - s}, (Dye){pale, 1 - t});
                for (int k = 0; k < 4; k++) {
                    float one = k * 1.5708f + clock * 0.5f + s * 7, two = one + 7.0f / TRAIL, w = size * (1 - s) * 0.95f, z = size * (1 - t) * 0.95f;
                    line(add(add(p, a, w * cosf(one)), b, w * sinf(one)), add(add(q, a, z * cosf(two)), b, z * sinf(two)), eye, size * 0.07f, (Dye){pale, 0.8f * (1 - s)}, (Dye){pale, 0.8f * (1 - t)});
                }
            }
        }
    }
    if (ball.gone > 0) {        /* what it held comes free: a flash, and a ring that runs out from it */
        float k = ball.gone / 16; if (k >= 1) return;
        float left = (1 - k) * (1 - k), wide = 0.12f + 0.95f * sqrtf(k);
        spot(at, right, up, 0.35f + 0.9f * k, 0.35f + 0.9f * k, cold, left); spot(at, right, up, 0.22f + 0.4f * k, 0.22f + 0.4f * k, pale, left);
        for (int i = 0; i < 40; i++) { float a = i * 0.15708f, b = a + 0.15708f; line(add(add(at, right, wide * cosf(a)), up, wide * sinf(a)), add(add(at, right, wide * cosf(b)), up, wide * sinf(b)), eye, 0.03f + 0.05f * k, (Dye){pale, 0.8f * left}, (Dye){pale, 0.8f * left}); }
        return;
    }
    if (size < 0.004f) return;
    const float beats = 1 + 0.06f * sinf(ball.age * 0.55f) + 0.04f * sinf(ball.age * 1.31f);
    spot(at, right, up, size * 3.4f * beats, size * 3.4f * beats, cold, 0.38f + 0.22f * tight);
    for (int i = 0; i < SPLINTERS && ball.draws > 0; i++) {     /* splinters come in from all sides and turn round it faster the closer they are */
        float life = 24 + 14 * chance(i, 31), t = ball.age / life + chance(i, 32), k = t - floorf(t); unsigned who = i + 64 * (int)floorf(t); V start = anywhere(who + 700);
        if (ball.age / life < k) continue;       /* it would have set out before there was a ball */
        float far = size + (0.14f + 0.30f * chance(who, 33)) * (1 - k) * (1 - k * k); V turns = unit(add((V){0, 1, 0}, anywhere(who), 0.4f)), p = spun(start, turns, 3.2f * k * k), q = spun(start, turns, 3.2f * k * k + 0.15f);
        splinter(add(at, p, far), unit(add(q, p, -0.98f)), eye, 0.011f + 0.018f * chance(who, 34), 0.003f + 0.003f * chance(who, 35), pale, ball.draws * smooth(0, 0.25f, k) * smooth(1, 0.9f, k));
    }
    for (int i = 0; i < WISPS && ball.draws > 0; i++) {         /* wisps of cold wind themselves up into it */
        V axis = unit(add(anywhere(i + 60), (V){0, 1, 0}, 0.5f)), a = across_of(axis), b = cross(axis, a), last = {0}; float before = 0, starts = i * 2.4f + clock * 0.26f;
        for (int k = 0; k <= WISP_PARTS; k++) {
            float s = k / (float)WISP_PARTS, out = 1 - s, far = size * (0.98f + 2.1f * out * sqrtf(out)), turn = starts + s * 3.6f, much = ball.draws * 0.75f * s * (0.55f + 0.45f * sinf(clock * 0.5f - s * 5 + i * 1.9f));
            V p = add(add(at, a, far * cosf(turn)), b, far * sinf(turn)); if (k) line(last, p, eye, size * (0.05f + 0.13f * s), (Dye){cold, before}, (Dye){cold, much}), line(last, p, eye, size * 0.045f, (Dye){pale, before}, (Dye){pale, much});
            last = p; before = much;
        }
    }
    for (int near = 0; near < 2; near++) {
        for (int i = 0; i < STRANDS; i++) {        /* each on a circle of its own that slowly tips over, half of them the other way round */
            V axis = spun(anywhere(i + 40), anywhere(i + 140), clock * 0.02f * (1 + chance(i, 51))), a = across_of(axis), b = cross(axis, a), last = {0}; float before = 0;
            float far = size * (i % 4 == 0 ? 0.45f + 0.25f * chance(i, 52) : 0.80f + 0.17f * chance(i, 52)), high = i % 4 == 0 ? 0 : 0.75f * (chance(i, 53) * 2 - 1), ring = sqrtf(1 - high * high);        /* not all go round the middle */
            float head = chance(i, 54) * 6.2831853f + clock * (0.16f + 0.2f * chance(i, 55)) * (i & 1 ? 1 : -1), length = (1.3f + 1.9f * chance(i, 56)) * (i & 1 ? -1 : 1), thin = size * (0.018f + 0.03f * chance(i, 57));
            for (int k = 0; k <= PARTS; k++) {
                float s = k / (float)PARTS, t = head + length * s; V out = add(add((V){axis.x * high, axis.y * high, axis.z * high}, a, ring * cosf(t)), b, ring * sinf(t)), p = add(at, out, far);
                float faces = dot(out, sight), much = (1 - s) * (0.75f + 0.25f * tight) * (near ? smooth(-0.05f, 0.25f, faces) : 0.6f * smooth(0.05f, -0.25f, faces));
                if (k && (much > 0.01f || before > 0.01f)) line(last, p, eye, thin, (Dye){pale, before}, (Dye){pale, much});
                last = p; before = much;
            }
        }
        if (!near) {
            SpriteVertex v[4]; Dye d = {{1, 1, 1}, smooth(0.004f, 0.03f, size)}; const float wide = size / 0.94f;
            put(&v[0], add(add(at, right, -wide), up, -wide), 0, 1, d); put(&v[1], add(add(at, right, -wide), up, wide), 0, 0, d); put(&v[2], add(add(at, right, wide), up, wide), 1, 0, d); put(&v[3], add(add(at, right, wide), up, -wide), 1, 1, d);
            draw(shell, SIDE, 0, v);
            float core = size * (0.55f + 0.3f * tight) * beats; spot(at, right, up, core, core, (V){1, 1, 1}, 0.75f + 0.25f * tight);
        }
    }
    /* light on the glass of the shell, and rays that flicker out of it once it can hardly hold any more */
    spot(add(add(at, up, size * 0.5f), right, -size * 0.42f), right, up, size * 0.26f, size * 0.17f, (V){1, 1, 1}, 0.75f);
    for (int i = 0; i < 7 && tight > 0; i++) {
        unsigned now = (unsigned)(ball.age / 4) * 16 + i; float a = chance(now, 61) * 6.2831853f, long_ = size * (1.3f + 1.5f * chance(now, 62)), k = ball.age / 4 - floorf(ball.age / 4);
        V out = add(add((V){0}, right, cosf(a)), up, sinf(a)); line(add(at, out, size * 0.8f), add(at, out, size * 0.8f + long_), eye, size * 0.09f, (Dye){pale, 0.8f * tight * (1 - k)}, (Dye){cold, 0});
    }
}
