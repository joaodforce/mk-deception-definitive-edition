/* Moloch (tools/deadly_moloch.py): part of deadly_moves.c. Deception's code for its own boss walks, blocks and decides for him, as it grew out of
   his; here is what he alone does, by the numbers in Deadly Alliance's program. */
#include "bosses.h"
#include "runtime/cam.h"
extern void native_boss_camera(int ticks, float distance, float height);
extern void plyr_bleed_large_ext(PlyrPdata* pdata, int bone, PlyrPdata* owner);
extern void* get_animation(int animation_id);
extern float drone_start(void);
extern int g_big_boss_intro_tap_out_f, winner, f_fatality_finished;

/* His animations by their places in the style, and one that all fighters fly with but only he makes them. */
enum { M_VICTORY = 30, M_BREATH = 36, M_TAUNT_4 = 41, M_TAUNT_5, M_FLOAT = 58, M_FLOATS, M_DEATH_1 = 75, M_DEATH_2, HEAD_BONE = 16, BALL_BONE = 0x24 };
enum { SAYS_ROAR = 353, SAYS_INTRO = 351, MOLOCH_FIRST = OWN_REACTIONS + 53 + MOLOCHS_BLOWS, BREATH_HITS = OWN_REACTIONS + 53 + 4, ON_HIS_BACK = OWN_REACTIONS + 28 };

void moloch_rattles(void) {                         /* his chains, never twice the same */
    static int last; int n = randu0(5);
    if (n == last) n = (n + 1) % 5;
    last = n; noise(346 + n);
}
int moloch_steps(void) {
    if (plyr_pdata->character_id != MOLOCH) return 0;
    AnimScript* now = plyr_anim_pdata->script;
    noise(now == get_animation(2) || now == get_animation(6) ? 1393 : 1389);
    return 1;
}
void moloch_walks(float one, float other) {
    float now = plyr_anim_pdata->frame, before = now - plyr_anim_pdata->step * game_speed;
    if (plyr_pdata->character_id == MOLOCH && ((before < one && now >= one) || (before < other && now >= other))) moloch_steps();
}

float moloch_room(float distance) {
    const float least = 3.4f;                       /* 2.6 for the others, and in the original for him too */
    const PlyrPdata *one = g_game_info.plyr0.pdata, *two = g_game_info.plyr1.pdata;
    return distance < least && ((one && one->character_id == MOLOCH) || (two && two->character_id == MOLOCH)) ? least : distance;
}

int moloch_leaps_back(void) {                       /* the leap forward, backwards: lower than the others' somersault, quicker down, and as far */
    if (plyr_pdata->character_id != MOLOCH) return 0;
    Vec to; uv_to_opponent(&to);
    transition_to_anim_script(plyr_anim_pdata, shared_ani[SHARED_ANI_JUMP_TOWARDS], 3, 0.1f);
    plyr_anim_pdata->frame = 11; anim_set_hiframe(plyr_anim_pdata, 29); plyr_anim_pdata->obj_movement_weight = 0;        /* after that he would turn round, as whoever jumps over somebody does */
    setup_to_match_land_frame(0.1f, -0.0055f, 18); plyr_anim_pdata->step = 18 / 33.0f;
    plyr_obj->pos_vel.x = -0.05f * to.x; plyr_obj->pos_vel.z = -0.05f * to.z;
    return 1;
}

/* ---- dust, stones, the cracked ground, what he breathes in, and the glow of his eyes ---- */

enum { POUND, STONES, CRACK, BALL, BREATH, SHINES, AIR = 450 };
typedef struct Air { MkHdr hdr; MkObj* obj; unsigned int life; int kind, first; float left, holds; Vec at; float r, g, b, a, asked; int dark; Cloud cloud; Flame flames[AIR]; } Air;
enum { EYES = 0xA070 };
static float p_air(void) {
    Air* s = (Air*)pdata_of_proc(aproc); MkObj* obj = MK_HDR_LIVE(s->obj, s->life); Cloud* c = &s->cloud; const float floor = g_game_info.ground_height; Vec at;
    if (obj == 0) return -1;
    if (s->kind == SHINES) {                        /* two in the eyes at each tick, that go out at once */
        cloud_fades(c, 40, 40);
        for (int i = 0; i < c->count; i++) c->flame[i].size -= along(0.02f);
        if (s->asked > 0) { s->asked -= game_speed; if (s->dark) s->r = s->g = s->b = s->a = 0; }
        else { float up = along(2); s->r = fminf(255, s->r + up); s->g = fminf(255, s->g + up); s->b = fminf(255, s->b + up); s->a = fminf(255, s->a + up); }
        if (s->a > 40 && obj->flags.hidden == 0) {
            RwMatrix head = bone_frame(obj, HEAD_BONE);
            for (int side = -1; side < 2; side += 2) { Vec off = turned(&head, 0.057f * side, 0, 0.22f); Flame* f = flame(c, plus(*(Vec*)&head.pos, off), 0.12f, 100); f->r = s->r; f->g = s->g; f->b = s->b; f->alpha = s->a; f->angle = 0; }
        }
        cloud_tick(c); return 1;
    }
    if (s->left > 0) {
        s->left -= game_speed;
        if (s->kind == BREATH) {
            get_bone_world_pos(obj, HEAD_BONE, &at);
            for (int i = 0; i < 15; i++) {
                Vec from = {s->at.x, floor + 0.01f + frand(3), s->at.z}, way = {at.x - from.x, at.y - from.y, at.z - from.z};
                normalize_v3(&way); Flame* f = flame(c, from, 1, 200); scale_v3(&f->speed, &way, 0.3f); f->alpha = 3; f->r = f->g = f->b = 200;
            }
        } else if (s->kind == CRACK) {
            if (s->first) { s->first = 0; get_bone_world_pos(obj, BALL_BONE, &at); at.y = floor + 0.01f; Flame* f = flame(c, at, 2.5f, 10000); int near_middle = at.x * at.x + at.z * at.z < 25; f->r = near_middle ? 0 : 89; f->g = near_middle ? 0 : 74; f->b = near_middle ? 0 : 63; }
        } else {
            get_bone_world_pos(obj, BALL_BONE, &at); if (s->kind != BALL) at.y = floor;
            for (int i = 0; i < (s->kind == BALL ? 3 : 8); i++) {
                Vec by = {sfrand(s->kind == BALL ? 0.05f : 0.7f), s->kind == BALL ? 0 : 0.01f, sfrand(s->kind == BALL ? 0.05f : 0.7f)};
                Flame* f = flame(c, plus(at, by), 0.5f, 1000); if (by.x == 0 && by.z == 0) by.x = 1;
                normalize_v3(&by); scale_v3(&f->speed, &by, s->kind == STONES ? 0.08f : 0.05f);
                if (s->kind == STONES) { f->speed.y = frand(0.1f); f->size = 0.1f + frand(0.1f); f->r = f->g = 120; f->b = 100; f->age = 0; } else { f->speed.y = frand(0.005f); f->r = f->g = f->b = 200; }
            }
        }
    }
    if (s->kind == BREATH) {
        get_bone_world_pos(obj, HEAD_BONE, &at);
        for (int i = 0; i < c->count; i++) {
            Flame* f = &c->flame[i];
            if (dist_v3_to_v3(&f->at, &at) < 0.5f) { c->flame[i--] = c->flame[--c->count]; continue; }
            if (f->alpha < 240) f->alpha += along(15);
            if (f->size > 0.2f && (f->size -= along(0.05f)) < 0.2f) f->size = 0.2f;
        }
    } else {
        for (int i = 0; i < c->count; i++) {
            Flame* f = &c->flame[i];
            if (s->kind == POUND && f->size < 0.8f) f->size += along(0.1f);
            if (s->kind == BALL) { float keeps = powf(0.9f, game_speed); f->speed.x *= keeps; f->speed.z *= keeps; }
            if (s->kind != STONES) continue;
            f->speed.y -= along(0.005f);
            if (f->at.y < floor + 0.03f && over_floor(&f->at)) { f->at.y = floor + 0.03f; f->speed = f->falls < 2 ? (Vec){f->speed.x * 0.4f, fabsf(f->speed.y) * 0.6f, f->speed.z * 0.4f} : (Vec){0, 0, 0}; if (f->falls < 2) f->falls++; }
        }
        if (s->holds > 0) s->holds -= game_speed; else cloud_fades(c, s->kind == STONES ? 2 : 5, 15);
    }
    cloud_tick(c);
    return s->left > 0 || c->count ? 1 : -1;
}
static void air(MkObj* obj, int kind, float ticks, float holds) {
    static const struct { const char* picture; int wide, one, frames; float ticks; } how[] = {{"DA_SMOKE", 64, 16, 16, 4}, {"DA_13", 128, 32, 16, 4}, {"DA_14", 0, 0, 1, 1}, {"DA_SMOKE", 64, 16, 16, 4}, {"DA_SMOKE", 64, 16, 16, 2}, {"DA_12", 0, 0, 1, 1}};
    Air* s = 0; Vec way = facing(plyr_obj, 5);
    if (_create_mkproc_generic_nostack(kind == SHINES ? EYES + plyr_pdata->plyr_num : 0xA072, 0x1F, p_air, sizeof *s, &s) == 0 || s == 0) return;
    s->obj = obj; s->life = obj->hdr.instance; s->kind = kind; s->first = 1; s->left = ticks; s->holds = holds; s->asked = 0; s->dark = 0; s->r = s->g = s->b = s->a = 255;
    s->at = plus(obj->pos.value, way);
    flames_start(&s->hdr, &s->cloud, s->flames, AIR, art_slot(), how[kind].picture, how[kind].wide, how[kind].one, how[kind].frames, how[kind].ticks, kind == CRACK ? 50 : -1000);
    if (kind == CRACK) cloud_flat(&s->cloud);
    if (kind == STONES) cloud_again(&s->cloud);
}
static void eyes(int red, float ticks) {            /* red, or for good without any light */
    MkProc* p = find_mkproc_pid(EYES + plyr_pdata->plyr_num); Air* s = p ? (Air*)pdata_of_proc(p) : 0;
    if (s == 0) return;
    s->r = s->a = red ? 255 : 0; s->g = s->b = 0; s->asked = ticks; s->dark = !red;
}

/* ---- his moves ---- */

static void pounds(void) { air(plyr_obj, POUND, 6, 30); air(plyr_obj, STONES, 5, 60); air(plyr_obj, CRACK, 2, 300); }
static void lands(void) { Vec at = plyr_obj->pos.value; dust(at, "DA_SMOKE", 12, 6, 0.12f, 0, 0.4f, 1); }
void moloch_leap_ends(void) {                       /* his legs are stretched when he comes down: his feet are there before his hips are as low as they were */
    if (plyr_pdata->character_id != MOLOCH) return;
    while (plyr_obj->flags.moving && plyr_obj->gravity != 0 && (plyr_obj->pos_vel.y > 0 || plyr_obj->pos.value.y > plyr_obj->ground_colls_y + 1.3f)) rest(1);
    plyr_obj->flags.moving = 0;
}
int moloch_landed(void) {                           /* he cannot duck, so he does not rise from it either: straight into his stance */
    if (plyr_pdata->character_id != MOLOCH) return 0;
    lands(); blend_to_stance(0.15f);
    return 1;
}
static int before_him(float far) { return collide_cylinder_vs_plyr(him(), &plyr_obj->pos.value, &plyr_obj->ang, 0.5f, far) != 0; }
static float bad_breath(void) {                     /* he breathes in, and pulls the other towards him */
    plyr_pdata->block_requirement = 0;
    set_my_secondary_state(0x10D);
    eyes(1, 90); noise(344);
    blend_to_ani(get_animation(M_BREATH), 3, 0.1f);
    ani_to_frame_x(20);
    air(plyr_obj, BREATH, 30, 0);
    set_ani_speed(1.25f);
    for (int i = 0; i < 4; i++) {
        if (before_him(7) && !before_him(2.5f)) { reaction_xfer_him(BREATH_HITS, 0, 4); noise(424); break; }
        rest(1); ani_1_frame();
    }
    ani_to_end();
    set_my_state(0);
    blend_to_stance(0.1f);
    return go(j_exit);
}
static int calls_own(const char* name) { int n = get_script_function_by_name(plyr_pdata->cmo, (char*)name); if (n) { active_cmdscript->unk28 = n; go(r_call_player_char_script_function); } return n; }
static int moloch_moves(int n) {
    switch (n) {
    case STARTS: if (find_mkproc_pid(EYES + plyr_pdata->plyr_num) == 0) air(plyr_obj, SHINES, 0, 0); return 1;
    case 5100: moloch_rattles(); return 1;
    case 5101: eyes(1, 75); return 1;
    case 5102: his_obj->pos_vel = (Vec){0, 0, 0}; return 1;
    case 5175:                                      /* the computer always goes on into the next blow; whoever plays him does it with another press */
        active_cmdscript->registers[0].i = plyr_pdata->drone_request != 0 || was_button_pressed(4) || was_button_pressed(5) || was_button_pressed(6) || was_button_pressed(7); return 1;
    case 5180: go(bad_breath); return 1;
    case 5181: calls_own("z_moloch_4"); return 1;
    case 200 + 22: pounds(); return 1;
    case 200 + 23: case 200 + 28: air(plyr_obj, BALL, n == 200 + 23 ? 35 : 10, 20); return 1;
    case 200 + 25: plyr_bleed_large_ext(his_pdata, HEAD_BONE, his_pdata); return 1;
    case 200 + 26: case 200 + 27: lands(); return 1;
    case 200 + 29: smoke_on(plyr_obj, 0x0C, (Puffs){"DA_SMOKE", 16, 4, 0.4f, 5, 0.005f, 40}); return 1;
    }
    return 0;
}

/* ---- what his blows do ---- */

static float from_him(const char* name) {           /* a script of his, for the one he hits */
    PlyrPdata* he = plyr_pdata->his_plyr_pdata;
    cmdscript_reset_stack();
    cmdscript_setup_execution(he->cmo, get_script_function_by_name(he->cmo, (char*)name));
    call_player_script_function(he->cmo);
    return 0;
}
float r_molochs_throw(void) { return from_him("r_thrown_moloch"); }
float r_molochs_other_throw(void) { return from_him("r_thrown2_moloch"); }
float r_molochs_fist(void) { return from_him("r_moloch_faceonfront"); }
float r_molochs_blow(void) {
    face_opponent_now();
    wall_eligible_on();
    got_hit_fx(2, 4, 1, 10, 0, 0.025f, 0);
    random_hit(12); random_hit(0);
    plyr_obj->flags.launched = 1;
    update_bone_hierarchy(as_mkhdr(&plyr_obj->hdr));
    ground_me(as_mkhdr(&plyr_obj->hdr));
    force_away(0.1f, 9, 0.9f, 8);
    glitch_to_ani(shared_ani[1], 3);
    set_ani_weight(1); set_ani_speed(0.7f);
    set_anim_hiframe(47);
    ani_to_blend_frame(15);
    blend_to_stance(0.1f);
    return go(j_exit);
}
static float falls_at_him(void) {                   /* the fall that his rising ball gives. It is number 48 there; Deception's 48 only jolts the head */
    active_cmdscript->unk28 = (int)deadly_reactions(0)[ON_HIS_BACK].dispatch.entry; return go(r_call_script_function);
}
static int reached(float* was) {
    float far = xz_distance_between_players();
    if (far >= 0.4225f && far <= *was + 0.01f) { *was = far; return 0; }
    myvel_his_angle_y(0, 0, 0); return 1;
}
float r_molochs_breath(void) {
    float harm = 0.12f * HIT, was;
    if (his_pdata->damage_boost_until > (unsigned int)game_tick_ctr) harm *= his_pdata->damage_boost;
    if (plyr_pdata == g_game_info.plyr0.pdata) adjust_p1_life(-harm * 0.8f); else adjust_p2_life(-harm * 0.8f);
    plyr_pdata->combo_damage += harm * 0.8f;
    rotate_towards_him(0.2f);
    glitch_to_ani(his_pdata->fighter_definition->animation_data[M_FLOAT], 3);
    init_air_move();
    random_voice(their_shout(15));
    myvel_his_angle_y(0, -0.24f, -0.24f);
    was = xz_distance_between_players();
    while (plyr_anim_pdata->frame < 21) { if (reached(&was)) return go(falls_at_him); ani_1_frame(); rest(1); }
    for (int i = 0; i < 3; i++) {
        glitch_to_ani(his_pdata->fighter_definition->animation_data[M_FLOATS], 3);
        while (plyr_anim_pdata->frame < 39) { if (reached(&was)) return go(falls_at_him); ani_1_frame(); rest(1); }
    }
    myvel_his_angle_y(0, 0, 0);
    back_rollup_check(); ani_to_end(); init_ground_move();
    return go(j_exit);
}

/* ---- what blows do to him ---- */

#define REELS(n, name) float r_moloch_##n(void) { return calls_own(name) ? 0 : go(j_exit); }
REELS(1, "r_moloch_1_2") REELS(2, "r_moloch_1_3") REELS(3, "r_moloch_1_4") REELS(4, "r_moloch_2_1") REELS(5, "r_moloch_2_2") REELS(6, "r_moloch_3_1") REELS(7, "r_moloch_trip")
/* Deadly Alliance has a list for its 192 reactions, two thirds of them the first. Deception sorts its own into six kinds for its boss, which go by the same parts of the body. */
int moloch_hit(int reaction, int bosses) {
    if (reaction >= MOLOCH_FIRST) return reaction;
    if (reaction == 269) return MOLOCH_FIRST + 5;       /* Onaga's heavy blow */
    if (bosses == reaction && reaction < 0x139) return reaction;       /* the few that stay as they are */
    switch (bosses) {
    case 0x116: return MOLOCH_FIRST + 3;
    case 0x117: return MOLOCH_FIRST + 5;
    case 0x118: case 0x12E: return MOLOCH_FIRST + 6;
    }
    return MOLOCH_FIRST;
}

/* ---- how his fights begin and end ---- */

static int skipped(void) {
    if (!check_switch(his_pdata->controller_port, 6)) return 0;
    g_big_boss_intro_tap_out_f = 1; return 1;
}
static int plays_until(float frame) { while (plyr_anim_pdata->frame < frame) { if (skipped()) return 0; ani_1_frame(); rest(1); } return 1; }
float moloch_intro(void) {
    init_3d_move_no_aniproc();
    set_my_state(0x420A);
    hide_player(his_pdata, 1);
    native_boss_camera(280, 2.35f, 0.6f);
    set_ani_speed(0.8f);
    blend_to_ani(get_animation(M_TAUNT_5), 3, 0.1f);
    set_ani_speed(0.8f);
    noise(SAYS_ROAR);
    if (plays_until(plyr_anim_pdata->high_frame)) {
        blend_to_ani(get_animation(M_TAUNT_4), 3, 0.1f);
        set_ani_speed(0.8f); noise(SAYS_INTRO);
        plays_until(plyr_anim_pdata->high_frame - 20);
    }
    blend_to_stance(0.05f);
    set_my_state(0);
    show_player(his_pdata);
    if (g_big_boss_intro_tap_out_f) native_boss_camera(5, 0, 0);
    return go(j_exit);
}
/* After a round that is not the last he roars at having lost it, or waits for the other to get up. */
float moloch_round_over(void) {
    int lost = !do_i_have_life_left();
    init_ground_move_no_aniproc();
    if (lost) {
        noise(SAYS_ROAR); set_my_state(0x420A);
        blend_to_ani(get_animation(M_TAUNT_5), 3, 0.1f); set_ani_speed(0.95f);
        ani_to_end();
        init_ground_move(); back_to_normal();
    }
    blend_to_stance(0.1f);
    while (!do_i_have_life_left() || !does_he_have_life_left() || g_game_info.flag_bits.lens_flare_enabled == 0) ani_loop_more_frames(1);
    plyr_obj->flags.tightrope_restricted = 1;
    plyr_obj->flags.bit0B_6 = 0;
    return go(plyr_pdata->drone_request ? drone_start : j_exit);
}
/* The last one kills him, in one of two ways. */
void moloch_dies(void) {
    static const unsigned char bones[] = {16, 9, 15, 17, 24, 25, 1, 2, 4, 5}; int second = randu0(2);
    fighters_tune(1236);
    init_ground_move_no_aniproc();
    for (int i = 0; i < (int)sizeof bones; i++) plyr_bleed_large_ext(plyr_pdata, bones[i], plyr_pdata);
    set_my_state(0x420F);
    hide_player(his_pdata, 1);
    native_boss_camera((second ? 235 : 285) + 250, 2.35f, 0.55f);
    set_ani_speed(1);
    blend_to_ani(get_animation(second ? M_DEATH_2 : M_DEATH_1), 3, 0.1f);
    if (!second) {
        noise(359);
        ani_to_frame_x(130); eyes(0, 100000);
        ani_to_frame_x(170); noise(355);
        ani_to_frame_x(270); init_air_move(); noise(354);
        ani_to_frame_x(318); got_hit_fx(4, 9, 1, 1, 1, 0, 0);
        ani_to_frame_x(325); noise(345); lands();
        ani_to_frame_x(393); got_hit_fx(4, 8, 0, 0, 0, 0, 0);
        ani_to_frame_x(400); air(plyr_obj, BALL, 10, 20);
    } else {
        noise(1006);
        ani_to_frame_x(108); eyes(0, 100000);
        ani_to_frame_x(238); init_air_move(); noise(355);
        ani_to_frame_x(252); got_hit_fx(4, 9, 1, 1, 1, 0, 0);
        ani_to_frame_x(274); noise(345); air(plyr_obj, BALL, 10, 20);
        ani_to_frame_x(297); lands();
        ani_to_frame_x(320); got_hit_fx(4, 8, 0, 0, 0, 0, 0); lands();
    }
    ani_to_end();
    rest(20);
    show_player(his_pdata);
    f_fatality_finished = 1;
    for (;;) rest(60);
}
/* The camera looks up at the winner, and then rises over him. */
static float p_moloch_wins(void) {
    MkObj *camera = MK_HDR_LIVE(camera_item.obj, camera_item.instance), *he = winner == 1 ? g_game_info.plyr0.mirror_a : g_game_info.plyr1.mirror_a;
    if (camera == 0 || he == 0) return go(p_camera_proc);
    end_round_cam_done = 0;
    float angle = he->ang.y - 1.48353f, x = gxMathSin(angle), z = gxMathCos(angle);
    for (int i = 0; i < 260; i++) {
        float up = i < 170 ? 0 : sqrtf((i - 170) / 90.0f), far = 3.65f - 0.25f * up; Vec at = he->pos.value;
        camera->pos.value = (Vec){at.x + x * far, at.y - 0.3f + 5.5f * up, at.z + z * far};
        at.y += 0.3f - 0.5f * up;
        look_at_target(&at); rest(1);
    }
    end_round_cam_done = 1;
    for (;;) rest(60);
}
float moloch_wins(void) {
    set_ani_speed(1);
    fighters_tune(1235);
    blend_to_ani(get_animation(M_VICTORY), 3, 0.1f);
    ani_to_frame_x(10); noise(360);
    xfer_camera(p_moloch_wins, 0);
    ani_to_frame_x(100); init_air_move();
    ani_to_frame_x(170); init_ground_move();
    ani_to_frame_x(180); noise(358);
    ani_to_frame_x(278);
    ani_to_blend_frame(10);
    blend_to_stance(0.1f);
    set_my_state(0x4253);
    for (;;) ani_loop_more_frames(1);
}

/* How much of a blow he takes while a person plays him: as much as anybody else. The game counts a boss as holding a weapon, and whoever does loses 1.15 times as much, which is
   taken off again here. The boss takes 0.9 at every difficulty, before those 1.15. */
float moloch_takes(void) {
    static float much;
    if (much == 0) { const char* set = getenv("MKD_TAKES"); much = set ? (float)atof(set) : 1 / 1.15f; }
    return much;
}
