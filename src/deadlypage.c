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
/* The small one of each is only 52 pixels wide and square, so the place shows the head of the large picture, over what is behind the small one. */
static const struct { short left, top; } heads[] = {{73, 4}, {67, 32}};
static const unsigned char* pixel(const RwTexture* t, int x, int y) { return (const unsigned char*)t->raster->unk04 + (y * t->raster->unk0C + x) * 4; }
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
            int from = heads[which].left + x, down = heads[which].top + y;
            const unsigned char* q = down < 128 ? pixel(top, from, down) : pixel(body, from, down - 128);
            for (int c = 0; c < 3; c++) d[c] = (unsigned char)((side[0][c] * (1 - across) + side[1][c] * across) * (255 - q[3]) / 255 + q[c] * q[3] / 255);
            d[3] = 255;
        }
    }
}
extern void* picture_room(size_t size);
RwTexture* deadly_picture(int slot, const char* name) {
    static const char* const names[] = {"HEAD_JAX", "HEAD_SHANG_TSUNG", "BODY_JAX", "BODY_SHANG_TSUNG"};
    static OUTLIVES unsigned char* made[4];
    int n = 0, side;
    while (n < 4 && strcmp(name, names[n])) n++;
    if (n == 4) return 0;
    side = n < 2 ? SMALL : SIDE;
    if (made[n] == 0) {
        RwTexture* own = load_named_tga_from_slot(slot, name);
        if (own == 0) return 0;
        made[n] = picture_room(side * side * 4);
        char top[32];
        snprintf(top, sizeof top, "%s_TOP", names[n < 2 ? n + 2 : n]);
        if (n < 2) face(made[n], own, load_named_tga_from_slot(slot, top), load_named_tga_from_slot(slot, names[n + 2]), n);
        else {
            paste(made[n], load_named_tga_from_slot(slot, top), DOWN); paste(made[n], own, DOWN + 128);
        }
    }
    RwRaster* r = RwRasterCreate(side, side, 32, 0x504 | 0x80);
    r->unk04 = made[n]; r->unk18 = side * 4; r->unk28 = r->unk2C = side;
    RwTexture* t = RwTextureCreate(r);
    t->filter_flags = 0x1102;
    return t;
}

