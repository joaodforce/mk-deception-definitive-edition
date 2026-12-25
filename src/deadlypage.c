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
#include "runtime/outlive.h"
#include "game/pselect.h"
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
   from this corner on and so wide. Those in the last row are taken from a little further away, so that no hair, hat or chin is cut.
   In the order of game/src/game/pselect.c, from its place 27 on: the fighter, and column and row on a board of eleven by four. */
static const struct { const char* name; short left, top, wide; signed char fighter, column, row, ready; } heads[DEADLY_FIGHTERS + DEADLY_BOTH] = {
    {"JAX", 73, 4, SMALL, 33, 0, 1, 1}, {"SHANG_TSUNG", 67, 32, SMALL, 40, 10, 1, 1}, {"SONYA", 88, 10, SMALL, 38, 0, 0, 1}, {"KITANA", 88, 8, SMALL, 42, 10, 0, 1}, {"CAGE", 46, 11, SMALL, 37, 0, 2, 1},
    {"QUAN_CHI", 56, 10, SMALL, 35, 10, 2, 1}, {"KANO", 78, 12, 144, 45, 0, 3, 1}, {"CYRAX", 77, 12, 150, 46, 1, 3, 1}, {"HSU_HAO", 45, 14, 150, 49, 2, 3, 1}, {"FROST", 73, 29, 150, 41, 3, 3, 1}, {"REPTILE", 26, 12, 144, 47, 4, 3, 1},
    {"NITARA", 41, 27, 144, 39, 6, 3, 1}, {"KUNG_LAO", 70, 14, 160, 36, 7, 3, 1}, {"MAVADO", 62, 0, 144, 48, 8, 3, 1}, {"DRAHMIN", 72, 6, 144, 43, 9, 3, 1},
    /* behind the portraits of Deception's own */
    {"DA_SCORPION", 60, 6, SMALL, DA_SCORPION, 3, 0, 1}, {"DA_SUBZERO", 104, 16, SMALL, DA_SUBZERO, 7, 0, 1}, {"DA_RAIDEN", 47, 10, 200, DA_RAIDEN, 1, 1, 1}, {"DA_KENSHI", 74, 12, SMALL, DA_KENSHI, 1, 0, 1},
    {"DA_LIMEI", 54, 4, SMALL, DA_LIMEI, 2, 2, 1}, {"DA_BORAICHO", 76, 6, 150, DA_BORAICHO, 7, 1, 1}};
int deadly_usual(int fighter) { static const unsigned char usual[] = {0, 3, 23, 12, 9, 10}; return fighter >= DA_SCORPION && fighter <= DA_BORAICHO ? usual[fighter - DA_SCORPION] : fighter; }
int deadly_ready(int which) { return heads[which].ready ? heads[which].fighter : -1; }
void deadly_place(int place, int* column, int* row) {
    if (place < DECEPTIONS) { *column = 1 + place % 9; *row = place / 9; } else { *column = heads[place - DECEPTIONS].column; *row = heads[place - DECEPTIONS].row; }
}
/* the next place to the left, right, up or down, around the edge if there is none; the last row has two empty ones */
int deadly_step(int place, int way) {
    int column, row, c, r;
    deadly_place(place, &column, &row);
    for (;;) {
        if (way < 2) column = (column + (way ? 1 : 10)) % 11; else row = (row + (way == 3 ? 1 : 3)) % 4;
        for (int i = 0; i < DECEPTIONS + DEADLY_FIGHTERS; i++) { deadly_place(i, &c, &r); if (c == column && r == row) return i; }
    }
}
static const unsigned char* pixel(const RwTexture* t, int x, int y) { return (const unsigned char*)t->raster->unk04 + (y * t->raster->unk0C + x) * 4; }
/* the large picture between its pixels, already multiplied by how solid it is */
static void large(const RwTexture* top, const RwTexture* body, float x, float y, float out[4]) {
    int x0 = (int)x, y0 = (int)y;
    out[0] = out[1] = out[2] = out[3] = 0;
    for (int k = 0; k < 4; k++) {
        int u = x0 + (k & 1), v = y0 + (k >> 1);
        if (u > 255) continue;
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
extern void* picture_room(size_t size);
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
RwTexture* deadly_picture(int slot, const char* name) {
    static OUTLIVES unsigned char* made[2 * EVERY];
    int large = !strncmp(name, "BODY_", 5), who = 0, n;
    if (!large && strncmp(name, "HEAD_", 5)) return 0;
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
RwTexture* deadly_to_come(int slot, int which) {
    static OUTLIVES unsigned char* made[DEADLY_FIGHTERS];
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
        made[who] = cut(ROOM, who, heads[who].left + heads[who].wide / 2 - WIDE_CUT / 2, heads[who].top - 12, WIDE_CUT / 128.0f, 128, 128);
        unload_section_slot(ROOM);
    }
    return made[who] ? texture(made[who], 128, 128) : 0;
}
