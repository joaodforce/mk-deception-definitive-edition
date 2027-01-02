/* What the bosses who can be played have in common. The character select, the random choices and the end of a fight ask here. */
#include <stdlib.h>
#include "game/game_info.h"
#include "runtime/mk_proc.h"
#include "runtime/mk_pdata.h"
#include "runtime/sound.h"
#include "deadly_own.h"
#include "bosses.h"
#ifdef MKD_PS2
enum { ONAGA_WINS = 132 };          /* in dragonking.mko */
#else
enum { ONAGA_WINS = 134 };
#endif
extern int mode_of_play, native_training, flow_together(void);       /* flow.c: two people online */
enum { CHESS_SELECT = 9, CHESS_FIGHT = 10, CHESS_BOARD = 12 };
int boss_played(int fighter) { return fighter == ONAGA_PLAYED || fighter == MOLOCH_PLAYED; }
int never_finished(int fighter) { return boss_played(fighter); }
int boss_finishes(int fighter) { return fighter == ONAGA_PLAYED; }
int only_fights(int fighter) { return boss_played(fighter); }
int not_by_chance(int fighter) { return boss_played(fighter); }
int not_chosen_now(int fighter) {
    return only_fights(fighter) && (flow_together() || mode_of_play == CHESS_SELECT || mode_of_play == CHESS_FIGHT || mode_of_play == CHESS_BOARD || native_training);
}

/* The announcer has no line with only Onaga's name, but one that begins with it: "Onaga wins". It fades away after the name. */
enum { SAYS_NAME = 0xA061, NAME_LASTS = 53, FADES = 8 };
typedef struct NameSaid { MkHdr hdr; MslSoundHandle handle; int left; } NameSaid;
static float p_name_said(void) {
    NameSaid* n = (NameSaid*)pdata_of_proc(aproc);
    if (--n->left <= 0) { snd_stop(n->handle); return -1; }
    set_snd_vol(n->handle, ONAGA_WINS, n->left / (float)FADES);
    return 1;
}
void onaga_name_said(void) {
    NameSaid* n = 0;
    destroy_mkprocs_pid(SAYS_NAME);
    MkProc* p = _create_mkproc_generic_tinystack(SAYS_NAME, 0x27, p_name_said, sizeof *n, &n);
    if (p == 0 || n == 0) return;
    n->handle = disc_snd_req(ONAGA_WINS); n->left = FADES + 1;
    p->sleep_ticks = NAME_LASTS;
}

/* What a blow takes from a boss in a player's hands, as a share of what it takes from others. The disc has 0.9 for all of them.
   Onaga loses to a blow what anybody else does: the game counts a boss as holding a weapon, and whoever does takes 1.15 times as much, which is taken off again here. */
float boss_takes(int character) {
    static float much;
    if (much == 0) much = getenv("MKD_ONAGA_TAKES") ? (float)atof(getenv("MKD_ONAGA_TAKES")) : 1;      /* for tests */
    return character == ONAGA_PLAYED ? much / 1.15f : 0.9f;
}
/* Each further blow of a combo takes less. It is what one does when hit that says so, mostly 0.75, and what bosses do instead has it nowhere. It begins anew when he can act again. */
void boss_wears(PlyrPdata* victim) { if (victim->character_id == ONAGA_PLAYED && victim->drone_request == 0) victim->damage_multiplier *= 0.75f; }

/* Falling Cliffs: its edge breaks away five times, and who stands there falls. The game's own bosses never fought there. They do not fall, so its script gave them no more than a blow,
   and they stayed in the air where the ground had been. A boss leaps back onto what is left, Onaga as in his escape. */
extern void* get_animation(int animation_id);
extern void init_air_move_no_aniproc(void);
extern int is_big_boss(PlyrPdata* player);
enum { FALLS_OFF = 18, LEAPS = 22, ONAGA_LEAPS = 23, FLAPS = 458 };      /* a function in fallingcliff.mko; ticks; his animation; the sound of his wings */
typedef struct Cliffs { float waits; int fallen; char rest[24]; int falls[2]; } Cliffs;         /* struct BgndDamageState in bgnd_jmt.c: how many times it broke, and which players fall now */
extern Cliffs* get_cliff_data(void);
static int leaping[2];          /* until this tick */
static float leaps_back(void) {
    static const float left[] = {8.7f, 8.7f, 7.2f, 5.7f, 4.2f, 4.2f};         /* how far the ground still goes, from dangerzone_info in the script */
    MkObj* body = plyr_obj;
    Cliffs* c = get_cliff_data();
    int fallen = c ? c->fallen : 0;
    float x = body->pos.value.x, y = body->pos.value.y, z = body->pos.value.z, far = sqrtf(x * x + z * z), to = left[fallen < 0 ? 0 : fallen > 5 ? 5 : fallen] - 1.4f;
    float by = far > to ? (to / far - 1) / LEAPS : 0;
    init_air_move_no_aniproc();
    if (plyr_pdata->character_id == ONAGA_PLAYED) { blend_to_ani(get_animation(ONAGA_LEAPS), 3, 0.1f); set_ani_speed(1); snd_req(FLAPS); }
    for (int i = 1; i <= LEAPS; i++) {
        float t = i / (float)LEAPS;
        ani_1_frame();
        body->pos.value.x += x * by; body->pos.value.z += z * by; body->pos.value.y = y + 4 * t * (1 - t);
        rest(1);
    }
    body->pos.value.y = y;
    face_opponent_now();
    ani_to_blend_frame(10);
    return leave(10, 10, 10, 5, 1, 0);
}
int boss_stays_up(PlyrPdata* who, int script) {
    Cliffs* c;
    int side;
    MkProc* his;
    if (script != FALLS_OFF || !is_big_boss(who) || (c = get_cliff_data()) == 0) return 0;         /* only that arena has it */
    side = who->plyr_info == &g_game_info.plyr1;
    c->falls[side] = 0;
    his = MK_LIVE(who->own_player_proc, who->own_player_proc_instance);
    if (his == 0 || exec_tick_ctr < leaping[side] && leaping[side] - exec_tick_ctr <= 60) return 1;
    leaping[side] = exec_tick_ctr + 60;
    xfer_player_proc(his, leaps_back);
    return 1;
}
