/* Two fighters run by the game's own code: its loader, control loop, moves and reactions (p_game_loop without the
   screens around it). */
#include "runtime/outlive.h"
#include "game/mcardmsg.h"
#include "assets.h"
#include "outfits.h"
#include "motorgame.h"
#include "motormenu.h"
#include "game/settings.h"
#include "runtime/mtRand2.h"
#include "snapshot.h"
#include "tables.h"
#include <strings.h>
#include "game/game_info.h"
#include "game/controller.h"
#include "game/konquest.h"
#include "game/mk_chess.h"
#include "game/konquest_pdata.h"
#include "game/plyr.h"
#include "game/plyr_globals.h"
#include "game/moves.h"
#include "game/bgnd_item.h"
#include "platform/io.h"
#include "platform/main.h"
#include "runtime/anim_pdata.h"
#include "runtime/cam.h"
#include "rw/rwcore_types.h"
#include "rw/rwcamera_internal.h"
#include "runtime/mk_cmdscript.h"
#include "runtime/mk_fileinfo.h"
#include "runtime/mk_obj.h"
#include "runtime/mk_pdata.h"
#include "runtime/mk_proc.h"
#include "runtime/plyr_pdata.h"
#include "runtime/section.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern RwCamera* Camera;
extern RwMatrix* camera_mat;
extern int force_midpoint_calculation_update, init_camera(void), _rwFrameSyncDirty(void);
extern void start_constrain_proc(void), init_collision_system(void);
extern int native_missing_ok;
extern void tell_scripts(void);
extern void native_fill_move_tables(void);
extern void number_functions_as_ps2(void);
extern void scripts_start(void);
extern void start_bone_hierarchy_proc(void);
extern float p_plyr_start(void);
extern float p_animate(void);
extern void reset_game_state(void);
extern void push_game_state(int state);
extern int stage_adopt(int which, MkObj* object, AnimPdata* anim);
extern void stage_publish(void);
extern GlobalPlayerEntry global_player_data[];

static OUTLIVES unsigned int held[4];        /* what each pad holds now, in the game's own button bits */

static OUTLIVES GcPadSlot more_pads[2];     /* the third's and the fourth's: where the game would have the fourth it keeps the round's number and more */
GcPadSlot* fight_pad(int which) { return which < 2 ? &g_game_info.pads[which] : &more_pads[which - 2]; }
static OUTLIVES unsigned int stale[4];       /* of these, what was already down when the screen came up */

void fight_buttons(int pad, unsigned int buttons) { held[pad] = buttons; }

/* Each press is for one screen. The console took a while to load the next one, and by then the button was up again. Here the
   next screen is there at once: one press led from the logo past the opening and the title straight into the main menu. */
void fight_new_screen(void) { memcpy(stale, held, sizeof stale); }
static float sticks[4][2][2];
void fight_sticks(int pad, const float left[2], const float right[2]) { memcpy(sticks[pad][0], left, 8); memcpy(sticks[pad][1], right, 8); }

/* Konquest is walked with the sticks. The direction buttons and the keyboard push them all the way. */
static void walk_with(GcPadSlot* pad, int which) {
    static const unsigned int pushes[2][4] = {{PAD_LEFT, PAD_RIGHT, PAD_UP, PAD_DOWN}, {PAD_LOOK_LEFT, PAD_LOOK_RIGHT, PAD_LOOK_UP, PAD_LOOK_DOWN}};
    unsigned char at[2][2];
    for (int s = 0; s < 2; s++) {
        float *v = sticks[which][s], to[2] = {v[0], v[1]};
        if (hypotf(v[0], v[1]) < 0.3f) for (int i = 0; i < 2; i++) {
            int push = ((held[which] & pushes[s][i * 2 + 1]) != 0) - ((held[which] & pushes[s][i * 2]) != 0);
            if (push) to[i] = push;
        }
        float all = hypotf(to[0], to[1]), far = fminf(all, 1);
        if (getenv("MKD_TILT")) far *= atof(getenv("MKD_TILT"));
        /* The game drops the first 48 of 127 of each direction by itself and stretches the rest. Walking, that would bend and
           slow every slanted push, so the push is dropped and stretched as a whole and each direction starts at the 48. */
        float push = fmaxf(far * 127 - 48, 0);
        for (int i = 0; i < 2; i++) {
            float part = all > 0 ? to[i] / all : 0;
            at[s][i] = 0x7F + (s == 0 ? push > 0 && part ? (int)(part * push + copysignf(48.5f, part)) : 0 : (int)(part * far * 127));
        }
    }
    pad->stick_axis_3 = at[0][0]; pad->stick_axis_2 = at[0][1]; pad->stick_axis_1 = at[1][0]; pad->stick_axis_0 = at[1][1];
}
/* A kart is steered with the stick alone, or with the direction buttons, and then those also are the pedals. */
static void drive_with(GcPadSlot* pad, int which) {
    const float* v = sticks[which][0]; unsigned int now = held[which]; float to = v[0];
    if (hypotf(v[0], v[1]) >= 0.3f) pad->buttons &= ~(PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT);        /* the stick presses them as well */
    else to = ((now & PAD_RIGHT) != 0) - ((now & PAD_LEFT) != 0);
    pad->stick_pack = 0x7F7F7F7F; pad->stick_axis_3 = 0x7F + (int)(fmaxf(-1, fminf(1, to)) * 127);
}
/* Online, in fights and in Puzzle, the pause menu stops nobody: the game goes on behind it, and its player just stands there. Both computers run the menu, so that
   they can go back over it, but only his shows it and plays its sounds. apart: his controller's number and one. */
static int apart;
int menu_goes_apart(int port) { apart = online_on() && (mode_of_play == 1 || mode_of_play == 6) ? port + 1 : 0; return apart != 0; }
int menu_apart(void) { if (apart && find_mkproc_pid(0x208B) == 0) apart = 0; return apart - 1; }
int menu_elsewhere(void) { return menu_apart() >= 0 && menu_apart() != online_me(); }
int fight_paused(void) { return find_mkproc_pid(0x208B) != 0 && !menu_elsewhere(); }
int fight_still(void) { return find_mkproc_pid(0x208B) != 0 && menu_apart() < 0; }
/* Whether somebody in Konquest speaks or a scene is played: 0 no, 1 yes, 2 and it can be skipped */
enum { FREE_MODE_TALK = 1, FREE_MODE_STORY = 3, SCENE = 0x16, SPEECH = 0xA012, SKIP_SCENE = 0x901A };
static int talk(int state) {
    if (flow_place() != PLACE_KONQUEST || konquest_pdata == 0 || fight_paused()) return 0;
    int mode = get_konquest_game_mode();
    if (mode == FREE_MODE_STORY && konquest_pdata->region_index == 0) return 2;     /* what comes before the first realm */
    if (pointer_wanted()) return 0;
    if (state == SCENE) return find_mkproc_pid(SKIP_SCENE) ? 2 : 1;
    if (mode == FREE_MODE_TALK) return 2;
    return find_mkproc_pid(SPEECH) && g_game_info.flag_bits.controllers_disabled;
}
int touch_skips(void) { extern int get_game_state(void); return talk(get_game_state()) == 2; }
static int finishing_move(void) {
    extern int f_fatality_was_done, round_winner;
    return (f_fatality_was_done && round_winner) || g_game_info.flag_bits.level_fatality_active;
}
extern ChessModeState* mk_chess_pdata;
int chess_goes_back(void) {
    enum { PIECE_CHOSEN = 1, SPELLS = 9 };
    const ChessModeState* c = mk_chess_pdata;
    if (c == 0 || c->input_transition_busy || (unsigned)c->manager.active_side > 1) return 0;
    if (c->sides[c->manager.active_side] == 0 || c->sides[c->manager.active_side]->controller == 0) return 0;       /* the board is still loading */
    if (c->sides[c->manager.active_side]->controller->flags.drone_controlled) return 0;
    return c->manager.input_state == PIECE_CHOSEN || c->manager.input_state == SPELLS;
}
int konquest_display(void) { return konquest_pdata != 0 && konquest_pdata->hud_visible; }
int touch_layout(void) {
    extern int get_game_state(void), is_load_meter_active(void);
    int state = get_game_state();
    if (is_load_meter_active()) return TOUCH_WATCH;       /* nothing to press on a loading picture */
    if (flow_place() == PLACE_CHESS) return TOUCH_CHESS;
    if (talk(state)) return TOUCH_TALK;
    if (pointer_wanted() && (flow_place() != PLACE_MENU || state != 7 || fight_paused())) return TOUCH_MENU;      /* a fight from the command line has no place */
    if (motor_running() == 2) return motor_stage() == MOTOR_AWAY ? TOUCH_WATCH : TOUCH_MOTOR;
    if (flow_minigame()) return flow_minigame() == 1 ? TOUCH_MIGHT : TOUCH_SIGHT;
    if (flow_is_puzzle()) { extern int native_puzzle_finish; return native_puzzle_finish ? TOUCH_WATCH : TOUCH_PUZZLE; }
    return flow_place() == PLACE_KONQUEST && state >= 0x13 && state <= 0x15 ? TOUCH_KONQUEST : finishing_move() ? TOUCH_WATCH : TOUCH_FIGHT;
}
int weapon_near(void) {
    extern int native_weapon_near(PlyrInfo* player);
    PlyrInfo* p = &g_game_info.players[online_on() ? online_me() : 0];
    if (training_shown()) return 1;      /* that button shows the move there */
    return p->player_state == 2 && native_weapon_near(p);
}
int fight_person(void) { return motor_on() ? 0 : g_game_info.plyr0.player_state == 2 ? 0 : g_game_info.plyr1.player_state == 2 ? 1 : -1; }

const char* fighter_name(int number) { return global_player_data[number].name; }

enum { CHARACTERS = PLYR_ALL };       /* all of global_player_data, with those of Deadly Alliance; #50 and on are its versions of Deception's */
static int character(const char* name) {
    if (*name == '#') return atoi(name + 1);       /* young Shujinko, 26, has the old one's name */
    for (int i = 0; i < CHARACTERS; i++) if (global_player_data[i].name && !strcasecmp(global_player_data[i].name, name)) return i;
    fprintf(stderr, "no fighter called %s\n", name);
    return -1;
}

/* What the game sets up before anything is loaded (mk_system_reset). */
/* A real game gets a different number every time; tests keep the same one. */
void fight_prepare(unsigned int seed) {
    sgenrand(seed); reload_rnd_tbl();
    extern void init_global_vars(void), prepare_arena_effects(void), init_mkproc(void), init_weapon_trails(void), start_ani_texture_control(void), start_obj_proc(void), start_cloth_proc(void), start_morph_proc(void);
    extern void pfxsystem_init(void), init_mk_render(void), pfxscript_initialize(void);
    extern int mkpfx_init(void);
    extern int objects_update_themselves;
    extern void match_art(void);
    native_missing_ok = 1;
    scripts_start();
    init_global_vars();
    init_mkproc();
    init_weapon_trails();
    start_obj_proc();
    start_bone_hierarchy_proc();
    start_ani_texture_control();
    prepare_arena_effects();
    start_cloth_proc();
    start_morph_proc();
    objects_update_themselves = 1;
    init_camera();
    init_collision_system();
    { extern void pfxsystem_set_frame_info(int, int, const float*, RwCamera*); static const float straight[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}; pfxsystem_init(); pfxsystem_set_frame_info(0, 0, straight, Camera); }      /* arenas start effects while they load */
    mkpfx_init(); init_mk_render(); pfxscript_initialize();
    _rwFrameSyncDirty();
    set_game_speed(1.0f);
    match_art();        /* before the arena, whose flames use its pictures */
}

extern void match_start(void), init_screen_engine(void);

int fight_start(const char* first, const char* second, int first_look, int second_look, int practice, int computer) {
    const char* names[2] = {first, second};
    int looks[2] = {first_look, second_look};
    PlyrInfo* players[2] = {&g_game_info.plyr0, &g_game_info.plyr1};
    if (!native_tables_agree()) { fprintf(stderr, "script tables are read wrongly\n"); return 0; }
    native_fill_move_tables();
    number_functions_as_ps2();
    scripts_start();
    init_switch_log();
    init_port_info_struct();
    init_player_switch_maps();
    reset_game_state();
    push_game_state(7);
    mode_of_play = practice ? 4 : 1;       /* 1 is two players against each other */
    set_game_speed(1.0f);
    for (int i = 0; i < 2; i++) {
        PlyrInfo* p = players[i];
        p->player_index = character(names[i]);
        if (p->player_index < 0) return 0;
        p->player_state = computer >> i & 1 ? 0 : 2;         /* the computer, or a person */
        outfit_put_on(p, looks[i] >> 1);                    /* 0 to 11: outfit, then colours */
        p->flags_14_bits.alternate_palette = looks[i] & 1;
        p->max_life = p->life = 1.0f;
        p->pad_index = -1;
        g_game_info.pads[i].flag_bits.connected = 1;
        bind_player_to_port(p, i);
    }
    active_cmdscript = alloc_cmdscript();       /* the effects' scripts are loaded through one */
    for (int i = 0; i < 2; i++) {
        create_player(i, players[i]);
        if (players[i]->mirror_a == 0) { fprintf(stderr, "%s did not load\n", names[i]); return 0; }
        stage_adopt(i, players[i]->mirror_a, (AnimPdata*)pdata_of_proc(players[i]->pdata->anim_proc));
    }
    active_cmdscript = 0;
    for (int i = 0; i < 2; i++) xfer_proc(players[i]->idle_proc, p_plyr_start);
    g_game_info.flag_bits.load_complete = 1;
    init_screen_engine();       /* for the screens shown over a fight */
    match_start();
    snapshot_take(SNAPSHOT_MATCH);
    return 1;
}

/* After the camera was moved outside the game's step. */
void fight_look(void) { if (camera_mat && Camera) { RwFrameUpdateObjects(Camera->object.object.parent); _rwFrameSyncDirty(); } }
/* The game's own fight camera: right, up, forward and place, and the half width and height of its view. */
void fight_camera(float eye[4][4], float window[2]) {
    RwMatrix* m = camera_mat;
    memcpy(eye[0], &m->right, 12); memcpy(eye[1], &m->up, 12); memcpy(eye[2], &m->at, 12); memcpy(eye[3], &m->pos_row.value, 12);
    window[0] = Camera->viewWindow.x; window[1] = Camera->viewWindow.y;
}

/* Whether anything of a sphere is within the picture, which can be wider than the original's 4:3; margin: that much further out at the sides. */
int picture_shows(const RwSphere* s, float margin) {
    if (camera_mat == 0 || Camera == 0) return 1;
    const RwMatrix* m = camera_mat;
    float d[3] = {s->center.x - m->pos_row.value.x, s->center.y - m->pos_row.value.y, s->center.z - m->pos_row.value.z};
    float x = fabsf(d[0] * m->right.x + d[1] * m->right.y + d[2] * m->right.z), y = fabsf(d[0] * m->up.x + d[1] * m->up.y + d[2] * m->up.z);
    float z = d[0] * m->at.x + d[1] * m->at.y + d[2] * m->at.z, h = Camera->viewWindow.y * renderer_taller(), shape = renderer_shape();
    float w = h * (shape > 0.3f && shape < 9 ? shape : 16 / 9.0f);      /* 16:9 while no picture is made, in tests */
    if (z < Camera->nearPlane - s->radius || z > Camera->farPlane + s->radius) return 0;
    return x - z * w <= (s->radius + margin) * sqrtf(1 + w * w) && y - z * h <= s->radius * sqrtf(1 + h * h);
}

extern void arena_tick(void), particles_tick(void), flow_step(void), sprites_behind(void);

/* The game's lists keep an entry for a thing that is gone until somebody walks along them. Its main loop did that for the list
   of everything, and its drawing for the particles. There are 16384 entries, and a long arcade run used them all up. */
static void drop_gone_entries(void) {
    extern MkPtr* pfx_render_list;
    purge_master_clean_up_list();
    for (MkPtr* p = first_mkptr(&pfx_render_list); p; p = next_mkptr(p)) {}
}

/* One tick, a 60th of a second, in the order of the game's main loop. */
static void trace_for_tests(void); static void motion_for_tests(void); static void finish_for_tests(void), style_for_tests(void);
static void push_for_tests(void), pick_for_tests(void), hold_for_tests(void), win_for_tests(void);
int finishing_since;     /* the tick a finishing move began, for tests */

void service_game_timers(void);
unsigned int tour_buttons(void);
void tour_where(void);
void tour_objects(void), tour_spots(void), tour_visit(void);
static void round_for_tests(void);
void fight_step(void) {
    flow_step();
    practice_step(held);
    exec_tick_ctr++;
    extern int flow_together(void); if (!flow_together()) held[0] |= shortcut_buttons();
    if (getenv("MKD_TOUR") && !(getenv("MKD_TOUR_END") && exec_tick_ctr >= atoi(getenv("MKD_TOUR_END")))) { unsigned int now = tour_buttons(); if (now != ~0u) held[0] = now; }
    static unsigned int before; unsigned int theirs = 0; int by = motor_paused_by();       /* but not what they still held as it opened */
    for (int i = 1; i < 4; i++) if (by >> i & 1) theirs |= held[i];
    if (by) { before &= theirs; held[0] |= theirs & ~before; } else before = ~0u;
    motor_online_buttons(held);
    unsigned int left = controls_step(held[0] | held[1]);
    if (left != (held[0] | held[1])) { held[0] = left; held[1] = 0; }       /* the controls page took them */
    if (hdr_setup(held[0] | held[1]) == 0) held[0] = held[1] = 0;      /* its pages took them */
    pause_options(held);
    quests_step(held);
    { extern void trader_step(unsigned int*); trader_step(held); extern void challenge_step(unsigned int*); challenge_step(held); extern void lessons_step(unsigned int*); lessons_step(held); extern void stage_pick_step(unsigned int*); stage_pick_step(held); extern void stage_page_step(unsigned int*); stage_page_step(held); }
    if (!g_game_info.flag_bits.controller_disable_guard) game_tick_ctr++;       /* not while paused */
    if (reseed_rnd_tbl) reload_rnd_tbl();       /* the console did this once a picture */
    for (int i = 0; i < 2; i++) {
        GcPadSlot* pad = &g_game_info.pads[i];
        pad->prev_buttons = pad->buttons;
        pad->buttons = held[i] & 0xFFFF;
        if (mode_of_play == 7) walk_with(pad, i); else if (motor_on() && !fight_paused()) drive_with(pad, i); else pad->stick_pack = 0;
        stale[i] &= held[i];
        pad->edge = pad->buttons & ~pad->prev_buttons & ~stale[i];
        if (pad->edge && pad->player == 0) assign_player(i);        /* whoever presses something first is player one, or two */
    }
    for (int i = 2; i < 4; i++) {           /* the third and the fourth in Motor Kombat, whom the game itself does not know */
        GcPadSlot* pad = fight_pad(i); int here = motor_seats() >> i & 1 || motor_seat_open() == i;
        pad->prev_buttons = pad->buttons; pad->buttons = here ? held[i] & 0xFFFF : 0; pad->stick_pack = 0;
        if (here && motor_on() && !fight_paused()) drive_with(pad, i);
        stale[i] &= held[i]; pad->edge = pad->buttons & ~pad->prev_buttons & ~stale[i];
    }
    particles_tick();
    if (getenv("MKD_TRACE")) trace_for_tests();
    if (getenv("MKD_MOTION")) motion_for_tests();
    if (getenv("MKD_STYLE")) style_for_tests();
    if (getenv("MKD_FINISH")) finish_for_tests();
    if (getenv("MKD_WIN")) win_for_tests();
    if (getenv("MKD_PUSH") && g_game_info.plyr1.mirror_a && mode_of_play != 9) push_for_tests();
    if (getenv("MKD_PICK")) pick_for_tests();
    if (getenv("MKD_AT")) hold_for_tests();
    if (getenv("MKD_LIFE")) { int at; float a, b; if (sscanf(getenv("MKD_LIFE"), "%d,%f,%f", &at, &a, &b) == 3 && exec_tick_ctr == at) g_game_info.plyr0.life = a, g_game_info.plyr1.life = b; }     /* for tests: how much is left at a tick */
    if (getenv("MKD_ROUND")) round_for_tests();
    tell_scripts();
    service_game_timers();
    if (ck_mcard_msg()) mcard_msg_handler();     /* a question that stops everything else */
    if (!g_game_info.flag_bits.controller_disable_guard) unstack_switches();
    mkproc_dispatch();
    arena_tick();
    if (getenv("MKD_WHERE")) tour_where();
    if (getenv("MKD_HOUSES")) tour_houses();
    if (getenv("MKD_OBJECTS")) tour_objects();
    if (getenv("MKD_SPOTS")) tour_spots();
    if (getenv("MKD_VISIT") || getenv("MKD_STAND") || getenv("MKD_PARADE") || getenv("MKD_DUEL") || getenv("MKD_HERO_DOES")) tour_visit();
    if (camera_mat && Camera) RwFrameUpdateObjects(Camera->object.object.parent);       /* moves with a camera of their own write its place straight in; particles look it up to face it */
    _rwFrameSyncDirty();
    stage_publish();
    sprites_behind();
    drop_gone_entries();
    { extern void felt_tick(void); felt_tick(); }
}

/* For tests: presses what the moves list says for a finishing move, from the middle of the distance it gives. */
static void finish_by_buttons(int by, int which) {
    extern int finisher_inputs(PlyrPdata* pdata, int which, int* directions, int* button, float* from, float* to);
    PlyrInfo* p[2] = {&g_game_info.plyr0, &g_game_info.plyr1};
    static int began, told, d[12], button, n, pressed;
    static float from, to;
    if (told) return;
    if (began == 0) {
        if (!finisher_inputs(p[by]->pdata, which, d, &button, &from, &to)) { printf("%s has no finisher %d\n", global_player_data[p[by]->player_index].name, which + 1); told = 1; return; }
        if (g_game_info.flag_bits.controllers_disabled || (which != 2 ? p[by] : p[!by])->pdata->state != 0) { g_game_info.pads[0].buttons = g_game_info.pads[1].buttons = 0; return; }
        began = exec_tick_ctr + 30; g_game_info.field_200 = 0;
        while (d[n]) n++;
    }
    int at = exec_tick_ctr - began;
    if (pressed == 0 && which != 2) {       /* until the last button, as directions also walk */
        float x = p[!by]->mirror_a->pos.value.x - p[by]->mirror_a->pos.value.x, z = p[!by]->mirror_a->pos.value.z - p[by]->mirror_a->pos.value.z;
        float want = (from + to) / 2 / sqrtf(x * x + z * z);
        p[!by]->mirror_a->pos.value.x = p[by]->mirror_a->pos.value.x + x * want; p[!by]->mirror_a->pos.value.z = p[by]->mirror_a->pos.value.z + z * want;
    }
    int swap = is_a_to_the_right_of_b(p[by]->mirror_a, p[!by]->mirror_a) != 0, pad = p[by]->pad_index;
    unsigned int bits[] = {0, swap ? PAD_LEFT : PAD_RIGHT, swap ? PAD_RIGHT : PAD_LEFT, PAD_UP, PAD_DOWN};
    static const unsigned int attack[] = {PAD_1, PAD_2, PAD_3, PAD_4};
    g_game_info.pads[0].buttons = g_game_info.pads[1].buttons = 0;
    if (at >= 0 && at < 6 * n) {
        if (at % 6 < 3) g_game_info.pads[pad].buttons = bits[d[at / 6]];
        if (which != 2) g_game_info.pads[pad].buttons |= PAD_BLOCK;      /* or two directions in a row make a dash */
    } else if (at >= 6 * n) {       /* the button once the fighter stands still, but within the 50 ticks there are */
        if (pressed == 0 && (which == 2 || p[by]->pdata->state == 0 || at > 46)) pressed = at;
        if (pressed && at < pressed + 3) g_game_info.pads[pad].buttons = attack[button];
    }
    g_game_info.pads[pad].edge = g_game_info.pads[pad].buttons & ~g_game_info.pads[pad].prev_buttons;
    if (at > 90) { told = 1; printf("%s finisher %d %s (%d)\n", global_player_data[p[by]->player_index].name, which + 1, g_game_info.field_200 == (which < 5 ? which + 1 : 5) ? "works" : "FAILED", g_game_info.field_200); }
}

/* For tests: MKD_TRACE=1 prints each change of what the two fighters do: tick, animation, picture of how many, speed, state. */
static void trace_for_tests(void) {
    static struct { void* script; float step; int state; } was[2]; int when = 0; float gap = 0;      /* MKD_GAP=tick,distance puts them so far apart, once */
    if (getenv("MKD_GAP") && sscanf(getenv("MKD_GAP"), "%d,%f", &when, &gap) == 2 && (int)game_tick_ctr == when) {
        MkObj *a = g_game_info.plyr0.mirror_a, *b = g_game_info.plyr1.mirror_a; float dx = b->pos.value.x - a->pos.value.x, dz = b->pos.value.z - a->pos.value.z, l = gap / sqrtf(dx * dx + dz * dz);
        b->pos.value.x = a->pos.value.x + dx * l; b->pos.value.z = a->pos.value.z + dz * l;
    }
    for (int i = 0; i < 2; i++) {
        PlyrPdata* p = i ? g_game_info.plyr1.pdata : g_game_info.plyr0.pdata; if (p == 0 || p->anim_proc == 0) continue;
        AnimPdata* a = (AnimPdata*)pdata_of_proc(p->anim_proc); if (a == 0) continue;
        if (a->script == was[i].script && atoi(getenv("MKD_TRACE")) < 2 && a->step == was[i].step && p->state == was[i].state) continue;
        printf("%d %5u %s %.2f/%g x%.2f %x at %.2f %.2f %.2f\n", i, game_tick_ctr, a->script ? (char*)a->script + 4 : "-", a->frame, a->high_frame, a->step, p->state, p->plyr_info->mirror_a->pos.value.x, p->plyr_info->mirror_a->pos.value.y, p->plyr_info->mirror_a->pos.value.z);
        was[i].script = a->script; was[i].step = a->step; was[i].state = p->state;
    }
}

/* For tests: MKD_MOTION=file has where the joints of both are in every tick of a finishing move, and the camera (tools/motion.py looks for jumps and for poses that stand still). */
static void motion_for_tests(void) {
    static FILE* to; static const short bones[] = {0, 3, 9, 13, 16, 1, 2, 4, 5, 7, 8, 15, 17, 20, 21, 24, 25}; extern int f_fatality_was_done; extern void get_bone_world_pos(MkObj*, int, Vec*);
    if (!f_fatality_was_done || (to == 0 && (to = fopen(getenv("MKD_MOTION"), "w")) == 0)) return;
    MkObj* c = MK_HDR_LIVE(camera_item.obj, camera_item.instance);
    fprintf(to, "%d %.4f %.4f %.4f %.4f %.4f", exec_tick_ctr, c ? c->pos.value.x : 0, c ? c->pos.value.y : 0, c ? c->pos.value.z : 0, c ? c->ang.x : 0, c ? c->ang.y : 0);
    for (int i = 0; i < 2; i++) {
        PlyrInfo* p = &g_game_info.players[i]; MkObj* o = p->mirror_a; AnimPdata* a = p->pdata && p->pdata->anim_proc ? (AnimPdata*)pdata_of_proc(p->pdata->anim_proc) : 0;
        fprintf(to, " %.20s %.2f", a && a->script && a->script->name[0] ? a->script->name : "-", a ? a->frame : 0);
        for (int b = 0; b < (int)(sizeof bones / sizeof *bones); b++) { Vec v = {0}; if (o && bones[b] < (int)o->bone_count && o->bones[bones[b]]) get_bone_world_pos(o, bones[b], &v); fprintf(to, " %.4f %.4f %.4f", v.x, v.y, v.z); }
    }
    fputc('\n', to); fflush(to);
}

/* For tests: MKD_FINISH=who,kind[,wait] has fighter who (0 or 1) win quickly and then do finish move kind (1, 2, 4 for Deadly Alliance's, or 3 on oneself; 0 leaves it to the buttons; 11 to 14 press the buttons in the moves list), after so
   many ticks: at 0 the camera may still be on its way round, and the move's own starts from there. */
static void finish_for_tests(void) {
    static int who = -1, kind, wait, since;
    extern int f_fatality_available, f_fatality_was_done;
    extern float xz_distance_between_players(void);
    extern float start_fatality(void), start_2nd_fatality(void), start_suicide(void), start_3rd_fatality(void), start_deadly_2nd(void), start_deadly_3rd(void), start_deadly_4th(void);
    PlyrInfo* p[2] = {&g_game_info.plyr0, &g_game_info.plyr1};
    if (who == -1) { who = -2; if (getenv("MKD_FINISH")) sscanf(getenv("MKD_FINISH"), "%d,%d,%d", &who, &kind, &wait); }
    if (who < 0) return;
    if (p[!who]->life > 0.03f) p[!who]->life = 0.03f;
    if (p[who]->life < 0.5f) p[who]->life = 0.5f;
    static int pressing;
    if (kind > 10 && (pressing || p[!who]->pdata->state == 0x4203)) { pressing = 1; finish_by_buttons(kind == 13 ? !who : who, kind - 11); return; }
    if (getenv("MKD_CLOSE") && p[0]->mirror_a && p[1]->mirror_a && p[0]->pdata && p[1]->pdata && !f_fatality_available && !g_game_info.flag_bits.controllers_disabled && sqrtf(xz_distance_between_players()) > 1.3f) {     /* the loser never gets away */
        RwV3d *a = &p[who]->mirror_a->pos.value, *b = &p[!who]->mirror_a->pos.value;
        b->x += (a->x - b->x) * 0.1f; b->z += (a->z - b->z) * 0.1f;
    }
    { extern int f_fatality_finished; static int over; if (finishing_since && !over && f_fatality_finished) { over = 1; printf("finish move over after %d\n", exec_tick_ctr - finishing_since); } }
    if (f_fatality_was_done || !f_fatality_available) return;
    if (kind == 9) { extern int has_suicide(const PlyrPdata* who); static int told; if (!told++) printf("fighter %d: hara-kiri %d\n", p[!who]->pdata->character_id, has_suicide(p[!who]->pdata));
        g_game_info.pads[who].buttons = g_game_info.pads[who].edge = 0; return; }       /* the winner only waits */
    if (kind > 10) return;
    if (kind == 0) { static int told; if (told++) return; for (int i = 0; i < 2; i++) { struct FatalityDefinition* d = p[i]->pdata->runtime_data->fatality_definition; if (d) printf("distances %d: first %.2f to %.2f, second %.2f to %.2f\n", i, d->primary_min, d->primary_max, d->secondary_min, d->secondary_max); }
        printf("finish now: tick %d, %.2f apart\n", exec_tick_ctr, sqrtf(xz_distance_between_players())); return; }
    int by = kind == 3 ? !who : who;
    if (p[!who]->pdata->state != 0x4203) return;
    if (since == 0) since = exec_tick_ctr;
    if (exec_tick_ctr - since < wait) return;
    extern int has_suicide(const PlyrPdata* who); if (kind == 3 && !has_suicide(p[by]->pdata)) return;
    if ((kind == 1 || kind == 2) && p[by]->pdata->runtime_data->fatality_definition == 0) return;      /* those from Deadly Alliance have only kind 4 */
    { int way[12]; float to; extern int deadly_more_inputs(int fighter, int which, int* directions, float* to); if (kind >= 5 && deadly_more_inputs(p[by]->pdata->character_id, kind - 5, way, &to) < 0) return; }
    printf("finish move %d by %d\n", kind, by); finishing_since = exec_tick_ctr;
    f_fatality_was_done = 1;
    xfer_proc(p[by]->idle_proc, kind == 1 ? start_fatality : kind == 2 ? start_2nd_fatality : kind == 4 ? start_3rd_fatality : kind == 5 ? start_deadly_2nd : kind == 6 ? start_deadly_3rd : kind == 7 ? start_deadly_4th : start_suicide);
}

/* For tests: MKD_STYLE=0, 1 or 2 has the fighter on the left, or who wins with MKD_FINISH, in that one of the styles, also in Fatality training. */
static void style_for_tests(void) {
    static int waits; extern int f_fatality_was_done; int who = getenv("MKD_FINISH") ? atoi(getenv("MKD_FINISH")) == 1 : 0;
    PlyrInfo* p = &g_game_info.players[who]; if (waits > 0) { waits--; return; }
    if (p->pdata == 0 || p->mirror_a == 0 || g_game_info.flag_bits.controllers_disabled || f_fatality_was_done || p->pdata->player_slot == atoi(getenv("MKD_STYLE"))) return;
    advance_active_moveset(p->pdata); waits = 5;
}

/* For tests: MKD_WIN=who wins every round, a second into it. */
static void win_for_tests(void) {
    static int fighting;
    PlyrInfo* p[2] = {&g_game_info.plyr0, &g_game_info.plyr1};
    fighting = g_game_info.flag_bits.controllers_disabled || !g_game_info.flag_bits.lens_flare_enabled || p[0]->mirror_a == 0 || p[1]->mirror_a == 0 ? 0 : fighting + 1;
    if (fighting == 60) p[!atoi(getenv("MKD_WIN"))]->life = 0;
}

/* The same in Puzzle Kombat. MKD_PUZZLE=arena,super picks one of the six places, or -1 for any, and gives the first player that super move. */
static int puzzle_test(int which) { int v[2] = {-1, -1}; if (getenv("MKD_PUZZLE")) sscanf(getenv("MKD_PUZZLE"), "%d,%d", &v[0], &v[1]); return v[which]; }
int native_puzzle_arena(void) { return puzzle_test(0); }
int native_puzzle_super(void) { return puzzle_test(1); }
/* MKD_LADDER=list,beaten: this one of the tower's 14 lists of opponents, and so many of them already beaten */
/* MKD_TOWER="fighter,outfit,arena ..." puts those on a random tower, from the bottom up. */
void native_say_ladder(int* e, int* looks) {
    const char* put = getenv("MKD_TOWER");
    for (int i = 0, n; put && i < 8 && sscanf(put, "%d,%d,%d%n", &e[4 * i + 2], &looks[i], &e[4 * i], &n) == 3; i++, put += n) e[4 * i + 3] = e[4 * i + 2], e[4 * i + 1] = e[4 * i];
    if (getenv("MKD_LADDER")) for (int i = 0; i < 8; i++) fprintf(stderr, "tower %d: fighter %d, outfit %d, arena %d\n", i, e[4 * i + 2], looks[i], e[4 * i]);
}
void native_ladder_for_tests(int* list, int* beaten) { if (getenv("MKD_LADDER")) sscanf(getenv("MKD_LADDER"), "%d,%d", list, beaten); if (*list < 0) { *list = 0; game_settings.extras |= EXTRA_RANDOM_TOWER; } }      /* -1: a random one */
void native_chess_teams_for_tests(int* first, int* second) {      /* MKD_TEAMS: ten fighters */
    const char* s = getenv("MKD_TEAMS");
    for (int i = 0; s && i < 10; i++) { (i < 5 ? first : second)[i % 5] = atoi(s); s = strchr(s, ','); if (s) s++; }
}
int native_plain_chess(void) { return getenv("MKD_PIECES") ? !atoi(getenv("MKD_PIECES")) : !flow_together() && game_settings.extras & EXTRA_PLAIN_CHESS; }      /* the original's small models as pieces; online both players have to have the same */
int native_chess_winner(void) { static int turns; return getenv("MKD_WIN") && ++turns % 4 == 0 ? atoi(getenv("MKD_WIN")) : -1; }      /* after three turns */
int native_puzzle_winner(int tick) { return getenv("MKD_WIN") && tick == 60 ? atoi(getenv("MKD_WIN")) : -1; }

/* For tests: MKD_PUSH=degrees moves the second fighter that way until the arena's walls stop them. */
static void push_for_tests(void) {
    static float x, z; static int ready;
    if (!ready++) { float a = atof(getenv("MKD_PUSH")) * 0.0174533f; x = sinf(a) * 0.04f; z = cosf(a) * 0.04f; }
    PlyrInfo* p[2] = {&g_game_info.plyr0, &g_game_info.plyr1};
    if (g_game_info.flag_bits.controllers_disabled) return;
    for (int i = 0; i < 2; i++) { if (p[i]->life < 0.5f && getenv("MKD_LONG")) p[i]->life = 0.5f; if (i) p[i]->mirror_a->pos.value.x += x, p[i]->mirror_a->pos.value.z += z; }
}

/* For tests: MKD_AT=x,z keeps the second fighter there, and the first in front of them, until the arena takes over. MKD_AT="x,z x,z": then there, for a lower level.
   x,z,a,b: the first stands on the side a,b of them. MKD_TRAP=n[,obstacle] sets off function n of the arena's script at the last place, whatever the blow, as if they had touched that obstacle.
   MKD_AFTER=tick leaves them alone until then. */
static void hold_for_tests(void) {
    static float x, z, fx, fz; static int state, there; static const char* next;
    PlyrInfo* p[2] = {&g_game_info.plyr0, &g_game_info.plyr1};
    int n;
    if (state == 0) next = getenv("MKD_AT"), state = 2;
    if (getenv("MKD_AFTER") && exec_tick_ctr < atoi(getenv("MKD_AFTER"))) return;
    if (state == 2 && next && !g_game_info.flag_bits.controllers_disabled && (n = sscanf(next, "%f,%f,%f,%f", &x, &z, &fx, &fz)) >= 2) { state = 1; if (n < 4) fx = -x, fz = -z; next = strchr(next, ' '); if (next) next++; }
    if (state == 2 || p[1]->mirror_a == 0 || p[1]->pdata == 0) return;
    if (g_game_info.flag_bits.controllers_disabled) {
        if (state == 3) state = 2, finishing_since = exec_tick_ctr, printf("trapped at tick %d\n", exec_tick_ctr);
        return;
    }
    state = 3;
    float l = sqrtf(fx * fx + fz * fz);
    if (p[1]->life < 0.5f) p[1]->life = 0.5f;
    if (getenv("MKD_TRAP") && next == 0 && fabsf(p[1]->mirror_a->pos.value.x - x) + fabsf(p[1]->mirror_a->pos.value.z - z) < 0.5f && ++there > 60) { int id = 0; extern void misc_data_set_col_obj_id(int); sscanf(getenv("MKD_TRAP"), "%d,%d", &p[1]->pdata->danger_zone_callback, &id); if (id) misc_data_set_col_obj_id(id); }     /* what the arena would do to them, whatever the blow */
    RwV3d* at = &p[1]->mirror_a->pos.value;
    float dx = x - at->x, dz = z - at->z, d = sqrtf(dx * dx + dz * dz), step = d > 0.3f ? 0.3f / d : 1;      /* the game takes back a jump across the room */
    at->x += dx * step; at->z += dz * step;
    p[0]->mirror_a->pos.value.x = at->x + fx / l * 1.1f; p[0]->mirror_a->pos.value.z = at->z + fz / l * 1.1f;
}

/* For tests: MKD_ROUND=1, or how far from its middle, leads both round the arena, to its edges and half way, in line with the edge and across it: what the camera then sees. 100 ticks for each place. */
static void round_for_tests(void) {
    PlyrInfo* p[2] = {&g_game_info.plyr0, &g_game_info.plyr1}; static int ticks;
    if (g_game_info.flag_bits.controllers_disabled || !p[0]->mirror_a || !p[1]->mirror_a) return;
    for (int i = 0; i < 2; i++) if (p[i]->life < 0.5f) p[i]->life = 0.5f;
    int n = ticks / 100, now = ticks++ % 100, way = n % 3; float a = 6.2831853f / 24 * (n / 3 % 24), most = atof(getenv("MKD_ROUND")), far = n / 72 % 2 ? 4 : most > 1 ? most : 16;
    extern int force_midpoint_calculation_update;
    for (int i = 0; i < 2; i++) set_constrain_last_pos(i, (Vec*)&p[i]->mirror_a->pos.value);        /* the line they fight along follows them */
    force_midpoint_calculation_update = 1;      /* or the camera waits until one of them stirs */
    if (now > 55) return;
    RwV3d *at = &p[1]->mirror_a->pos.value, *first = &p[0]->mirror_a->pos.value;
    float dx = far * cosf(a) - at->x, dz = far * sinf(a) - at->z, d = sqrtf(dx * dx + dz * dz), step = d > 0.3f ? 0.3f / d : 1, side = way == 0 ? 3.1415927f : way == 1 ? 1.5707963f : -1.5707963f, apart = n / 144 % 2 ? 3.5f : 1.3f;
    at->x += dx * step; at->z += dz * step;
    first->x = at->x + cosf(a + side) * apart; first->z = at->z + sinf(a + side) * apart;
}

/* For tests: MKD_PICK keeps the first fighter beside the arena's weapon until it is picked up. */
static void pick_for_tests(void) {
    static int had;
    MkPtr* at = g_game_info.pickup_items;
    MkObj* me = g_game_info.plyr0.mirror_a;
    BgndDisplayedItem* item;
    if (g_game_info.flag_bits.controllers_disabled || me == 0) return;
    if (at == 0) { if (had == 1) had = 2, finishing_since = exec_tick_ctr, printf("picked up at tick %d\n", exec_tick_ctr); return; }
    if (had == 2) return;
    had = 1; item = (BgndDisplayedItem*)at->hdr;
    me->pos.value.x = item->position.x + 0.9f; me->pos.value.y = item->position.y; me->pos.value.z = item->position.z;
}

/* One line on each fighter, for tests. */
void fight_report(int tick) {
    PlyrInfo* players[2] = {&g_game_info.plyr0, &g_game_info.plyr1};
    if (players[0]->mirror_a == 0 || players[1]->mirror_a == 0 || players[0]->pdata == 0 || players[1]->pdata == 0) return;
    printf("%5d", tick);
    for (int i = 0; i < 2; i++) {
        PlyrInfo* p = players[i];
        AnimPdata* a = (AnimPdata*)pdata_of_proc(p->pdata->anim_proc);
        printf(" | state %4x at %6.2f %5.2f %6.2f turn %5.2f life %.3f %s %.0f", p->pdata->state, p->mirror_a->pos.value.x, p->mirror_a->pos.value.y,
               p->mirror_a->pos.value.z, p->mirror_a->ang.y, p->life, a->script ? a->script->name : "-", a->frame);
    }
    printf(" | hits %d %d", players[0]->pdata->hit_count, players[1]->pdata->hit_count);
    printf(" | camera %5.2f %4.2f %5.2f\n", camera_mat->pos_row.value.x, camera_mat->pos_row.value.y, camera_mat->pos_row.value.z);
}

void fight_middle(float at[3], float* apart) {
    Vec *a = &g_game_info.plyr0.mirror_a->pos.value, *b = &g_game_info.plyr1.mirror_a->pos.value;
    at[0] = (a->x + b->x) / 2; at[1] = (a->y + b->y) / 2; at[2] = (a->z + b->z) / 2;
    *apart = sqrtf((a->x - b->x) * (a->x - b->x) + (a->z - b->z) * (a->z - b->z));
}


/* For tests (MKD_WALLS=1): which walls the game wants out of the camera's way. */
struct BgndWallHiderRuntime {
    MkHdr hdr;
    int walls_to_hide[8];
    unsigned int hide_count;
    int walls_to_unhide[8];
    unsigned int unhide_count;
    unsigned int hidden_effects[4];
    unsigned int hidden_effect_count;
    Vec normal;
    float normal_distance;
    int normal_flags;
};      /* as in bgnd.c */
void fight_walls(void) {
    MkObj* c = camera_item.obj;
    BgndWallHiderData* h = g_game_info.wall_hider;
    printf("camera %.2f %.2f %.2f turn %.2f level %d hider %p", c->pos.value.x, c->pos.value.y, c->pos.value.z, c->ang.y, g_game_info.active_level, (void*)h);
    if (h) printf(" flags %x distance %g:", h->flags, h->hide_distance);
    for (MkPtr* l = h ? h->walls : 0; l; l = l->next) {
        BgndWallHiderRuntime* r = (BgndWallHiderRuntime*)l->hdr;
        printf(" [%s%.2f %.2f %.2f > %.2f:", r->normal_flags ? "*" : "", r->normal.x, r->normal.y, r->normal.z, r->normal_distance);
        for (unsigned i = 0; i < r->hide_count; i++) printf(" %x", r->walls_to_hide[i]);
        printf("]");
    }
    printf("\n");
}
