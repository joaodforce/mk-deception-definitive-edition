/* The rest of src/deadly_moves.c: Mavado and Reptile. */

/* ---- Mavado: from each hand an elastic rope with a hook, that he pulls himself along ---- */

enum { ROPE = 0xA04D, KNOTS = 100, ROPE_GOES = 0, ROPE_HOLDS, ROPE_BACK };
typedef struct Rope {
    MkHdr hdr; PlyrPdata* me; MkObj *obj, *hook; unsigned int life, hook_life;
    int bone, state, next, waves; float age, ticks, takes; Vec from, to;
    float swing, turn, fades, evens, grows; Cloud cloud; Flame knots[KNOTS];
} Rope;
static void rope_drawn(Rope* r, const Vec* hook) {      /* a wave that runs along it and calms down, as on Scorpion's spear */
    Vec hand, way; get_bone_world_pos(r->obj, r->bone, &hand);
    v3_sub_v3(&way, hook, &hand); float far = normalize_v3_length(&way), high = 0, wide = far, phase = 0, at = 0;
    if (r->swing > 0) {
        if (r->age > r->next) {
            r->next += (int)game_speed + 1; r->swing *= r->fades; if ((r->evens += r->grows) > 1.02f) r->evens = 1.02f;
            if ((r->turn += 6.2831853f / (5.5f + r->waves)) >= 6.2831853f) { r->turn -= 6.2831853f; r->waves++; }
        }
        high = r->swing * gxMathSin(r->turn); wide = far / r->waves;
    }
    r->cloud.count = 0;
    while (r->cloud.count < KNOTS && at <= far - 0.05f) {
        float step = 0.05f, tall = fabsf(high);
        if (r->swing > 0) {
            phase += 0.31415927f / (3.1415927f * tall + wide);
            step = (0.05f * (1 - tall) + tall * 0.1f * fabsf(gxMathSin(phase))) / (1 + tall); high *= r->evens;
        }
        at += step;
        Vec knot = {hook->x - way.x * at, hook->y + (r->swing > 0.01f ? high * gxMathSin(phase) : 0), hook->z - way.z * at};
        knot.y -= at * (knot.y - hand.y) / far;
        flame(&r->cloud, knot, 0.09f, 1000)->angle = 0;
    }
}
static Vec between(Vec a, Vec b, float part) { return (Vec){a.x + (b.x - a.x) * part, a.y + (b.y - a.y) * part, a.z + (b.z - a.z) * part}; }
static float p_rope(void) {
    Rope* r = (Rope*)pdata_of_proc(aproc); MkObj* hook = MK_HDR_LIVE(r->hook, r->hook_life);
    if (MK_HDR_LIVE(r->obj, r->life) == 0 || hook == 0) { thing_gone(hook); return -1; }
    if (r->state != ROPE_BACK && (r->me->state & 0xF00) == 0x600) { r->state = ROPE_BACK; r->ticks = 0; r->takes = 6; }       /* something hit him */
    r->ticks += game_speed; r->age += game_speed;
    float part = r->ticks / r->takes; Vec at = r->to;
    if (r->state == ROPE_GOES) {
        if (part >= 1) { r->state = ROPE_HOLDS; r->fades = 0.6f; r->grows = 0.005f; }
        else at = between(r->from, r->to, part);
    }
    if (r->state == ROPE_BACK) {
        if (part >= 1) { thing_gone(hook); return -1; }
        Vec hand; get_bone_world_pos(r->obj, r->bone, &hand);
        at = between(r->to, hand, part);
    }
    hook->pos.value = at; hook->flags.hidden = r->obj->flags.hidden;
    rope_drawn(r, &at);
    if (r->obj->flags.hidden) r->cloud.count = 0;
    return 1;
}
static Rope* rope_of(const PlyrPdata* me, int bone) {
    for (MkPtr* p = active_proc_list; p; p = p->next) {
        MkProc* proc = p->instance == p->hdr->instance ? (MkProc*)p->hdr : 0;
        if (proc && proc->pid == ROPE) { Rope* r = (Rope*)pdata_of_proc(proc); if (r && r->me == me && r->bone == bone) return r; }
    }
    return 0;
}
void rope_in(PlyrPdata* me, int bone, float takes) {
    Rope* r = rope_of(me, bone);
    if (r && r->state != ROPE_BACK) { r->state = ROPE_BACK; r->ticks = 0; r->takes = takes; }
}
void rope_to(PlyrPdata* me, MkObj* obj, int bone, Vec to, float takes) {
    Rope* r = 0; MkObj* hook = own_thing(me, "DA_5", 0x600B, 1);
    if (hook == 0) return;
    MkProc* p = _create_mkproc_generic_nostack(ROPE, 0x20, p_rope, sizeof *r, &r);
    if (p == 0 || r == 0) { thing_gone(hook); return; }
    memset(&r->me, 0, sizeof *r - offsetof(Rope, me));
    r->me = me; r->obj = obj; r->life = obj->hdr.instance; r->hook = hook; r->hook_life = hook->hdr.instance; r->bone = bone; r->takes = takes; r->to = to; r->next = 3; r->waves = 1;
    get_bone_world_pos(obj, bone, &r->from); hook->pos.value = r->from; hook->ang = (Vec){0, obj->ang.y, 0}; mk_insert(&hook->hdr, &p->pdata_list_b);
    r->swing = 0.5f; r->fades = 0.955f; r->evens = 0.94f;
    flames_start(&r->hdr, &r->cloud, r->knots, KNOTS, get_shared_art_section_for_plyr_pdata(me), "DA_7", 0, 0, 1, 1, -2000);
}
static void rope_out(int bone) {                    /* into the ground, as far before him as the script says */
    if (rope_of(plyr_pdata, bone)) { rope_in(plyr_pdata, bone, 10); return; }
    Vec way, to; uv_v3_to_v3(&way, &plyr_obj->pos.value, &his_obj->pos.value); get_bone_world_pos(plyr_obj, bone, &to);
    v3_x_v_add_v3(&to, &way, plyr_pdata->summon_position_x); to.y = g_game_info.ground_height;
    rope_to(plyr_pdata, plyr_obj, bone, to, 6);
}
static void rope_out_l(void) { rope_out(HAND_L); }
static void rope_out_r(void) { rope_out(HAND_R); }
static void rope_in_l(void) { rope_in(plyr_pdata, HAND_L, 10); }
static void rope_in_r(void) { rope_in(plyr_pdata, HAND_R, 10); }
float mavado_switch(void) {                         /* along one rope to the other side of his opponent */
    trial_register_attack(plyr_pdata->plyr_num, 3, 0x36);
    init_3d_move();
    plyr_obj->flags.face_opponent = 1; plyr_obj->flags.still_move = 0;
    blend_to_ani(plyr_pdata->animation_data[7], 3, 0.1f);
    xfer_proc(plyr_anim_proc, p_animate);
    plyr_pdata->summon_position_x = 2;
    int flipped = am_i_flipped();
    if (flipped) rope_out_l(); else rope_out_r();
    noise(257); rest(7); noise(259);
    float side = which_way_is_towards() > 0 ? 1.4f : -1.4f;
    for (int i = 0; i < 20; i++) { myvel_my_angle_y(side, 0.2f, 0.2f); rest(1); }
    stop_me();
    if (flipped) rope_in_l(); else rope_in_r();
    plyr_pdata->script_exit_value_int = 0;
    set_my_state(0);
    disable_this_move_exec(0x420E, 100);
    return to_stance(15);
}
static void computer_switch(void) { go(mavado_switch); }

/* ---- Reptile: acid, and he rolls into the other's legs ---- */

static void reptile_roll(void) {
    start_plyr_attack(0);
    plyr_pdata->collision_result = 0;               /* a move starts with -1 here, with 0 there */
    for (int i = 0; i < 30; i++) {
        rest(1);
        if (plyr_pdata->collision_result || !collision_2(13, 1, 0)) continue;
        plyr_obj->flags.face_opponent = 0;
        reaction_xfer_him(SLID_INTO, 0.12f * HIT, 1);
        rest(8);
        break;
    }
    if (plyr_pdata->collision_result == 0) trial_state_collision_check(0, him()->pdata->plyr_num);
    init_air_move_no_aniproc();
    ani_to_end();
}

enum { VAPOUR = 160, STAINS = 60 };
typedef struct Acid { MkHdr hdr; Tra* tra; unsigned int tra_life; Vec at; int bursts, ticks, quiet; Cloud steam, stains; Flame a[VAPOUR], b[STAINS]; } Acid;
static Flame* steam(Acid* c, float by) {
    Flame* f = flame(&c->steam, around(c->at, by), 0.5f, 1000);
    f->r = 137; f->g = 181; f->b = 73; return f;
}
static void acid_lands(Acid* c, Vec at) {
    static const short splash[] = {436, 437, 438, 439, 440};
    at.y = g_game_info.ground_height + 0.011f;
    Flame* f = flame(&c->stains, at, 0.1f, 100000); f->r = f->g = f->b = 150; f->alpha = 75 + randu0(100);
    if (c->ticks >= c->quiet) { noise(splash[randu0(5)]); c->quiet = c->ticks + 25 + randu0(75); }
}
static float p_acid(void) {
    Acid* c = (Acid*)pdata_of_proc(aproc); Tra* t = MK_HDR_LIVE(c->tra, c->tra_life);
    c->ticks++;
    if (t) {
        if (t->state != WAITS) c->at = t->at;
        if (t->state == FLIES || t->state == PASSED) steam(c, 0.1f)->speed.y = 0.004f;
        else if (t->state == SPENT && c->bursts > 0) { c->bursts--; for (int i = 0; i < 20; i++) steam(c, 0.4f); }
        for (int i = 0; i < t->fire.count; i++) {       /* the drops that fall */
            Flame* f = &t->fire.flame[i];
            if (!f->falls) continue;
            f->speed.y -= along(t->ball.count ? 0.005f : 0.008f);
            if (f->at.y > g_game_info.ground_height) continue;
            if ((f->falls == 2 || randu0(100) < 10) && over_floor(&f->at)) acid_lands(c, f->at);
            t->fire.flame[i--] = t->fire.flame[--t->fire.count];
        }
    }
    for (int i = 0; i < c->steam.count; i++) {
        Flame* f = &c->steam.flame[i]; f->alpha -= along(2);
        if (f->r < 250) f->r += 3; else f->r = 255;
        if (f->g < 250) f->g += 2; else f->g = 255;
        if (f->b < 250) f->b += 4; else f->b = 255;
        if (f->alpha <= 12) c->steam.flame[i--] = c->steam.flame[--c->steam.count];
    }
    for (int i = 0; i < c->stains.count; i++) { Flame* f = &c->stains.flame[i]; f->size += 0.1f * (0.5f - f->size) * game_speed; if (f->age > 256) f->alpha -= along(2); }
    cloud_tick(&c->steam); cloud_tick(&c->stains);
    return t || c->steam.count || c->stains.count ? 1 : -1;
}
static void spit_moves(Tra* t) {
    if (t->state == WAITS) {
        if (t->ticks < 2) return;
        RwMatrix head = bone_frame(t->obj, 16);
        t->state = FLIES; t->life = 200; t->speed = facing(t->obj, 0.13f);
        flame(&t->ball, t->at, 0.1f, 1000);
        for (int i = 0; i < 20; i++) { Flame* f = flame(&t->fire, around(t->at, 0.02f), 0.07f + frand(0.07f), 100); f->r = f->g = f->b = 150; f->speed = turned(&head, sfrand(0.04f), frand(0.14f), frand(0.02f)); f->falls = 2; }
    }
    if (t->ball.count) {
        flies(t); t->ball.flame->at = t->at; if ((t->ball.flame->size += along(0.02f)) > 0.4f) t->ball.flame->size = 0.4f;
        if (t->ticks > 6) for (int i = 0; i < 15; i++) {
            Vec by = around((Vec){0, 0, 0}, 1); normalize_v3_length(&by); scale_v3(&by, &by, 0.1f + frand(0.04f));
            Flame* f = flame(&t->fire, plus(t->at, by), 0.1f, 120); f->r = f->g = f->b = 150; f->speed = (Vec){-0.1f * by.x, -0.1f * by.y, -0.1f * by.z}; f->grow = 0.01f; f->falls = randu0(100) < 2 ? 2 : 0;
            if (f->falls) f->speed.y = -0.01f;
        }
    }
    for (int i = 0; i < t->fire.count; i++) {
        Flame* f = &t->fire.flame[i];
        if (f->size > 0.2f) { f->size = 0.2f; f->grow = 0; }
        if (!f->falls && (f->alpha -= along(20)) < 30) t->fire.flame[i--] = t->fire.flame[--t->fire.count];
    }
}
static void spit_bursts(Tra* t) {
    t->life = 65; t->ball.count = 0;
    for (int i = 0; i < 150; i++) { Flame* f = flame(&t->fire, t->at, 0.15f, 100); f->r = f->g = f->b = 150; f->speed = (Vec){sfrand(0.1f), 0.05f + sfrand(0.15f), sfrand(0.1f)}; f->falls = 1; }
}
static void reptile_spit(void) {
    Tra* t = throws(16, PROJECTILE_HIT, 0.14f, 0.12f, 200, 0, spit_moves); Acid* c = 0;
    if (t == 0) return;
    t->offset = (Vec){0, 0.08f, 0}; t->duckable = 1; t->bursts = spit_bursts;
    tra_flames(t, "DA_19", 64, 16, 16, 2, "DA_23");
    if (_create_mkproc_generic_nostack(0xA04E, 0x20, p_acid, sizeof *c, &c) == 0 || c == 0) return;
    c->tra = t; c->tra_life = t->hdr.instance; c->ticks = c->quiet = 0; c->bursts = 3; c->at = t->at;
    flames_start(&c->hdr, &c->steam, c->a, VAPOUR, art_slot(), "DA_SMOKE", 64, 16, 16, 4, -1000);
    flames_start(&c->hdr, &c->stains, c->b, STAINS, art_slot(), "DA_22", 0, 0, 1, 1, -500); cloud_flat(&c->stains);
}
