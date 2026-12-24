/* Sharper faces for the character select. The small ones are 62 by 46; Chess Kombat has portraits of everyone that are more than twice as
   large, and eleven of them are the same painting. Those are laid exactly over the small one, which keeps its framing and background. The
   other fifteen look another way in Chess Kombat, so they stay as they are. */
#include "runtime/section.h"
#include "runtime/asset.h"
#include "runtime/image.h"
#include "rw/rwengine.h"
#include "runtime/outlive.h"
#include "deadly.h"
#include <math.h>
#include <string.h>

/* where the small face lies in the portrait: how many of its pixels one of the small one's is across and down, and the corner it begins in */
static const struct { const char *head, *portrait, *section; int mirrored; float across, down, left, top; } faces[] = {
    {"HEAD_DAIROU", "PORT_DAIROU", "mkc_dairou.sec", 0, 2.381f, 2.378f, -18.63f, 10.66f},
    {"HEAD_HAVIK", "PORT_SKAB", "mkc_skab.sec", 0, 2.669f, 2.659f, -0.39f, 1.37f},
    {"HEAD_JADE", "PORT_JADE", "mkc_jade.sec", 0, 2.416f, 2.422f, -11.04f, 4.37f},
    {"HEAD_KABAL", "PORT_KABAL", "mkc_kabal.sec", 1, 2.428f, 2.426f, -3.14f, 0.81f},
    {"HEAD_KIRA", "PORT_KIRA", "mkc_kira.sec", 0, 2.406f, 2.414f, -8.05f, 15.73f},
    {"HEAD_KOBRA", "PORT_KOBRA", "mkc_kobra.sec", 0, 2.629f, 2.633f, -12.10f, 3.75f},
    {"HEAD_LIMEI", "PORT_LIMEI", "mkc_limei.sec", 0, 2.647f, 2.569f, -10.27f, 20.13f},
    {"HEAD_RAIDEN", "PORT_RAIDEN", "mkc_raiden.sec", 0, 1.812f, 1.828f, 10.48f, 32.75f},
    {"HEAD_SHUJINKO", "PORT_SHUJINKO", "mkc_shujinko.sec", 0, 2.208f, 2.199f, 0.37f, 13.68f},
    {"HEAD_SMOKENOOB", "PORT_NOOBSMOKE", "mkc_noobsmoke.sec", 0, 2.402f, 2.404f, -1.56f, 12.47f},
    {"HEAD_TANYA", "PORT_TANYA", "mkc_tanya.sec", 0, 2.617f, 2.648f, -19.36f, 12.26f},
};
enum { FACES = sizeof faces / sizeof *faces, SMALL = 64, WIDE = 62, HIGH = 46, SIDE = 160, SLOT = 0x170076 };
extern void* picture_room(size_t size);
extern int chess_section(int handle, const char* name);

static const unsigned char* pixel(const RwRaster* r, int x, int y) { return (const unsigned char*)r->unk04 + (y * r->unk0C + x) * 4; }
static int within(int v, int most) { return v < 0 ? 0 : v > most ? most : v; }
static void smooth(const RwRaster* r, float x, float y, float* out) {        /* the small one, larger */
    int x0 = (int)floorf(x), y0 = (int)floorf(y);
    float at[2] = {x - x0, y - y0}, w[2][4];
    for (int k = 0; k < 2; k++) {
        float t = at[k], t2 = t * t, t3 = t2 * t;
        w[k][0] = (-t3 + 2 * t2 - t) / 2; w[k][1] = (3 * t3 - 5 * t2 + 2) / 2; w[k][2] = (-3 * t3 + 4 * t2 + t) / 2; w[k][3] = (t3 - t2) / 2;
    }
    out[0] = out[1] = out[2] = 0;
    for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) {
        const unsigned char* p = pixel(r, within(x0 + i - 1, SMALL - 1), within(y0 + j - 1, SMALL - 1));
        for (int c = 0; c < 3; c++) out[c] += p[c] * w[0][i] * w[1][j];
    }
}
static float portrait(const RwRaster* r, float x, float y, float* out) {     /* already multiplied by how solid it is, which it returns */
    int x0 = (int)floorf(x), y0 = (int)floorf(y);
    float solid = 0;
    out[0] = out[1] = out[2] = 0;
    for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) {
        int u = x0 + i, v = y0 + j;
        if (u < 0 || v < 0 || u >= r->unk0C || v >= r->unk10) continue;
        const unsigned char* p = pixel(r, u, v);
        float w = (i ? x - x0 : 1 - x + x0) * (j ? y - y0 : 1 - y + y0) * p[3] / 255;
        solid += w;
        for (int c = 0; c < 3; c++) out[c] += p[c] * w;
    }
    return solid;
}
static void compose(unsigned char* to, const RwRaster* small, const RwRaster* large, int n) {
    for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++, to += 4) {
        float sx = (x + 0.5f) * SMALL / SIDE, sy = (y + 0.5f) * SMALL / SIDE, under[3], over[3], solid = 0;
        smooth(small, sx - 0.5f, sy - 0.5f, under);
        if (sx < WIDE && sy < HIGH) {
            float px = faces[n].left + sx * faces[n].across;
            solid = portrait(large, (faces[n].mirrored ? large->unk0C - px : px) - 0.5f, faces[n].top + sy * faces[n].down - 0.5f, over);
        }
        for (int c = 0; c < 3; c++) { float v = under[c] * (1 - solid) + (solid > 0 ? over[c] : 0); to[c] = (unsigned char)(v < 0 ? 0 : v > 255 ? 255 : v + 0.5f); }
        to[3] = 255;
    }
}
RwTexture* sharp_face(int slot, const char* name) {
    static OUTLIVES unsigned char* made[FACES];
    int n = 0;
    while (n < FACES && strcmp(name, faces[n].head)) n++;
    if (n == FACES) return 0;
    if (made[n] == 0) {
        const RwTexture *small = load_named_tga_from_slot(slot, name), *large = chess_section(SLOT, faces[n].section) ? load_named_tga_from_slot(SLOT, faces[n].portrait) : 0;
        if (small && small->raster && small->raster->unk04 && small->raster->unk0C == SMALL && small->raster->unk10 == SMALL && large && large->raster && large->raster->unk04) {
            made[n] = picture_room(SIDE * SIDE * 4);
            compose(made[n], small->raster, large->raster, n);
        }
        unload_section_slot(SLOT);
    }
    if (made[n] == 0) return 0;
    RwRaster* r = RwRasterCreate(SIDE, SIDE, 32, 0x504 | 0x80);
    r->unk04 = made[n]; r->unk18 = SIDE * 4; r->unk28 = r->unk2C = SIDE;
    RwTexture* t = RwTextureCreate(r);
    t->filter_flags = 0x1102;
    return t;
}
