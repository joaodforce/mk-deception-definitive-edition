/* The page where one picks a stage at the character select. The marked stage itself is behind it, drawn live, with a camera that drifts
   round the place where the fighters begin; below are all stages as cards in two rows that roll.
   The original's window with the arenas is still there and stays in charge: this page comes when it opens, takes the buttons, and closes
   it with the stage that was picked, or without one. Only it is not drawn.
   As on Motor Kombat's page with the tracks, a stage cannot be taken down again without leaving the screen. So all is remembered before
   the first one is read, and put back before the next and at the end (snapshot.c). What this page itself knows outlives that. */
#include "game/game_info.h"
#include "game/settings.h"
#include "platform/display_metrics.h"
#include "runtime/asset.h"
#include "runtime/cam.h"
#include "runtime/fonts.h"
#include "runtime/mk_obj.h"
#include "runtime/mk_proc.h"
#include "runtime/mtRand2.h"
#include "runtime/outlive.h"
#include "rw/rwcamera_internal.h"
#include "rw/rwcore_types.h"
#include "scene.h"
#include "snapshot.h"
#include "stagepage.h"
#include "stages.h"
#include "window.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int native_arena(int i, RwTexture** picture), native_arena_flags(int i), native_arena_window(void), native_arena_marked(void);      /* game/src/game/pselect.c */
extern const char* native_arena_name(int arena);
extern void pselect_set_arena(int which), menu_sound(int sound), sprite_add(int which, const RwTexture* texture, int from, int to, const SpriteVertex corners[4]);
extern void renderer_unlink(void), renderer_put_back(void), sound_remember(int), sound_recall(int), sound_forget(void);
extern int load_background(int arena), arena_middle(float at[3], float* from), flow_together(void), exec_tick_ctr;
extern unsigned int genlrand(void); extern unsigned long long SDL_GetTicksNS(void); extern void game_heap(void** from, size_t* size);
extern RwCamera* Camera;

/* the cards: Deception's stages and RANDOM fill twelve columns, Deadly Alliance's come after them */
enum { OWN = 23, RANDOM = OWN, OWN_CARDS, ROWS = 2, SLOT = 0x17006A };
enum { SETTLES = 14, SHOWS = 16, FADES = 10, HELD = 22, AGAIN = 5 };
enum { DOWN, PICKS, PUTS_BACK, CLOSES, FADES_OUT };
enum { NOTHING, READS, EMPTIES };
static OUTLIVES struct {
    int phase, since, box, by, picked, wants, reads, taken, there /* which card's stage is loaded, plus one */, last, still, shown, repeat;
    unsigned int before[2]; float scroll, seen; unsigned long long took;
} p;

static int cards(void) { return OWN_CARDS + stages_to_choose(); }
static int arena_at(int card) { return card < OWN ? card : card - 1; }          /* its place in the game's own table */
static int card_of(int arena) { return arena < OWN ? arena : arena + 1; }
static int columns(int section) { return section ? (cards() - OWN_CARDS + ROWS - 1) / ROWS : OWN_CARDS / ROWS; }
static void where(int card, int* column, int* row) {
    int second = card >= OWN_CARDS, i = second ? card - OWN_CARDS : card, wide = columns(second);
    *column = i % wide + (second ? columns(0) : 0); *row = i / wide;
}
static int card_at(int column, int row) {
    int second = column >= columns(0), wide = columns(second), i = column - (second ? columns(0) : 0) + row * wide;
    i += second ? OWN_CARDS : 0;
    return i < cards() ? i : i - wide;
}
int stage_page_up(void) { return p.phase != DOWN && p.phase != FADES_OUT; }
void stage_page_forget(void) { snapshot_drop(SNAPSHOT_TRACK); memset(&p, 0, sizeof p); }

/* ---- the buttons ---- */
static void go(int phase) { p.phase = phase; p.since = 0; }
static void ends(int picked) { p.picked = picked; menu_sound(picked >= 0 ? 2 : 1); p.wants = p.taken ? EMPTIES : NOTHING; go(PUTS_BACK); }
static void marks(int card) { if (card != p.box) { p.box = card; menu_sound(0); } }
void stage_page_step(unsigned int held[2]) {
    static OUTLIVES int opener;
    if (flow_together()) return;        /* online there is another page, src/stagepick.c */
    for (int i = 0; i < 2; i++) {
        unsigned int now = held[i] & ~p.before[i];
        p.before[i] = held[i];
        if (p.phase == DOWN) { if (now) opener = i; continue; }
        held[i] = 0;
        if (p.phase == CLOSES && i == p.by && native_arena_window() && p.since % 12 < 4) held[i] = p.picked >= 0 ? PAD_3 : PAD_2;       /* the original's window closes as it always did */
        if (p.phase != PICKS || i != p.by) continue;
        unsigned int way = p.before[i] & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT);
        p.repeat = way && !now ? p.repeat + 1 : 0;
        if (p.repeat > HELD && p.repeat % AGAIN == 0) now |= way;
        int column, row, all = columns(0) + (cards() > OWN_CARDS ? columns(1) : 0);
        where(p.box, &column, &row);
        if (now & PAD_LEFT) marks(card_at((column + all - 1) % all, row));
        else if (now & PAD_RIGHT) marks(card_at((column + 1) % all, row));
        else if (now & (PAD_UP | PAD_DOWN)) marks(card_at(column, !row));
        else if (now & PAD_3) ends(p.box == RANDOM ? (int)(genlrand() % (cards() - 1)) : arena_at(p.box));
        else if (now & (PAD_2 | PAD_1)) ends(-1);
    }
    if (p.phase == DOWN) p.by = opener;
}

/* ---- the stage itself ---- */
/* Between ticks, when no process is running. */
void stage_page_between(void) {
    if (p.wants == NOTHING) return;
    p.took = SDL_GetTicksNS();
    if (!p.taken) { renderer_unlink(); snapshot_take(SNAPSHOT_TRACK); sound_remember(2); p.taken = 1; }
    else {
        int seconds = g_game_info.elapsed_seconds, all_seconds = g_game_info.play_seconds, ticks = exec_tick_ctr; unsigned int seed = genlrand(), down[2] = {g_game_info.pads[0].buttons, g_game_info.pads[1].buttons};
        if (!snapshot_restore(SNAPSHOT_TRACK)) return;
        exec_tick_ctr = ticks; g_game_info.elapsed_seconds = seconds; g_game_info.play_seconds = all_seconds; sgenrand(seed); reload_rnd_tbl();
        for (int i = 0; i < 2; i++) g_game_info.pads[i].buttons = down[i];
        renderer_put_back(); sound_recall(2);
    }
    p.there = 0; p.reads = p.wants == READS; p.wants = NOTHING; p.took = SDL_GetTicksNS() - p.took;
}
/* The camera sways round the middle, never far from where a fight looks from, as behind it a wall may stand. */
static void look(void) {
    float at[3], from; if (!camera_obj || !arena_middle(at, &from)) return;
    float t = exec_tick_ctr % 100000 / 60.0f, turn = from + 0.55f * sinf(t * 0.21f), far = 6.2f + 0.8f * sinf(t * 0.13f), high = 2.1f + 0.7f * sinf(t * 0.17f);
    float eye[3] = {at[0] + far * sinf(turn), at[1] + high, at[2] + far * cosf(turn)}, x = at[0] - eye[0], y = at[1] + 1.5f - eye[1], z = at[2] - eye[2];
    memcpy(&camera_obj->pos.value, eye, 12); camera_obj->ang.x = -atan2f(y, sqrtf(x * x + z * z)); camera_obj->ang.y = atan2f(x, z); camera_obj->ang.z = 0;
    camera_obj->flags.transform_dirty = 1; camera_obj->flags.bit08_7 = 1; update_mkobj(camera_obj);
    CameraSize(Camera, 0, 0.5f, 640 / 448.0f);
}
static void stage(void) {
    if (p.reads) {
        unsigned long long began = SDL_GetTicksNS(); int arena = native_arena(arena_at(p.box), 0);
        p.reads = 0; p.there = load_background(arena) ? p.box + 1 : 0;
        if (getenv("MKD_STAGES")) { void* from; size_t size; game_heap(&from, &size); printf("stage %d (%s) read in %.1f ms, remembered or put back in %.1f ms, the game has %zu MB\n", arena, native_arena_name(arena), (SDL_GetTicksNS() - began) / 1e6, p.took / 1e6, size >> 20); }
        p.shown = 0; p.still = -100000 * !p.there;
    }
    if (p.there) look();
    if (p.there == p.box + 1) { p.still = 0; if (p.shown < SHOWS) p.shown++; return; }
    if (p.shown) p.shown--;
    if (p.last != p.box) { p.last = p.box; p.still = 0; }
    if (p.box != RANDOM && ++p.still == SETTLES) p.wants = READS;
}
/* so far the cards have rolled: the marked one stays away from the edges */
enum { CARD_W = 96, CARD_H = 48, STEP_X = 102, STEP_Y = 54, EDGE = 22, CARDS_TOP = 323, NAME_TOP = 232, NAME_LOW = 281, LOW = 431 };
static float beyond(void) { return (screen_width - 640) / 2.0f; }
static float rolled(void) {
    float wide = 640 + 2 * beyond() - 2 * EDGE, all = (columns(0) + (cards() > OWN_CARDS ? columns(1) : 0)) * STEP_X - (STEP_X - CARD_W); int column, row;
    where(p.box, &column, &row);
    float to = column * STEP_X + CARD_W / 2 - wide / 2;
    return all <= wide ? (all - wide) / 2 : to < 0 ? 0 : to > all - wide ? all - wide : to;
}
float p_stage_page(void) {
    for (;;) {
        int open = native_arena_window();
        p.since++;
        if (p.phase == DOWN && open) {
            p.box = p.last = card_of(native_arena_marked()); p.still = p.shown = p.there = p.wants = p.reads = p.taken = p.repeat = 0; p.picked = -1; p.scroll = rolled();
            go(PICKS);
        }
        else if (p.phase == PICKS && p.since > SETTLES) stage();
        else if (p.phase == PUTS_BACK && p.wants == NOTHING) { snapshot_drop(SNAPSHOT_TRACK); p.taken = 0; if (p.picked >= 0) pselect_set_arena(p.picked); go(CLOSES); }
        else if (p.phase == CLOSES && !open && p.since > SETTLES) go(FADES_OUT);
        else if (p.phase == FADES_OUT && p.since > FADES) go(DOWN);
        p.scroll += (rolled() - p.scroll) * 0.22f;
        _mkproc_sleep_ticks = 1; aproc->vtbl->sleep();
    }
    return -1;
}

/* ---- the picture, on the menus' 640 by 480 and as far to the sides as the window goes ---- */
static const unsigned char white[3] = {255, 255, 255}, gold[3] = {226, 178, 84}, dull[3] = {92, 88, 76}, dark[3] = {120, 120, 120}, black[3] = {0, 0, 0}, soft[3] = {176, 172, 160};
void stage_piece(const RwTexture* t, StageBox at, float u0, float v0, float u1, float v1, const unsigned char* c, int above, int below) {
    SpriteVertex v[4]; memset(v, 0, sizeof v);
    for (int i = 0; i < 4; i++) {
        int right = i > 1, low = i == 0 || i == 3;
        v[i].pos[0] = ((right ? at.r : at.l) + beyond()) / screen_width; v[i].pos[1] = (low ? at.b : at.t) / screen_height;
        v[i].uv[0] = right ? u1 : u0; v[i].uv[1] = low ? v1 : v0; memcpy(v[i].color, c, 3); v[i].color[3] = (unsigned char)(low ? below : above);
    }
    sprite_add(1, t, 5, 6, v);
}
void stage_rim(StageBox b, float thick, const unsigned char* c) {
    stage_piece(0, (StageBox){b.l - thick, b.t - thick, b.r + thick, b.t}, 0, 0, 0, 0, c, 255, 255); stage_piece(0, (StageBox){b.l - thick, b.b, b.r + thick, b.b + thick}, 0, 0, 0, 0, c, 255, 255);
    stage_piece(0, (StageBox){b.l - thick, b.t, b.l, b.b}, 0, 0, 0, 0, c, 255, 255); stage_piece(0, (StageBox){b.r, b.t, b.r + thick, b.b}, 0, 0, 0, 0, c, 255, 255);
}
static const RwTexture* art(const char* name) { return load_named_tga_from_slot(SLOT, name); }
#ifdef MKD_PS2
#define SMALL_FONT "MINIONCOND_14"
#else
#define SMALL_FONT "GC_MINIONCOND_14"
#endif
PfxFontSlot* stage_small_font(void) {        /* the letters of the select screen itself */
    static PfxFontSlot f; int size = 0;
    f.face = (FontFace*)art(SMALL_FONT); f.metrics = f.face ? load_named_binary_block(SLOT, SMALL_FONT "_MET", &size) : 0;
    if (!f.face || !f.metrics) return window_font(FONT_TITLE);
    f.face->filter_flags = (f.face->filter_flags & 0xFFFF0000) | 0x3301;
    return &f;
}
void stage_plate(StageBox b) {        /* the arenas' name plate, whose picture is its right half */
    const RwTexture* t = art("ARENANAME_BKGD"); float middle = (b.l + b.r) / 2; if (!t) return;
    stage_piece(t, (StageBox){middle, b.t, b.r, b.b}, 0, 0, 1, 1, white, 255, 255); stage_piece(t, (StageBox){b.l, b.t, middle, b.b}, 1, 0, 0, 1, white, 255, 255);
}
void stage_title(const char* text) {        /* stands in the arenas' window, whose middle is left out */
    enum { WIDE = 180 }; static const float cut[2][2] = {{0, 0.2f}, {0.9f, 1}}; float at = 12; const RwTexture* t = art("ARENAPIECE2");
    for (int i = 0; t && i < 2; i++) {
        float high = (cut[i][1] - cut[i][0]) * WIDE;
        stage_piece(t, (StageBox){320, at, 320 + WIDE, at + high}, 0, cut[i][0], 1, cut[i][1], white, 255, 255); stage_piece(t, (StageBox){320 - WIDE, at, 320, at + high}, 1, cut[i][0], 0, cut[i][1], white, 255, 255);
        at += high;
    }
    window_words(window_font(FONT_TITLE), text, 320, 49, 1, gold);
}
static StageBox card_box(int card) {
    int column, row; where(card, &column, &row);
    float l = EDGE - beyond() + column * STEP_X - p.scroll, t = CARDS_TOP + row * STEP_Y;
    return (StageBox){l, t, l + CARD_W, t + CARD_H};
}
static StageBox button(int right) { float l = right ? 640 + beyond() - EDGE - 155 : EDGE - beyond(); return (StageBox){l, LOW, l + 155, LOW + 38}; }
void stage_card_picture(int card, StageBox b, int bright) {
    unsigned char c[3] = {(unsigned char)bright, (unsigned char)bright, (unsigned char)bright}; RwTexture* t = 0;
    if (card != RANDOM) native_arena(arena_at(card), &t);
    if (t) { stage_piece(t, b, 0.004f, 0.008f, 0.996f, 0.992f, c, 255, 255); return; }
    static const unsigned char ground[3] = {24, 20, 16};
    stage_piece(0, b, 0, 0, 0, 0, ground, 255, 255);
    for (int i = 0; i < 3; i++) c[i] = (unsigned char)(gold[i] * bright / 255);
    window_words(window_font(FONT_TITLE), "?", (b.l + b.r) / 2, (b.t + b.b) / 2 + 7, 1, c);
}
void stage_features(int card, float top) {      /* what there is in it, with the original's own signs */
    static const struct { int flag; const char *sign, *says; } all[] = {{4, "AXEICON", "WEAPON"}, {2, "ARROWICON", "MORE THAN ONE FLOOR"}, {1, "SKULLICON", "DEATH TRAP"}};
    PfxFontSlot* small = stage_small_font(); float wide = 0, x; int flags = card == RANDOM ? 0 : native_arena_flags(arena_at(card));
    for (int i = 0; i < 3; i++) if (flags & all[i].flag) wide += 25 + window_width(small, all[i].says) + 18;
    x = 320 - (wide - 18) / 2;
    for (int i = 0; i < 3; i++) if (flags & all[i].flag) {
        const RwTexture* t = art(all[i].sign); if (t) stage_piece(t, (StageBox){x, top, x + 22, top + 20}, 0.21f, 0.235f, 0.78f, 0.755f, white, 255, 255);
        window_words(small, all[i].says, x + 25, top + 15, 0, soft); x += 25 + window_width(small, all[i].says) + 18;
    }
}
/* its picture over the whole screen; drift, 0 to 1, moves it a little */
void stage_behind(int card, float drift, const unsigned char* c, int alpha) {
    if (card == RANDOM) {        /* one stage after the other, darkly */
        enum { LASTS = 100, FADE = 30 }; static const unsigned char dim[3] = {84, 84, 84}; int n = exec_tick_ctr / LASTS, in = exec_tick_ctr % LASTS;
        stage_behind((n * 7 + 7 * (OWN - 1)) % OWN, drift, dim, alpha); if (in < FADE) stage_behind(n * 7 % OWN, drift, dim, alpha * in / FADE); else stage_behind(n * 7 % OWN, drift, dim, alpha);
        return;
    }
    StageBox all = {-beyond(), 0, 640 + beyond(), 480}; RwTexture* t = 0; if (card != RANDOM) native_arena(arena_at(card), &t);
    float shape = (all.r - all.l) / 480, part = shape < 2 ? shape / 2 : 1, high = shape > 2 ? 2 / shape : 1, left = 0.5f - part / 2, over = 0.5f - high / 2;
    left += (drift - 0.5f) * 2 * left * 0.9f;
    if (t) stage_piece(t, all, left, over, left + part, over + high, c, alpha, alpha); else stage_piece(0, all, 0, 0, 0, 0, black, alpha, alpha);
}
void stage_page_draw(void) {
    StageBox all = {-beyond(), 0, 640 + beyond(), 480}; char text[40];
    if (p.phase == DOWN) return;
    native_menu_layer(1);
    if (p.phase == FADES_OUT) { int left = 255 * (FADES - p.since) / FADES; if (left > 0) stage_piece(0, all, 0, 0, 0, 0, black, left, left); native_menu_layer(0); return; }
    int cover = 255 - 255 * p.shown / SHOWS;
    if (!p.there || cover) {        /* until the stage itself is there, its picture over the whole screen */
        if (!p.there) cover = 255;
        stage_behind(p.box, 0, dark, cover);
    }
    stage_piece(0, (StageBox){all.l, 0, all.r, 90}, 0, 0, 0, 0, black, 170, 0); stage_piece(0, (StageBox){all.l, 225, all.r, 325}, 0, 0, 0, 0, black, 0, 190); stage_piece(0, (StageBox){all.l, 325, all.r, 480}, 0, 0, 0, 0, black, 190, 235);
    stage_title("Select An Arena");
    PfxFontSlot *big = window_font(FONT_TITLE), *small = stage_small_font();
    const char* name = p.box == RANDOM ? "RANDOM" : native_arena_name(native_arena(arena_at(p.box), 0));
    float half = window_width(big, name) / 2 + 40; if (half < 140) half = 140;
    stage_plate((StageBox){320 - half, NAME_TOP, 320 + half, NAME_LOW}); window_words(big, name, 320, NAME_TOP + 32, 1, white);
    stage_features(p.box, NAME_LOW + 2);
    for (int k = 0; k < 2; k++) for (int i = 0; i < cards(); i++) if ((i == p.box) == k) {      /* the marked one last, over its neighbours */
        StageBox b = card_box(i); if (b.r < all.l - 200 || b.l > all.r + 200) continue;
        if (k) { b.l -= 5; b.r += 5; b.t -= 2.5f; b.b += 2.5f; }
        stage_rim(b, k ? 3 : 1, k ? gold : dull); stage_card_picture(i, b, k ? 255 : 130);
    }
    if (cards() > OWN_CARDS) for (int s = 0; s < 2; s++) {
        StageBox b = card_box(s ? OWN_CARDS : 0); if (b.l > all.l - 100 && b.l < all.r) window_words(small, s ? "DEADLY ALLIANCE" : "DECEPTION", b.l, CARDS_TOP - 7, 0, gold);
    }
    const char ok = "]>[<+={}"[__builtin_ctz(PAD_3)], back = "]>[<+={}"[__builtin_ctz(pointer_usual_back())];       /* these letters are pictures of buttons */
    for (int i = 0; i < 2; i++) { StageBox b = button(i); stage_plate(b); snprintf(text, sizeof text, i ? "%c  SELECT" : "%c  BACK", i ? ok : back); window_words(small, text, (b.l + b.r) / 2, LOW + 25, 1, white); }
    native_menu_layer(0);
}
static int in(StageBox b, float x, float y, float more) { return x >= b.l - more && x <= b.r + more && y >= b.t - more && y <= b.b + more; }
/* A click or tap on a card marks it, and another one there takes it. */
unsigned int stage_page_click(float x, float y) {
    if (p.phase != PICKS) return 0;
    for (int i = 0; i < 2; i++) if (in(button(i), x, y, 3)) return i ? PAD_3 : PAD_2;
    for (int i = 0; i < cards(); i++) if (in(card_box(i), x, y, 3)) { if (i == p.box) return PAD_3; marks(i); break; }
    return 0;
}
