/* Select in practice: the match is again as it was when the fighters could first move. The arena, weapons and blood go back too,
   because the whole state is put back, as for a rematch (snapshot.c).
   Fatality training is practice in which one of the two is dizzy from the start and stays so until a finishing move is done. Then all
   goes back to that moment. For the fatalities it is the opponent, for the hara-kiri the player's own fighter. A list shows
   the moves; one of them is marked, and a button has the game itself do that one. */
#include "runtime/outlive.h"
#include "game/controller.h"
#include "game/game_info.h"
#include "game/game.h"
#include "game/mcardmsg.h"
#include "game/menu.h"
#include "game/moves.h"
#include "game/plyr.h"
#include "game/settings.h"
#include "platform/display_metrics.h"
#include "runtime/fonts.h"
#include "runtime/mk_obj.h"
#include "runtime/mk_proc.h"
#include "runtime/mtRand2.h"
#include "runtime/plyr_pdata.h"
#include "scene.h"
#include "msl.h"
#include "snapshot.h"
#include "window.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int is_a_to_the_right_of_b(MkObj* a, MkObj* b);
extern int display_off, f_fatality_available, f_fatality_was_done;
extern void sound_setting(int which, float volume), menu_sound(int sound);
extern int finisher_inputs(PlyrPdata* pdata, int which, int* directions, int* button, float* from, float* to);
extern const char *finisher_name(PlyrPdata* pdata, int which), *finisher_distance(int which, float from);
extern char native_button_letter(unsigned int bit);
extern float start_fatality(void), start_2nd_fatality(void), start_suicide(void), start_3rd_fatality(void), start_deadly_2nd(void), start_deadly_3rd(void), start_deadly_4th(void);

enum { FIGHT, FINISH };         /* the two beginnings: SNAPSHOT_PRACTICE and SNAPSHOT_FINISH */
static int ready;       /* the beginning is remembered. Every other screen starts from a clean state, with 0 here */
static int beaten, dizzy_there;      /* of fatality training: the loser is on the way, and is there */
static OUTLIVES unsigned int before;

int practice_can_reset(void) { return ready && flow_practice() && !fight_paused() && !is_controller_removed() && !ck_mcard_msg(); }

static void remember(int which) {
    renderer_unlink();
    snapshot_take(which == FIGHT ? SNAPSHOT_PRACTICE : SNAPSHOT_FINISH);
    sound_remember(which);
}
static int go_back(int which) {
    int seconds = g_game_info.elapsed_seconds, all_seconds = g_game_info.play_seconds;
    unsigned int seed = genlrand();
    if (!snapshot_restore(which == FIGHT ? SNAPSHOT_PRACTICE : SNAPSHOT_FINISH)) return 0;
    g_game_info.elapsed_seconds = seconds; g_game_info.play_seconds = all_seconds;
    sgenrand(seed); reload_rnd_tbl();
    fight_new_screen();         /* what is held now was not pressed for the new match */
    renderer_put_back();
    sound_recall(which);
    for (int i = 0; i < 5; i++) sound_setting(i, game_settings.volume[i]);       /* they may have been changed since */
    return 1;
}

/* ---- fatality training ---- */

enum { FIRST, SECOND, HARA_KIRI, THIRD, MORE, KINDS = MORE + 3 };       /* as finisher_inputs has them */
typedef struct Finisher { int kind, ways[12], button; float from, to; } Finisher;
static OUTLIVES int marked, again, tries;        /* the line in the list; the finishing move is over; for how many ticks the loser has been waited for */

void training_again(void) { again = 1; }        /* from the game's own process, which then only waits */

static PlyrInfo* me(void) { int pad = g_game_info.plyr0.pad_index; return pad == 0 || pad == 1 ? &g_game_info.plyr0 : &g_game_info.plyr1; }
static PlyrInfo* other(void) { return me() == &g_game_info.plyr0 ? &g_game_info.plyr1 : &g_game_info.plyr0; }
static int finishers(Finisher all[KINDS]) {
    static const int order[KINDS] = {FIRST, SECOND, THIRD, MORE, MORE + 1, MORE + 2, HARA_KIRI};
    int n = 0;
    for (int i = 0; i < KINDS; i++) {
        Finisher* f = &all[n];
        if (finisher_inputs(me()->pdata, order[i], f->ways, &f->button, &f->from, &f->to)) { f->kind = order[i]; n++; }
    }
    return n;
}
static int on_oneself(void) { Finisher all[KINDS]; int n = finishers(all); return marked < n && all[marked].kind == HARA_KIRI; }
static PlyrInfo* loser(void) { return on_oneself() ? me() : other(); }

static float apart(float* x, float* z) {
    const Vec *a = &me()->mirror_a->pos.value, *b = &other()->mirror_a->pos.value;
    *x = b->x - a->x; *z = b->z - a->z;
    return sqrtf(*x * *x + *z * *z);
}
/* The game does the marked move, as if its buttons had been pressed at a distance where it works. */
static void show_marked(void) {
    static const MkProcEntryFn begins[KINDS] = {start_fatality, start_2nd_fatality, start_suicide, start_3rd_fatality, start_deadly_2nd, start_deadly_3rd, start_deadly_4th};
    Finisher all[KINDS];
    float x, z, far = apart(&x, &z);
    if (marked >= finishers(all)) return;
    const Finisher* f = &all[marked];
    if (f->kind != HARA_KIRI && far > 0 && (far < f->from || far > f->to)) {
        float step = 1 - (f->from + f->to) / 2 / far;
        me()->mirror_a->pos.value.x += x * step; me()->mirror_a->pos.value.z += z * step;
    }
    f_fatality_was_done = 1;
    xfer_proc(me()->idle_proc, begins[f->kind]);
}

/* What was pressed, in the original controller's buttons whatever the profile made of them. They are taken away from the game. */
static unsigned int own_buttons(unsigned int* held, unsigned int pressed) {
    const SwitchMapEntry* map = g_game_info.pads[me()->pad_index & 1].switch_map;
    unsigned int does = pressed & PAD_SELECT;
    for (int i = 0; i < 16; i++) if (default_switch_map[i].mask & (PAD_ITEM | PAD_THROW)) {
        unsigned int bit = map ? map[i].mask : default_switch_map[i].mask;
        if (pressed & bit) does |= default_switch_map[i].mask;
        *held &= ~bit;
    }
    return does;
}

static void training_step(unsigned int* held, unsigned int pressed) {
    Finisher all[KINDS];
    if (!dizzy_there) {
        *held = 0;
        if (!beaten) {
            PlyrInfo* p = loser();
            beaten = 1; tries = 0; again = 0;
            p->life = 0;
            xfer_proc(p->idle_proc, dizzy);
        } else if (f_fatality_available && loser()->pdata->state == 0x4203) {
            dizzy_there = 1;
            remember(FINISH);
            if (getenv("MKD_INPUT")) fprintf(stderr, "training: dizzy, line %d of %d\n", marked, finishers(all));
        } else if (again || ++tries > 600) { again = 0; tries = 0; go_back(FIGHT); }        /* should not happen, but must not end here */
        return;
    }
    if (again) {
        if (getenv("MKD_INPUT")) fprintf(stderr, "training: over, move done %d\n", f_fatality_was_done);
        again = 0; go_back(FINISH);
        return;
    }
    if (!practice_can_reset()) return;
    unsigned int does = own_buttons(held, pressed);
    if (does & PAD_THROW) {
        int n = finishers(all), was = on_oneself();
        marked = n ? (marked + 1) % n : 0;
        menu_sound(0);
        if (on_oneself() != was) go_back(FIGHT);        /* the other one loses now */
        else if (f_fatality_was_done) go_back(FINISH);
    } else if (does & PAD_ITEM) { if (go_back(FINISH)) show_marked(); }
    else if (does & PAD_SELECT) go_back(FINISH);
    if (does && getenv("MKD_INPUT")) fprintf(stderr, "training: line %d, buttons %x\n", marked, does);
}

int training_shown(void) { return native_training && dizzy_there && flow_practice() && !f_fatality_was_done && f_fatality_available; }
/* The marked move, its buttons as they are for the side the player stands on, and where it works: gold once the fighters stand like that. */
void training_draw(void) {
    enum { LEFT = 24, TOP = 72, ROW = 30, SIGN = 25, GAP = 16, SIGNS = 7 };
    static const unsigned char gold[3] = {240, 180, 50}, white[3] = {255, 255, 255}, grey[3] = {165, 180, 175};
    static const char towards_right[] = " /:({", towards_left[] = " :/({";
    static const unsigned int attack[] = {PAD_1, PAD_2, PAD_3, PAD_4};
    static const struct { unsigned int bit; const char* says; } helps[] = {{PAD_THROW, "NEXT MOVE"}, {PAD_ITEM, "WATCH IT"}, {PAD_STYLE, "FATALITY STANCE"}};
    Finisher all[KINDS];
    float x, z, far;
    char sign[2] = {0, 0};
    if (!training_shown() || fight_paused() || display_off || controls_shown() || marked >= finishers(all)) return;
    PfxFontSlot *font = window_font(FONT_LINE), *signs = &font_table[SIGNS].slot;
    const Finisher* f = &all[marked];
    const char *ways = is_a_to_the_right_of_b(me()->mirror_a, other()->mirror_a) ? towards_left : towards_right, *where = finisher_distance(f->kind, f->from);
    float left = -(screen_width - 640) / 2 + LEFT, at = left;
    far = apart(&x, &z);
    native_menu_layer(1);
    window_words(font, finisher_name(me()->pdata, f->kind), at, TOP + 20, 0, white);
    at += window_width(font, finisher_name(me()->pdata, f->kind)) + GAP + SIGN / 2;
    for (int k = 0; ; k++, at += SIGN) {
        sign[0] = f->ways[k] ? ways[f->ways[k]] : native_button_letter(attack[f->button]);
        window_words(signs, sign, at, TOP + 27, 1, white);
        if (f->ways[k] == 0) break;
    }
    window_words(font, where, at + SIGN / 2 + GAP, TOP + 20, 0, f->kind == HARA_KIRI || (far >= f->from && far <= f->to) ? gold : grey);
    at = left + 10;
    for (int i = 0; i < 3 - (f->kind == HARA_KIRI); i++) {
        sign[0] = native_button_letter(helps[i].bit);
        window_words(signs, sign, at, TOP + ROW + 25, 1, white);
        window_words(font, helps[i].says, at + 17, TOP + ROW + 18, 0, grey);
        at += 16 + window_width(font, helps[i].says) + GAP + 10;
    }
    native_menu_layer(0);
}

/* ---- the other side ----
   In practice the player can move the opponent, to put them somewhere or in some stance. The controller changes hands: whoever has none stands still, as the opponent
   always did. */
static OUTLIVES int side, side_wanted;
int practice_sides(void) { return flow_practice() && !native_training; }
int practice_side(void) { return side_wanted; }
void practice_choose_side(int which) { side_wanted = which; }
static void change_hands(void) {
    PlyrInfo *from = me(), *to = other();
    int port = from->pad_index, state = from->player_state;
    if (port != 0 && port != 1) return;
    g_game_info.pads[port].player = to; to->pad_index = port; from->pad_index = -1;
    from->player_state = to->player_state; to->player_state = state;
    if (from->pdata) from->pdata->controller_port = -1;
    if (to->pdata) to->pdata->controller_port = port;
    set_game_switch_maps();
    fight_new_screen();         /* what is held now was meant for the other one */
    side = !side;
}
static void side_step(void) {
    if (side == side_wanted) return;
    change_hands();
    renderer_say(side ? "YOU CONTROL THE OPPONENT" : "YOU CONTROL YOUR FIGHTER");
    if (getenv("MKD_INPUT")) fprintf(stderr, "practice: side %d\n", side);
}
void practice_side_back(void) { if (side && me()->pad_index >= 0) change_hands(); side = side_wanted = 0; }

/* Between ticks, when no process is running. */
void practice_step(unsigned int held[2]) {
    unsigned int now = held[0] | held[1], pressed = now & ~before;
    before = now;
    if (!flow_practice()) return;
    if (!ready) {
        held[0] &= ~PAD_SELECT; held[1] &= ~PAD_SELECT;
        if (!g_game_info.flag_bits.lens_flare_enabled || g_game_info.flag_bits.controllers_disabled || display_off || fight_paused()) return;       /* the first: the round runs */
        ready = 1; marked = 0; side = side_wanted = 0;
        remember(FIGHT);
        return;
    }
    if (native_training) training_step(&held[me()->pad_index & 1], pressed);
    else if (pressed & PAD_SELECT && practice_can_reset() && go_back(FIGHT)) { side = 0; if (getenv("MKD_INPUT")) fprintf(stderr, "practice starts again\n"); }      /* the beginning has the usual sides; side_step puts it right */
    if (!native_training && !fight_paused()) side_step();
    held[0] &= ~PAD_SELECT; held[1] &= ~PAD_SELECT;       /* the game itself does not know this button */
}
