/* Onaga in the hands of a player. On the disc he is only the computer's: eight single attacks, all as strong, without a combo between them.
   Here a player gets a set of his own, made of the same animations. A blow takes about three quarters of what the disc's takes, for here they follow
   each other. What hits him takes what it does from anybody else (boss_takes in bosses.c). The computer's Onaga keeps the disc's scripts, so the last fight is as it was.
   How the buttons are laid out follows the playable Onaga of Mortal Kombat: Armageddon, as far as his animations are in Deception too. */
#include "deadly_own.h"
#include "bosses.h"
#include "game/jmt.h"

extern void* get_animation(int animation_id);
struct MovesAttackInfo;

typedef struct Blow {
    /* as struct MovesAttackInfo in moves.c, which the scripts' tables are */
    float starts, hits, blend, speed, weight; unsigned int voice, whoosh; int transition, region; float reach, advance, harm; unsigned int blocked;
    int clip, reaction;
} Blow;
enum { STANDING = 4, LOW = 1, FIST = 0x60000, HARD_FIST = 0x60001, FOOT = 0x50001, SWEEP = 0x30001, ROARS = 0xA0000 };       /* how it is blocked; what is heard */
enum { PUNCH_1 = 32, PUNCH_2, PUNCH_3, PUNCH_4, KICK_1 = 42, KICK_3, KICK_4 };
enum { STAGGERS = 269, STAGGERS_2 = 270, BENDS = 47, SPINS = 64, FALLS = 86, THROWN = 105, THROWN_ASIDE = 153 };             /* what it does to the other: those that the disc's Onaga uses */
#define REACH(harm)             {9, 13, 0.1f, 0.9f, 1, FIST, 0x30008, 3, 7, 2.5f, 0, harm, STANDING, PUNCH_1, STAGGERS}
#define CLAWS(harm)             {9, 13, 0.1f, 1, 1, FIST, 0x30008, 3, 7, 3, 0, harm, STANDING, PUNCH_2, BENDS}
#define HAND(harm, does)        {11, 15, 0.1f, 0.8f, 1.6f, HARD_FIST, 0x30008, 3, 10, 2, 0, harm, STANDING, PUNCH_3, does}
#define SWIPE(harm)             {12, 16, 0.1f, 0.6f, 1, ROARS, 0x70008, 3, 10, 2, 0.4f, harm, STANDING, PUNCH_4, THROWN_ASIDE}
#define CRUNCH(harm, how, does) {11, 18, 0.1f, 0.9f, 1.4f, FOOT, 0x70008, 3, 8, 1.4f, 0.2f, harm, how, KICK_1, does}
#define KICK(harm)              {10, 12, 0.1f, 1, 1.2f, FOOT, 0x70008, 3, 9, 1.4f, 0.3f, harm, STANDING, KICK_3, STAGGERS}
#define TRIP(harm)              {11, 15, 0.1f, 0.8f, 1, SWEEP, 0x20007, 3, 9, 1.4f, 0.3f, harm, STANDING, KICK_4, STAGGERS}
enum { LANDED = 1 };                 /* collision_result; 0 is missed, 2 blocked */
enum { ONE = 7, TWO = 4, THREE = 6, AWAY_FROM_HIM = 4 };        /* attacks 1 to 3 as the scripts ask for them */

static int strikes(const Blow* b) {
    attack_opponent_with(get_animation(b->clip), (struct MovesAttackInfo*)b, b->reaction);
    return plyr_pdata->collision_result;
}
static float ends(float speed) {
    set_ani_speed(speed);
    ani_to_blend_frame(10);
    return leave(15, 15, 15, 5, 1, 0);
}
static float leaves_open(float speed) {        /* after the slow ones he cannot do anything for a moment, more so if they missed */
    if (plyr_pdata->collision_result != LANDED) speed *= 0.8f;
    ani_to_blend_frame(20);
    set_ani_speed(speed);
    return leave(20, 30, 20, 1, 1, 0);
}
static void strikes_again(float to, int region, float reach, float advance, int reaction, float harm) {      /* another blow of the same animation */
    if_collision_autoface_me(); if_collision_autoface_him(); collision_result_dont_care();
    ani_to_frame_x_col(to, region, reach, advance, reaction, harm, STANDING);
}
static float three_claws(void) {
    static const Blow b = CLAWS(0.055f);
    force_away(-0.07f, 10, 0.8f, 3);
    strikes(&b);
    ani_to_frame_x(18); random_hit(7);
    strikes_again(22, 6, 2, 0.5f, STAGGERS_2, 0.035f);
    set_ani_speed(0.85f);
    ani_to_frame_x(32); random_hit(8); ani_to_frame_x(34);
    force_away(-0.04f, 8, 0.8f, 3);
    strikes_again(37, 7, 2, 0.7f, THROWN, 0.05f);
    if (plyr_pdata->collision_result == LANDED) snd_req(470);
    return ends(0.75f);
}
static float swipe(void) {
    static const Blow b = SWIPE(0.115f);
    dk_voice_call(1, 60);
    force_away(-0.1f, 2, 0.5f, 1);
    strikes(&b);
    ani_to_blend_frame(10);
    return leave(15, 15, 15, 5, 1, 0);
}
static float reach(void) {                    /* 1; 1, 1; 1, 1, 1; and 1, 1, away and 2 */
    static const Blow one = REACH(0.075f), two = HAND(0.055f, BENDS), three = REACH(0.06f);
    strikes(&one);
    if (!was_button_pressed(ONE)) return ends(0.75f);
    strikes(&two);
    if (was_button_and_direction(TWO, AWAY_FROM_HIM)) return go(swipe);
    if (!was_button_pressed(ONE)) return leaves_open(0.7f);
    force_away(-0.1f, 8, 0.8f, 3);
    strikes(&three);
    return ends(0.7f);
}
static float hand(void) {
    static const Blow b = HAND(0.1f, SPINS);
    if (strikes(&b) == LANDED) dk_voice_call(1, 60);
    return leaves_open(0.7f);
}
static float kick(void) {
    static const Blow b = KICK(0.09f);
    strikes(&b);
    return ends(0.75f);
}
static float trip(void) {
    static const Blow b = TRIP(0.075f);
    strikes(&b);
    return ends(0.55f);
}
static float crunch(void) {                   /* 4; 4, 3; and 4, away and 1 */
    static const Blow b = CRUNCH(0.08f, STANDING, BENDS);
    force_away(-0.1f, 7, 0.8f, 3);
    strikes(&b);
    if (was_button_and_direction(ONE, AWAY_FROM_HIM)) return go(three_claws);
    if (was_button_pressed(THREE)) { force_away(-0.1f, 8, 0.8f, 3); return go(kick); }
    return ends(0.75f);
}
static float low_kick(void) {                 /* the one that has to be blocked low */
    static const Blow b = CRUNCH(0.075f, LOW, FALLS);
    force_away(-0.1f, 7, 0.8f, 3);
    if (strikes(&b) == LANDED) dk_voice_call(2, 240);
    return ends(plyr_pdata->collision_result == LANDED ? 0.75f : 0.6f);
}

int onaga_by_hand(const PlyrPdata* who) { return who->character_id == ONAGA_PLAYED && who->drone_request == 0; }
/* what a button does, with a direction as my_joypad_state_5 has it; 0: what the disc says */
MkProcEntryFn onaga_attack(int button, int way) {
    static const MkProcEntryFn moves[4][3] = {{reach, reach, three_claws}, {hand, hand, swipe}, {kick, trip, trip}, {crunch, low_kick, crunch}};
    if (!onaga_by_hand(plyr_pdata) || button > 3) return 0;
    return moves[button][way == 2 ? 1 : way == AWAY_FROM_HIM ? 2 : 0];
}
/* the throw button: a script's number, or 0 */
int onaga_throw(void) { return onaga_by_hand(plyr_pdata) ? get_script_function_by_name(plyr_pdata->cmo, "dragon_king_fly_slam") : 0; }

/* His page of the moves list; the disc has only lines to be filled in. The names are those of Armageddon's Onaga where the move is the same.
   The attack buttons are 1 to 4 here, for they have other letters on each disc. */
int onaga_listed(int row, int* style, const char** name, char* buttons) {
#ifdef MKD_PS2
    static const char letters[] = "YAXB";
#else
    static const char letters[] = "BYAX";
#endif
    static const struct { const char *name, *s; } rows[] = {
        {"DRAGON REACH", "1"}, {"ROAR OF THE DRAGON", ":+1"}, {"FORCEFUL HAND", "2"}, {"HORROR SWIPE", ":+2"}, {"GROIN KICK", "3"}, {"LONG REACH FOOT TRIP", ":+3"},
        {"STOMACH CRUNCH KICK", "4"}, {"DRAGON HEEL", "{+4"}, {"KING KLAWS", "1,1"}, {"TRIPLE DRAGON HIT", "1,1,1"}, {"DRAGON'S RAGE", "1,1,:+2"}, {"MOON KICKS", "4,3"}, {"DECEPTIVE FURY", "4,:+1"},
        {"DRAGON'S FIRE", "/,:+1"}, {"FLAME BREATH", "/,{+1"}, {"JUMPING STOMP", "/,/+1"}, {"DRAGON SLAM", "/,/+2"}, {"DRAGON ESCAPE", "/,/+3"}};
    enum { ROWS = sizeof rows / sizeof *rows, SPECIALS = 5 };
    if (row >= ROWS) return 0;
    *style = row >= ROWS - SPECIALS ? 3 : 0; *name = rows[row].name;
    for (const char* c = rows[row].s; (*buttons = *c >= '1' && *c <= '4' ? letters[*c - '1'] : *c) != 0; c++) buttons++;
    return 1;
}

/* The throw (dragon_king_fly_slam). On the disc he does it in his own temple only, whose roof is 30 m up: he rises 6.65 m and throws the other down from there, and
   one of four cameras watches, two of them from high above. Elsewhere there are roofs. He keeps his full height wherever it fits and otherwise rises as far as
   there is room, the other held over his head included. The camera then stays down with those on the ground, and one that is above never goes through a roof.
   The disc's script goes on as it is: only what it asks for is changed here, so this is the same for the computer's Onaga. */
extern float arena_ceiling(float x, float z, float from);
extern void camera_runs(void (*what)(void)), camera_setup_radial_position(float distance, float angle, float height), camera_set_look_mode(int), camera_set_movement_mode(int),
    camera_set_movement_rate(float), camera_set_rotation_rate(float), camera_set_lookat_focus(MkObj*), camera_set_movement_focus_obj(MkObj*), camera_special_function(int), cam_recalc_midpoint(void);
extern int randu0(int); extern void shake_camera(int kind, float much);
extern MkObj *camera_get_victim(void), *camera_get_attacker(void); extern MkObj* camera_obj;
enum { FROM_THE_GROUND = 22, LAST_CAMERA = 25 };        /* functions of dragonking.mko */
static const float FULL = 6.65f, OVERHEAD = 5.1f, LEAST = 0.5f, FALL_TICKS = 36.5f, HIS_FALL = 9.65f;
static struct { float rises; int watched, lands; } slam = {6.65f};
static float room_over(float x, float z) {          /* above him and the reach of his arms */
    float ground = g_game_info.ground_height, low = arena_ceiling(x, z, ground + 2.5f);
    for (int i = 0; i < 8; i++) low = fminf(low, arena_ceiling(x + 1.2f * sinf(i * 0.7853982f), z + 1.2f * cosf(i * 0.7853982f), ground + 2.5f));
    return low - ground;
}
static void low_camera(void) {
    camera_special_function(0); camera_set_movement_rate(0.05f); camera_set_rotation_rate(0.1f);
    camera_set_movement_focus_obj(camera_get_victim()); camera_set_lookat_focus(camera_get_attacker());        /* the other is over his head, and both are to be seen */
    camera_set_movement_mode(3); camera_set_look_mode(5); camera_setup_radial_position(-4.494f, -3.623f, 0.7305f + g_game_info.ground_height);
    for (int i = 0; i < 300 && slam.lands != 0; i++) { if (slam.lands > 0) slam.lands--; rest(1); }
    cam_recalc_midpoint();
}
/* a script's camera begins; 1: another one does instead */
int onaga_watched(const ScriptSlot* script, unsigned int which) {
    slam.watched = 0;
    if (script == 0 || plyr_pdata == 0 || plyr_pdata->character_id != ONAGA_PLAYED || script != plyr_pdata->cmo || which < FROM_THE_GROUND || which > LAST_CAMERA) return 0;
    slam.rises = fmaxf(LEAST, fminf(FULL, room_over(plyr_obj->pos.value.x, plyr_obj->pos.value.z) - OVERHEAD));
    if (slam.rises < FULL) { slam.lands = -1; camera_runs(low_camera); return 1; }
    slam.watched = 1;
    return 0;
}
/* The heights in his cameras are from the temple's floor, which is at 0. */
float onaga_camera_height(float y) {
    if (!slam.watched) return y;
    y += g_game_info.ground_height;
    return camera_obj ? fminf(y, arena_ceiling(camera_obj->pos.value.x, camera_obj->pos.value.z, camera_obj->pos.value.y) - 0.5f) : y;
}
float onaga_looks_at(float y) { return slam.watched ? y - g_game_info.ground_height : y; }       /* the script gives where he is, and the camera adds the floor's height once more */
static int is(float a, float b) { return fabsf(a - b) < 0.0005f; }
void onaga_launched(float* up, float* pull) {
    if (plyr_pdata->character_id == ONAGA_PLAYED && is(*up, 0.2f) && is(*pull, -0.003f)) *up = sqrtf(2 * 0.003f * slam.rises + 0.0001f);      /* the script stops him at 0.01 */
    else if (plyr_pdata->character_id == ONAGA_PLAYED && is(*up, 0) && is(*pull, -0.01f) && slam.rises < FULL) {        /* down again; his animation tells when he lands */
        float time = fmaxf(0.7f, sqrtf(slam.rises / FULL)), ticks = FALL_TICKS * time;
        set_ani_speed(0.85f / time); *pull = -2 * (plyr_obj->pos.value.y - g_game_info.ground_height - 1) / (ticks * ticks); slam.lands = (int)ticks + 30;
    } else if (is(*up, -0.3f) && is(*pull, -0.006f) && his_pdata->character_id == ONAGA_PLAYED && slam.rises < FULL) {      /* the one he throws: as long as from up there */
        float share = (plyr_obj->pos.value.y - g_game_info.ground_height - 0.75f) / HIS_FALL;
        *up *= share; *pull *= share;
    }
}

/* His heavy steps: the original has them in the computer's way of walking only. The two moments are those at which his feet come down, as there. */
void onaga_walks(float one, float other) {
    float now = plyr_anim_pdata->frame, before = now - plyr_anim_pdata->step * game_speed;
    if (plyr_pdata->character_id != ONAGA_PLAYED || !((before < one && now >= one) || (before < other && now >= other))) return;
    snd_req(0x1B0 + randu0(3));
    shake_camera(1, 0.01f);
}
