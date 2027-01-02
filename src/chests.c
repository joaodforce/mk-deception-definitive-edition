/* Light in Konquest's chests: gold through the seam below the lid of a golden one, silver from a common one. Ours: on the discs they are
   plain. A closed chest shines, one that opens lets its light out, and one that stands open was emptied and is dark. */
#include "game/game_info.h"
#include "game/konquest.h"
#include "game/konquest_pdata.h"
#include "runtime/mk_obj.h"
#include "scene.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

extern int mode_of_play, exec_tick_ctr;
extern int native_glowing_chests(void), get_game_state(void);
extern float konquest_hour(void);
extern int native_in_a_room(void);
extern MkObj* konquest_hero(void);

enum { ROOM = 24, MOTES = 6 };
#define FAR 38.0f
static struct Chest { const MkObj* object; float right[3], up[3], ahead[3], at[3], closed, bursts; int gold; } chests[ROOM];
static int count;
static const float shine[2][3] = {{0.74f, 0.86f, 1.0f}, {1.0f, 0.70f, 0.24f}};

int chest_kind(const char* picture) { return !strcasecmp(picture, "chestgold") ? 2 : !strcasecmp(picture, "chestmetal") ? 1 : 0; }
void chests_begin(void) { count = 0; }

static float smooth(float from, float to, float v) { v = (v - from) / (to - from); v = v < 0 ? 0 : v > 1 ? 1 : v; return v * v * (3 - 2 * v); }
static float chance(unsigned a, unsigned b) { unsigned h = a * 73856093u ^ b * 19349663u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; return (h & 0xFFFF) / 65536.0f; }
static void place(const struct Chest* k, float x, float y, float z, float to[3]) { for (int c = 0; c < 3; c++) to[c] = k->at[c] + k->right[c] * x + k->up[c] * y + k->ahead[c] * z; }
static float breath(const struct Chest* k) { return 0.88f + 0.12f * sinf(exec_tick_ctr * 0.028f + k->at[0] * 1.7f + k->at[2]); }

/* The lower part of a chest that is in sight, in the world. */
void chest_seen(SceneLights* s, MkObj* object, int kind, const float right[3], const float up[3], const float ahead[3], const float at[3]) {
    MkSobj* lid = obj_find_sobj_by_id(object, 10); struct Chest* k = &chests[count];
    if (count == ROOM || !lid || !native_glowing_chests() || hypotf(at[0] - s->eye_from[0], at[2] - s->eye_from[2]) > FAR) return;
    float turned = lid->ang.x, open;
    open = turned < 0.01f ? 0 : (6.2831855f - turned) / 2.3561945f; open = open < 0 ? 0 : open > 1 ? 1 : open;
    if (open > 0.985f) return;
    if (getenv("MKD_CHEST_SAY") && exec_tick_ctr % 20 == 0) printf("chest %d: kind %d at %.1f %.1f %.1f, lid %.2f, state %x\n", exec_tick_ctr, kind, at[0], at[1], at[2], open, get_game_state());
    k->object = object; k->gold = kind == 2; k->closed = 1 - smooth(0, 0.35f, open); k->bursts = sinf(3.1415927f * sqrtf(open));
    memcpy(k->right, right, 12); memcpy(k->up, up, 12); memcpy(k->ahead, ahead, 12); memcpy(k->at, at, 12); count++;
    if (s->lantern_count == 128) return;
    float *l = s->lantern[s->lantern_count], *color = s->lantern_color[s->lantern_count], hour = konquest_hour(), day = hour < 12 ? smooth(5.5f, 7.5f, hour) : smooth(18.5f, 16.5f, hour);
    if (native_in_a_room()) day = 0;       /* daylight does not reach it there */
    s->lantern_count++;
    place(k, 0, 0.55f, 0, l); l[3] = 3.4f + 1.4f * k->bursts;
    for (int c = 0; c < 3; c++) color[c] = shine[k->gold][c] * ((1.0f - 0.55f * day) * breath(k) * k->closed + 0.9f * k->bursts);
}

static unsigned char glow[32 * 32 * 4];
static void quad(const unsigned char* picture, float p[4][3], const float color[3], const float strength[4]) {
    SpriteVertex v[4]; memset(v, 0, sizeof v);
    for (int i = 0; i < 4; i++) {
        memcpy(v[i].pos, p[i], 12); v[i].uv[0] = i == 1 || i == 2; v[i].uv[1] = i < 2;
        for (int c = 0; c < 3; c++) v[i].color[c] = (unsigned char)(255 * color[c]);
        v[i].color[3] = (unsigned char)(255 * fminf(1, fmaxf(0, strength[i])));
    }
    sprite_pixels(0, picture, picture ? 32 : 0, picture ? 32 : 0, 0x3300, 5, 2, v);
}
static void spot(const float at[3], const float right[3], const float up[3], float half, const float color[3], float strength) {
    static const float sides[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}; float p[4][3], all[4] = {strength, strength, strength, strength};
    if (strength < 0.01f) return;
    for (int i = 0; i < 4; i++) for (int c = 0; c < 3; c++) p[i][c] = at[c] + half * (right[c] * sides[i][0] + up[c] * sides[i][1]);
    quad(glow, p, color, all);
}

/* All around the rim: a thin bright line in the seam, and light that comes out of it and fades. */
static void seam(const struct Chest* k, float much) {
    enum { FANS = 5 };
    static const float rim[4][2] = {{-0.492f, 0.302f}, {0.492f, 0.302f}, {0.492f, -0.302f}, {-0.492f, -0.302f}}, fans[FANS][3] = {{0.10f, 0.17f, 0.20f}, {0.19f, 0.10f, 0.26f}, {0.23f, 0.0f, 0.26f}, {0.19f, -0.10f, 0.26f}, {0.10f, -0.16f, 0.20f}};      /* how far out and up, and how strong */
    const float* color = shine[k->gold]; float core[3]; for (int c = 0; c < 3; c++) core[c] = 0.45f + 0.55f * color[c];
    for (int i = 0; i < 8; i++) {       /* each side in two halves: weaker at the corners, where a sharp edge would show */
        const float *one = rim[i / 2], *two = rim[(i / 2 + 1) & 3], half[2] = {(one[0] + two[0]) / 2, (one[1] + two[1]) / 2}, *a = i & 1 ? half : one, *b = i & 1 ? two : half; float p[4][3], line[4];
        const float *side = i / 2 & 1 ? &one[0] : &one[1]; float s = *side > 0 ? 1 : -1, l = i & 1 ? 1 : 0.5f, r = i & 1 ? 0.5f : 1; int across = i / 2 & 1;       /* which way is out */
#define TO(v, far, along, y, to) place(k, (v)[0] + (across ? s * (far) : (v) == half ? 0 : (v)[0] > 0 ? along : -(along)), y, (v)[1] + (!across ? s * (far) : (v) == half ? 0 : (v)[1] > 0 ? along : -(along)), to)
        line[0] = line[3] = much * l; line[1] = line[2] = much * r;
        TO(a, 0.006f, 0.006f, 0.425f, p[0]); TO(b, 0.006f, 0.006f, 0.425f, p[1]); TO(b, 0.006f, 0.006f, 0.438f, p[2]); TO(a, 0.006f, 0.006f, 0.438f, p[3]);
        quad(0, p, core, line);
        for (int f = 0; f < FANS; f++) {
            float from = fans[f][2] * much, out = fans[f][0], fade[4] = {from * (l - 0.2f), from * (r - 0.2f), 0, 0};
            TO(a, 0.004f, 0.004f, 0.432f, p[0]); TO(b, 0.004f, 0.004f, 0.432f, p[1]); TO(b, out, out * 0.5f, 0.432f + fans[f][1], p[2]); TO(a, out, out * 0.5f, 0.432f + fans[f][1], p[3]);
            quad(0, p, color, fade);
        }
    }
}

void chests_draw(const float right[3], const float up[3], const float eye[3], const float ahead[3]) {
    if (mode_of_play != 7 || !konquest_pdata || !konquest_hero()) return;
    if (!glow[16 * 128 + 67]) for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
        float u = (x - 15.5f) / 15.5f, v = (y - 15.5f) / 15.5f, d = 1 - sqrtf(u * u + v * v); unsigned char* p = &glow[(y * 32 + x) * 4];
        p[0] = p[1] = p[2] = 255; p[3] = (unsigned char)(255 * (d > 0 ? d * d * (3 - 2 * d) : 0));
    }
    for (int i = 0; i < count; i++) {
        const struct Chest* k = &chests[i]; float d = 0, t = exec_tick_ctr / 60.0f, at[3], much; unsigned who = (unsigned)(int)(k->at[0] * 8) * 31u + (unsigned)(int)(k->at[2] * 8);
        for (int c = 0; c < 3; c++) d += (k->at[c] - eye[c]) * ahead[c];
        much = smooth(FAR, FAR * 0.6f, d) * breath(k);
        if (d < 0.2f || much < 0.01f) continue;
        if (k->closed > 0.01f) seam(k, much * k->closed);
        if (k->bursts > 0.01f) for (int n = 0; n < 9; n++) {       /* light above the koins, in layers that lie flat, so that nothing cuts through them */
            float y = 0.45f + 0.075f * n, wide = 0.62f + 0.03f * n, deep = 0.46f + 0.03f * n, fades = 0.30f * much * k->bursts * (1 - n / 9.0f), p[4][3], all[4] = {fades, fades, fades, fades};
            place(k, -wide, y, deep, p[0]); place(k, wide, y, deep, p[1]); place(k, wide, y, -deep, p[2]); place(k, -wide, y, -deep, p[3]);
            quad(glow, p, shine[k->gold], all);
        }
        for (int n = 0; n < MOTES && k->closed > 0.01f; n++) {       /* a few specks that rise from the seam */
            float lasts = 2.4f + 1.6f * chance(who, n), p = t / lasts + chance(who, n + 50), turn = floorf(p); p -= turn;
            unsigned me = who + n * 101u + (unsigned)turn * 7919u; float side = chance(me, 1) * 2 - 1, sway = 0.04f * sinf(t * 2 + 6 * chance(me, 2));
            if (chance(me, 3) < 0.6f) place(k, side * 0.46f + sway, 0.44f + 0.42f * p, 0.33f + 0.08f * chance(me, 4), at); else place(k, (side > 0 ? 0.52f : -0.52f) + sway, 0.44f + 0.42f * p, 0.28f * (chance(me, 4) * 2 - 1), at);
            spot(at, right, up, 0.022f, shine[k->gold], much * k->closed * smooth(0, 0.15f, p) * smooth(1, 0.5f, p));
        }
    }
}
