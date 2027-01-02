/* The game's side of src/words.c: which language was chosen, and letters with accents for the fonts that lack them. */
#include "game/settings.h"
#include "libmkparticle/gc_font.h"
#include "libmkparticle/pfxfont.h"
#include "words.h"
#include <stdlib.h>

int game_language(void) {
    static int test = -1;       /* MKD_LANGUAGE=3: for tests */
    if (test < 0) test = getenv("MKD_LANGUAGE") ? atoi(getenv("MKD_LANGUAGE")) : 0;
    int n = test ? test : (game_settings.look & LOOK_LANGUAGE) / LOOK_LANGUAGE_STEP;
    return words_there(n) ? n : ENGLISH;
}

/* LANGUAGE in the options: English and what data/words.bin has, in the order of their numbers */
static const char* const names[LANGUAGES] = {"ENGLISH", "ESPA\xD1OL", "DEUTSCH", "FRAN\xC7" "AIS", "ITALIANO", 0, "PORTUGU\xCAS"};
static int nth(int n) { for (int i = 0; i < LANGUAGES; i++) if (names[i] && words_there(i) && n-- == 0) return i; return ENGLISH; }
int language_names(char** to) { int n = 0; for (int i = 0; i < LANGUAGES; i++) if (names[i] && words_there(i)) to[n++] = (char*)names[i]; return n; }
int languages_there(void) { return nth(1) != ENGLISH; }
void language_pick(int n) { game_settings.look = (game_settings.look & ~LOOK_LANGUAGE) | nth(n) * LOOK_LANGUAGE_STEP; }
int language_picked(void) { int is = (game_settings.look & LOOK_LANGUAGE) / LOOK_LANGUAGE_STEP; for (int n = 1; nth(n) != ENGLISH; n++) if (nth(n) == is) return n; return 0; }

/* ---- letters ---- */

enum { NONE, ACUTE, GRAVE, HAT, DOTS, TAIL, WAVE, RING, PAIR /* two letters as one: the second is `mark` */ };
static const struct { unsigned char letter, base, kind, mark; } accents[] = {
    {0xC0, 'A', GRAVE}, {0xC1, 'A', ACUTE}, {0xC2, 'A', HAT}, {0xC3, 'A', WAVE}, {0xC4, 'A', DOTS}, {0xC5, 'A', RING}, {0xC7, 'C', TAIL}, {0xC8, 'E', GRAVE}, {0xC9, 'E', ACUTE}, {0xCA, 'E', HAT}, {0xCB, 'E', DOTS},
    {0xCC, 'I', GRAVE}, {0xCD, 'I', ACUTE}, {0xCE, 'I', HAT}, {0xCF, 'I', DOTS}, {0xD1, 'N', WAVE}, {0xD2, 'O', GRAVE}, {0xD3, 'O', ACUTE}, {0xD4, 'O', HAT}, {0xD5, 'O', WAVE}, {0xD6, 'O', DOTS}, {0xD9, 'U', GRAVE}, {0xDA, 'U', ACUTE}, {0xDB, 'U', HAT}, {0xDC, 'U', DOTS},
    {0xE0, 'a', GRAVE}, {0xE1, 'a', ACUTE}, {0xE2, 'a', HAT}, {0xE3, 'a', WAVE}, {0xE4, 'a', DOTS}, {0xE5, 'a', RING}, {0xE7, 'c', TAIL}, {0xE8, 'e', GRAVE}, {0xE9, 'e', ACUTE}, {0xEA, 'e', HAT}, {0xEB, 'e', DOTS},
    {0xEC, 'i', GRAVE}, {0xED, 'i', ACUTE}, {0xEE, 'i', HAT}, {0xEF, 'i', DOTS}, {0xF1, 'n', WAVE}, {0xF2, 'o', GRAVE}, {0xF3, 'o', ACUTE}, {0xF4, 'o', HAT}, {0xF5, 'o', WAVE}, {0xF6, 'o', DOTS}, {0xF9, 'u', GRAVE}, {0xFA, 'u', ACUTE}, {0xFB, 'u', HAT}, {0xFC, 'u', DOTS},
    {0x8C, 'O', PAIR, 'E'}, {0x9C, 'o', PAIR, 'e'}, {0xC6, 'A', PAIR, 'E'}, {0xE6, 'a', PAIR, 'e'}, {0xDF, 's', PAIR, 's'}, {0x92, '\'', NONE}, {0x91, '\'', NONE}, {0x93, '"', NONE}, {0x94, '"', NONE}, {0xAB, '"', NONE}, {0xBB, '"', NONE}, {0x96, '-', NONE}, {0x97, '-', NONE}, {0xA0, ' ', NONE}};
static int there(const FontMetrics* m, unsigned char c) {
    const GlyphMetrics *g = &m->glyphs[c - 0x20], *unknown = &m->glyphs['?' - 0x20];
    return g->box_w > 0 && g->u1 != g->u0 && !(c >= 0x80 && g->u0 == unknown->u0 && g->v0 == unknown->v0);      /* some show a question mark for what they lack */
}
/* 0 if the font has the letter, or if nothing can be done about it */
static int accent_of(const FontMetrics* m, unsigned char c) {
    if (c < 0x80 || there(m, c)) return -1;
    for (int i = 0; i < (int)(sizeof accents / sizeof *accents); i++) if (accents[i].letter == c) return i;
    return -1;
}
unsigned char native_letter(const FontMetrics* m, unsigned char c) { int i = accent_of(m, c); return i < 0 ? c : accents[i].base; }
float native_letter_more(const FontMetrics* m, unsigned char c) { int i = accent_of(m, c); return i < 0 || accents[i].kind != PAIR ? 0 : m->glyphs[accents[i].mark - 0x20].advance; }

static NativeFontQuad* put(const FontMetrics* m, NativeFontQuad* q, unsigned char c, float l, float t, float r, float b, float lean) {
    const GlyphMetrics* g = &m->glyphs[c - 0x20];
    if (!there(m, c)) return q;
    *q = (NativeFontQuad){.x0 = l, .y0 = t, .x1 = r, .y1 = b, .u0 = g->u0, .v0 = g->v0, .u1 = g->u1, .v1 = g->v1, .lean = lean};
    return q + 1;
}
/* What belongs on top of, below or beside the plain letter, which stands at x, y: up to three pieces, made from the font's own ' . , and ~. */
int native_letter_marks(const FontMetrics* m, unsigned char c, float x, float y, NativeFontQuad to[3]) {
    int i = accent_of(m, c);
    if (i < 0 || accents[i].kind == NONE) return 0;
    const GlyphMetrics* g = &m->glyphs[accents[i].base - 0x20];
    float l = x - g->off_x, t = y - g->off_y, r = l + g->box_w, b = t + g->box_h, mid = (l + r) / 2, em = m->glyphs['E' - 0x20].box_h;
    NativeFontQuad* q = to;
    if (accents[i].kind == PAIR) {
        const GlyphMetrics* h = &m->glyphs[accents[i].mark - 0x20];
        float from = x + g->advance - h->off_x, top = y - h->off_y;
        return (int)(put(m, q, accents[i].mark, from, top, from + h->box_w, top + h->box_h, 0) - to);
    }
    /* Some fonts have a dark edge, which is in the letters' boxes. It stays as wide as it is, or it would leave nothing of a small mark. */
    float dot = m->glyphs['.' - 0x20].box_w, edge = dot > em * 0.35f ? (dot - em * 0.2f) / 2 : 0;
    float high = em * 0.34f, wide = em * 0.17f, lift = t - high * 0.62f, lean = high * 0.55f;
    switch (accents[i].kind) {
    case ACUTE: q = put(m, q, '\'', mid - wide / 2, lift, mid + wide / 2, lift + high, lean); break;
    case GRAVE: q = put(m, q, '\'', mid - wide / 2, lift, mid + wide / 2, lift + high, -lean); break;
    case HAT: {     /* two strokes that lean against each other */
        float foot = em * 0.15f + edge * 0.5f, half = em * 0.08f, top = lift + high * 0.15f;
        q = put(m, q, '\'', mid - foot - half, top, mid - foot + half, lift + high, foot * 0.8f); q = put(m, q, '\'', mid + foot - half, top, mid + foot + half, lift + high, -foot * 0.8f);
        if (edge > 0 && q - to == 2) { const GlyphMetrics* a = &m->glyphs['\'' - 0x20]; to[1].x0 += edge; to[1].u0 += edge / a->box_w * (a->u1 - a->u0); }      /* its dark edge would hide the first */
        break;
    }
    case WAVE: {        /* a ~, or two short strokes, the second a little lower */
        const GlyphMetrics *w = &m->glyphs['~' - 0x20], *d = &m->glyphs['-' - 0x20]; float h = (d->box_h - 2 * edge) * 0.8f, half = em * 0.3f; if (h > em * 0.2f) h = em * 0.2f;
        if (there(m, '~')) { float size = em * 0.62f / w->box_w, tall = w->box_h * size; q = put(m, q, '~', mid - em * 0.31f, t - tall * 1.25f, mid + em * 0.31f, t - tall * 0.25f, 0); break; }
        if (edge > 0) {     /* the two touch without the dark edge between them */
            float cut = edge * 1.5f / d->box_w * (d->u1 - d->u0);
            q = put(m, q, '-', mid - half, t - h * 1.3f, mid - edge, t - h * 0.3f, 0); q = put(m, q, '-', mid + edge, t - h, mid + half, t, 0);
            if (q - to == 2) { to[0].u1 -= cut; to[1].u0 += cut; }
            break;
        }
        q = put(m, q, '-', mid - half, t - h * 1.5f, mid + half * 0.15f, t - h * 0.5f, 0); q = put(m, q, '-', mid - half * 0.15f, t - h * 1.1f, mid + half, t - h * 0.1f, 0); break;
    }
    case DOTS: case RING: {
        const GlyphMetrics* p = &m->glyphs['.' - 0x20];
        float s = p->box_w * 0.85f, h = p->box_h * 0.85f, down = t - h * 0.9f;
        q = put(m, q, '.', mid - s * 1.05f, down, mid - s * 0.05f, down + h, 0); q = put(m, q, '.', mid + s * 0.05f, down, mid + s * 1.05f, down + h, 0); break;
    }
    case TAIL: { const GlyphMetrics* p = &m->glyphs[',' - 0x20]; q = put(m, q, ',', mid - p->box_w / 2, b - p->box_h * 0.35f, mid + p->box_w / 2, b + p->box_h * 0.65f, 0); break; }
    }
    if (edge > 0 && (accents[i].kind <= HAT || accents[i].kind == WAVE)) for (NativeFontQuad* e = to; e < q; e++) {
        e->lean *= (e->y1 - e->y0 + 2 * edge) / (e->y1 - e->y0);
        e->x0 -= edge; e->x1 += edge; e->y0 -= edge; e->y1 += edge;
    }
    return (int)(q - to);
}

/* The biographies are longer in other languages, up to 28 lines where 19 fit. A text that is too tall gets smaller letters, and with them longer lines. */
void native_text_fits(PfxFontString* s, PfxFontSlot* font, const char* text, float wide, int halign) {
    enum { TALLEST = 330, SMALLEST = 14 };      /* twentieths */
    int small = 20;
    if (game_language() == ENGLISH) return;
    while (s->height * small > TALLEST * 20 && small > SMALLEST) {
        small--;
        pfxfont_string_cleanup(s); pfxfont_string_init(s);
        pfxfont_string_set(s, font, text, wide * 20 / small, halign);
    }
    if (small == 20) return;
    float by = small / 20.0f;
    for (PfxFontInstance* i = &s->instance0; i; i = i->next) for (unsigned k = 0; i->dl && k < i->dl_size; k++) {
        NativeFontQuad* q = (NativeFontQuad*)i->dl + k;
        q->x0 *= by; q->x1 *= by; q->y0 *= by; q->y1 *= by; q->lean *= by;
    }
    s->height *= by; s->width *= by;
}
