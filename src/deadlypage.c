/* The character select has Deadly Alliance's fighters on a second page, which L1 and R1 turn: game/src/game/pselect.c has the pages, tools/deadly_fighters.py brings the pictures. */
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

extern int screen_width, native_page(void);         /* the page that is shown, -1 where there is only one */
extern void native_turn_page(int player);

const signed char deadly_fighters[2] = {33, 40};
extern const MkFileEntry mkda_shang_file_table[];
int deadly_here(void) {
    const MkFileEntry* e = mkda_shang_file_table + 1;
    while (e->info && (e->info->name == 0 || strcmp(e->info->name, "da_snake.mko"))) e++;
    return e->info != 0;
}

/* Deadly Alliance's large pictures are 256 by 384 in two pieces and end with the screen; the small ones have dark edges. */
enum { SIDE = 376, ACROSS = 60, DOWN = 36, SOFT = 28, SMALL = 64, SMALL_HIGH = 46 };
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
static void fit(unsigned char* to, const RwTexture* t) {          /* what is inside of the edges, as large as Deception's are */
    const RwRaster* r = t ? t->raster : 0;
    if (r == 0 || r->unk04 == 0) return;
    const unsigned char* p = r->unk04;
    int w = r->unk0C, h = r->unk10, l = w, t0 = h, e = 0, b = 0;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (p[(y * w + x) * 4] + p[(y * w + x) * 4 + 1] + p[(y * w + x) * 4 + 2] > 60) {
        if (x < l) l = x;
        if (x > e) e = x;
        if (y < t0) t0 = y;
        if (y > b) b = y;
    }
    if (e <= l || b <= t0) return;
    for (int y = 0; y < SMALL_HIGH; y++) for (int x = 0; x < SMALL; x++) {
        float u = l + (e - l) * x / (SMALL - 1.0f), v = t0 + (b - t0) * y / (SMALL_HIGH - 1.0f);
        int i = (int)u < w - 1 ? (int)u : w - 2, j = (int)v < h - 1 ? (int)v : h - 2;
        const unsigned char* q = p + (j * w + i) * 4;
        for (int c = 0; c < 3; c++) to[(y * SMALL + x) * 4 + c] = (unsigned char)((q[c] * (1 - u + i) + q[c + 4] * (u - i)) * (1 - v + j) + (q[c + w * 4] * (1 - u + i) + q[c + w * 4 + 4] * (u - i)) * (v - j));
        to[(y * SMALL + x) * 4 + 3] = 255;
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
        if (n < 2) fit(made[n], own);
        else {
            char top[32];
            snprintf(top, sizeof top, "%s_TOP", name);
            paste(made[n], load_named_tga_from_slot(slot, top), DOWN); paste(made[n], own, DOWN + 128);
        }
    }
    RwRaster* r = RwRasterCreate(side, side, 32, 0x504 | 0x80);
    r->unk04 = made[n]; r->unk18 = side * 4; r->unk28 = r->unk2C = side;
    RwTexture* t = RwTextureCreate(r);
    t->filter_flags = 0x1102;
    return t;
}

/* The line under the fighters: the button, and what the other page has. */
enum { PAGE_LINE = 466 };
void deadly_page_draw(void) {
    int user = pointer_on_fighters(1) ? 0 : pointer_on_fighters(2) ? 1 : -1, page = native_page();
    if (page < 0 || user < 0) return;
    const char* says = page ? "DECEPTION FIGHTERS" : "DEADLY ALLIANCE FIGHTERS";
    float middle = screen_width / 2.0f - (screen_width - 640) / 2;
    page_words(says, middle + 1.2f, PAGE_LINE + 1.2f, 0.66f, 1, 0);
    float wide = page_words(says, middle, PAGE_LINE, 0.66f, 1, 220);
    page_sign(input_sign(g_game_info.players[user].pad_index, PAD_STYLE, 0), middle - wide / 2 - 15, PAGE_LINE, 20);
    page_sign(input_sign(g_game_info.players[user].pad_index, PAD_THROW, 0), middle + wide / 2 + 15, PAGE_LINE, 20);
}
int deadly_page_under(float x, float y) { return native_page() >= 0 && y > PAGE_LINE - 12 && x > 190 && x < 450; }
void deadly_page_switches(unsigned int pressed, int user) {
    if ((pressed & (PAD_STYLE | PAD_THROW)) && native_page() >= 0 && pointer_on_fighters(user)) native_turn_page(user - 1);
}
