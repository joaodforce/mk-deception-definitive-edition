/* The rest of src/deadly_moves.c: Drahmin and Kano. */

/* ---- Drahmin: the flies around him, those he throws, and his blow into the ground ---- */

enum { SWARM = 40 };
typedef struct Swarm { MkHdr hdr; MkObj* obj; unsigned int life; int side, left; Vec at; float far[SWARM], turn[SWARM], step[SWARM]; Cloud cloud; Flame flames[SWARM]; } Swarm;
static unsigned int buzz[2];                        /* which sound it is does not belong to the game's own data: the same tick may be played again */
static float p_swarm(void) {
    Swarm* s = (Swarm*)pdata_of_proc(aproc); Vec to;
    if (MK_HDR_LIVE(s->obj, s->life) == 0) return -1;
    get_bone_world_pos(s->obj, 9, &to);
    if (s->left == 0) { s->left = 1; s->at = to; }
    if (s->side && g_game_info.plyr0.pdata && g_game_info.plyr0.pdata->character_id == DRAHMIN);        /* two of them: one sound for both, or it is twice as loud */
    else if (getenv("MKD_NO_FLIES"));        /* tests that go on for hours */
    else if (buzz[s->side] == 0 || !mslSoundIsValid(buzz[s->side])) buzz[s->side] = heard(OF_FIGHTS + 277, 3, 1);
    Vec way = {to.x - s->at.x, 0, to.z - s->at.z}; float far = sqrtf(way.x * way.x + way.z * way.z), fast = far > 0.03f ? 0.03f : far;      /* they follow him slowly, and spread while he moves */
    if (far > 0) { s->at.x += way.x / far * along(fast); s->at.z += way.z / far * along(fast); }
    for (int i = 0; i < SWARM; i++) {
        Flame* f = &s->cloud.flame[i];
        s->far[i] += (game_speed < 1 ? game_speed : 1) * (sfrand(0.05f) - frand(0.003f) + frand(0.025f * far));
        if (s->far[i] > 0.8f + 0.025f * far) s->far[i] = 0.8f + 0.025f * far;
        if (s->far[i] < 0.3f) s->far[i] = 0.3f;
        s->turn[i] += along(s->step[i]);
        f->at.x = s->at.x + s->far[i] * gxMathCos(s->turn[i]); f->at.z = s->at.z + s->far[i] * gxMathSin(s->turn[i]);
        f->age += game_speed; f->alpha = s->obj->flags.hidden ? 0 : 255;
    }
    return 1;
}
static void swarm(void) {
    Swarm* s = 0;
    if (_create_mkproc_generic_nostack(0xA04A, 0x1F, p_swarm, sizeof *s, &s) == 0 || s == 0) return;
    s->obj = plyr_obj; s->life = plyr_obj->hdr.instance; s->side = plyr_pdata->plyr_num != 0; s->left = 0;
    flames_start(&s->hdr, &s->cloud, s->flames, SWARM, art_slot(), "DA_13", 16, 8, 4, 3, -1000); cloud_again(&s->cloud);
    for (int i = 0; i < SWARM; i++) {
        s->far[i] = 0.4f + frand(0.5f); s->turn[i] = frand(6.2831853f); s->step[i] = (5 + randu0(15)) * 6.2831853f / 1024 * (s->turn[i] > 3.14159f ? 1 : -1);
        Vec at = {0, g_game_info.ground_height + 1.25f + sfrand(0.5f), 0}; Flame* f = flame(&s->cloud, at, 0.1f, 1000); f->angle = 0; f->age = s->turn[i] / 6.2831853f * 1024;     /* each beats its wings in its own time */
    }
}

static void swarm_ball_moves(Tra* t) {
    if (t->state == WAITS) {
        if (t->ticks < 2) { t->base = t->at; return; }
        t->at = t->base;                    /* it leaves from where the club was a tick ago, at the height of a head: the arm comes down fast */
        flame(&t->ball, t->at, 0.75f, 1000)->angle = 0; t->state = FLIES; t->life = 120;
        t->speed = (Vec){t->his_obj->pos.value.x - t->at.x, 0, t->his_obj->pos.value.z - t->at.z}; normalize_xz(&t->speed); scale_v3(&t->speed, &t->speed, 0.16f);
        return;
    }
    flies(t);
    if (t->ball.count) {
        Flame* ball = t->ball.flame; ball->at = t->at;
        if (t->state == SPENT) { ball->size += 0.12f * (3 - ball->size) * game_speed; ball->alpha *= 1 - 0.1f * game_speed; if (ball->alpha < 3) t->ball.count = 0; }
    }
    if (t->state != SPENT) return;
    if (t->left > 0) {
        t->left--;
        for (int i = 0; i < 100; i++) { Flame* f = flame(&t->fire, t->at, 0.1f, 1000); f->speed = around((Vec){0, 0, 0}, 0.15f); f->r = 106; f->g = 81; f->b = 28; f->angle = 0; }
    }
    scale_v3(&t->speed, &t->speed, 0.88f);
    if (t->life < 45) cloud_fades(&t->fire, 10, 20);
}
static void swarm_ball_bursts(Tra* t) { t->life = 65; t->left = 5; }
static void swarm_ball(void) {
    Tra* t = throws(25, FLIES_BITE, 0.15f, 0.12f, 120, 0, swarm_ball_moves);
    if (t == 0) return;
    t->offset = (Vec){-0.4f, 0, 0}; t->duckable = 1; t->bursts = swarm_ball_bursts;
    flames_start(&t->hdr, &t->fire, t->flames, SWARM_BURST, art_slot(), "DA_15", 16, 8, 4, 3, -1000); cloud_again(&t->fire);
    flames_start(&t->hdr, &t->ball, t->glow, 1, art_slot(), "DA_14", 0, 0, 1, 1, -1000);
}
static void quake(void) {                           /* wherever he stands, unless he is in the air or gets up */
    int his = his_pdata->state, misses = his == 0x605 || his == 0x3202 || his == 0xC602 || (his_obj->pos_vel.y != 0 && his_obj->gravity != 0);
    trial_state_collision_check(!misses, him()->pdata->plyr_num);
    if (!misses) reaction_xfer_him(QUAKE, 0.13f * HIT, 2);
}

/* ---- Kano: he rolls into the other, and a ray from his eye ---- */

extern float p_animate(void);
static float lands_from_ball(void) {
    trial_clear_provision();
    plyr_anim_pdata->step = 2;
    blend_to_ani(plyr_pdata->animation_data[2], 3, 1);
    ani_to_frame_x(9);
    init_ground_move();
    noise(1389); random_voice(9);
    return to_stance(15);
}
static float back_from_ball(void) {
    set_ani_weight(1.4f);
    myvel_my_angle_y(0, -0.02f, -0.02f);
    launch_me_up(0.1f, -0.006f);
    do rest(1); while (plyr_obj->pos.value.y > g_game_info.ground_height + 1.8f || plyr_obj->pos_vel.y > 0);
    return lands_from_ball();
}
float kano_ball(void) {
    set_my_secondary_state(0x10C);
    trial_increment_state_value(plyr_pdata->plyr_num, 6, 0);
    plyr_pdata->block_requirement = 0;
    noise(187);
    trial_register_attack(plyr_pdata->plyr_num, 3, 0x33);
    init_air_move_no_aniproc();
    attack_to_frame_x(plyr_pdata->animation_data[0], 5, 0.1f, 0.75f, 1, 0x10001, 0x30007, 3);
    myvel_my_angle_y(0, 0.11f, 0.11f);
    ani_to_frame_x_col(10, 9, 2, 0, KANO_BALL, 0.09f * HIT, 0);
    set_my_secondary_state(0); set_my_state(0x4206);
    plyr_anim_pdata->step = 0.75f;
    glitch_to_ani(plyr_pdata->animation_data[1], 0);
    if (plyr_pdata->collision_result) { xfer_proc(plyr_anim_proc, p_animate); return back_from_ball(); }
    xfer_proc(plyr_anim_proc, p_animate);
    start_plyr_attack(0);
    for (int i = 0; i < 18; i++) {
        trial_register_attack(plyr_pdata->plyr_num, 3, 0x33);
        if (i % 8 == 0) noise(411);
        ani_1_frame();
        if (plyr_pdata->collision_result) i = 30;
        else if (collision_2(9, 1, 0)) { set_collision_made_flag(); reaction_xfer_him(KANO_BALL, 0.09f * HIT, 0); }
        rest(1);
    }
    return plyr_pdata->collision_result ? back_from_ball() : lands_from_ball();
}

enum { RAY_DOTS = 120 };
typedef struct Beam { MkHdr hdr; PlyrPdata* me; MkObj *obj, *his; AnimPdata* anim; unsigned int life, anim_life; int ticks, over; Vec to; Cloud cloud; Flame flames[RAY_DOTS]; } Beam;
static unsigned int ray_sound[2];
static void ray_quiet(const PlyrPdata* me) {
    unsigned int* s = &ray_sound[me->plyr_num != 0];
    if (*s && mslSoundIsValid(*s)) snd_stop(*s);
    *s = 0;
}
static float p_beam(void) {
    Beam* b = (Beam*)pdata_of_proc(aproc); Vec from; AnimPdata* anim = MK_HDR_LIVE(b->anim, b->anim_life);
    if (MK_HDR_LIVE(b->obj, b->life) == 0 || b->over || anim == 0 || anim->script != b->me->animation_data[4]) { ray_quiet(b->me); return -1; }
    if (b->me->collision_result) b->to = b->his->pos.value;
    get_bone_world_pos(b->obj, 16, &from); from.y += 0.05f;
    Vec way = {b->to.x - from.x, 0, b->to.z - from.z}; float far = sqrtf(way.x * way.x + way.z * way.z);
    b->ticks++; b->cloud.count = 0;
    if (far > 0.01f) for (int i = 0; i < RAY_DOTS && i < b->ticks * 8 && 0.05f * i <= far - 0.05f; i++) {
        Vec at = from; v3_x_v_add_v3(&at, &way, 0.05f * (i + 1) / far);
        Flame* f = flame(&b->cloud, at, 0.1f, 1000); f->alpha = 100; f->angle = 0;
    }
    return 1;
}
float kano_eye_laser(void) {
    trial_register_attack(plyr_pdata->plyr_num, 3, 0x35);
    set_my_secondary_state(0x100);
    trial_increment_state_value(plyr_pdata->plyr_num, 6, 0);
    plyr_pdata->block_requirement = 0;
    init_ground_move();
    blend_to_ani(plyr_pdata->animation_data[3], 3, 0.1f);
    set_ani_speed(1); ani_to_end();
    set_my_secondary_state(0x101);
    plyr_pdata->collision_result = 0;
    blend_to_ani(plyr_pdata->animation_data[4], 0, 0.5f);
    xfer_proc(plyr_anim_proc, p_animate);
    Beam* b = 0; Vec from; float reach = 0;
    MkProc* p = _create_mkproc_generic_nostack(0xA04B, 0x1F, p_beam, sizeof *b, &b);
    unsigned int life = p && b ? b->hdr.instance : 0;
    if (p && b) {
        b->me = plyr_pdata; b->obj = plyr_obj; b->life = plyr_obj->hdr.instance; b->his = his_obj; b->anim = plyr_anim_pdata; b->anim_life = plyr_anim_pdata->hdr.instance; b->ticks = b->over = 0;
        b->to = plyr_obj->pos.value; Vec way = facing(plyr_obj, 5); b->to.x += way.x; b->to.z += way.z;
        flames_start(&b->hdr, &b->cloud, b->flames, RAY_DOTS, art_slot(), "DA_17", 0, 0, 1, 1, -2000);
    }
    ray_sound[plyr_pdata->plyr_num != 0] = heard(OF_FIGHTS + 188, 3, 1);
    for (int i = 0; i < 80; i++) {
        get_bone_world_pos(plyr_obj, 16, &from);
        plyr_pdata->duck_reaction_active = 1; plyr_pdata->saved_position.x = from.x; plyr_pdata->saved_position.z = from.z;
        if (plyr_pdata->collision_result == 0) {
            int past = 0; float far = xz_distance_between_players(); Vec way, mine;
            if (reach > 2 && far < 2 && far < reach * reach - 2) { uv_to_opponent(&way); uv_from_angle_y(&mine, plyr_obj->ang.y); past = mine.x * way.x + mine.z * way.z < 0.9f; }
            if (!past && collide_cylinder_vs_plyr(him(), &from, &plyr_obj->ang, 0.01f, reach)) {
                trial_state_collision_check(1, him()->pdata->plyr_num);
                set_my_state(0x4206); set_my_secondary_state(0);
                plyr_pdata->duck_reaction_active = 0;
                set_collision_made_flag();
                reaction_xfer_him(EYE_LASER, 0.12f * HIT, 0);
                if (plyr_pdata->collision_result == 2) { rest(50); break; }
            }
        }
        rest(1);
        if ((reach += 0.4f) > 5) reach = 5;
    }
    set_my_state(0xD202);
    if (MK_HDR_LIVE(b, life)) b->over = 1;
    ray_quiet(plyr_pdata);
    xfer_proc(plyr_anim_proc, p_animate);
    glitch_to_ani(plyr_pdata->animation_data[5], 0);
    ani_to_frame_x(5);
    set_my_state(0x4206); set_my_secondary_state(0);
    plyr_pdata->duck_reaction_active = 0;
    if (plyr_pdata->collision_result != 2) trial_state_collision_check(0, him()->pdata->plyr_num);
    ani_to_blend_frame(20);
    blend_to_stance(0.05f);
    return go(j_exit);
}
static void computer_ball(void) { go(kano_ball); }
static void computer_ray(void) { go(kano_eye_laser); }

/* What the ray does on his chest. */
enum { FUME = 260, SEARS = 112 };
typedef struct Burn { MkHdr hdr; MkObj* obj; unsigned int life; int ticks; float high; Cloud smoke, sear; Flame a[FUME], b[SEARS]; } Burn;
static float p_burn(void) {
    Burn* b = (Burn*)pdata_of_proc(aproc);
    if (MK_HDR_LIVE(b->obj, b->life) == 0) return -1;
    if (b->ticks++ < 70) {
        RwMatrix chest = bone_frame(b->obj, 9); const RwMatrix* m = &chest; Vec at = *(Vec*)&m->pos;
        for (int i = 0; i < 4; i++) {
            Vec by = plus(at, turned(m, 0, 0, 0.25f)); by.y = b->high;
            Flame* f = flame(&b->smoke, by, 0.2f, 1000); f->speed = turned(m, sfrand(0.007f), 0.007f + frand(0.01f), 0.005f + frand(0.01f)); f->grow = 0.01f; f->g = f->b = 100;
            by = plus(at, turned(m, 0, 0, 0.15f)); by.y = b->high;
            f = flame(&b->sear, by, 0.05f, 1000); f->speed = turned(m, sfrand(0.02f), sfrand(0.025f), 0.03f + sfrand(0.01f));
        }
    }
    for (int i = 0; i < b->smoke.count; i++) { Flame* f = &b->smoke.flame[i]; if (f->size >= 0.5f) f->grow = 0; if (f->g < 253) f->g = f->b = f->g + 3; }
    if (b->ticks > 30) cloud_fades(&b->smoke, 2, 12);
    if (b->ticks > 5) cloud_fades(&b->sear, 10, 20);
    cloud_tick(&b->smoke); cloud_tick(&b->sear);
    return b->ticks < 70 || b->smoke.count || b->sear.count ? 1 : -1;
}
void laser_burns(MkObj* mine, MkObj* his) {
    Burn* b = 0; Vec eye;
    noise(189);
    if (_create_mkproc_generic_nostack(0xA04C, 0x1F, p_burn, sizeof *b, &b) == 0 || b == 0) return;
    get_bone_world_pos(his, 16, &eye); b->obj = mine; b->life = mine->hdr.instance; b->ticks = 0; b->high = eye.y + 0.05f;
    int slot = get_shared_art_section_for_plyr_pdata(his_pdata);
    flames_start(&b->hdr, &b->smoke, b->a, FUME, slot, "DA_SMOKE", 64, 16, 16, 7, -1000);
    flames_start(&b->hdr, &b->sear, b->b, SEARS, slot, "DA_18", 64, 16, 16, 2, -1000);
}

enum { EYE = 9 };
typedef struct Eye { MkHdr hdr; MkObj* obj; unsigned int life; Cloud cloud; Flame flames[EYE]; } Eye;
static float p_eye(void) {
    Eye* e = (Eye*)pdata_of_proc(aproc);
    if (MK_HDR_LIVE(e->obj, e->life) == 0) return -1;
    cloud_fades(&e->cloud, 30, 40);
    for (int i = 0; i < e->cloud.count; i++) if (e->cloud.flame[i].size > 0.015f) e->cloud.flame[i].size -= along(0.02f);
    if (e->obj->flags.hidden) return 1;
    const PlyrPdata* he = e->obj == g_game_info.plyr0.mirror_a ? g_game_info.plyr0.pdata : e->obj == g_game_info.plyr1.mirror_a ? g_game_info.plyr1.pdata : 0;
    MkObj *off = he ? MK_HDR_LIVE(he->severed_limbs[0].obj, he->severed_limbs[0].instance) : 0, *on = off && off->bones[16] ? off : e->obj;       /* it goes with the head when that is cut off */
    RwMatrix head = bone_frame(on, 16); const RwMatrix* m = &head;
    Flame* f = flame(&e->cloud, plus(*(Vec*)&m->pos, turned(m, -0.035f, 0.058f, 0.1f)), 0.11f, 1000);
    f->alpha = 150; f->g = f->b = 0; f->angle = 0;
    return 1;
}
static void eye(void) {
    Eye* e = 0;
    if (_create_mkproc_generic_nostack(0xA04D, 0x1F, p_eye, sizeof *e, &e) == 0 || e == 0) return;
    e->obj = plyr_obj; e->life = plyr_obj->hdr.instance;
    flames_start(&e->hdr, &e->cloud, e->flames, EYE, art_slot(), "DA_19", 0, 0, 1, 1, -1000);
}
