/* The pictures of Deadly Alliance's fighters on the character select. tools/deadly_fighters.py brings them; WideGrid in src/screens.cpp and
   game/src/game/pselect.c have their places. */
#include "game/game_info.h"
#include "runtime/plyr_info.h"
#include "runtime/mk_fileinfo.h"
#include "runtime/section.h"
#include "runtime/asset.h"
#include "runtime/image.h"
#include "rw/rwengine.h"
#include "files.h"
#include "input.h"
#include "scene.h"
#include "deadly.h"
#include "bosses.h"
#include "runtime/outlive.h"
#include "game/pselect.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const MkFileEntry mkda_shang_file_table[];
int deadly_here(void) {
    const MkFileEntry* e = mkda_shang_file_table + 1;
    if (getenv("MKD_NO_DEADLY")) return 0;        /* for tests: as without that disc */
    while (e->info && (e->info->name == 0 || strcmp(e->info->name, "da_snake.mko"))) e++;
    return e->info != 0;
}

/* Deadly Alliance's large pictures are 256 by 384 in two pieces and end with the screen. */
enum { SIDE = 376, ACROSS = 60, DOWN = 36, SOFT = 28, SMALL = 128, SMALL_HIGH = 92, EVERY = DEADLY_FIGHTERS + DEADLY_BOTH };
static void paste(unsigned char* to, const RwTexture* t, int top) {
    const RwRaster* r = t ? t->raster : 0;
    if (r == 0 || r->unk04 == 0) return;
    int wide = r->unk0C;
    for (int y = 0; y < r->unk10 && y + top < SIDE; y++) for (int x = 0; x < wide; x++) {
        unsigned char* d = to + ((y + top) * SIDE + ACROSS + x) * 4;
        int edge = x < wide - 1 - x ? x : wide - 1 - x;
        memcpy(d, (unsigned char*)r->unk04 + (y * wide + x) * 4, 4);
        if (edge < SOFT) d[3] = (unsigned char)(d[3] * edge / SOFT);
    }
}
/* The small one of each is only 52 pixels wide and square, so the place shows the head of the large picture, over what is behind the small one:
   from this corner on and so wide. Every head is in the middle and more than four fifths as high as the place, as Deception's own are.
   In the order of game/src/game/pselect.c, from its place 27 on: the fighter, and column and row on a board of eleven by four. */
static const struct { const char* name; short left, top, wide; signed char fighter, column, row, ready; } heads[DEADLY_FIGHTERS + DEADLY_BOTH] = {
    {"JAX", 64, 3, 136, 33, 0, 1, 1}, {"SHANG_TSUNG", 48, 22, 156, 40, 10, 1, 1}, {"SONYA", 78, 7, 137, 38, 0, 0, 1}, {"KITANA", 88, 5, 146, 42, 10, 0, 1}, {"CAGE", 38, 7, 142, 37, 0, 2, 1},
    {"QUAN_CHI", 42, 5, 144, 35, 10, 2, 1}, {"KANO", 54, 10, 164, 45, 0, 3, 1}, {"CYRAX", 68, 12, 169, 46, 1, 3, 1}, {"HSU_HAO", 35, 14, 166, 49, 2, 3, 1}, {"FROST", 73, 28, 162, 41, 3, 3, 1}, {"REPTILE", 22, 20, 137, 47, 4, 3, 1},
    {"NITARA", 42, 37, 142, 39, 6, 3, 1}, {"KUNG_LAO", 64, 28, 159, 36, 7, 3, 1}, {"MAVADO", 59, 3, 144, 48, 8, 3, 1}, {"DRAHMIN", 76, 7, 142, 43, 9, 3, 1},
    /* behind the portraits of Deception's own */
    {"DA_SCORPION", 52, 5, 149, DA_SCORPION, 3, 0, 1}, {"DA_SUBZERO", 100, 15, 133, DA_SUBZERO, 7, 0, 1}, {"DA_RAIDEN", 60, -2, 166, DA_RAIDEN, 1, 1, 1}, {"DA_KENSHI", 78, 16, 117, DA_KENSHI, 1, 0, 1},
    {"DA_LIMEI", 42, 5, 136, DA_LIMEI, 2, 2, 1}, {"DA_BORAICHO", 50, 29, 139, DA_BORAICHO, 7, 1, 1}};
int deadly_usual(int fighter) { static const unsigned char usual[] = {0, 3, 23, 12, 9, 10}; return fighter >= DA_SCORPION && fighter <= DA_BORAICHO ? usual[fighter - DA_SCORPION] : fighter; }
int deadly_ready(int which) { return heads[which].ready ? heads[which].fighter : -1; }
/* The bosses: neither disc has pictures of them for this screen, so tools/stage_pictures.py takes two of each, all of him and the face. From this corner of the second on, and so wide, is what the place shows. */
static const struct { const char *name, *file, *face; short left, top, wide; signed char column, row; unsigned char high[3], low[3]; float light; short less; } bosses[BOSSES] = {
    {"ONAGA", "onaga", "onaga_face", 110, 215, 600, 5, 3, {190, 70, 20}, {34, 14, 12}, 2, 46}, {"MOLOCH", "moloch", "moloch_face", 190, 265, 440, 10, 3, {200, 90, 30}, {40, 14, 10}, 1.25f, 12}};
static int boss_at(int place) { place -= deadly_here() ? BOSS_AT : DECEPTIONS; return place >= 0 && place < BOSSES ? place : -1; }
int board_places(int bosses) { return deadly_here() ? DECEPTIONS + DEADLY_FIGHTERS + (bosses ? BOSSES : 0) : DECEPTIONS + (bosses != 0); }       /* Moloch is on that disc */
void deadly_place(int place, int* column, int* row) {
    int boss = boss_at(place);
    if (boss >= 0) { *column = bosses[boss].column; *row = bosses[boss].row; }
    else if (place < DECEPTIONS) { *column = 1 + place % 9; *row = place / 9; } else { *column = heads[place - DECEPTIONS].column; *row = heads[place - DECEPTIONS].row; }
}
/* the next place to the left, right, up or down, around the edge if there is none; empty ones are passed over */
int deadly_step(int place, int way, int places) {
    int column, row, c, r;
    deadly_place(place, &column, &row);
    for (;;) {
        if (way < 2) column = (column + (way ? 1 : 10)) % 11; else row = (row + (way == 3 ? 1 : 3)) % 4;
        for (int i = 0; i < places; i++) { deadly_place(i, &c, &r); if (c == column && r == row) return i; }
    }
}
static const unsigned char* pixel(const RwTexture* t, int x, int y) { return (const unsigned char*)t->raster->unk04 + (y * t->raster->unk0C + x) * 4; }
/* the large picture between its pixels, already multiplied by how solid it is */
static void large(const RwTexture* top, const RwTexture* body, float x, float y, float out[4]) {
    int x0 = (int)floorf(x), y0 = (int)floorf(y);
    out[0] = out[1] = out[2] = out[3] = 0;
    for (int k = 0; k < 4; k++) {
        int u = x0 + (k & 1), v = y0 + (k >> 1);
        if (u < 0 || u > 255 || v < 0) continue;
        const unsigned char* q = v < 128 ? pixel(top, u, v) : pixel(body, u, v - 128);
        float share = (k & 1 ? x - x0 : 1 - x + x0) * (k >> 1 ? y - y0 : 1 - y + y0) * q[3] / 255;
        for (int c = 0; c < 3; c++) out[c] += q[c] * share;
        out[3] += share;
    }
}
static int seen(const RwTexture* t) { return t && t->raster && t->raster->unk04; }
static void face(unsigned char* to, const RwTexture* small, const RwTexture* top, const RwTexture* body, int which) {
    if (!seen(small) || !seen(top) || !seen(body)) return;
    int w = small->raster->unk0C, h = small->raster->unk10, l = w, e = 0, t0 = h, b = 0;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (pixel(small, x, y)[3] > 60) {
        if (x < l) l = x;
        if (x > e) e = x;
        if (y < t0) t0 = y;
        if (y > b) b = y;
    }
    if (e - l < 8 || b - t0 < 8) return;
    for (int y = 0; y < SMALL_HIGH; y++) {
        float v = t0 + 1 + (b - t0) * 0.75f * y / (SMALL_HIGH - 1), part = v - (int)v;       /* lower down the shoulders reach its edges */
        float side[2][3] = {{0}};
        for (int s = 0; s < 2; s++) for (int c = 0; c < 3; c++) for (int k = 1; k < 5; k++) for (int r = -1; r < 3; r++) {
            int row = (int)v + r; float share = r == -1 ? 1 - part : r == 2 ? part : 1;
            side[s][c] += pixel(small, s ? e - k : l + k, row < t0 + 1 ? t0 + 1 : row)[c] * share / 12;
        }
        for (int x = 0; x < SMALL; x++) {
            unsigned char* d = to + (y * SMALL + x) * 4;
            float across = x / (SMALL - 1.0f);
            float q[4], size = heads[which].wide / (float)SMALL;
            large(top, body, heads[which].left + x * size, heads[which].top + y * size, q);
            for (int c = 0; c < 3; c++) d[c] = (unsigned char)((side[0][c] * (1 - across) + side[1][c] * across) * (1 - q[3]) + q[c] + 0.5f);
            d[3] = 255;
        }
    }
}
extern void *picture_room(size_t size), picture_room_back(void* p);
static RwTexture* texture(unsigned char* pixels, int wide, int high) {
    RwRaster* r = RwRasterCreate(wide, high, 32, 0x504 | 0x80);
    r->unk04 = pixels; r->unk18 = wide * 4; r->unk28 = wide; r->unk2C = high;
    RwTexture* t = RwTextureCreate(r);
    t->filter_flags = 0x1102;
    return t;
}
static RwTexture* part(int slot, const char* kind, int who, const char* which) {
    char name[32];
    snprintf(name, sizeof name, "%s_%s%s", kind, heads[who].name, which);
    return load_named_tga_from_slot(slot, name);
}
static unsigned char* head(int slot, int who) {
    RwTexture* own = part(slot, "HEAD", who, "");
    if (own == 0) return 0;
    unsigned char* to = picture_room(SMALL * SMALL * 4);
    face(to, own, part(slot, "BODY", who, "_TOP"), part(slot, "BODY", who, ""), who);
    return to;
}
/* The small one is the head before a warm light from above, as Deception's own have a colour behind them. */
extern unsigned char* picture_taken(const char* file, int* w, int* h);
static RwTexture* boss_picture(int who, int large, int dark) {
    static OUTLIVES unsigned char* made[BOSSES][3];
    static OUTLIVES int side[BOSSES];
    unsigned char** to = &made[who][large ? 0 : 1 + dark];
    if (*to == 0) {
        int wide, high;
        unsigned char* from = picture_taken(large ? bosses[who].file : bosses[who].face, &wide, &high);
        if (from == 0) return 0;
        for (int i = 0; i < wide * high * 4; i++) if (i % 4 < 3) { int v = large ? from[i] * 4 / 3 : (int)(from[i] * bosses[who].light) - bosses[who].less; from[i] = (unsigned char)(v > 255 ? 255 : v < 0 ? 0 : v); }       /* he is dark, and so is the screen behind him; the small face needs more contrast to be seen */
        if (large) { *to = from; side[who] = wide; return texture(*to, wide, wide); }
        float dots = bosses[who].wide / (float)SMALL;
        *to = picture_room(SMALL * SMALL * 4);
        memset(*to, 0, SMALL * SMALL * 4);
        for (int y = 0; y < SMALL_HIGH; y++) for (int x = 0; x < SMALL; x++) {
            float q[4] = {0}, across = (x - SMALL / 2) / (SMALL * 0.5f), down = y / (SMALL_HIGH - 1.0f), lit = (1 - down) * (1 - across * across * 0.6f);
            unsigned char* d = *to + (y * SMALL + x) * 4;
            int n = 0;
            for (int v = (int)(bosses[who].top + y * dots); v < bosses[who].top + (y + 1) * dots; v++) for (int u = (int)(bosses[who].left + x * dots); u < bosses[who].left + (x + 1) * dots; u++, n++) {
                const unsigned char* p = from + (v * wide + u) * 4;
                for (int c = 0; c < 3; c++) q[c] += p[c] * p[3] / 255.0f;
                q[3] += p[3] / 255.0f;
            }
            for (int c = 0; c < 3; c++) { float back = bosses[who].low[c] + (bosses[who].high[c] - bosses[who].low[c]) * lit; d[c] = (unsigned char)(q[c] / n + back * (1 - q[3] / n) + 0.5f); }
            if (dark) d[0] = d[1] = d[2] = (unsigned char)((d[0] * 3 + d[1] * 6 + d[2]) / 38);
            d[3] = 255;
        }
        picture_room_back(from);
    }
    return texture(*to, large ? side[who] : SMALL, large ? side[who] : SMALL);
}
/* The strip with the eyes that stands under the life bar, 46 by 17 dots in the corner of a picture, as the others have. */
RwTexture* boss_bar_face(int fighter, RwTexture* own) {
    enum { WIDE = 46, HIGH = 17, LEFT = 10, TOP = 7, DOTS = 8, EYES_X = 480, EYES_Y = 500 };
    static OUTLIVES unsigned char* made;
    static RwTexture* shown;                /* once: nothing lets go of a picture here */
    if (fighter != MOLOCH_PLAYED || own == 0) return own;
    if (shown) return shown;
    int w = own->raster->unk0C, h = own->raster->unk10;
    if (made == 0) {
        int wide, high;
        unsigned char* from = picture_taken("moloch_face", &wide, &high);
        if (from == 0) return own;
        made = picture_room(w * h * 4); memset(made, 0, w * h * 4);
        for (int y = 0; y < HIGH; y++) for (int x = 0; x < WIDE; x++) {
            int sum[4] = {0};
            for (int v = 0; v < DOTS; v++) for (int u = 0; u < DOTS; u++) { const unsigned char* p = from + ((EYES_Y + (y - 8) * DOTS + v) * wide + EYES_X + (x - WIDE / 2) * DOTS + u) * 4; for (int c = 0; c < 4; c++) sum[c] += p[c]; }
            unsigned char* d = made + ((TOP + y) * w + LEFT + x) * 4;
            for (int c = 0; c < 4; c++) d[c] = (unsigned char)(sum[c] / (DOTS * DOTS));
        }
        picture_room_back(from);
    }
    return shown = texture(made, w, h);
}
static int boss_named(const char* name) { for (int i = 0; i < BOSSES; i++) if (!strcmp(name + 5, bosses[i].name)) return i; return -1; }
RwTexture* deadly_picture(int slot, const char* name) {
    static OUTLIVES unsigned char* made[2 * EVERY];
    int large = !strncmp(name, "BODY_", 5), who = 0, n;
    if (!large && strncmp(name, "HEAD_", 5)) return 0;
    if (boss_named(name) >= 0) return boss_picture(boss_named(name), large, 0);
    while (who < EVERY && strcmp(name + 5, heads[who].name)) who++;
    if (who == EVERY) return 0;
    n = 2 * who + large;
    if (made[n] == 0 && !large) made[n] = head(slot, who);
    if (made[n] == 0 && large) {
        RwTexture* own = load_named_tga_from_slot(slot, name);
        if (own == 0) return 0;
        made[n] = picture_room(SIDE * SIDE * 4);
        paste(made[n], part(slot, "BODY", who, "_TOP"), DOWN); paste(made[n], own, DOWN + 128);
    }
    return made[n] ? texture(made[n], large ? SIDE : SMALL, large ? SIDE : SMALL) : 0;
}
/* Who is not in the game yet stands on the board all the same, dark and without colour, as Deception shows who is still locked. */
RwTexture* deadly_to_come(int slot, int place) {
    static OUTLIVES unsigned char* made[DEADLY_FIGHTERS];
    int which = place - DECEPTIONS;
    if (boss_at(place) >= 0) return boss_picture(boss_at(place), 0, 1);
    if (made[which] == 0 && (made[which] = head(slot, which)) != 0)
        for (unsigned char *p = made[which], *end = p + SMALL * SMALL * 4; p < end; p += 4) p[0] = p[1] = p[2] = (unsigned char)((p[0] * 3 + p[1] * 6 + p[2]) / 38);
    return made[which] ? texture(made[which], SMALL, SMALL) : 0;
}
/* Part of the large picture, from this corner on, with this many of its dots for each of ours. The sides fade away where it is cut. */
static unsigned char* cut(int slot, int who, int left, int top, float dots, int wide, int high) {
    const RwTexture *upper = part(slot, "BODY", who, "_TOP"), *body = part(slot, "BODY", who, "");
    if (!seen(upper) || !seen(body)) return 0;
    unsigned char* to = picture_room(wide * high * 4);
    memset(to, 0, wide * high * 4);
    for (int y = 0; y < high; y++) for (int x = 0; x < wide; x++) {
        float q[4], u = left + x * dots, v = top + y * dots, edge = x < wide - 1 - x ? x : wide - 1 - x;
        if (u < 0 || v < 0 || u > 255 || v > 382) continue;
        if (u < edge) edge = u;
        if (255 - u < edge) edge = 255 - u;
        large(upper, body, u, v, q);
        if (q[3] <= 0) continue;
        for (int c = 0; c < 3; c++) to[(y * wide + x) * 4 + c] = (unsigned char)(q[c] / q[3] + 0.5f);
        to[(y * wide + x) * 4 + 3] = (unsigned char)(255 * q[3] * (edge < 14 ? edge / 14 : 1));
    }
    return to;
}
/* Chess Kombat's own: on its select screen, whose place for the large picture is twice as high as wide, and beside its board */
RwTexture* deadly_standing(int slot, const char* name) {
    static OUTLIVES unsigned char* made[EVERY];
    for (int who = 0; who < EVERY; who++) if (!strncmp(name, "BODY_", 5) && !strcmp(name + 5, heads[who].name)) {
        if (made[who] == 0) made[who] = cut(slot, who, 0, -112, 1, 256, 512);
        return made[who] ? texture(made[who], 256, 512) : 0;
    }
    return 0;
}
RwTexture* deadly_portrait(int fighter) {
    static OUTLIVES unsigned char* made[EVERY];
    enum { ROOM = 0x7E0040, WIDE_CUT = 192 };
    extern const MkFileEntry pselect_file_table[];
    int who = 0;
    while (who < EVERY && heads[who].fighter != fighter) who++;
    if (who == EVERY) return 0;
    if (made[who] == 0) {
        load_ssf(pselect_file_table);
        load_art_section_by_name(ROOM, "pselect_art.sec");
        made[who] = cut(ROOM, who, heads[who].left + heads[who].wide / 2 - WIDE_CUT / 2, heads[who].top - 4, WIDE_CUT / 128.0f, 128, 128);
        unload_section_slot(ROOM);
    }
    return made[who] ? texture(made[who], 128, 128) : 0;
}

/* When SELECT turns a portrait, the other picture pushes the one before it aside: to the left when Deadly Alliance's comes, and back to the right.
   What is asked for by the same number is the same place on the screen: SLID_FACE and on are the small ones, then the large ones of both players
   and Chess Kombat's. pselect.c passes each picture through deadly_slid on its way to the screen. */
enum { SLIDES = SLID_CHESS + DEADLY_BOTH, HALF_A_SECOND = 30 };
static OUTLIVES struct Slide { unsigned char *last, *from, *now; int wide, high, from_wide, from_high, now_wide, now_high, since, back; } slides[SLIDES];     /* since: 0 still, 1 asked for, then the time */
static OUTLIVES const unsigned char* slide_to[SLIDES];
static void sample(const unsigned char* p, int wide, int high, float x, float y, float out[4]) {
    x = x < 0 ? 0 : x > wide - 1 ? wide - 1 : x; y = y < 0 ? 0 : y > high - 1 ? high - 1 : y;
    int x0 = (int)x, y0 = (int)y, x1 = x0 + 1 < wide ? x0 + 1 : x0, y1 = y0 + 1 < high ? y0 + 1 : y0;
    x -= x0; y -= y0;
    const unsigned char *a = p + (y0 * wide + x0) * 4, *b = p + (y0 * wide + x1) * 4, *c = p + (y1 * wide + x0) * 4, *d = p + (y1 * wide + x1) * 4;
    for (int i = 0; i < 4; i++) out[i] = (a[i] * (1 - x) + b[i] * x) * (1 - y) + (c[i] * (1 - x) + d[i] * x) * y;
}
static void slide_draw(int which) {
    struct Slide* s = &slides[which];
    float t = (s->since - 1) / (float)HALF_A_SECOND, gone = t * t * (3 - 2 * t);
    int soft = which < SLID_LARGE ? 0 : s->now_wide / 10;       /* the large ones have no frame that hides where they end */
    for (int y = 0; y < s->now_high; y++) for (int x = 0; x < s->now_wide; x++) {
        float at = (x + 0.5f) / s->now_wide, q[4], down = (y + 0.5f) / s->now_high;
        int edge = x < s->now_wide - 1 - x ? x : s->now_wide - 1 - x, next;
        at = s->back ? at - gone : at + gone;
        next = at < 0 || at >= 1;
        at -= floorf(at);
        if (next) sample(s->last, s->wide, s->high, at * s->wide - 0.5f, down * s->high - 0.5f, q);
        else sample(s->from, s->from_wide, s->from_high, at * s->from_wide - 0.5f, down * s->from_high - 0.5f, q);
        if (edge < soft) q[3] *= edge / (float)soft;
        for (int c = 0; c < 4; c++) s->now[(y * s->now_wide + x) * 4 + c] = (unsigned char)(q[c] + 0.5f);
    }
    renderer_changed(s->now);
}
static unsigned char* kept(unsigned char* old, const unsigned char* p, int wide, int high) {
    picture_room_back(old);
    return memcpy(picture_room(wide * high * 4), p, wide * high * 4);
}
void deadly_slide(int which, int back) {
    struct Slide* s = &slides[which];
    if (s->last == 0) return;
    if (s->since > 1) { s->from = kept(s->from, s->now, s->now_wide, s->now_high); s->from_wide = s->now_wide; s->from_high = s->now_high; }
    else { s->from = kept(s->from, s->last, s->wide, s->high); s->from_wide = s->wide; s->from_high = s->high; }
    s->since = 1; s->back = back; slide_to[which] = 0;
}
struct RwTexture* deadly_slid(int which, RwTexture* t) {
    struct Slide* s = &slides[which];
    if (!seen(t)) { s->since = 0; return t; }
    const unsigned char* p = (const unsigned char*)t->raster->unk04; int wide = t->raster->unk0C, high = t->raster->unk10;
    if (s->since && slide_to[which] && slide_to[which] != p) s->since = 0;        /* somebody else is shown meanwhile */
    if (s->since == 0 || slide_to[which] == 0) { s->last = kept(s->last, p, wide, high); s->wide = wide; s->high = high; }
    if (s->since == 0) return t;
    if (slide_to[which] == 0) {
        slide_to[which] = p;
        picture_room_back(s->now);
        s->now_wide = wide > s->from_wide ? wide : s->from_wide; s->now_high = high > s->from_high ? high : s->from_high;
        s->now = picture_room(s->now_wide * s->now_high * 4);
        slide_draw(which);
    }
    return texture(s->now, s->now_wide, s->now_high);
}
/* one tick; 1 when a slide has come to its end and the screen is to show the picture itself again, -1 when none moves */
int deadly_slides_step(void) {
    int moving = 0, ended = 0;
    for (int i = 0; i < SLIDES; i++) if (slides[i].since) {
        if (slide_to[i] == 0 && slides[i].since == 1 && i >= SLID_CHESS) slides[i].since = 0;        /* no such picture on this screen */
        else if (slide_to[i] == 0 || ++slides[i].since > HALF_A_SECOND) slides[i].since = 0, ended = 1; else slide_draw(i), moving = 1;
    }
    return ended ? 1 : moving ? 0 : -1;
}
void deadly_slides_forget(void) { for (int i = 0; i < SLIDES; i++) slides[i].since = 0; }
