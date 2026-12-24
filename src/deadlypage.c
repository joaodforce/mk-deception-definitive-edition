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

const signed char deadly_fighters[2] = {33, 40};
extern const MkFileEntry mkda_shang_file_table[];
int deadly_here(void) {
    const MkFileEntry* e = mkda_shang_file_table + 1;
    while (e->info && (e->info->name == 0 || strcmp(e->info->name, "da_snake.mko"))) e++;
    return e->info != 0;
}

/* Deadly Alliance's large pictures are 256 by 384 in two pieces and end with the screen. */
enum { SIDE = 376, ACROSS = 60, DOWN = 36, SOFT = 28, SMALL = 128, SMALL_HIGH = 92 };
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
   from this corner on and so wide. Those in the last row are taken from a little further away, so that no hair, hat or chin is cut. */
static const struct { const char* name; short left, top, wide; } heads[] = {{"JAX", 73, 4, SMALL}, {"SHANG_TSUNG", 67, 32, SMALL},      /* and those who are not in the game yet: */
    {"SONYA", 88, 10, SMALL}, {"KITANA", 88, 8, SMALL}, {"CAGE", 46, 11, SMALL}, {"QUAN_CHI", 56, 10, SMALL}, {"KANO", 78, 12, 144}, {"CYRAX", 77, 12, 150}, {"HSU_HAO", 45, 14, 150}, {"FROST", 73, 29, 150},
    {"REPTILE", 26, 12, 144}, {"NITARA", 41, 27, 144}, {"KUNG_LAO", 70, 14, 160}, {"MAVADO", 62, 0, 144}, {"DRAHMIN", 72, 6, 144}};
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
static RwTexture* texture(unsigned char* pixels, int side) {
    RwRaster* r = RwRasterCreate(side, side, 32, 0x504 | 0x80);
    r->unk04 = pixels; r->unk18 = side * 4; r->unk28 = r->unk2C = side;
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
    static OUTLIVES unsigned char* made[4];
    int n = 0, large, who;
    for (; n < 4; n++) if (!strncmp(name, n < 2 ? "HEAD_" : "BODY_", 5) && !strcmp(name + 5, heads[n & 1].name)) break;
    if (n == 4) return 0;
    large = n >= 2; who = n & 1;
    if (made[n] == 0 && !large) made[n] = head(slot, who);
    if (made[n] == 0 && large) {
        RwTexture* own = load_named_tga_from_slot(slot, name);
        if (own == 0) return 0;
        made[n] = picture_room(SIDE * SIDE * 4);
        paste(made[n], part(slot, "BODY", who, "_TOP"), DOWN); paste(made[n], own, DOWN + 128);
    }
    return made[n] ? texture(made[n], large ? SIDE : SMALL) : 0;
}
/* Who is not in the game yet stands on the board all the same, dark and without colour, as Deception shows who is still locked. */
RwTexture* deadly_to_come(int slot, int which) {
    static OUTLIVES unsigned char* made[DEADLY_TO_COME];
    if (made[which] == 0 && (made[which] = head(slot, 2 + which)) != 0)
        for (unsigned char *p = made[which], *end = p + SMALL * SMALL * 4; p < end; p += 4) p[0] = p[1] = p[2] = (unsigned char)((p[0] * 3 + p[1] * 6 + p[2]) / 38);
    return made[which] ? texture(made[which], SMALL) : 0;
}
