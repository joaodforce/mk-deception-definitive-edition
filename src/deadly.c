/* Fighters from Deadly Alliance (tools/deadly_fighters.py). Their attacks are scripts and need nothing here; this is what that game
   did in its own code: which buttons lead to the special moves, and the moves that are more than an animation. */
#include "deadly_own.h"
#include "runtime/outlive.h"

enum { NONE = 0xFFFFFFFF, TOWARDS = 0x80000001, AWAY, UP, DOWN, OWN_SCRIPT = 0x03000000 };

/* Their styles have the numbers from 0x100, so Deception's fighters never come here. */
int deadly_style(const PlyrPdata* pdata) {
    const GlobalMoveset* style = pdata ? pdata->fighter_definition : 0;
    return style && style->fighter_id >= 0x100 && style->fighter_id < 0x200;
}

/* As in the original: once it is in the opponent, the fighter goes without for the rest of the round. */
int deadly_one_armed(const PlyrPdata* pdata) { return pdata && (pdata->character_id == DRAHMIN || pdata->character_id == MOLOCH); }
/* The last blow of Cage's square, square, triangle, away and triangle is played as its mirror image in Deadly Alliance: he strikes with the empty hand and
   never hits. Deception gave Liu Kang the same combo without that, and so has Cage here. The same blow by itself is right. */
int deadly_same_hand(AnimScript* animation, int how) {
    extern void* get_animation(int);
    return how == 11 && plyr_pdata->character_id == CAGE && plyr_pdata->player_slot == 2 && deadly_style(plyr_pdata) && animation == get_animation(33) ? 3 : how;
}
int deadly_disarmed(const PlyrPdata* pdata) {
    const PlyrPdata* him = pdata->his_plyr_pdata;
    if (pdata->character_id == KITANA && MK_HDR_LIVE(pdata->thrown_fan[0].obj, pdata->thrown_fan[0].instance)) return deadly_style(pdata);      /* her fans are thrown */
    return deadly_style(pdata) && him && MK_HDR_LIVE(him->impaled_item_a.obj, him->impaled_item_a.instance) != 0;
}

static void scan_fatality(int button) {     /* the one they had in Deadly Alliance, and what they have besides that */
    static unsigned int lists[1 + DEADLY_MORE][10]; float (*const does[])(void) = {do_my_3rd_fatality, do_my_deadly_2nd, do_my_deadly_3rd, do_my_deadly_4th};
    int way[12]; float to;
    for (int n = 0; n <= DEADLY_MORE; n++) {
        unsigned int* list = lists[n];
        if ((n ? deadly_more_inputs(plyr_pdata->character_id, n - 1, way, &to) : deadly_fatality_inputs(plyr_pdata->character_id, way, &to)) != button - 1) continue;
        list[0] = 0x3FFFFFFE; list[1] = 0x01000000 | 50; list[2] = (unsigned int)(uintptr_t)does[n];
        for (int i = 0; i < 5; i++) list[3 + i] = i < 4 && way[i] ? 0x80000000 | way[i] : NONE;       /* three or four */
        scan_switch_sequences(list);
    }
}
/* That game's own lists: a state that must not be blocked, the longest pause and the kind of action, the action, the directions. The
   scripts' functions follow those that Deception has for the same fighter: OF is how many. */
static float x_gun(void);
float throw_spear(void), throw_ice(void), shaker(void), mind_push(void), mind_throw(void), frost_slide(void), kano_ball(void), kano_eye_laser(void), mavado_switch(void), cyrax_spin(void), cyrax_slice_and_dice(void), hao_stomp(void);
#define OWN(state, pause, function) state, OWN_SCRIPT | pause, function
#define CODE(state, pause, function) state, 0x01000000 | pause, (unsigned int)(uintptr_t)function
void deadly_scan(int button) {
    scan_fatality(button);
    if (!deadly_style(plyr_pdata)) return;
    unsigned int list[16] = {NONE};
    int hits = his_pdata->hit_count, in_air = his_pdata->reaction_hit_count;       /* some may not follow a long row of blows */
#define SCAN(who, which, ...) if (plyr_pdata->character_id == who && button == which) memcpy(list, ((unsigned int[]){__VA_ARGS__, NONE}), sizeof (unsigned int[]){__VA_ARGS__, NONE})
    enum { OF_KUNG_LAO = 6, OF = 3, LATE = 8 };    /* the files of the last ones are made from Cage's, whose five come first */
    SCAN(JAX, 1, OWN(0, 30, 7), DOWN, TOWARDS); SCAN(JAX, 3, OWN(0, 30, 6), TOWARDS, TOWARDS, DOWN); SCAN(JAX, 4, CODE(0, 27, x_gun), AWAY, TOWARDS);
    SCAN(SHANG_TSUNG, 1, OWN(0, 25, 9), AWAY, TOWARDS, OWN(0, 25, 8), TOWARDS, AWAY, OWN(0, 25, 6), DOWN, AWAY); SCAN(SHANG_TSUNG, 3, OWN(0x1220, 25, 4), DOWN, AWAY);
    SCAN(KUNG_LAO, 1, OWN(0x1209, 30, OF_KUNG_LAO), AWAY, TOWARDS); SCAN(KUNG_LAO, 4, OWN(0, 25, OF_KUNG_LAO + 1), DOWN, AWAY);
    SCAN(CAGE, 1, OWN(0x120A, 30, OF), DOWN, AWAY); SCAN(CAGE, 4, OWN(0, 30, OF + 2), AWAY, TOWARDS);
    SCAN(SONYA, 1, OWN(0x1207, 30, OF + 2), DOWN, AWAY); SCAN(SONYA, 3, OWN(0x3201, 20, OF), TOWARDS, TOWARDS);
    if (plyr_pdata->player_slot == 2 && !deadly_disarmed(plyr_pdata) && in_air < 3 && hits < 5) { SCAN(KITANA, 1, OWN(0x120D, 30, OF + 1), AWAY, TOWARDS); }
    if (in_air < 2 && hits < 3) { SCAN(FROST, 3, OWN(0, 25, OF), DOWN, AWAY); } SCAN(FROST, 4, CODE(0x1212, 25, frost_slide), DOWN, TOWARDS);
    SCAN(NITARA, 2, OWN(0, 25, OF + 1), TOWARDS, AWAY); SCAN(NITARA, 4, OWN(0, 30, OF + 2), AWAY, DOWN);
    SCAN(QUAN_CHI, 1, OWN(0x1208, 25, OF + 1), DOWN, AWAY); SCAN(QUAN_CHI, 4, OWN(0, 25, OF + 3), AWAY, DOWN);
    SCAN(DRAHMIN, 1, OWN(0, 25, OF + 4), DOWN, AWAY); SCAN(DRAHMIN, 2, OWN(0, 25, OF + 5), TOWARDS, TOWARDS, OWN(0x1218, 25, OF + 3), AWAY, TOWARDS); SCAN(DRAHMIN, 4, OWN(0x1221, 25, OF), AWAY, DOWN);
    SCAN(KANO, 1, CODE(0, 25, kano_ball), AWAY, TOWARDS); SCAN(KANO, 2, CODE(0, 25, kano_eye_laser), TOWARDS, TOWARDS);
    SCAN(MAVADO, 2, CODE(0x420E, 30, mavado_switch), DOWN, UP); SCAN(MAVADO, 3, OWN(0, 25, LATE), TOWARDS, TOWARDS);
    SCAN(REPTILE, 1, OWN(0, 30, LATE + 1), AWAY, TOWARDS); SCAN(REPTILE, 4, OWN(0, 30, LATE + 2), TOWARDS, DOWN);
    SCAN(CYRAX, 1, OWN(0x1206, 30, LATE + 2), AWAY, TOWARDS, OWN(0x1206, 30, LATE + 3), TOWARDS, AWAY); SCAN(CYRAX, 3, CODE(0, 25, cyrax_spin), DOWN, AWAY); SCAN(CYRAX, 4, CODE(0x120F, 25, cyrax_slice_and_dice), AWAY, TOWARDS);
    SCAN(HSU_HAO, 1, OWN(0x1213, 25, LATE), AWAY, DOWN); SCAN(HSU_HAO, 3, CODE(0, 25, hao_stomp), AWAY, TOWARDS);
    if (hits < 2) { SCAN(DA_SCORPION, 1, CODE(0x1203, 27, throw_spear), AWAY, TOWARDS); } SCAN(DA_SCORPION, 2, OWN(0x420B, 25, LATE + 3), DOWN, AWAY); SCAN(DA_SCORPION, 3, OWN(0, 25, LATE + 2), TOWARDS, AWAY);
    if (in_air < 2) { SCAN(DA_SUBZERO, 1, CODE(0, 25, throw_ice), DOWN, TOWARDS); if (!is_this_move_disabled_exec(0x1204)) SCAN(DA_SUBZERO, 2, CODE(0, 25, shaker), AWAY, DOWN); } SCAN(DA_SUBZERO, 4, OWN(0x1214, 30, LATE), AWAY, TOWARDS);
    SCAN(DA_RAIDEN, 1, OWN(0, 30, LATE + 6), TOWARDS, TOWARDS, OWN(0x120E, 25, LATE + 3), DOWN, AWAY); SCAN(DA_RAIDEN, 4, OWN(0x1217, 30, LATE), TOWARDS, TOWARDS);
    SCAN(DA_KENSHI, 1, OWN(0, 40, LATE), AWAY, DOWN, AWAY); SCAN(DA_KENSHI, 2, CODE(0, 30, mind_push), TOWARDS, TOWARDS); SCAN(DA_KENSHI, 4, CODE(0, 30, mind_throw), DOWN, AWAY);
    SCAN(DA_LIMEI, 1, OWN(0, 30, LATE + 2), DOWN, AWAY); SCAN(DA_LIMEI, 2, OWN(0, 25, LATE + 4), TOWARDS, TOWARDS); SCAN(DA_LIMEI, 3, OWN(0, 30, LATE + 3), TOWARDS, DOWN); SCAN(DA_LIMEI, 4, OWN(0, 25, LATE + 5), DOWN, AWAY);
    SCAN(DA_BORAICHO, 1, OWN(0, 25, LATE + 7), DOWN, AWAY); if (hits < 1) { SCAN(DA_BORAICHO, 2, OWN(0x4205, 25, LATE + 2), AWAY, TOWARDS); } SCAN(DA_BORAICHO, 3, OWN(0, 25, LATE + 6), TOWARDS, AWAY); SCAN(DA_BORAICHO, 4, OWN(0, 25, LATE + 3), TOWARDS, TOWARDS);
    if (list[0] != NONE) scan_switch_sequences(list);
}

/* Away and the special button is Cage's uppercut in all of his styles; nobody else has such a thing */
int deadly_own_button(int way) { return plyr_pdata->character_id == CAGE && way == 4 ? get_script_function_by_name(plyr_pdata->cmo, "cage_splits_uppercut") : 0; }

extern float r_enough_air_already(void);

/* ---- sounds: the bank that tools/deadly_fighters.py makes has all that they shout, then what belongs to their moves ---- */
extern unsigned int mslBankPlayVolPanPitch(void* bank, int id, int track, int priority, float volume, float pan, float pitch, unsigned int flags);
extern void mslBankLoadAsync(void* system, unsigned int flags, char* file, void* response), sound_of_setting(int which, float share);
enum { VOICES = 117 };
static void* da_fighters(void) {
    static void* bank; static int asked;
    if (!asked) {
        static struct { void (*callback)(void*); int status; void* result; } response;
        asked = 1; mslBankLoadAsync(0, 0, "da_fighters.msb", &response); bank = response.status ? 0 : response.result;
    }
    return bank;
}
unsigned int heard(int id, int setting, float volume) {
    if (da_fighters() == 0) return 0;
    sound_of_setting(setting, volume);
    return mslBankPlayVolPanPitch(da_fighters(), id, -1, 1, volume * game_settings.volume[setting], 0, 1, 1);
}
/* A tune by its number in Deadly Alliance, where the stages' tunes play too: the next one ends it, and it is as loud as the music is set. */
void fighters_tune(int old) {
    stop_tunes();
    if (da_fighters() == 0) return;
    sound_of_setting(0, 0.55f);
    bgnd_music_ptr1 = mslBankPlayVolPanPitch(da_fighters(), OF_FIGHTS + old, 0, 0x40, 0.55f * game_settings.volume[0], 0, 1, 0);
}
void noise(int old) { heard(OF_FIGHTS + old, 3, 1); }
typedef struct Later { MkHdr hdr; int sound; } Later;
static float p_noise_later(void) { noise(((Later*)pdata_of_proc(aproc))->sound); return -1; }
void noise_later(int old, int ticks) {
    Later* l = 0; MkProc* p = ticks ? _create_mkproc_generic_tinystack(0xA03A, 0x27, p_noise_later, sizeof *l, &l) : 0;
    if (p && l) { l->sound = old; p->sleep_ticks = ticks; } else noise(old);
}
/* Deception asks for a shout by its number, one of 92 that stand in groups: the first and last of each, then what Deadly Alliance has for it. The hurt ones are, in
   Deception: 13 to 17 and 28 to 31 a light or middling blow to the head, 18 a hard one, 22 a light or middling one to the body, 25 a hard one, 32 blasted, 34 stabbed.
   Deadly Alliance keeps light, middling and hard apart: 25, 30 and 35 for the head, 40, 45 and 50 for the body. */
static const unsigned char shouts[][8] = {
    {1, 5, 0, 1, 2, 3, 4, 255}, {6, 9, 15, 16, 17, 18, 255}, {10, 12, 20, 21, 22, 255}, {13, 17, 25, 26, 27, 28, 255}, {18, 21, 35, 36, 37, 255},
    {22, 24, 40, 45, 41, 255}, {25, 27, 50, 51, 255}, {28, 31, 30, 31, 32, 33, 255}, {32, 33, 105, 106, 255}, {34, 35, 50, 51, 255},
    {36, 37, 65, 66, 75, 255}, {38, 39, 70, 71, 80, 255}, {40, 41, 85, 86, 255}, {43, 44, 90, 91, 255}, {46, 48, 95, 96, 97, 255}, {49, 50, 100, 101, 255},
    {51, 52, 105, 106, 255}, {53, 56, 110, 111, 255}, {67, 70, 100, 101, 255}, {71, 72, 115, 255},
};
/* From 68 on most of them belong to the arenas' death traps, and Deadly Alliance has nothing made for those. Whoever falls or is held fast gives that
   game's one long scream, whoever lands or is bitten the cry after a hard hit, whoever is still alive after that a groan. Finishing moves stay as they were. */
enum { FIRST_OF_TRAPS = 68, SCREAMS = 115, LONGEST_OF_CYRAX = 35 };
static const unsigned char trapped[] = {
    SCREAMS, 100, SCREAMS, SCREAMS, SCREAMS, 0, 0, 0, 0, 0, 0, 0, 0, 0,        /* held by the prisoners; down a floor; over an edge; the two death screams; 73 to 81 are for no trap */
    30, 60, 30, 36,                                                    /* bitten in two, twice; under the prison's press; under the foundry's */
    SCREAMS, SCREAMS, 60, 37, SCREAMS, SCREAMS};                       /* a long fall; a longer one; on the ground; still alive there; to the lower floor and dead; into the portal */
/* Many of them share a voice, each has a name, and the announcer says who wins: numbers of sounds there. */
static const struct { unsigned char fighter, voice, name, wins; } heard_as[] = {
    {JAX, 0, 77, 53}, {SHANG_TSUNG, 1, 82, 58}, {KUNG_LAO, 2, 95, 71}, {CAGE, 3, 88, 64}, {SONYA, 5, 76, 52}, {KITANA, 5, 89, 65}, {FROST, 5, 94, 70}, {NITARA, 4, 84, 60}, {QUAN_CHI, 1, 81, 57},
    {DRAHMIN, 7, 86, 62}, {KANO, 1, 87, 63}, {MAVADO, 8, 83, 59}, {REPTILE, 9, 91, 67}, {CYRAX, 6, 90, 66}, {HSU_HAO, 2, 93, 69},
    {DA_SCORPION, 3, 75, 51}, {DA_SUBZERO, 8, 78, 54}, {DA_RAIDEN, 2, 92, 68}, {DA_KENSHI, 3, 80, 56}, {DA_LIMEI, 4, 79, 55}, {DA_BORAICHO, 1, 85, 61}, {MOLOCH, 10, 96, 72}};       /* Blaze and Mokap: names 97 and 98, wins 73 and 74 */
enum { HEARD_AS = sizeof heard_as / sizeof *heard_as, REVERSAL = 455 };
static int voice_of(int fighter) { for (int i = 0; i < HEARD_AS; i++) if (heard_as[i].fighter == fighter) return heard_as[i].voice * VOICES; return -1; }
/* Whoever falls off the Sky Temple falls for seven seconds, and the longest scream there is in Deadly Alliance lasts three. Armageddon has that arena and all of these
   fighters, each with a scream as long as the fall, so with its disc they have those there (tools/armageddon.py). The game counts with the length of the other one: who has
   the disc and who has not stay in step online. */
enum { OFF_THE_TEMPLE = 90, FIRST_NAME = 75 };
extern int data_there(const char* path), arena_is(const char* name); extern void sound_in_place_of(void* bank, int id);
static unsigned int falls_from_temple(int fighter, int instead) {
    static OUTLIVES void* bank; static OUTLIVES int asked;
    if (!arena_is("skytemple") || da_fighters() == 0) return 0;
    if (!asked) {
        static OUTLIVES struct { void (*callback)(void*); int status; void* result; } response;
        asked = 1;
        if (data_there("data/sound/armageddon_falls.bank")) { mslBankLoadAsync(0, 0, "armageddon_falls.msb", &response); bank = response.status ? 0 : response.result; }
    }
    for (int i = 0; bank && i < HEARD_AS; i++) if (heard_as[i].fighter == fighter) {
        sound_of_setting(4, 0.9f); sound_in_place_of(da_fighters(), instead);
        return mslBankPlayVolPanPitch(bank, heard_as[i].name - FIRST_NAME + 1, -1, 1, 0.9f * game_settings.volume[4], 0, 1, 1);      /* a bank's sounds count from 1 */
    }
    return 0;
}
int deadly_voice(const PlyrPdata* who, int asked, unsigned int* handle) {
    extern int f_fatality_was_done;
    int first = voice_of(who->character_id);
    if (first < 0) return 0;
    *handle = 0;
    int cry = asked >= FIRST_OF_TRAPS && asked < FIRST_OF_TRAPS + (int)sizeof trapped && (asked == 86 || !f_fatality_was_done) ? trapped[asked - FIRST_OF_TRAPS] : 0;
    if (who->character_id == CYRAX && (cry == SCREAMS || cry == 100)) cry = LONGEST_OF_CYRAX;      /* where the others scream the machine is silent */
    if (cry && asked == OFF_THE_TEMPLE && (*handle = falls_from_temple(who->character_id, first + cry))) return 1;
    if (cry) { *handle = heard(first + cry, 4, 0.9f); return 1; }
    for (int i = 0; i < (int)(sizeof shouts / sizeof *shouts); i++) if (asked >= shouts[i][0] && asked <= shouts[i][1]) {
        int n = 0; while (n < 5 && shouts[i][2 + n] != 255) n++;
        *handle = heard(first + shouts[i][2 + (asked - shouts[i][0]) % n], 4, 0.9f); break;
    }
    return 1;
}

static void deadly_soul(MkObj* from);

/* ---- what a hit does, where Deception has nothing like it ---- */

enum { STUMBLE = 1, GUT1 = 23, GUT2 = 29, FACE1 = 42, HOLDS_FACE = 44, SPINS_ON_BACK = 52, FALLS_ON_KNEE = 78, UPPERCUT2 = 87, HEADSLAM = 94, IMPALED = 97, TOP_OF_HEAD = 98, BOUNCES = 113, HYPERBEND = 116 };        /* the animations are still among those that all fighters share */

static float r_impaled_gut(void) {
    face_opponent_now();
    if (disable_impale_check()) {
        got_hit_fx(2, 4, 0, 10, 0, 0, 0);
        force_away(0.05f, 2, 0.9f, 6);
        init_air_move();
        blend_to_ani(shared_ani[GUT2], 3, 0.2f);
        ani_to_frame_x(13);
        init_ground_move();
        ani_to_frame_x(20);
        return leave(20, 20, 20, 0, 0, 0);
    }
    set_my_state(0x608);
    got_hit_fx(2, 5, 1, 11, 0, 0, 0);
    ejb_call(33);                                   /* he bleeds for the rest of the round */
    blend_to_ani(shared_ani[IMPALED], 3, 0.2f);
    ani_to_blend_frame(10);
    return leave(10, 10, 10, 0, 0, 0);
}
static float r_impaled_face(void) {
    face_opponent_now();
    wall_eligible_off();
    init_ground_move();
    if (disable_impale_check()) {
        got_hit_fx(0, 1, 0, 1, 0, 0.04f, 0);
        force_away(0.1f, 3, 0.9f, 8);
        blend_to_ani_frame(shared_ani[0], 3, 0.33f, 6);
        ani_to_blend_frame(10);
        return leave(10, 10, 10, 0, 0, 0);
    }
    set_my_state(0x608);
    noise(264); random_hit(13); random_voice(their_shout(4));
    ejb_call(33);
    blend_to_ani(shared_ani[HOLDS_FACE], 3, 0.1f);
    set_ani_speed(0.5f); ani_to_frame_x(2);
    special_move_cam_setup(1.17f, 3, 1, -2, 0, 1, 40, 0);
    ani_to_blend_frame(10);
    return leave(10, 10, 10, 0, 0, 0);
}
static float r_skull(void) {
    noise(141);
    got_hit_fx(0, 2, 0, 0, 0, 0, 2);
    blend_to_ani(his_pdata->animation_data[PLYR_ANI_REACTION], 3, 0.1f);
    set_ani_speed(0.75f);
    ani_to_blend_frame(10);
    return leave(20, 20, 20, 0, 0, 0);
}
static float r_eye_laser(void) {                    /* he shakes until the other is done */
    face_opponent_now();
    ejb_call(49);
    got_hit_fx(0, 2, 0, 0, 0, 0, 2);
    blend_to_ani(his_pdata->animation_data[PLYR_ANI_REACTION], 0, 0.1f);
    set_ani_speed(0.8f);
    laser_burns(plyr_obj, his_obj);
    while (plyr_anim_pdata->frame < plyr_anim_pdata->high_frame && his_pdata->state != 0xD202) { ani_1_frame(); rest(1); }
    return to_stance(15);
}
static float r_chin3a(void) {
    face_opponent_now();
    adjust_my_damage_multiplier(0.6f);
    if (plyr_pdata->reaction_hit_count >= 2) return go(r_enough_air_already);
    got_hit_fx(0, 2, 1, 3, 0, 0.05f, 0);
    plyr_obj->flags.launched = 0;
    myvel_his_angle_y(0, 0.02f, 0.02f);
    launch_n_land_ani(shared_ani[UPPERCUT2], 0, 0, 25, 0, 0.11f, -0.004f, 0.2f);
    random_hit(5);
    got_hit_fx(4, 9, 1, 0, 0, 0, 0);
    if (large_ground_fx) large_ground_fx();
    back_rollup_check();
    plyr_anim_pdata->step = 1;
    ani_to_end();
    return go(j_getup_back_6);
}
static float r_fireball(void) {
    face_opponent_now();
    got_hit_fx(5, 2, 1, 1, 0, 0.05f, 2);
    force_away(0.2f, 3, 0.8f, 8);
    blend_to_ani(shared_ani[HYPERBEND], 3, 0.5f);
    set_ani_speed(0.5f);
    ani_to_frame_x(20);
    return leave(15, 15, 15, 0, 1, 0);
}
static float r_soul_steal(void) {
    face_opponent_now();
    deadly_soul(plyr_obj);
    random_voice(13);
    force_away(0.2f, 3, 0.6f, 4);
    blend_to_ani(shared_ani[STUMBLE], 3, 0.1f);
    return to_stance(15);
}
static void shot(int region, float shake) { got_hit_fx(2, region, 6, 0, 0, shake, 2); got_hit_fx(0, 0, 0, 2, 0, 0, 3); }
static float r_shot_close(void) {
    face_opponent_now();
    ejb_call(49);                                   /* he drifts to the ground */
    wall_eligible_off();
    special_move_cam_him(2.31f, 3, 2, -0.4f, 0.15f, 1, 60, 0);
    shot(4, 0.025f);
    blend_to_ani(shared_ani[STUMBLE], 3, 0.2f); slow_ani_x(1, 10); shot(4, 0);
    blend_to_ani(shared_ani[STUMBLE], 3, 0.2f); slow_ani_x(1, 20); shot(4, 0);
    ani_to_blend_frame(20); shot(4, 0);
    blend_to_ani(shared_ani[STUMBLE], 3, 0.2f); slow_ani_x(1, 10); shot(4, 0);
    slow_ani_x(1, 20); shot(4, 0);
    return leave(15, 15, 15, 15, 1, 1);
}
static float r_shot_far(void) {
    face_opponent_now();
    ejb_call(49);
    wall_eligible_off();
    special_move_cam_him(2.31f, 3, 2, -0.4f, 0.15f, 1, 60, 0);
    shot(0, 0.025f);
    blend_to_ani(shared_ani[STUMBLE], 3, 0.2f); slow_ani_x(1, 10); shot(0, 0);
    slow_ani_x(1, 20); shot(0, 0);
    ani_to_blend_frame(20);
    return leave(15, 15, 15, 15, 1, 1);
}
/* These Deception has too, but there they are over sooner or go higher. */
static float r_gut_combo(void) {
    face_opponent_now();
    got_hit_fx(2, 3, 0, 0, 0, 0, 0);
    adjust_my_damage_multiplier(0.75f);
    blend_to_ani(shared_ani[GUT1], 3, 0.2f);
    set_ani_speed(1.2f); set_ani_weight(0.8f);
    return leave(10, 10, 10, 10, 1, 0);
}
static float r_gut_combo_hard(void) {
    face_opponent_now();
    adjust_my_damage_multiplier(0.6f);
    wall_eligible_on();
    got_hit_fx(2, 5, 1, 0, 0, 0, 0);
    blend_to_ani(shared_ani[GUT2], 3, 0.2f);
    set_ani_speed(1.2f); set_ani_weight(0.8f);
    return leave(10, 10, 10, 10, 1, 0);
}
static float face_combo(float speed) {
    face_opponent_now();
    got_hit_fx(0, 0, 0, 0, 0, 0.025f, 0);
    adjust_my_damage_multiplier(0.75f);
    force_away(0.1f, 3, 0.9f, 8);
    got_hit_fx(0, 0, 0, 0, 1, 0, 3);
    blend_to_ani(shared_ani[FACE1], 3, 0.2f);
    set_ani_speed(speed); ani_to_frame_x(17);
    if (speed == 0.9f) set_ani_speed(1);
    blend_to_stance(0.2f);
    return go(j_exit);
}
static float r_face_combo(void) { return face_combo(0.9f); }
static float r_face_combo_slow(void) { return face_combo(0.7f); }
static float r_holds_face(void) {
    face_opponent_now();
    adjust_my_damage_multiplier(0.6f);
    wall_eligible_off();
    init_ground_move();
    got_hit_fx(1, 12, 1, 9, 0, 0.04f, 0);
    blend_to_ani(shared_ani[HOLDS_FACE], 3, 0.1f);
    set_ani_speed(0.8f);
    ani_to_frame_x(20);
    ani_to_blend_frame(10);
    return leave(10, 10, 10, 0, 1, 0);
}
static float r_spins_on_back(void) {
    face_opponent_now();
    got_hit_fx(0, 2, 1, 3, 0, 0.05f, 0);
    blend_to_ani(shared_ani[SPINS_ON_BACK], 3, 0.1f);
    set_ani_speed(0.8f); ani_to_frame_x(26);
    got_hit_fx(4, 8, 1, 0, 0, 0, 0);
    back_rollup_check();
    ani_to_end();
    return go(j_getup_back_6);
}
static float r_head_stomp(void) {                   /* the fall is in the style of whoever does it, not with their own animations as in Deception */
    disable_both_repel_flags();
    got_hit_fx(0, 2, 1, 1, 0, 0, 0);
    blend_to_ani(his_pdata->fighter_definition->alternate_animations[0], 3, 0.5f);
    ani_to_frame_x(9);
    got_hit_fx(4, 0, 0, 0, 0, 0.065f, 3);
    face_opponent_now();
    ani_to_frame_x(24);
    front_rollup_check();
    ani_to_end();
    return go(j_getup_front_12);
}
static float r_falls_on_knee(void) {
    face_opponent_now();
    init_ground_move();
    got_hit_fx(3, 1, 0, 0, 0, 0, 0);
    blend_to_ani(shared_ani[FALLS_ON_KNEE], 3, 0.2f);
    force_away(0.1f, 3, 0.9f, 8);
    ani_to_blend_frame(10);
    return to_stance(10);
}
static float r_bounces(void) {
    face_opponent_now();
    stop_me();
    init_air_move();
    adjust_my_damage_multiplier(0.6f);
    if (plyr_pdata->reaction_hit_count >= 2) return go(r_enough_air_already);
    got_hit_fx(2, 5, 0, 1, 0, 0.05f, 0);
    blend_to_ani(shared_ani[BOUNCES], 3, 0.2f);
    set_ani_speed(1.2f); ani_to_frame_x(5);
    init_ground_move();
    got_hit_fx(4, 0, 1, 0, 0, 0, 1);
    ani_to_frame_x(7);
    init_air_move();
    set_my_state(0x605);
    set_ani_speed(0.6f); ani_to_frame_x(34);
    check_for_combo_message();
    set_my_state(0x600);
    got_hit_fx(4, 8, 1, 0, 0, 0, 0);
    ani_to_frame_x(51);
    got_hit_fx(4, 0, 5, 0, 0, 0, 1);
    init_ground_move();
    ani_to_end();
    return go(j_getup_back_6);
}

static float r_chin3b(void) {
    face_opponent_now();
    adjust_my_damage_multiplier(0.6f);
    if (plyr_pdata->reaction_hit_count >= 2) return go(r_enough_air_already);
    face_opponent_now();
    got_hit_fx(0, 2, 1, 3, 0, 0.05f, 0);
    plyr_obj->flags.launched = 0;
    face_bleed_me(3);
    myvel_his_angle_y(0, 0.025f, 0.025f);
    launch_n_land_ani(shared_ani[UPPERCUT2], 0, 0, 25, 0, 0.14f, -0.006f, 0.2f);
    random_hit(5);
    if (large_ground_fx) large_ground_fx();
    got_hit_fx(4, 9, 1, 0, 0, 0, 0);
    back_rollup_check();
    plyr_anim_pdata->step = 1;
    ani_to_end();
    return go(j_getup_back_6);
}
static float r_head_on_seat(void) {                 /* a blow on the head that sits him down */
    face_opponent_now();
    add_facial_damage(0.05f);
    plyr_obj->flags.launched = 0;
    got_hit_fx(2, 5, 1, 0, 0, 0.05f, 0);
    random_hit(3);
    blend_to_ani(shared_ani[HEADSLAM], 3, 0.5f);
    set_ani_speed(1.5f); ani_to_frame_x(9);
    set_ani_speed(2.5f); ani_to_blend_frame(4);
    myvel_his_angle_y(0, 0.03f, 0.03f);
    launch_n_land_ani(shared_ani[TOP_OF_HEAD], 10, 2, 30, 0, 0.13f, -0.01f, 0.25f);
    got_hit_fx(4, 8, 1, 0, 0, 0, 0);
    ani_to_end();
    return go(j_getup_sit_6);
}

/* In the order that tools/deadly_fighters.py numbers them, after the game's own; the last twenty are scripts that it puts at the end of those of all fighters. */
#define SCRIPT(n) {4, (ReactionEntry)(147 + n)}
enum { HEAD = 93, OPEN_HEAD = OWN_REACTIONS + 51 };
static ReactionXferAddress reactions[OWN_REACTIONS + 53 + MOLOCHS_BLOWS + MOLOCH_REELS] = {
    [OWN_REACTIONS] = {{1, r_impaled_gut}, 0, 0, 1}, {{1, r_chin3a}, 5, 2, 0x12}, {{1, r_fireball}, 0, 0, 1}, {{1, r_soul_steal}, 0, 0, 0x12},
    {{1, r_shot_close}, 3, 0, 0x12}, {{1, r_shot_far}, 3, 0, 0x12},
    {{1, r_holds_face}, 3, 2, 0x101}, {{1, r_holds_face}, 3, 1, 0x301}, {{1, r_falls_on_knee}, 3, 2, 2}, {{1, r_falls_on_knee}, 3, 1, 2}, {{1, r_bounces}, 4, 1, 0x212},
    {{1, r_gut_combo}, 0, 1, 0x201}, {{1, r_gut_combo_hard}, 0, 1, 0x201}, {{1, r_face_combo}, 0, 1, 0x201}, {{1, r_face_combo_slow}, 0, 1, 0x201}, {{1, r_spins_on_back}, 5, 2, 0x342}, {{1, r_fireball}, 100, 0, 1}, {{1, r_head_stomp}, 0, 0, 1},
    {{1, r_chin3b}, 5, 2, 0x12}, {{1, r_head_on_seat}, 5, 0, 2},
    {SCRIPT(0), 0, 1, 0x201}, {SCRIPT(1), 0, 1, 0x201}, {SCRIPT(2), 0, 1, 0x201}, {SCRIPT(3), 0, 1, 0x201}, {SCRIPT(4), 0, 1, 0x201}, {SCRIPT(5), 3, 2, 2}, {SCRIPT(6), 0, 0, 1}, {SCRIPT(7), 3, 1, 0x201},
    {SCRIPT(8), 5, 1, 0x3D2}, {SCRIPT(9), 5, 0, 0x3D2}, {SCRIPT(10), 0, 1, 0x201}, {SCRIPT(11), 3, 1, 0x201}, {SCRIPT(12), 3, 1, 0x12}, {SCRIPT(13), 0, 0, 1}, {SCRIPT(14), 0, 2, 1},
    {SCRIPT(15), 0, 0, 0x12}, {SCRIPT(16), 0, 0, 0x12}, {SCRIPT(17), 0, 0, 0x12}, {SCRIPT(18), 0, 0, 0x12}, {SCRIPT(19), 0, 0, 0x12},
    {{1, r_skull}, 0, 0, 1}, {{1, r_impaled_face}, 0, 0, 1}, {SCRIPT(20), 0, 0, 1}, {SCRIPT(21), 0, 0, 1}, {SCRIPT(22), 3, 1, 0x201}, {SCRIPT(23), 5, 2, 1}, {{1, r_eye_laser}, 0, 2, 0x12},
    {{4, (ReactionEntry)0x3E}, 0, 1, 0x212},      /* the game's own 222, whose strength has no block there: a blocked one threw him into the air */
    {SCRIPT(24), 0, 0, 1}, {SCRIPT(25), 0, 0, 0x12}, {SCRIPT(26), 0, 2, 1},
    [OWN_REACTIONS + 53] = {{1, r_molochs_throw}, 0, 0, 0x11}, {{1, r_molochs_other_throw}, 0, 0, 0x11}, {{1, r_molochs_blow}, 3, 2, 1}, {{1, r_molochs_fist}, 0, 0, 0x12}, {{1, r_molochs_breath}, 0, 2, 0x11},
    {{1, r_moloch_1}, 0, 0, 1}, {{1, r_moloch_2}, 0, 0, 1}, {{1, r_moloch_3}, 0, 0, 1}, {{1, r_moloch_4}, 0, 0, 1}, {{1, r_moloch_5}, 0, 0, 1}, {{1, r_moloch_6}, 0, 0, 1}, {{1, r_moloch_7}, 0, 0, 1}
};
const ReactionXferAddress* deadly_reactions(const ReactionXferAddress* own) {
    if (reactions[0].dispatch.call_type == 0) {
        memcpy(reactions, own, OWN_REACTIONS * sizeof *own);
        for (int i = 0; i < 2; i++) { reactions[OPEN_HEAD + i] = own[HEAD + 2 * i]; reactions[OPEN_HEAD + i].dispatch = own[HEAD + 2 * i + 1].dispatch; }
    }
    return reactions;
}
/* What keeps the other reeling while a combo goes on: the converted scripts still have Deadly Alliance's own numbers there. */
int deadly_holds(int reaction) {
    static const short to[][2] = {{10, OWN_REACTIONS + 11}, {35, OWN_REACTIONS + 21}, {71, OWN_REACTIONS + 23}, {88, 92}};
    if (deadly_style(plyr_pdata)) for (int i = 0; i < 4; i++) if (to[i][0] == reaction) return to[i][1];
    return reaction;
}
/* Whoever falls on his front after a third blow falls as high as the script says there. Here the floor pulled him down at once, and a fourth blow, like the last of Sambo's combos, always went over him. 162 is dizzyfall2 */
void deadly_tumble(void) { if (his_pdata && deadly_style(his_pdata) && his_pdata->pending_reaction == 162) plyr_obj->flags.launched = 0; }
/* A blow to the head that sends him reeling ends a combo in Deception, and in Deadly Alliance, whose lessons want such combos, it goes on after it. */
int deadly_hit(int reaction) { return lessons_fight() && (reaction == HEAD || reaction == HEAD + 2) ? OPEN_HEAD + (reaction - HEAD) / 2 : reaction; }

/* Deception's list of what a blow does to its boss ends before ours begin, and each of them went through as it was: an uppercut threw Onaga into the air, again and again. So each has the place here that the list gives to the one most like it. Moloch has his own way (moloch_hit). */
int deadly_boss_hit(int reaction) {
    enum { GUT = 0x115, CHIN = 0x114, BODY = 0x116, FACE = 0x117, FEET = 0x118 };       /* the boss's own five, by where it hits him */
    static const short to[] = {
        GUT, CHIN, BODY, BODY, BODY, BODY, CHIN, FACE, FEET, FEET, FACE, GUT, GUT, GUT, GUT, FACE, BODY, BODY, CHIN, FACE,      /* impaled_gut to head_on_seat; a light blow to the face counts as one to the gut, as there */
        GUT, GUT, GUT, FEET, FEET, FEET, FEET, FACE, CHIN, CHIN, BODY, BODY, BODY, BODY, BODY, BODY, BODY, BODY, BODY, BODY,    /* SCRIPT(0) to (19) */
        BODY, FACE, BODY, BODY, BODY, BODY, BODY, BODY, BODY, BODY, BODY, FACE, FACE,       /* skull to SCRIPT(26), then the two of OPEN_HEAD */
        BODY, BODY, BODY, BODY, BODY };     /* Moloch's blows, when he meets Onaga */
    _Static_assert(sizeof to / sizeof *to == 53 + MOLOCHS_BLOWS, "one for each");
    if (reaction == 269) return FACE;       /* Onaga's own heavy blow (STAGGERS in src/onaga.c): the list leaves it as it was, for there he never meets another boss */
    return reaction >= OWN_REACTIONS && reaction < OWN_REACTIONS + 53 + MOLOCHS_BLOWS ? to[reaction - OWN_REACTIONS] : 0;
}

/* ---- flames ---- */

static float p_cloud(void) {
    MkHdr* owner = MK_HDR_LIVE((MkHdr*)apfx->tracked_object, apfx->tracked_object_instance);
    if (owner == 0) return -1;
    Cloud* c = (Cloud*)((char*)owner + apfx->effect_state);
    PfxVm* vm = &apfx->vm;
    char* at = pfx_get_field(vm, -2, 0x100); PfxColor* colour = pfx_get_field(vm, -2, 0x101);
    float *size = pfx_get_field(vm, -2, 0x102), *angle = pfx_get_field(vm, -2, 0x103), *age = pfx_get_field(vm, -2, 0x301);
    int step = vm->transforms[0].particle_field_stride, age_step = vm->particles.stride;
    for (int i = 0; i < c->count; i++) {
        Flame* f = &c->flame[i];
        *(Vec*)(at + i * step) = f->at;
        PfxColor* k = PFX_FIELD_AT(colour, i * step); k->r = f->r; k->g = f->g; k->b = f->b; k->a = f->alpha > 255 ? 255 : (unsigned char)f->alpha;
        *(float*)PFX_FIELD_AT(size, i * step) = f->size; *(float*)PFX_FIELD_AT(angle, i * step) = f->angle; *(float*)PFX_FIELD_AT(age, i * age_step) = f->age;
    }
    vm->particles.cursor = c->count;
    return 1;
}
/* A picture of `wide` with `frames` in it, each `one` wide, that lasts `ticks`. */
void flames_start(MkHdr* owner, Cloud* c, Flame* flame, int most, int slot, const char* picture, int wide, int one, int frames, float ticks, float depth) {
    struct FxPfxDefinition d = {4, 0x272, 3, {0, 0, 0}, 0, 255, 255, 255, 255, 1, most};
    MkPfx* fx = 0; RwTexture* t = load_named_tga_from_slot(slot, picture);
    c->flame = flame; c->most = most; c->count = 0; c->pfx = 0;
    if (t == 0 || create_pfx(0xA035, 0xA035, p_cloud, &fx, &d, "deadly") == 0 || fx == 0) return;
    pfx_set_texture(&fx->vm, t);
    if (frames > 1) { pfx_texture_animate(&fx->vm, wide, one & 255, one >> 8 ? one >> 8 : one, frames, ticks); fx->vm.texture_anim.mode = 0; }
    fx->depth_bias = depth; fx->tracked_object = (MkObj*)owner; fx->tracked_object_instance = owner->instance; fx->effect_state = (int)((char*)c - (char*)owner);
    c->pfx = fx; c->life = fx->hdr.instance;
}
void cloud_again(Cloud* c) { if (c->pfx) c->pfx->vm.texture_anim.mode = 1; }      /* its pictures start over, instead of staying at the last */
void cloud_flat(Cloud* c) {                         /* on the ground, not turned to the camera */
    if (c->pfx == 0) return;
    PfxVm* vm = &c->pfx->vm; vm->flag150_10 = 1; vm->geometry_axis0 = (PfxVec3){1, 0, 0}; vm->geometry_axis1 = (PfxVec3){0, 0, 1};
}
Flame* flame(Cloud* c, Vec at, float size, float life) {
    static Flame none;
    Flame* f = c->flame && c->count < c->most ? &c->flame[c->count++] : &none;
    *f = (Flame){at, {0, 0, 0}, size, 0, 255, 1, sfrand(3.14159f), 0, life, 255, 255, 255};
    return f;
}
void cloud_tick(Cloud* c) {
    for (int i = 0; i < c->count; i++) {
        Flame* f = &c->flame[i];
        f->age += game_speed; f->alpha *= 1 - (1 - f->fade) * game_speed; f->size += f->grow * game_speed;
        if (f->age >= f->life || f->alpha < 2 || f->size <= 0) { c->flame[i--] = c->flame[--c->count]; continue; }
        v3_x_v_add_v3(&f->at, &f->speed, game_speed);
    }
}
Vec around(Vec at, float by) { return (Vec){at.x + sfrand(by), at.y + sfrand(by), at.z + sfrand(by)}; }

/* ---- Shang Tsung's fireballs ---- */

void tra_done(Tra* t) { t->me->duck_reaction_active = 0; }
static void tra_bursts(Tra* t) {
    if (t->burst) return;
    t->burst = 1; t->ball.count = 0; t->life = 30;
    if (!t->twin) {
        for (int i = 0; i < 10; i++) flame(&t->fire, around(t->at, 0.25f), 0.9f + frand(0.3f), 16)->alpha = 0xAA;
        for (int i = 0; i < 20; i++) { Flame* f = flame(&t->fire, t->at, 0.1f + frand(0.1f), 32); f->alpha = 0xAA; f->speed = around((Vec){0, 0, 0}, 0.15f); }
        return;
    }
    for (int i = 0; i < t->fire.count; i++) { Flame* f = &t->fire.flame[i]; f->grow = 0.1f; f->fade = 0.93f; f->age = 0; f->life = 30; }
    if (t->bone == HAND_R) for (int i = 0; i < SPARKS; i++) {
        float size = 0.01f + frand(0.4f);
        Flame* f = flame(&t->fire, t->at, size, 60);
        f->speed = around((Vec){0, 0, 0}, size < 0.1f ? 0.1f : 0.025f); f->alpha = 192; f->fade = 0.92f; f->grow = 0.012f;
    }
}
/* Whether it touches him. It can be ducked, blocked, and turned back as those that Deception's fighters throw. */
static void tra_meets(Tra* t, MkObj* mine) {
    if (MK_HDR_LIVE(t->his_obj, t->his_life) == 0 || (t->state != FLIES && t->state != PASSED)) return;
    if (t->state == FLIES && t->me->state != 0x4206) { t->me->duck_reaction_active = 1; t->me->saved_position.x = t->at.x; t->me->saved_position.z = t->at.z; }
    int way = t->meets ? t->meets(t) : simple_3d_projectile_collision(&mine->pos.value, &t->his_obj->pos.value, &t->at, 0, t->radius, 225, 0), his = t->him->state;
    if (way == 1 && t->state == FLIES) {            /* past him */
        t->state = PASSED; tra_done(t);
        if (t->me->secondary_state == 0x101) { t->me->state = 0x4206; trial_state_collision_check(0, t->him->plyr_num); }
        t->me->secondary_state = 0;
    }
    if (way != 0 || (t->duckable && (his == 0x101 || his == 0x302 || his == 0x900)) || his == 0x1222 || t->him->state_flags.projectile_invulnerable) return;
    t->state = SPENT; tra_done(t);
    if (!t->bursts) tra_bursts(t);
    if (t->reaction == 0) return;
    trial_state_collision_check(1, t->him->plyr_num);
    reaction_xfer_him(t->reaction, t->harm * HIT, 0);
    t->blocked = t->me->collision_result == 2;
    if (t->bursts) t->bursts(t);
    if (t->me->collision_result == 2 && t->me->secondary_state == 0x101) t->me->state = 0x4206;
}
static void tra_goes(Tra* t) {
    if (t->moves) { if (t->starts) t->starts(t); return; }
    t->state = FLIES; t->base = t->at; t->turn = 0; t->life = 120;
    if (t->twin) {                                  /* the two go around and come together where he was */
        Vec way; uv_v3_to_v3(&way, &t->at, &t->there);
        float wide = 0.7f * t->far * (t->bone == HAND_R ? -1 : 1);
        t->side = (Vec){way.z * wide, 0, -way.x * wide}; t->speed = (Vec){way.x * 0.2f, 0, way.z * 0.2f};
        t->turning = 3.14159f / (t->far / 0.2f);
        flame(&t->ball, t->at, 1.15f, 1000);
    }
    noise(0x135);
}
static float p_tra(void) {
    Tra* t = (Tra*)pdata_of_proc(aproc);
    MkObj* mine = MK_HDR_LIVE(t->obj, t->obj_life);
    if (mine == 0) return -1;
    t->ticks++;
    if (t->state == WAITS) {                        /* in his hand, and gone if something stops him */
        AnimPdata* anim = MK_HDR_LIVE(t->anim, t->anim_life);
        if (anim == 0 || (t->ticks > 2 && anim->script != t->script)) { if (t->ends) t->ends(t); return -1; }
        get_bone_offset_world_pos(mine, t->bone, &t->offset, &t->at);
    } else if ((t->life -= game_speed) < 0) { tra_done(t); if (t->ends) t->ends(t); return -1; }
    else if (t->moves) ;
    else if (!t->burst) {
        v3_x_v_add_v3(&t->base, &t->speed, game_speed); t->at = t->base;
        if (t->twin) { t->turn += t->turning * game_speed; v3_x_v_add_v3(&t->at, &t->side, gxMathSin(t->turn)); }
        if (t->ball.count) t->ball.flame->at = t->at;
        if (t->twin && t->turn >= 3.14159f) { t->radius = 2; tra_bursts(t); }
    }
    if (t->moves) t->moves(t);
    else if (!t->burst && t->twin) {
        t->size += 0.055f * (0.6f - t->size) * game_speed;             /* it grows in his hand */
        flame(&t->fire, t->at, t->size > 0.5f ? 0.5f : t->size, 16);
    } else if (!t->burst) {
        Vec back = t->at; v3_x_v_add_v3(&back, &t->speed, -2);
        Flame* f = flame(&t->fire, back, t->ticks < 3 ? 0.7f : 0.4f, 16); f->alpha = 0xAA; f->grow = -0.01f;
        if (t->ticks < 3) f->at.y += t->ticks == 1 ? 0.2f : -0.3f;
        for (int i = 0; i < 3; i++) {
            Vec by = t->at; v3_x_v_add_v3(&by, &t->speed, -1.5f);
            f = flame(&t->fire, around(by, 0.08f), 0.12f + frand(0.12f), 10 + frand(6)); f->alpha = 0xAA; f->speed = around((Vec){0, 0, 0}, 0.025f);
        }
    }
    cloud_tick(&t->fire);
    tra_meets(t, mine);
    return 1;
}
Tra* tra_new(int bone, int reaction, float radius) {
    Tra* t = 0;
    MkProc* p = _create_mkproc_generic_tinystack(TRA, 0x1F, p_tra, sizeof *t, &t);
    if (p == 0 || t == 0) return 0;
    memset(&t->his_proc, 0, sizeof *t - offsetof(Tra, his_proc));
    t->his_proc = plyr_pdata->player_proc_latch.proc; t->his_proc_life = plyr_pdata->player_proc_latch.instance;
    t->him = plyr_pdata->his_plyr_pdata; t->his_obj = plyr_pdata->his_obj; t->his_life = t->his_obj->hdr.instance;
    t->me = plyr_pdata; t->obj = plyr_obj; t->obj_life = plyr_obj->hdr.instance; t->anim = plyr_anim_pdata; t->anim_life = plyr_anim_pdata->hdr.instance;
    t->bone = bone; t->reaction = reaction; t->radius = radius; t->state = WAITS; t->size = 0.1f; t->there = t->his_obj->pos.value;
    t->harm = 0.1f; t->offset = (Vec){bone == HAND_R ? -0.2f : 0.2f, -0.2f, 0};
    return t;
}
void tra_flames(Tra* t, const char* fire, int wide, int one, int frames, float ticks, const char* ball) {
    flames_start(&t->hdr, &t->fire, t->flames, SPARKS + 20, art_slot(), fire, wide, one, frames, ticks, -2000);
    if (ball) flames_start(&t->hdr, &t->ball, t->glow, 1, art_slot(), ball, 0, 0, 1, 1, -2000);
}
static Tra* fireball(int bone, int reaction, float radius) {
    Tra* t = tra_new(bone, reaction, radius);
    if (t) tra_flames(t, "DA_FIRE", 64, 16, 16, 1, "DA_GLOW");
    return t;
}
void tra_each_waiting(void (*what)(Tra*)) {
    for (MkPtr *p = active_proc_list, *next; p; p = next) {
        next = p->next;
        MkProc* proc = p->instance == p->hdr->instance ? (MkProc*)p->hdr : 0;
        if (proc && proc->pid == TRA && proc->entry == p_tra) { Tra* t = (Tra*)pdata_of_proc(proc); if (t && t->me == plyr_pdata && t->state == WAITS) what(t); }
    }
}
void tra_stops(Tra* t) { t->state = SPENT; t->life = 0; }
void tra_away(void) { tra_each_waiting(tra_stops); plyr_pdata->duck_reaction_active = 0; }
static void two_fireballs(float far, int reaction) {
    tra_away();
    for (int i = 0; i < 2; i++) {
        Tra* t = fireball(i ? HAND_L : HAND_R, i ? 0 : reaction, 0.4f);
        if (t) { t->twin = 1; t->far = far; t->script = plyr_pdata->animation_data[0]; }
    }
}
static void fireballs_close(void) { two_fireballs(3, FIREBALL); }
static void fireballs_far(void) { two_fireballs(5, FIREBALL); }
static void fireballs_go(void) { tra_each_waiting(tra_goes); }
static void forward_zap(void) {
    Tra* t = fireball(HAND_L, ZAP, 0.2f);
    if (t == 0) return;
    Vec right, left, way = {plyr_obj->field_24->at.x, 0, plyr_obj->field_24->at.z};
    get_bone_world_pos(plyr_obj, HAND_R, &right); get_bone_world_pos(plyr_obj, HAND_L, &left);
    midpoint_v3(&t->at, &right, &left); t->at.y += 0.05f;
    normalize_xz(&way); t->speed = (Vec){way.x * 0.2f, 0, way.z * 0.2f};
    tra_goes(t); flame(&t->ball, t->at, 0.8f, 1000);
}

/* ---- his soul steal ---- */

enum { SOULS = 72 };
typedef struct Soul { MkHdr hdr; MkObj *from, *to; unsigned int from_life, to_life; int ticks; Cloud cloud; Flame flames[SOULS]; float fast[SOULS]; } Soul;
static float p_soul(void) {
    static const unsigned char start[12] = {24, 7, 7, 4, 10, 15, 17, 8, 8, 5, 11, 17}, end[12] = {20, 4, 4, 1, 7, 1, 21, 5, 5, 2, 8, 2};       /* the limbs they leave from */
    Soul* s = (Soul*)pdata_of_proc(aproc);
    if (MK_HDR_LIVE(s->from, s->from_life) == 0 || MK_HDR_LIVE(s->to, s->to_life) == 0) return -1;
    Vec hand[2]; get_bone_world_pos(s->to, HAND_R, &hand[0]); get_bone_world_pos(s->to, HAND_L, &hand[1]);
    if (s->ticks++ < 6) for (int i = 0; i < 12; i++) {
        Vec a, b, at; get_bone_world_pos(s->from, start[i], &a); get_bone_world_pos(s->from, end[i], &b); interp_v3(&at, &a, &b, frand(1));
        s->fast[s->cloud.count] = 0.01f; flame(&s->cloud, at, 0.5f, 200)->angle = 0;
    }
    for (int i = 0; i < s->cloud.count; i++) {
        Flame* f = &s->cloud.flame[i]; Vec* to = &hand[i & 1]; Vec way;
        s->fast[i] = s->fast[i] + 0.006f * game_speed > 0.2f ? 0.2f : s->fast[i] + 0.006f * game_speed;
        uv_v3_to_v3(&way, &f->at, to); scale_v3(&f->speed, &way, s->fast[i]);
        if (f->size > 0.25f) f->size -= 0.005f * game_speed;
        if (s->ticks > 25) f->alpha = f->alpha > 10 ? f->alpha - 10 : 0;
        if (dist_v3_to_v3(&f->at, to) < 0.15f) f->alpha = 0;
    }
    for (int i = 0; i < s->cloud.count; i++) v3_x_v_add_v3(&s->cloud.flame[i].at, &s->cloud.flame[i].speed, game_speed);
    return s->ticks > 60 ? -1 : 1;
}
static void deadly_soul(MkObj* from) {
    Soul* s = 0; MkProc* p = _create_mkproc_generic_tinystack(0xA036, 0x1F, p_soul, sizeof *s, &s);
    if (p == 0 || s == 0) return;
    s->from = from; s->from_life = from->hdr.instance; s->to = his_obj; s->to_life = his_obj->hdr.instance; s->ticks = 0;
    PlyrPdata* mine = plyr_pdata; plyr_pdata = his_pdata;       /* the picture is his */
    flames_start(&s->hdr, &s->cloud, s->flames, SOULS, get_shared_art_section_for_plyr_pdata(plyr_pdata), "DA_SOUL", 128, 128, 1, 1, -1000);
    plyr_pdata = mine;
}
static void soul_steal(void) {
    plyr_pdata->collision_result = 0;
    for (int i = 0; i < 40; i++) {
        if (i < 10 && plyr_pdata->collision_result == 0 && collide_cylinder_vs_plyr(him(), &plyr_obj->pos.value, &plyr_obj->ang, 0.25f, 3.3f)) {
            noise(0x13C); noise(0x13D); noise(0x13E);
            trial_state_collision_check(1, him()->pdata->plyr_num);
            reaction_xfer_him(SOUL_STEAL, 0.1f * HIT, 4);
            if (plyr_pdata->collision_result != 2) { adjust_player_life(plyr_pdata->plyr_num, 0.09f); plyr_pdata->collision_result = 1; }
        }
        if (i == 10 && plyr_pdata->collision_result == 0) trial_state_collision_check(0, him()->pdata->plyr_num);
        if (i == 12) { set_my_state(0x4206); set_my_secondary_state(0); }
        ani_1_frame(); rest(1);
    }
}

/* ---- Jax's gun ---- */

WeaponDefinition* gun_place(const char* name) {
    ScriptSlot* s = plyr_pdata->cmo;
    for (unsigned int i = 1; i <= s->max_table; i++) if (!strcmp(get_name_of_table(s, i), name)) return get_data_table(s, i);
    return 0;
}
static MkObj* gun(void) { return MK_HDR_LIVE(plyr_pdata->aux_weapon_latch.obj, plyr_pdata->aux_weapon_latch.instance); }
static void gun_to(const char* place) {
    WeaponDefinition* d = gun_place(place);
    if (d && gun()) { gun()->weapon_definition = native_weapon(d); plyr_aux_weapon_grab(plyr_pdata, gun()); }
}
static void gun_start(void) { WeaponDefinition* d = gun_place("mkda_jax_gun_back_desc"); if (d) load_aux_weapon(d); }

enum { ROUNDS = 10, SHELLS = 24, RESTS = 1000 };
typedef struct Fire { MkHdr hdr; PlyrPdata* me; MkObj *gun, *obj; unsigned int gun_life, obj_life; int ticks, round_number, flipped; Cloud flash, round, shell; Flame a[1], b[ROUNDS], c[SHELLS]; } Fire;
static float p_gun_fires(void) {
    Fire* f = (Fire*)pdata_of_proc(aproc);
    if (MK_HDR_LIVE(f->gun, f->gun_life) == 0 || MK_HDR_LIVE(f->obj, f->obj_life) == 0) return -1;
    int firing = f->me->secondary_state == 0x101;
    f->ticks++; f->flash.count = 0;
    Vec offset = {-1, f->flipped ? -0.2f : 0.2f, 0.2f}, at, way; float turn = f->obj->ang.y;
    get_bone_offset_world_pos(f->gun, 0, &offset, &at); uv_from_angle_y(&way, turn);
    if (firing && f->ticks > 15) {
        Flame* k = flame(&f->flash, at, 1, 100); k->age = f->ticks % 4; k->angle = 0;
        if (f->ticks % 2 == 0) { k = flame(&f->round, at, 0.085f, 15); k->angle = 0; k->at.y += offset.y > 0 ? -0.1f : 0.1f; scale_v3(&k->speed, &way, 0.8f + frand(1)); }
        if (f->ticks % 4 == 0) {
            float a = 3.14159f - turn + sfrand(0.25f);          /* out of the gun's side */
            k = flame(&f->shell, f->gun->pos.value, 0.1f, 60); k->age = 1; k->angle = 0;
            k->speed = (Vec){gxMathCos(a) * (0.04f + frand(0.02f)), 0, gxMathSin(a) * (0.025f + frand(0.02f))};
        }
    }
    /* The shells jump lower each time, and stay where they come to rest until the round ends. */
    for (int i = 0; i < f->shell.count; i++) {
        Flame* k = &f->shell.flame[i]; float floor = g_game_info.ground_height + 0.02f;
        if (k->life == RESTS) continue;
        if (k->at.y > floor || k->speed.y > 0) k->speed.y -= 0.005f * game_speed;
        else {
            k->age += game_speed; k->speed.y = fabsf(k->speed.y * powf(0.7f, k->age));
            if (k->speed.y < 0.001f) { k->life = RESTS; k->at.y = floor; k->speed = (Vec){0, 0, 0}; continue; }
        }
        v3_x_v_add_v3(&k->at, &k->speed, game_speed);
    }
    cloud_tick(&f->round);
    return firing || f->round.count || (f->shell.count && f->round_number == g_game_info.pselect.round_number) ? 1 : -1;
}
static void gun_fires(void) {
    Fire* f = 0; MkProc* p = _create_mkproc_generic_tinystack(0xA037, 0x1F, p_gun_fires, sizeof *f, &f);
    if (p == 0 || f == 0) return;
    f->me = plyr_pdata; f->gun = gun(); f->gun_life = f->gun->hdr.instance; f->obj = plyr_obj; f->obj_life = plyr_obj->hdr.instance; f->ticks = 0; f->round_number = g_game_info.pselect.round_number;
    f->flipped = plyr_obj->flags.bit0A_6;
    flames_start(&f->hdr, &f->flash, f->a, 1, get_shared_art_section_for_plyr_pdata(plyr_pdata), "MUZZLEFLASH", 64, 32, 4, 1, -2000);
    if (f->flash.pfx && !am_i_on_the_left2(plyr_obj, his_obj)) {      /* the picture has the fire leaving to the right: turned around for the other side */
        PfxVm* vm = &f->flash.pfx->vm;
        for (int i = 0; i < 4; i++) vm->texture_anim.frames[i].u += vm->texture_anim.u_step;
        vm->texture_anim.u_step = -vm->texture_anim.u_step;
    }
    flames_start(&f->hdr, &f->round, f->b, ROUNDS, get_shared_art_section_for_plyr_pdata(plyr_pdata), "TRACER", 0, 0, 1, 1, -2000);
    flames_start(&f->hdr, &f->shell, f->c, SHELLS, get_shared_art_section_for_plyr_pdata(plyr_pdata), "BULLETSHELL", 0, 0, 1, 1, -2000);
}
static float x_gun(void) {
    trial_register_attack(plyr_pdata->plyr_num, 3, 0x33);
    set_my_secondary_state(0x100);
    plyr_pdata->duck_reaction_active = 1; plyr_pdata->saved_position = his_obj->pos.value;
    init_ground_move();
    noise(0x73);
    blend_to_ani(get_animation(400), 3, 0.1f);
    plyr_anim_pdata->step = 2;
    ani_to_frame_x(13);
    set_my_secondary_state(0x101);
    ani_to_frame_x(16);
    if (gun()) { gun_to("mkda_jax_gun_hand_desc"); gun_fires(); }
    ani_to_end();
    noise(0x67);
    blend_to_ani(get_animation(401), 0, 0.1f);
    plyr_pdata->collision_result = 0;
    for (int i = 0; i < 60; i++) {
        int beside = 0;                             /* he is next to the gun, not in front of it */
        if (i > 15 && xz_distance_between_players() < 2) { Vec to, way; uv_to_opponent(&to); uv_from_angle_y(&way, plyr_obj->ang.y); beside = to.x * way.x + to.z * way.z < 0.9f; }
        if (!beside && plyr_pdata->collision_result == 0) {
            int close = collide_cylinder_vs_plyr(him(), &plyr_obj->pos.value, &plyr_obj->ang, 0.1f, 2);
            if (close || collide_cylinder_vs_plyr(him(), &plyr_obj->pos.value, &plyr_obj->ang, 0.1f, 4.5f)) {
                trial_state_collision_check(1, him()->pdata->plyr_num);
                reaction_xfer_him(close ? SHOT_CLOSE : SHOT_FAR, (close ? 0.13f : 0.08f) * HIT, 0);
                if (plyr_pdata->collision_result == 0) plyr_pdata->collision_result = 1;
            }
        }
        ani_1_frame(); rest(1);
    }
    set_my_state(plyr_pdata->state & ~0x1000);
    plyr_pdata->duck_reaction_active = 0;
    set_my_secondary_state(0);
    if (plyr_pdata->collision_result == 0) trial_state_collision_check(0, him()->pdata->plyr_num);
    blend_to_ani(get_animation(402), 3, 0.1f);
    noise(0x65);
    ani_to_frame_x(22);
    gun_to("mkda_jax_gun_back_desc");
    return to_stance(15);
}

/* ---- his punch into the ground: a trail behind the fist, and two rings that run over the floor ---- */

enum { FIST = 0x1A, TRAIL = 32, PUNCH_TRAIL = 3005, PUNCH_RING };
typedef struct Trail { MkHdr hdr; MkObj* obj; unsigned int life; int ticks; Vec was; Cloud cloud; Flame flames[TRAIL]; } Trail;
static float p_trail(void) {
    Trail* t = (Trail*)pdata_of_proc(aproc); Vec at;
    if (MK_HDR_LIVE(t->obj, t->life) == 0) return -1;
    get_bone_world_pos(t->obj, FIST, &at);
    if (t->ticks < 35) for (int i = 0; i < 3; i++) { Vec by; interp_v3(&by, &at, &t->was, i / 3.0f); flame(&t->cloud, by, 0.8f, 10)->alpha = 100; }
    for (int i = 0; i < t->cloud.count; i++) { Flame* f = &t->cloud.flame[i]; if (f->age >= 8) f->size = 0.6f; if (f->age >= 9) f->alpha = 70; }
    t->was = at; t->ticks++;
    cloud_tick(&t->cloud);
    return t->ticks < 35 || t->cloud.count ? 1 : -1;
}
static void punch_trail(void) {
    Trail* t = 0; MkProc* p = _create_mkproc_generic_tinystack(0xA038, 0x1F, p_trail, sizeof *t, &t);
    if (p == 0 || t == 0) return;
    t->obj = plyr_obj; t->life = plyr_obj->hdr.instance; t->ticks = 0; get_bone_world_pos(plyr_obj, FIST, &t->was);
    flames_start(&t->hdr, &t->cloud, t->flames, TRAIL, get_shared_art_section_for_plyr_pdata(plyr_pdata), "DA_JAXBLASTTAIL", 0, 0, 1, 1, -2000);
}
typedef struct Ring { MkHdr hdr; MkObj *obj, *model; unsigned int life, model_life; float ticks, most; int fades, again; } Ring;
static void punch_ring(MkObj* obj, int first);
static float p_ring(void) {
    Ring* r = (Ring*)pdata_of_proc(aproc); float size = r->ticks * 0.2f;
    if (MK_HDR_LIVE(r->model, r->model_life) == 0) return -1;
    if (size > r->most || MK_HDR_LIVE(r->obj, r->life) == 0) { r->model->hdr.typed_vtbl->destroy(&r->model->hdr); return -1; }
    if (size >= 2.5f) {
        if (r->again) { r->again = 0; punch_ring(r->obj, 0); }
        int left = 255 - r->fades++ * (255 / (int)((r->most - 2.5f) / 0.2f)); RwRGBA colour = {255, 255, 255, left < 0 ? 0 : left};
        obj_set_color_for_all_materials(r->model, &colour);
    }
    r->model->scale.x = r->model->scale.z = size;
    r->ticks += game_speed;
    return 1;
}
static void punch_ring(MkObj* obj, int first) {
    Ring* r = 0; MkObj* model = load_named_model_for_player("DA_JAXBLAST", obj->hdr.instance == g_game_info.plyr0.pdata->his_obj->hdr.instance, 0x600B, 0);
    if (model == 0) return;
    MkProc* p = _create_mkproc_generic_nostack(0xA039, 0x1C, p_ring, sizeof *r, &r);
    if (p == 0 || r == 0) { model->hdr.typed_vtbl->destroy(&model->hdr); return; }
    r->obj = obj; r->life = obj->hdr.instance; r->model = model; r->model_life = model->hdr.instance; r->ticks = 6; r->most = first ? 6 : 4; r->fades = 0; r->again = first;
    get_bone_world_pos(obj, FIST, &model->pos.value); model->pos.value.y = g_game_info.ground_height + 0.01f;
    model->flags.scale_active = 1; model->scale = (Vec){1, 1, 1};
    insert_fgnd_mkobj(model); mk_insert(&model->hdr, &p->pdata_list_b);
}

/* ---- what Jax says as he fights ---- */

static void jax_says(int n) {
    if (plyr_pdata->character_id != JAX) return;
    int chance = randu0(100), line = 0, wait = 0;
    if (n == 38) { static const unsigned char any[] = {114, 118, 116, 121, 123}; line = any[randu0(5)]; }
    else if (n == 39) line = chance < 30 ? 119 : 0;
    else if (n == 40) line = chance < 40 ? 116 : chance < 75 ? 122 : 0;
    else if (n == 41) { line = chance < 50 ? 117 : chance < 80 ? 116 : 0; wait = 15; }
    else if (his_pdata->character_id == JAX) { line = chance < 40 ? 120 : chance < 70 ? 123 : 112; wait = 10; }
    if (line) noise_later(line, wait);
}

/* The computer's list of special moves has the gun too. As in Deadly Alliance, he does not take it while he holds his tonfas. */
static void computer_gun(void) { if (plyr_pdata->player_slot != 2) go(x_gun); }
/* What the scripts call by a number: up to 52 in the places that Deception left empty, then what tools/deadly_fighters.py numbers itself. */
enum { NOISES = 1000 };
int deadly_instead(int n) { return plyr_pdata->character_id >= DA_SCORPION && deadly_moves(n); }
void deadly_call(int n) {
    if (deadly_moves(n)) return;
    static const struct { int number; void (*what)(void); } calls[] = {
        {14, fireballs_close}, {15, fireballs_go}, {31, forward_zap}, {32, fireballs_far}, {47, soul_steal}, {HIS_GUN, computer_gun}, {PUNCH_TRAIL, punch_trail}};
    for (int i = 0; i < (int)(sizeof calls / sizeof *calls); i++) if (calls[i].number == n) { calls[i].what(); return; }
    if (n >= 38 && n <= 42) jax_says(n);
    else if (n == PUNCH_RING) punch_ring(plyr_obj, 1);
    else if (n >= NOISES && n < NOISES + 1410) noise(n - NOISES);
    else if (n == STARTS) { if (plyr_pdata->character_id == JAX) gun_start(); }
}

void deadly_says(int which) { heard(OF_FIGHTS + which, which == REVERSAL ? 3 : 4, 1); }
static float p_wins(void) { deadly_says(((Later*)pdata_of_proc(aproc))->sound); return -1; }
/* Deception names the winner as soon as the victim is finished, whatever else its fatalities show: each has a time for it. So have those here that go on for long afterwards */
float deadly_named_after(int fighter) {
    static const short after[][2] = {{KUNG_LAO, 595}, {NITARA, 735}, {SHANG_TSUNG, 600}, {DRAHMIN, 570}, {KANO, 590}, {CYRAX, 575}, {REPTILE, 650}, {MAVADO, 655}, {DA_BORAICHO, 560}};
    for (int i = 0; i < (int)(sizeof after / sizeof *after); i++) if (after[i][0] == fighter) return after[i][1];
    return 3600;        /* the others say themselves when it is time */
}
float deadly_shown_on(int fighter) { return g_game_info.field_200 == 4 && fighter == KUNG_LAO ? 170 : 0; }      /* he puts his hat away, takes his stance and looks up at the camera */
int deadly_wins(const PlyrPdata* who, int at_once) {
    if (!deadly_style(who)) return 0;
    for (int i = 0; i < HEARD_AS; i++) if (heard_as[i].fighter == who->character_id) {
        Later* l = 0; MkProc* p = at_once ? 0 : _create_mkproc_generic_tinystack(0xA05F, 0x27, p_wins, sizeof *l, &l);     /* half a second after the words, as there; not after a fatality, where more is said */
        if (p && l) { l->sound = heard_as[i].wins; p->sleep_ticks = 30 * inverse_game_speed; } else deadly_says(heard_as[i].wins);
    }
    return 1;
}

/* ---- the pose of the winner: each style has its own, with a camera, the sounds of feet and hands at some of its pictures, and how fast it goes on ---- */

extern float p_animate(void);
extern void* get_animation(int animation_id);
enum { POSE = 30, POSE_LOOP = 31, FLIPPED = 8, POSED = 0x4253 };        /* a style's animations; the last is the state of who has posed */
static struct { VictoryCameraConfig camera; float speed; short steps[5]; } poses[] = {
    {{0.87f, 1.34f, 1.55f, -0.1f, 0.6f, 90, 1.5f}, 1}, {{0.8f, 1.1f, 1.1f, -0.2f, 0.45f, 60, 2}, 1}, {{0.92f, 1.14f, 1.65f, -0.1f, 0.6f, 30, 1}, 1}, {{1.1f, 1.5f, 1.3f, -0.1f, 0.1f, 60, 1.4f}, 1},
    {{0.95f, 0.9f, 1.65f, -0.1f, 0.55f, 60, 1.5f}, 1}, {{0.82f, 1.5f, 0.5f, -0.1f, -0.1f, 30, 1}, 1, {34, 82}}, {{0.7f, 1.5f, 1.7f, -0.1f, 0.75f, 45, 1.8f}, 1}, {{1.5f, 1.26f, 1.2f, -0.4f, 0.45f, 50, 1.7f}, 1},
    {{1.75f, 1.65f, 1.5f, -0.25f, 0.4f, 45, 2}, 0.5f, {36, 67}}, {{2, 1.61f, 1.55f, -0.1f, 0.65f, 30, 1.3f}, 0.5f, {30, 85}}, {{2.6f, 1.7f, 1.8f, -0.2f, 0.45f, 30, 1.8f}, 0.5f, {64, 80, 97}},
    {{0.7f, 1.6f, 1, -0.1f, 0.2f, 45, 2}, 0.5f}, {{2.5f, 1.75f, 1.25f, -0.1f, 0.25f, 45, 2}, 0.5f, {26, 54, 68, 113}}};
enum { ESCRIMA_POSE = 7, KICKS_CAMERA = 4, LOUDER = 10 };
/* by a style's number: which of them is its own */
static const unsigned char pose_of[64] = {[33] = 11, [15] = 6, [20] = 8, [0] = 9, [10] = 2, [44] = 6, [9] = 4, [3] = 9, [21] = 3, [30] = 8, [26] = 7, [54] = 6, [48] = 8, [63] = 12, [22] = 3, [34] = 5, [29] = 10, [52] = 5,
    [7] = 10, [24] = 9, [50] = 4, [53] = 9, [28] = 4, [38] = 10, [27] = 2, [35] = 12, [1] = 12, [14] = 8, [56] = 11, [39] = 9, [59] = 4, [55] = 1, [62] = 4, [60] = 2, [4] = 4, [46] = 1, [31] = 2, [8] = 12, [6] = 7, [17] = 1,
    [36] = 1, [25] = 4, [32] = 5, [57] = 5, [41] = 6, [58] = 11, [18] = 1, [2] = 7, [40] = 2, [19] = 9, [13] = 3, [11] = 7, [37] = 8, [16] = 6, [42] = 10, [43] = 7};
float deadly_victory(void) {
    int style = plyr_pdata->fighter_definition->fighter_id - 0x100, n = pose_of[style & 63], flip = get_victory_flip_flags(), who = plyr_pdata->character_id;
    blend_to_ani(get_animation(POSE), flip | 3, 0.1f);
    set_ani_speed(1);
    ani_to_frame_x(10);
    do_victory_camera(&poses[n].camera);
    for (int i = 0; i < 5 && poses[n].steps[i]; i++) { ani_to_frame_x(poses[n].steps[i]); random_hit(n == LOUDER ? 8 : 7); }
    if (n == KICKS_CAMERA) {                        /* he kicks at the one who looks on */
        int says = who == JAX ? 1 : who == SONYA || who == DRAHMIN || who == HSU_HAO ? 2 : who == KANO ? 4 : who == DA_SCORPION ? 50 : -1, voice = voice_of(who);
        ani_to_frame_x(120); random_hit(8); random_voice(1);
        ani_to_frame_x(146); rest(2); kick_the_camera(); snd_req(3476);
        ani_to_frame_x(who == JAX ? 230 : 236);
        if (says >= 0 && voice >= 0) heard(voice + says, 4, 0.9f);
    }
    if (n == ESCRIMA_POSE) { ani_to_frame_x(210); if (who == DA_LIMEI) heard(voice_of(who) + 3, 4, 0.9f); random_voice(their_shout(17)); }
    ani_to_blend_frame(10);
    blend_to_ani(get_animation(POSE_LOOP), flip, 0.1f);
    set_ani_speed(poses[n].speed);
    xfer_proc(plyr_anim_proc, p_animate);
    rest(20);
    set_my_state(POSED);
    for (;;) rest(60);
}
/* The word REVERSAL slides in from the edge on the side of whoever turned the blow around, waits and leaves the same way. */
typedef struct Word { MkHdr hdr; ScreenObj* text; unsigned int life; int tick, right; } Word;
static float p_reversal(void) {
    Word* w = (Word*)pdata_of_proc(aproc); ScreenObj* s = MK_LIVE(w->text, w->life); int t = w->tick++, by;
    if (s == 0) return -1;
    if (t < 3) by = 30; else if (t < 11) by = 30 - 4 * (t - 3); else if (t < 41) by = 0; else if (t < 49) by = -4 * (t - 41); else if (t < 52) by = -30;
    else { vdestroy_screen_obj(s); return -1; }
    s->x += w->right ? -by : by;
    return 1;
}
static void show_word(const char* name) {
    Word* w = 0; RwTexture* t = load_named_tga_from_slot(get_shared_art_section_for_plyr_pdata(plyr_pdata), (char*)name);
    if (t == 0 || _create_mkproc_generic_tinystack(0x2048, 0x1B, p_reversal, sizeof *w, &w) == 0 || w == 0) return;
    w->tick = 0; w->right = plyr_pdata->plyr_num != 0;
    w->text = load_2d_pfxobj_with_texture(0x2063, t, 0, 0);
    if (w->text) { w->life = w->text->instance; w->text->x = w->right ? screen_width : -174; w->text->y = 300; }
}
/* Charging up: in Deadly Alliance each of the nine who can has a strength and a time of their own, a sound and the word POWER UP. */
void deadly_powers_up(void) {
    static const struct { int who, ticks; float boost; } charge[] = {{KUNG_LAO, 180, 2.4f}, {DA_KENSHI, 360, 1.5f}, {SONYA, 360, 1.3f}, {FROST, 360, 1.6f}, {QUAN_CHI, 300, 1.5f}, {NITARA, 300, 2.4f}, {DRAHMIN, 180, 2.9f}, {DA_SUBZERO, 300, 1.4f}, {KANO, 180, 2.6f}};
    if (!deadly_style(plyr_pdata)) return;
    for (unsigned int i = 0; i < sizeof charge / sizeof *charge; i++) if (charge[i].who == plyr_pdata->character_id) {
        plyr_pdata->damage_boost = charge[i].boost;
        plyr_pdata->damage_boost_until = game_tick_ctr + (int)(charge[i].ticks * inverse_game_speed + 0.5f);
        plyr_pdata->charge_up_disabled_until = game_tick_ctr + (int)((charge[i].ticks + 600) * inverse_game_speed + 0.5f);
    }
    show_word("DA_POWERUP"); noise(457);
}
int deadly_powerless(void) { if (!deadly_style(plyr_pdata)) return 0; noise(435); return 1; }       /* not yet again */
void deadly_caught(void) { if (deadly_style(plyr_pdata)) { show_word("DA_REVERSAL"); deadly_says(REVERSAL); } }
