/* Where an online fight takes place. After both have chosen their fighters, both pick a stage at the same time and one of the two picks
   is drawn. After a match, whoever lost it picks alone. On the same page each can switch the death traps off for the coming fight; one is enough.
   Both computers run this page from both players' buttons, like everything online.
   Neither can steer the draw, not even with a changed program: each first sends the fingerprint of a secret number, and only when both
   have the other's, the numbers themselves. The result comes from both. Whoever sends none, or another than announced, is not drawn. */
#include "words.h"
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
#include "stagepage.h"
#include "window.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void menu_sound(int sound), snd_set_game_vol(float volume);
extern float snd_get_game_vol(void);
extern int native_arena(int i, RwTexture** picture);        /* game/src/game/pselect.c */
extern const char* native_arena_name(int arena);
extern unsigned int genlrand(void);

enum { ARENAS = 23, RANDOM = ARENAS, CELLS, ACROSS = 8, SECONDS = 20, PATIENCE = 5 * 60, SHOWN = 130, FADES = 32, HOPS = 13 };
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
    if (getenv("MKD_STAGE") && getenv("MKD_STAGE")[0] >= '0') arena = atoi(getenv("MKD_STAGE"));       /* for tests, on both sides */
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
    float loud = snd_get_game_vol();
    for (int i = 0; i < SHOWN; i++) { if (SHOWN - i <= FADES) snd_set_game_vol(loud * (SHOWN - i - 1) / FADES); rest(); }        /* the character select's music, until here */
    pick.phase = SHUT;
    return pick.arena;
}

/* ---- the picture: 640 wide in the middle, and 106 more on each side, since online it is always 16:9 ----
   Made of the same parts as the page without another player (src/stagepage.c). But all cards are in sight at once, so that nobody loses the
   other one's mark, and behind them is a picture: a stage read here for the one who marks it would make the two games differ. */
enum { CARD_W = 96, CARD_H = 48, STEP_X = 102, STEP_Y = 54, GRID = -85, GRID_TOP = 270, PANEL = 212, PANEL_TOP = 66, SHOT_TOP = 88, SHOT_H = 88, LOW = 432 };
static const unsigned char gold[3] = {226, 178, 84}, white[3] = {255, 255, 255}, grey[3] = {176, 172, 160}, dark[3] = {80, 80, 80}, dull[3] = {92, 88, 76}, black[3] = {0, 0, 0}, colour_of[2][3] = {{222, 58, 40}, {70, 140, 232}};
static StageBox cell(int i) { float l = GRID + i % ACROSS * STEP_X, t = GRID_TOP + i / ACROSS * STEP_Y; return (StageBox){l, t, l + CARD_W, t + CARD_H}; }
static StageBox button(int right) { return right ? (StageBox){725 - 200, LOW, 725, LOW + 38} : (StageBox){-85, LOW, -85 + 230, LOW + 38}; }
static StageBox more(StageBox b, float by) { return (StageBox){b.l - by, b.t - by, b.r + by, b.b + by}; }
static int card_of(int arena) { for (int i = 0; i < ARENAS; i++) if (native_arena(i, 0) == arena) return i; return RANDOM; }
static const char* name_of(int card) { return card >= ARENAS ? "RANDOM" : native_arena_name(native_arena(card, 0)); }
static void panel(int p) {
    PfxFontSlot *big = window_font(FONT_TITLE), *small = stage_small_font(); char text[64];
    float l = p ? 725 - PANEL : -85, middle = l + PANEL / 2;
    int won = pick.phase == SHOWS && (pick.who == p || pick.same), chosen = pick.phase == SHOWS ? won : pick.phase == DRAWS ? pick.left == p : 1;
    window_words(big, online_name(p), middle, PANEL_TOP + 14, 1, chosen ? colour_of[p] : dark);
    StageBox b = {middle - SHOT_H, SHOT_TOP, middle + SHOT_H, SHOT_TOP + SHOT_H};
    if (picks(p)) {
        int card = won ? card_of(pick.arena) : pick.box[p];
        stage_rim(b, 3, pick.phase >= DRAWS && chosen ? gold : chosen ? colour_of[p] : dull);
        stage_card_picture(card, b, chosen ? 255 : 70);
        stage_plate((StageBox){l, b.b + 6, l + PANEL, b.b + 38}); window_words(small, name_of(card), middle, b.b + 27, 1, chosen ? white : dark);
        if (pick.ready[p] && pick.phase <= OPENS) { stage_piece(0, (StageBox){b.l, b.b - 24, b.r, b.b}, 0, 0, 0, 0, black, 190, 190); window_words(small, "READY", middle, b.b - 7, 1, gold); }
    }
    else {
        stage_piece(0, b, 0, 0, 0, 0, black, 150, 150); stage_rim(b, 1, dull);
        snprintf(text, sizeof text, SAY("%s picks"), online_name(kept.picker)); window_words(small, text, middle, (b.t + b.b) / 2 + 5, 1, grey);
    }
    snprintf(text, sizeof text, SAY("Death traps: %s"), SAY(kept.no_traps[p] ? "NO" : "YES"));
    window_words(small, text, middle, b.b + 56, 1, kept.no_traps[p] ? colour_of[0] : grey);
}
void stage_pick_draw(void) {
    static const unsigned char behind[3] = {150, 150, 150};
    static int last = -1, was = -1, seen; char text[96];         /* only here, not in the game: one picture goes over into the next */
    if (pick.phase == SHUT) { last = was = -1; return; }
    PfxFontSlot *big = window_font(FONT_TITLE), *small = stage_small_font();
    int me = online_me(), traps = !kept.no_traps[0] && !kept.no_traps[1], at = pick.phase == SHOWS ? card_of(pick.arena) : picks(me) ? pick.box[me] : pick.box[!me];
    static unsigned int pictures; float drift = 0.5f + 0.5f * sinf(pictures++ * 0.004f);
    if (at != last) { was = last < 0 ? at : last; last = at; seen = 0; }
    if (seen < 15) seen++;
    native_menu_layer(1);
    stage_piece(0, (StageBox){-110, 0, 750, 480}, 0, 0, 0, 0, black, 255, 255);
    stage_behind(was, drift, behind, 255); stage_behind(at, drift, behind, seen * 17);
    stage_piece(0, (StageBox){-110, 0, 750, 130}, 0, 0, 0, 0, black, 200, 90); stage_piece(0, (StageBox){-110, 130, 750, 270}, 0, 0, 0, 0, black, 90, 200); stage_piece(0, (StageBox){-110, 270, 750, 480}, 0, 0, 0, 0, black, 200, 240);
    stage_title(pick.phase == SHOWS ? native_arena_name(pick.arena) : "Select An Arena");
    for (int k = 0; k < 2; k++) for (int i = 0; i < CELLS; i++) {
        int one = picks(0) && pick.box[0] == i, two = picks(1) && pick.box[1] == i, on = pick.phase == SHOWS ? pick.box[pick.who] == i : one || two;
        if ((one || two) != k) continue;        /* the marked ones over their neighbours */
        StageBox b = cell(i);
        if (!k) { stage_rim(b, 1, dull); stage_card_picture(i, b, pick.phase == PICKS ? 150 : 60); continue; }
        if (one && two) stage_rim(more(b, 3), 3, pick.phase == SHOWS ? gold : colour_of[me]);
        stage_rim(b, 3, pick.phase == SHOWS ? on ? gold : dull : one && two ? colour_of[!me] : colour_of[two]);
        stage_card_picture(i, b, on ? 255 : 80);
        for (int p = 0; p < 2; p++) if ((p ? two : one) && pick.phase != SHOWS) {        /* whose mark it is */
            float x = p ? b.r - 17 : b.l; stage_piece(0, (StageBox){x, b.t, x + 17, b.t + 17}, 0, 0, 0, 0, colour_of[p], 255, 255); window_words(small, p ? "2" : "1", x + 8.5f, b.t + 14, 1, white);
        }
    }
    panel(0); panel(1);
    if (pick.phase == PICKS) { snprintf(text, sizeof text, "%d", (pick.left + 59) / 60); window_words(big, text, 320, 108, 1, pick.left < 5 * 60 ? colour_of[0] : white); }
    else if (pick.phase == DRAWS) window_words(big, "DRAWING...", 320, 108, 1, white);
    if (pick.both) snprintf(text, sizeof text, "One of the two picks is drawn"); else snprintf(text, sizeof text, SAY("%s lost the last match and picks"), online_name(kept.picker));
    if (pick.phase == PICKS) window_words(small, text, 320, 136, 1, grey);
    window_words(small, traps ? "Death traps are on" : "Death traps are off", 320, 164, 1, traps ? white : colour_of[0]);
    if (pick.phase == PICKS && traps) window_words(small, "One NO turns them off", 320, 184, 1, grey);
    stage_features(at, 242);
    if (pick.phase == PICKS) for (int i = 0; i < 2; i++) {
        static const char signs[] = "]>[<+={}";        /* these letters are pictures of buttons */
        StageBox b = button(i); stage_plate(b);
        if (i) snprintf(text, sizeof text, "%c  %s", signs[__builtin_ctz(pick.ready[me] ? pointer_usual_back() : PAD_3)], pick.ready[me] ? "CHANGE" : "READY");
        else snprintf(text, sizeof text, SAY("%c  DEATH TRAPS: %s"), signs[__builtin_ctz(PAD_4)], SAY(kept.no_traps[me] ? "NO" : "YES"));
        window_words(small, text, (b.l + b.r) / 2, LOW + 25, 1, i || !pick.ready[me] ? white : dark);
    }
    native_menu_layer(0);
}
static int in(StageBox b, float x, float y, float by) { b = more(b, by); return x >= b.l && x < b.r && y >= b.t && y < b.b; }
/* what a click of the player here is on; -1: nothing */
int stage_pick_point(const Pointer* p) {
    float x = p->x * screen_width - (screen_width - 640) / 2, y = p->y * 480;
    if (p->back & 2) return AT_BACK;
    if (!(p->choose & 2) || pick.phase != PICKS) return -1;
    for (int i = 0; i < CELLS; i++) if (in(cell(i), x, y, 3)) return i;
    return in(button(1), x, y, 3) ? AT_READY : in(button(0), x, y, 3) ? AT_TRAPS : -1;
}
