/* Where an online fight takes place. After both have chosen their fighters, both pick a stage at the same time and one of the two picks
   is drawn. After a match, whoever lost it picks alone. On the same page each can switch the death traps off for the coming fight; one is enough.
   Both computers run this page from both players' buttons, like everything online.
   Neither can steer the draw, not even with a changed program: each first sends the fingerprint of a secret number, and only when both
   have the other's, the numbers themselves. The result comes from both. Whoever sends none, or another than announced, is not drawn. */
#include "game/game_info.h"
#include "game/settings.h"
#include "platform/display_metrics.h"
#include "runtime/fonts.h"
#include "runtime/mk_proc.h"
#include "runtime/outlive.h"
#include "rw/rwcore_types.h"
#include "scene.h"
#include "online.h"
#include "stagepick.h"
#include "window.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void menu_sound(int sound), sprite_add(int which, const RwTexture* texture, int from, int to, const SpriteVertex corners[4]);
extern int native_arena(int i, RwTexture** picture);        /* game/src/game/pselect.c */
extern const char* native_arena_name(int arena);
extern unsigned int genlrand(void);

enum { ARENAS = 23, RANDOM = ARENAS, CELLS, ACROSS = 8, SECONDS = 20, PATIENCE = 5 * 60, SHOWN = 130, HOPS = 13 };
enum { AT_READY = 40, AT_TRAPS, AT_BACK };       /* after the cells, what a click can be on */
enum { SHUT, PICKS, OPENS, DRAWS, SHOWS };

static OUTLIVES struct { int picker /* -1: both */, no_traps[2]; } kept;
static struct { int phase, since, left, ready[2], box[2], who, same, arena, both; unsigned int before[2]; int again[2]; } pick;
static struct { int n; unsigned char is[SECRET_PRINT + SECRET]; } heard[2];       /* 11 bits a tick, put together */
static struct { int bits; unsigned int rest; } part[2];

void stage_pick_fresh(void) { kept.picker = -1; kept.no_traps[0] = kept.no_traps[1] = 0; pick.phase = SHUT; }
void stage_pick_over(int winner) { if (winner == 1 || winner == 2) kept.picker = 2 - winner; }      /* 1 or 2: the loser is the other */
int stage_pick_up(void) { return pick.phase != SHUT; }
static int picks(int p) { return kept.picker < 0 || kept.picker == p; }

static void go(int phase) { pick.phase = phase; pick.since = 0; }
static void hear(int p, int word) {
    part[p].rest |= (unsigned int)(word & 0x7FF) << part[p].bits; part[p].bits += 11;
    while (part[p].bits >= 8 && heard[p].n < (int)sizeof heard[p].is) { heard[p].is[heard[p].n++] = (unsigned char)part[p].rest; part[p].rest >>= 8; part[p].bits -= 8; }
    if (heard[p].n == SECRET_PRINT || heard[p].n == sizeof heard[p].is) { part[p].rest = 0; part[p].bits = 0; }        /* each of the two begins with a word of its own */
}
static void press(int p, unsigned int now) {
    if (now & PAD_4) { if (!pick.ready[p]) { kept.no_traps[p] ^= 1; menu_sound(0); } return; }
    if (now & (PAD_1 | PAD_2) && pick.ready[p]) { pick.ready[p] = 0; menu_sound(0); return; }
    if (now & PAD_3 && !pick.ready[p]) { pick.ready[p] = 1; menu_sound(2); return; }
    if (pick.ready[p] || !picks(p)) return;
    int at = pick.box[p], row = at / ACROSS, column = at % ACROSS, rows = (CELLS + ACROSS - 1) / ACROSS;
    if (now & PAD_LEFT) at = at % ACROSS ? at - 1 : (row + 1) * ACROSS - 1;
    else if (now & PAD_RIGHT) at = column == ACROSS - 1 || at == CELLS - 1 ? row * ACROSS : at + 1;
    else if (now & (PAD_UP | PAD_DOWN)) at = (row + (now & PAD_UP ? rows - 1 : 1)) % rows * ACROSS + column;
    if (at >= CELLS) at = CELLS - 1;
    if (at != pick.box[p]) { pick.box[p] = at; menu_sound(0); }
}
static void point(int p, int place) {
    if (place >= 0 && place < CELLS) {
        if (pick.ready[p] || !picks(p)) return;
        if (place == pick.box[p]) press(p, PAD_3); else { pick.box[p] = place; menu_sound(0); }
    }
    else if (place == AT_READY) press(p, pick.ready[p] ? PAD_2 : PAD_3);
    else if (place == AT_TRAPS) press(p, PAD_4);
    else if (place == AT_BACK) press(p, PAD_2);
}
/* Every tick: takes the buttons of both while the page is up. */
void stage_pick_step(unsigned int held[2]) {
    if (pick.phase == SHUT) return;
    for (int p = 0; p < 2; p++) {
        int place = online_pointed(p); unsigned int now = held[p] & ~pick.before[p], way = held[p] & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT);
        if (place >= SECRET_WORD) { hear(p, place); place = -1; }
        else pick.before[p] = held[p];
        held[p] = 0;
        if (pick.phase != PICKS) continue;
        pick.again[p] = way && !now ? pick.again[p] + 1 : 0;
        if (pick.again[p] > 22 && pick.again[p] % 6 == 0) now |= way;
        if (now) press(p, now);
        if (place >= 0) point(p, place);
    }
}

static void rest(void) { _mkproc_sleep_ticks = 1; aproc->vtbl->sleep(); pick.since++; }
static int honest(int p) { return heard[p].n == sizeof heard[p].is && online_secret_fits(p, heard[p].is, heard[p].is + SECRET_PRINT); }
static int arena_of(int box, unsigned int dice) { return native_arena(box == RANDOM ? (int)(dice % ARENAS) : box, 0); }

/* From the character select's own process: -> the arena */
int stage_pick(void) {
    memset(&pick, 0, sizeof pick); memset(heard, 0, sizeof heard); memset(part, 0, sizeof part);
    pick.before[0] = pick.before[1] = ~0u; pick.who = -1; pick.arena = -1; pick.both = kept.picker < 0;
    for (int p = 0; p < 2; p++) pick.box[p] = RANDOM;
    load_font(5); load_font(6);
    online_secret();
    go(PICKS);
    for (pick.left = SECONDS * 60; pick.left > 0 && !(pick.ready[0] && pick.ready[1]); pick.left--) rest();
    pick.ready[0] = pick.ready[1] = 1;       /* when the time is up, what is marked counts */
    go(OPENS);
    int good[2];
    while ((heard[0].n < SECRET_PRINT || heard[1].n < SECRET_PRINT) && pick.since < PATIENCE) rest();
    for (int p = 0; p < 2; p++) good[p] = heard[p].n >= SECRET_PRINT;       /* whoever keeps back even the fingerprint has lost the draw already */
    if (good[0] && good[1]) {
        online_secret_open();
        while ((heard[0].n < (int)sizeof heard[0].is || heard[1].n < (int)sizeof heard[1].is) && pick.since < PATIENCE) rest();
        for (int p = 0; p < 2; p++) good[p] = honest(p);
    }
    unsigned int dice = good[0] && good[1] ? online_secret_sum(heard[0].is + SECRET_PRINT, heard[1].is + SECRET_PRINT) : genlrand();
    pick.who = !pick.both ? kept.picker : good[0] != good[1] ? good[1] : (int)(dice & 1);
    int arena = arena_of(pick.box[pick.who], dice >> 1);
    if (getenv("MKD_STAGE") && atoi(getenv("MKD_STAGE")) > 1) arena = atoi(getenv("MKD_STAGE"));       /* for tests, on both sides */
    pick.same = pick.both && pick.box[0] == pick.box[1];
    if (getenv("MKD_STAGE")) printf("stage: %s picks, %d and %d, honest %d %d, dice %08x: player %d, arena %d\n", pick.both ? "each" : kept.picker ? "two" : "one", pick.box[0], pick.box[1], good[0], good[1], dice, pick.who + 1, arena);
    game_settings.death_traps = !kept.no_traps[0] && !kept.no_traps[1];
    if (pick.both && !pick.same) {
        go(DRAWS);
        for (int hop = 0, wait = 4; hop < HOPS; hop++, wait += hop > 7 ? 4 : 1) { pick.left = pick.who ^ ((HOPS - 1 - hop) & 1); menu_sound(0); for (int i = 0; i < wait; i++) rest(); }
    }
    pick.arena = arena;
    menu_sound(2);
    go(SHOWS);
    for (int i = 0; i < SHOWN; i++) rest();
    pick.phase = SHUT;
    return pick.arena;
}

/* ---- the picture: 640 wide in the middle, and 106 more on each side, since online it is always 16:9 ---- */
enum { CELL_W = 102, CELL_H = 57, GRID = -88, GRID_TOP = 66, PANEL = 262, PANEL_TOP = 248, PANEL_END = 452, SHOT_W = 200, SHOT_H = 100, READY_TOP = 372, READY_HIGH = 44, TRAPS_TOP = 408 };
static const unsigned char gold[3] = {214, 164, 48}, white[3] = {235, 235, 230}, grey[3] = {140, 150, 146}, dark[3] = {70, 74, 72}, colour_of[2][3] = {{214, 52, 36}, {58, 128, 220}};
static float panel_left(int p) { return p ? 726 - PANEL : -86; }
static void cell_at(int i, float* l, float* t) { int row = i / ACROSS, last = row == CELLS / ACROSS ? CELLS % ACROSS : ACROSS; *l = GRID + (ACROSS - last) * CELL_W / 2.0f + i % ACROSS * CELL_W; *t = GRID_TOP + row * CELL_H; }

static void flat(const RwTexture* t, float l, float top, float r, float b, const unsigned char* c, int alpha) {
    SpriteVertex v[4];
    memset(v, 0, sizeof v);
    for (int i = 0; i < 4; i++) {
        int right = i > 1, high = i == 1 || i == 2;
        v[i].pos[0] = ((right ? r : l) + (screen_width - 640) / 2) / screen_width; v[i].pos[1] = (high ? top : b) / screen_height;
        v[i].uv[0] = right ? 0.995f : 0.005f; v[i].uv[1] = high ? 0.005f : 0.995f;
        memcpy(v[i].color, c, 3); v[i].color[3] = (unsigned char)alpha;
    }
    sprite_add(1, t, 5, 6, v);
}
static void edge(float l, float t, float r, float b, float wide, const unsigned char* c, int alpha) {
    flat(0, l, t, r, t + wide, c, alpha); flat(0, l, b - wide, r, b, c, alpha);
    flat(0, l, t + wide, l + wide, b - wide, c, alpha); flat(0, r - wide, t + wide, r, b - wide, c, alpha);
}
static void shot(int box, int arena, float l, float t, float r, float b, int light) {
    static const unsigned char ground[3] = {26, 28, 30};
    unsigned char c[3] = {(unsigned char)light, (unsigned char)light, (unsigned char)light}; RwTexture* picture = 0;
    if (arena >= 0) for (int i = 0; i < ARENAS; i++) if (native_arena(i, 0) == arena) box = i;
    if (box < ARENAS) native_arena(box, &picture);
    if (picture) { flat(picture, l, t, r, b, c, 255); return; }
    flat(0, l, t, r, b, ground, 255);
    c[0] = (unsigned char)(gold[0] * light / 255); c[1] = (unsigned char)(gold[1] * light / 255); c[2] = (unsigned char)(gold[2] * light / 255);
    window_words(window_font(FONT_TITLE), "?", (l + r) / 2, (t + b) / 2 + 7, 1, c);
}
static void panel(int p) {
    PfxFontSlot *title = window_font(FONT_TITLE), *small = &font_table[6].slot;
    float l = panel_left(p), r = l + PANEL, middle = (l + r) / 2; char text[64];
    int chosen = pick.phase == SHOWS ? pick.who == p || pick.same : pick.phase == DRAWS ? pick.left == p : 1, light = chosen ? 255 : 80;
    static const unsigned char ground[3] = {10, 10, 12};
    flat(0, l, PANEL_TOP, r, PANEL_END, ground, 170);
    edge(l, PANEL_TOP, r, PANEL_END, pick.phase >= DRAWS && chosen ? 4 : 2, pick.phase >= DRAWS && chosen ? gold : colour_of[p], chosen ? 255 : 90);
    window_words(title, online_name(p), middle, PANEL_TOP + 24, 1, colour_of[p]);
    if (picks(p)) {
        int arena = pick.phase == SHOWS && chosen ? pick.arena : -1;
        float x = middle - SHOT_W / 2, y = PANEL_TOP + 34;
        shot(pick.box[p], arena, x, y, x + SHOT_W, y + SHOT_H, light);
        if (arena < 0 && pick.box[p] < ARENAS) arena = native_arena(pick.box[p], 0);
        window_words(title, arena < 0 ? "RANDOM" : native_arena_name(arena), middle, y + SHOT_H + 21, 1, chosen ? white : dark);
    }
    else {
        snprintf(text, sizeof text, "%s picks this time", online_name(kept.picker));
        window_words(small, text, middle, PANEL_TOP + 90, 1, grey);
    }
    /* the switch of this player; only their own is theirs to press */
    snprintf(text, sizeof text, "Death traps: %s", kept.no_traps[p] ? "NO" : "YES");
    if (pick.phase == PICKS && p == online_me() && !pick.ready[p]) edge(l + 34, TRAPS_TOP, r - 34, TRAPS_TOP + 34, 1.5f, grey, 160);
    window_words(small, text, middle, TRAPS_TOP + 23, 1, kept.no_traps[p] ? colour_of[0] : pick.phase == PICKS && !pick.ready[p] ? white : grey);
    if (pick.ready[p] && pick.phase <= OPENS) window_words(title, "READY", r - 44, PANEL_TOP + 24, 1, gold);
}
void stage_pick_draw(void) {
    static const unsigned char black[3] = {0, 0, 0}, dim[3] = {44, 44, 48}, press_me[3] = {92, 24, 16};
    char text[96]; float l, t;
    if (pick.phase == SHUT) return;
    PfxFontSlot *title = window_font(FONT_TITLE), *small = &font_table[6].slot;
    int me = online_me(), traps = !kept.no_traps[0] && !kept.no_traps[1];
    native_menu_layer(1);
    flat(0, -110, 0, 750, 480, black, 255);
    /* behind it all, darkly, the stage it is about: the one drawn, or the one marked here */
    RwTexture* behind = 0; int at = pick.phase == SHOWS ? pick.box[pick.who] : picks(me) ? pick.box[me] : pick.box[!me];
    for (int i = 0; i < ARENAS; i++) if (pick.phase == SHOWS ? native_arena(i, 0) == pick.arena : i == at) native_arena(i, &behind);
    if (behind) flat(behind, -110, 0, 750, 480, dim, 255);
    window_words(title, pick.phase == SHOWS ? native_arena_name(pick.arena) : "CHOOSE A STAGE", 320, 28, 1, gold);
    if (pick.both) snprintf(text, sizeof text, "One of the two picks is drawn"); else snprintf(text, sizeof text, "%s lost the last match and picks", online_name(kept.picker));
    window_words(small, text, 320, 54, 1, grey);
    for (int i = 0; i < CELLS; i++) {
        cell_at(i, &l, &t);
        int on = pick.phase == SHOWS ? pick.who >= 0 && pick.box[pick.who] == i : pick.phase == PICKS || (picks(0) && pick.box[0] == i) || (picks(1) && pick.box[1] == i);
        shot(i, -1, l + 2, t + 2, l + CELL_W - 2, t + CELL_H - 2, on ? 235 : 60);
        for (int p = 0, in = 0; p < 2; p++) if (picks(p) && pick.box[p] == i) { edge(l + in, t + in, l + CELL_W - in, t + CELL_H - in, 3, colour_of[p], pick.phase == SHOWS && pick.who != p ? 60 : 255); in += 3; }
    }
    panel(0); panel(1);
    /* between them: the time, what holds for the traps, and what this player can press */
    if (pick.phase == PICKS) {
        snprintf(text, sizeof text, "%d", (pick.left + 59) / 60);
        window_words(title, text, 320, PANEL_TOP + 40, 1, pick.left < 5 * 60 ? colour_of[0] : white);
        flat(0, 220, READY_TOP, 420, READY_TOP + READY_HIGH, press_me, pick.ready[me] ? 90 : 230); edge(220, READY_TOP, 420, READY_TOP + READY_HIGH, 2, gold, pick.ready[me] ? 90 : 255);
        window_words(title, pick.ready[me] ? "CHANGE" : "READY", 320, READY_TOP + 29, 1, white);
    }
    else if (pick.phase == DRAWS) window_words(title, "DRAWING...", 320, PANEL_TOP + 40, 1, white);
    window_words(small, traps ? "Death traps are on" : "Death traps are off", 320, PANEL_TOP + 82, 1, traps ? white : colour_of[0]);
    if (pick.phase == PICKS) window_words(small, "One NO turns them off", 320, PANEL_TOP + 102, 1, grey);
#ifdef MKD_PS2
    const char ok = '{', back = pointer_usual_back() == PAD_1 ? '}' : '+', switches = '=';
#else
    const char ok = '+', back = pointer_usual_back() == PAD_1 ? '=' : '}', switches = '{';
#endif
    if (pick.phase == PICKS) {
        if (pick.ready[me]) snprintf(text, sizeof text, "%c  Change", back); else snprintf(text, sizeof text, "%c  Ready      %c  Death traps", ok, switches);
        window_words(small, text, 320, 472, 1, white);
    }
    native_menu_layer(0);
}
/* what a click of the player here is on; -1: nothing */
int stage_pick_point(const Pointer* p) {
    float x = p->x * screen_width - (screen_width - 640) / 2, y = p->y * 480, l, t;
    if (p->back & 2) return AT_BACK;
    if (!(p->choose & 2) || pick.phase != PICKS) return -1;
    for (int i = 0; i < CELLS; i++) { cell_at(i, &l, &t); if (x >= l && x < l + CELL_W && y >= t && y < t + CELL_H) return i; }
    if (x >= 210 && x < 430 && y >= READY_TOP - 6 && y < READY_TOP + READY_HIGH + 6) return AT_READY;
    l = panel_left(online_me());
    return x >= l && x < l + PANEL && y >= TRAPS_TOP - 8 && y < PANEL_END ? AT_TRAPS : -1;
}
