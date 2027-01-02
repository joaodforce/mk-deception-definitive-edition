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

/* ---- Cyrax: bombs out of his chest, an arm with a saw, and a spin ---- */

enum { ARM_OUT = 0x120F, ARM_BACK = 0x420F, DOOR = 58, OPENS = 3, STAYS_OPEN, SHUTS, BLADE = 4 };
typedef struct Chest { MkHdr hdr; MkObj* obj; unsigned int life; PlyrPdata* me; AnimPdata* anim; unsigned int anim_life; Quat shut[2]; int open, out; float size, spin; } Chest;
static MkObj* arm_of(const PlyrPdata* me) { return MK_HDR_LIVE(me->aux_weapon_latch.obj, me->aux_weapon_latch.instance); }
static MkBone* door_of(MkObj* obj, int which) { MkBone* b = DOOR + which < (int)obj->bone_count ? obj->bones[DOOR + which] : 0; return b && b->tag == 51 + which ? b : 0; }        /* outfits.c puts them there */
static float p_chest(void) {                        /* what happens to the arm and the doors, whatever he does meanwhile */
    Chest* c = (Chest*)pdata_of_proc(aproc); MkObj* arm = arm_of(c->me);
    if (MK_HDR_LIVE(c->obj, c->life) == 0) return -1;
    AnimPdata* anim = MK_HDR_LIVE(c->anim, c->anim_life); const AnimScript* now = anim ? anim->script : 0; int at_door = 0;
    for (int i = OPENS; i <= SHUTS; i++) at_door |= now == c->me->animation_data[i];
    if (at_door || (c->me->state & 0xF000) == 0xD000) c->open = 1;
    else if (c->open) {                             /* something stopped him: they shut by themselves */
        if (c->open++ == 1) noise(222);
        for (int i = 0; i < 2; i++) { MkBone* b = door_of(c->obj, i); if (b) interp_quat(&b->rotation, &b->rotation, &c->shut[i], c->open > 12 ? 1 : 0.25f); }
        if (c->open > 14) c->open = 0;
    }
    if (arm == 0) return 1;
    int state = c->me->state;
    if (c->out && state != ARM_OUT && c->out != 2) { noise(226); c->out = 2; }
    if (c->out == 1 && (c->size += along(0.1f)) > 1) c->size = 1;
    if (c->out == 2 && (c->size -= along(state == ARM_BACK ? 0.1f : 0.05f)) <= 0.001f) { c->out = 0; c->size = 0.001f; }
    arm->flags.hidden = c->out == 0 || c->obj->flags.hidden; arm->flags.scale_active = 1; arm->scale = (Vec){c->size, c->size, c->size};
    if (c->out) {
        if ((c->spin += along(c->out == 1 ? 0.02f : -0.2f)) > 0.71f) c->spin = 0.71f;
        if (c->spin < 0) c->spin = 0;
        if ((int)arm->bone_count > BLADE && arm->bones[BLADE]->parent_matrix) {
            RwMatrix *m = arm->bones[BLADE]->parent_matrix, was = *m; float s = gxMathSin(c->spin), k = gxMathCos(c->spin);
            m->up = (RwV3d){was.up.x * k + was.at.x * s, was.up.y * k + was.at.y * s, was.up.z * k + was.at.z * s};
            m->at = (RwV3d){was.at.x * k - was.up.x * s, was.at.y * k - was.up.y * s, was.at.z * k - was.up.z * s};
        }
    } else c->spin = 0;
    return 1;
}
static Chest* chest_of(const PlyrPdata* me) {
    for (MkPtr* p = active_proc_list; p; p = p->next) {
        MkProc* proc = p->instance == p->hdr->instance ? (MkProc*)p->hdr : 0;
        if (proc && proc->pid == 0xA051) { Chest* c = (Chest*)pdata_of_proc(proc); if (c && c->me == me) return c; }
    }
    return 0;
}
static void chest(void) {
    Chest* c = 0;
    if (_create_mkproc_generic_nostack(0xA051, 0x1D, p_chest, sizeof *c, &c) == 0 || c == 0) return;
    memset(&c->obj, 0, sizeof *c - offsetof(Chest, obj));
    c->obj = plyr_obj; c->life = plyr_obj->hdr.instance; c->me = plyr_pdata; c->anim = plyr_anim_pdata; c->anim_life = plyr_anim_pdata->hdr.instance; c->size = 0.001f;
    for (int i = 0; i < 2; i++) { MkBone* b = door_of(plyr_obj, i); if (b) c->shut[i] = b->rotation; }        /* from the breast they hang on: rotation_90 is made anew from it in every tick */
    if (arm_of(plyr_pdata)) arm_of(plyr_pdata)->flags.hidden = 1;
    int slot = plyr_obj->oid == 0x1001 ? 0x3000A : 0x4000A; unsigned int book = get_artid_of_named_item_in_slot(slot, "LIGHTS", 0);        /* small lamps on his first outfit */
    AniTextureControl* lamps = book ? append_wiff_to_clump_material(slot, book, plyr_obj->clumps[0], "cyrax_anim_01") : 0;
    if (book && lamps == 0) lamps = append_wiff_to_clump_material(slot, book, plyr_obj->clumps[0], "ap_cyrax_anim_01");
    if (lamps) set_ani_texture_framerate(lamps, 0.25f);
}
static void door(void) {}                          /* that it is open shows in what he does */
static const char* arm_place(const PlyrInfo* who) { return outfit_look(who) == LOOK_DEADLY_2 ? "cutter_back_desc" : "cutter_chest_desc"; }
static void saws(void) {
    Chest* c = chest_of(plyr_pdata); MkObj* arm = arm_of(plyr_pdata); float reach = 0;
    if (c == 0 || arm == 0) return;
    plyr_pdata->block_requirement = 0;
    noise(223); c->out = 1; c->size = 0.001f; c->spin = 0;
    rest(5);
    plyr_pdata->collision_result = 0;
    for (float t = 0; t < 90; t += game_speed) {
        if ((reach += 0.3f) > 2.2f) reach = 2.2f;
        if (plyr_pdata->collision_result == 0 && collide_cylinder_vs_plyr(him(), &arm->pos.value, &plyr_obj->ang, 0.2f, reach)) {
            trial_state_collision_check(1, him()->pdata->plyr_num);
            plyr_pdata->collision_result = 1;
            if (!reaction_xfer_him(CUT_BY_SAW, 0.13f * HIT, 0)) noise(224);
        }
        if (c->out == 1 && t > 80) { set_my_state(ARM_BACK); noise(226); c->out = 2; }
        rest(1);
    }
    if (plyr_pdata->collision_result == 0) trial_state_collision_check(0, him()->pdata->plyr_num);
    for (int i = 0; i < 30 && c->out; i++) rest(1);
}
float cyrax_slice_and_dice(void) {
    trial_register_attack(plyr_pdata->plyr_num, 3, 0x3C);
    set_my_state(ARM_OUT); set_my_secondary_state(0x10D);
    blend_to_ani(plyr_pdata->animation_data[OPENS], 3, 0.1f);
    noise(217);
    ani_to_blend_frame(10);
    blend_to_ani(plyr_pdata->animation_data[STAYS_OPEN], 0, 0.1f);
    saws();
    plyr_pdata->state = 0x4206;
    blend_to_ani(plyr_pdata->animation_data[SHUTS], 3, 0.1f);
    noise(222);
    ani_to_end();
    disable_this_move_exec(ARM_OUT, 90);
    blend_to_stance(0.1f);
    return go(j_exit);
}
static void computer_saw(void) { go(cyrax_slice_and_dice); }

float cyrax_spin(void) {
    trial_increment_state_value(plyr_pdata->plyr_num, 7, 0);
    plyr_pdata->block_requirement = 0;
    set_my_secondary_state(0x100);
    trial_register_attack(plyr_pdata->plyr_num, 3, 0x33);
    trial_increment_state_value(plyr_pdata->plyr_num, 33, 0);
    blend_to_ani(plyr_pdata->animation_data[0], 3, 0.1f);
    plyr_anim_pdata->step = 1.1f;
    ani_to_frame_x(5);
    set_my_secondary_state(0x112);
    random_voice(their_shout(4));
    force_away(-0.08f, 40, 0.8f, 8);
    ani_to_end();
    for (int turn = 0; turn < 3; turn++) {
        if (turn) trial_register_attack(plyr_pdata->plyr_num, 3, 0x33);
        random_hit(8);
        glitch_to_ani(plyr_pdata->animation_data[1], 3);
        if (turn == 2) set_ani_speed(0.7f);
        plyr_pdata->collision_result = -1;
        ani_col_abort(2, 9, 1, 0.1f, turn < 2 ? SPUN : 8, 0.07f * HIT, 0);
        if (plyr_pdata->collision_result > 0) {
            his_obj->flags.face_opponent = 1; plyr_obj->flags.face_opponent = 1;
            if (turn < 2) force_away(-0.08f, 40, 0.8f, 8);
            else if (plyr_pdata->collision_result == 1) force_away(0.08f, 20, 0.8f, 8);
        }
        if (turn == 2) { set_my_state(0x4206); set_my_secondary_state(0); }
        ani_to_frame_x(20);
    }
    glitch_to_ani(plyr_pdata->animation_data[2], 3);
    ani_to_frame_x(10);
    plyr_pdata->script_exit_value_int = 0;
    set_my_state(0);
    return to_stance(10);
}
static void computer_spin(void) { go(cyrax_spin); }

enum { FIRE = 75, FIRE_UP = 50, WAVE = 180, SHARDS = 30, LIES = 3 };
typedef struct Blast { MkHdr hdr; Vec at; int ticks; Cloud fire, up, wave, shards; Flame a[FIRE], b[FIRE_UP], c[WAVE], d[SHARDS]; } Blast;
static Vec above(Vec at, float x, float y, float z) { return (Vec){at.x + sfrand(x), at.y + frand(y), at.z + sfrand(z)}; }
static float wide(float a, float b) { return sfrand(a) + sfrand(b); }
static float p_blast(void) {
    Blast* b = (Blast*)pdata_of_proc(aproc); float floor = g_game_info.ground_height;
    if (b->ticks < 5) {
        for (int i = 0; i < 15; i++) flame(&b->fire, above(b->at, 0.1f, 0.3f, 0.1f), 0.2f, 1000)->speed = (Vec){wide(0.0595f, 0.255f), 0.03f + frand(0.187f), wide(0.0595f, 0.255f)};
        for (int i = 0; i < 10; i++) { Flame* f = flame(&b->up, above(b->at, 0.2f, 0.3f, 0.3f), 0.4f, 1000); f->speed = (Vec){wide(0.02f, 0.015f), frand(0.02f) + frand(0.015f), wide(0.02f, 0.015f)}; f->grow = 0.02f; }
    }
    if (b->ticks < 9) for (int i = 0; i < 20; i++) {
        float a = frand(6.2831853f); Vec way = {0.3f * gxMathCos(a), 0, 0.3f * gxMathSin(a)};
        Flame* f = flame(&b->wave, (Vec){b->at.x + way.x, floor, b->at.z + way.z}, 0.2f, 1000); f->speed = way; f->alpha = 250; f->grow = 0.05f;
    }
    if (b->ticks < 3) for (int i = 0; i < 10; i++) flame(&b->shards, above(b->at, 0.2f, 0.3f, 0.3f), 0.3f + sfrand(0.1f), 1000)->speed = (Vec){wide(0.05f, 0.1f), 0.1f + frand(0.05f), wide(0.05f, 0.1f)};
    b->ticks++;
    for (int i = 0; i < b->fire.count; i++) {       /* they fall, slide to a stop and burn out */
        Flame* f = &b->fire.flame[i];
        f->speed.y -= along(0.004f);
        if (f->speed.y < 0) { f->speed.x *= 0.7f; f->speed.z *= 0.7f; f->speed.y = -0.02f; if (f->at.y <= floor + 0.02f && over_floor(&f->at)) { f->at.y = floor + 0.02f; f->speed.y = 0; } }
        if (f->age >= 31) { f->age = 31; if (f->speed.y == 0 || f->at.y < floor - 1) f->alpha -= along(5); if (f->alpha < 15) b->fire.flame[i--] = b->fire.flame[--b->fire.count]; }
    }
    for (int i = 0; i < b->up.count; i++) {
        Flame* f = &b->up.flame[i];
        if (f->size >= 1.2f) f->grow = 0;
        if (f->age >= 31) { f->age = 31; if ((f->alpha -= along(5)) < 15) b->up.flame[i--] = b->up.flame[--b->up.count]; }
    }
    for (int i = 0; i < b->wave.count; i++) { Flame* f = &b->wave.flame[i]; scale_v3(&f->speed, &f->speed, 0.99f); f->at.y += 0.001f; if (f->size >= 2) f->grow = 0; }
    cloud_fades(&b->wave, 2, 12);
    for (int i = 0; i < b->shards.count; i++) {     /* `falls` counts how often one has jumped */
        Flame* f = &b->shards.flame[i];
        if (f->falls < LIES && f->at.y < floor + 0.05f && over_floor(&f->at)) { f->at.y = floor + 0.05f; f->speed = (Vec){0.5f * f->speed.x, -0.5f * f->speed.y, 0.5f * f->speed.z}; f->falls++; }
        f->speed.y -= along(0.00675f);
        if (f->falls >= LIES) { f->at.y = floor + 0.05f; f->speed = (Vec){0, 0, 0}; }
        if ((f->falls >= LIES || f->at.y < floor - 1) && (f->alpha -= along(3)) < 13) b->shards.flame[i--] = b->shards.flame[--b->shards.count];
    }
    cloud_tick(&b->fire); cloud_tick(&b->up); cloud_tick(&b->wave); cloud_tick(&b->shards);
    return b->ticks < 9 || b->fire.count || b->up.count || b->wave.count || b->shards.count ? 1 : -1;
}
static void blast(Vec at, int slot) {
    Blast* b = 0;
    if (_create_mkproc_generic_nostack(0xA052, 0x20, p_blast, sizeof *b, &b) == 0 || b == 0) return;
    b->at = at; b->ticks = 0;
    flames_start(&b->hdr, &b->fire, b->a, FIRE, slot, "DA_8", 64, 16, 16, 2, -1000);
    flames_start(&b->hdr, &b->up, b->b, FIRE_UP, slot, "DA_8", 64, 16, 16, 2, -1000);
    flames_start(&b->hdr, &b->wave, b->c, WAVE, slot, "DA_SMOKE", 64, 16, 16, 2, -1000);
    flames_start(&b->hdr, &b->shards, b->d, SHARDS, slot, "DA_SHARDS", 64, 16 | 21 << 8, 12, 10, -1000);
    noise(221); shake_camera(5, 0.01f);
}

typedef struct Bomb {
    MkHdr hdr; MkProc* his_proc; unsigned int his_proc_life; PlyrPdata* him; MkObj* his_obj;       /* as a Tra */
    PlyrPdata* me; MkObj *obj, *model; unsigned int life, model_life; float left; int jumps, near_him, touches, last; Vec speed, turn;
} Bomb;
static PlyrInfo* side_of(const PlyrPdata* p) { return p == g_game_info.plyr0.pdata ? &g_game_info.plyr0 : &g_game_info.plyr1; }
static void bomb_meets(Bomb* b, int him) {          /* it rolls off whoever it meets, and lies there only until somebody kicks it */
    if (b->jumps < LIES && b->last == him) { b->speed = (Vec){-0.3f * b->speed.x, 0.6f * b->speed.y, -0.3f * b->speed.z}; }
    else if (b->jumps >= LIES) {
        Vec way, up = {0, 1, 0}; v3_sub_v3(&way, &(him ? b->obj : b->his_obj)->pos.value, &(him ? b->his_obj : b->obj)->pos.value); way.y = 0; normalize_v3(&way);
        b->speed = (Vec){0.04f * way.x, 0.03f, 0.04f * way.z}; b->jumps = 1;
        v3_cross_v3(&b->turn, &up, &b->speed); scale_v3(&b->turn, &b->turn, 2);
    }
    else return;
    b->touches = 1; b->last = !him;
}
static float p_bomb(void) {
    static const short knocks[] = {218, 219, 220};
    Bomb* b = (Bomb*)pdata_of_proc(aproc); MkObj* m = MK_HDR_LIVE(b->model, b->model_life); float low = g_game_info.ground_height + 0.16f;
    if (m == 0) return -1;
    if (MK_HDR_LIVE(b->obj, b->life) == 0) { thing_gone(m); return -1; }
    v3_x_v_add_v3(&m->pos.value, &b->speed, game_speed); v3_x_v_add_v3(&m->ang, &b->turn, game_speed);
    if (b->jumps < LIES) {
        b->speed.y -= along(0.005f);
        if (m->pos.value.y < low) {
            m->pos.value.y = low; noise(knocks[randu0(3)]);
            if (++b->jumps == LIES) b->speed = b->turn = (Vec){0, 0, 0};
            else { b->speed = (Vec){0.5f * b->speed.x, -0.6f * b->speed.y, 0.5f * b->speed.z}; scale_v3(&b->turn, &b->turn, -0.6f); }
        }
    }
    m->flags.transform_dirty = 1; update_mkobj(m);
    if ((b->left -= game_speed) <= 0) {
        if (!b->him->state_flags.projectile_invulnerable && collide_sphere_vs_plyr(side_of(b->him), &m->pos.value, 1)) {
            trial_register_attack(b->me->plyr_num, 3, 0x34); trial_state_collision_check(1, b->him->plyr_num);
            reaction_xfer_him(102, 0.16f * HIT, 2);
        }
        blast(m->pos.value, get_shared_art_section_for_plyr_pdata(b->me));
        thing_gone(m); return -1;
    }
    if (b->near_him) {
        int him = collide_sphere_vs_plyr(side_of(b->him), &m->pos.value, 0.15f), me = !him && collide_sphere_vs_plyr(side_of(b->me), &m->pos.value, 0.15f);
        if (!him && !me) b->touches = 0; else if (!b->touches) bomb_meets(b, him);
    }
    return 1;
}
static void bomb(float fast) {
    Bomb* b = 0; MkObj* m = own_thing(plyr_pdata, "DA_5", 0x600B, 1.5f);
    if (m == 0) return;
    MkProc* p = _create_mkproc_generic_nostack(TRA, 0x20, p_bomb, sizeof *b, &b);
    if (p == 0 || b == 0) { thing_gone(m); return; }
    memset(&b->his_proc, 0, sizeof *b - offsetof(Bomb, his_proc));
    b->his_proc = plyr_pdata->player_proc_latch.proc; b->his_proc_life = plyr_pdata->player_proc_latch.instance; b->him = plyr_pdata->his_plyr_pdata; b->his_obj = plyr_pdata->his_obj;
    b->me = plyr_pdata; b->obj = plyr_obj; b->life = plyr_obj->hdr.instance; b->model = m; b->model_life = m->hdr.instance; b->left = 100; b->near_him = fast < 0.1f; b->last = 1;
    RwMatrix breast = bone_frame(plyr_obj, 9); Vec up = {0, 1, 0};
    m->pos.value = *(Vec*)&breast.pos; v3_cross_v3(&b->turn, (Vec*)&breast.at, &up); normalize_v3(&b->turn); scale_v3(&b->turn, &b->turn, 0.2f);
    b->speed = facing(plyr_obj, fast); mk_insert(&m->hdr, &p->pdata_list_b);
}
static void bomb_far(void) { bomb(0.12f); }
static void bomb_near(void) { bomb(0.045f); }

/* In his second fatality, with Li Mei's animations: the last of the blows to the chest leaves one of his bombs there, and it goes off as his victim bursts. */
typedef struct Planted { MkHdr hdr; PlyrPdata* me; AnimPdata* anim; MkObj *obj, *model; unsigned int life, model_life; int slot; float ticks; } Planted;
static float p_planted(void) {
    enum { LEAVES = 362, BURSTS = 259 };
    Planted* b = (Planted*)pdata_of_proc(aproc); MkObj* o = MK_HDR_LIVE(b->obj, b->life);
    const int own = b->anim->script == b->me->animation_data[PLYR_ANI_FATALITY];
    if (o == 0) return -1;
    if (b->model == 0) {
        if (!own || b->anim->frame < LEAVES) return 1;
        if ((b->model = own_thing(b->me, "DA_5", 0x600B, 1)) == 0) return -1;
        b->model_life = b->model->hdr.instance; mk_insert(&b->model->hdr, &aproc->pdata_list_b); noise(219);
    }
    MkObj* m = MK_HDR_LIVE(b->model, b->model_life);
    if (m == 0) return -1;
    RwMatrix breast = bone_frame(o, 9);
    m->pos.value = *(Vec*)&breast.pos; v3_x_v_add_v3(&m->pos.value, (Vec*)&breast.at, 0.15f);
    if (!own && b->anim->frame >= BURSTS) { blast(m->pos.value, b->slot); thing_gone(m); return -1; }
    b->ticks += game_speed;
    const float hurry = own ? 30 : 30 - 22 * b->anim->frame / BURSTS, beat = 0.8f + 0.16f * (b->ticks < hurry / 2);      /* it beats, faster and faster */
    if (b->ticks >= hurry) { b->ticks = 0; noise(218); }
    m->scale = (Vec){beat, beat, beat}; m->flags.scale_active = 1; m->flags.transform_dirty = 1; update_mkobj(m);
    return 1;
}
void cyrax_leaves_bomb(void) {
    Planted* b = 0;
    if (_create_mkproc_generic_nostack(0xA043, 0xE, p_planted, sizeof *b, &b) == 0 || b == 0) return;
    b->me = plyr_pdata; b->anim = plyr_anim_pdata; b->obj = his_obj; b->life = his_obj->hdr.instance; b->model = 0; b->slot = get_shared_art_section_for_plyr_pdata(plyr_pdata); b->ticks = 0;
}

/* ---- Hsu Hao: he claps so hard that it hurts from afar, and stamps on who lies ---- */

enum { WIND = 750, SPLINTERS = 49 };
typedef struct Clap { MkHdr hdr; MkObj* obj; unsigned int life; int ticks; Cloud wind, flash, bits; Flame a[WIND], b[1], c[SPLINTERS]; } Clap;
static float p_clap(void) {
    Clap* c = (Clap*)pdata_of_proc(aproc); MkObj* mine = MK_HDR_LIVE(c->obj, c->life); Vec at;
    if (mine == 0) return -1;
    RwMatrix head = bone_frame(mine, 16); const RwMatrix* m = &head; get_bone_world_pos(mine, 38, &at);
    if (c->ticks < 50) {
        for (int i = 0; i < 15; i++) { Flame* f = flame(&c->wind, around(at, 0.1f), 0.2f, 1000); f->alpha = 160; f->grow = 0.02f; f->speed = (Vec){0.3f * m->at.x, sfrand(0.08f), 0.3f * m->at.z}; }
        if (c->ticks % 2 == 0) { Flame* f = flame(&c->bits, around(at, 0.1f), 0.4f, 1000); f->speed = (Vec){0.15f * m->at.x, sfrand(0.07f), 0.15f * m->at.z}; f->age = frand(20); }
    }
    if (c->ticks >= 3 && c->ticks < 30 && c->flash.count == 0) flame(&c->flash, at, 6, 1000);
    c->ticks++;
    for (int i = 0; i < c->wind.count; i++) if (c->wind.flame[i].size >= 0.5f) c->wind.flame[i].grow = 0;
    if (c->ticks > 30) cloud_fades(&c->wind, 2, 12);
    if (c->ticks > 50) cloud_fades(&c->bits, 10, 20);
    cloud_fades(&c->flash, 15, 25);
    cloud_tick(&c->wind); cloud_tick(&c->flash); cloud_tick(&c->bits);
    return c->ticks < 50 || c->wind.count || c->bits.count ? 1 : -1;
}
/* His throw flings the opponent three metres off. A wall used to keep them within reach, and he could go on throwing for ever:
   now whatever way they cannot go, he goes back himself, so that he ends as far away as anywhere else. */
typedef struct Fling { MkHdr hdr; int side; MkObj *me, *him; unsigned int my_life, his_life; Vec was; float owed; int ticks; } Fling;
static float p_fling(void) {
    Fling* f = pdata_of_proc(aproc); MkObj *me = MK_HDR_LIVE(f->me, f->my_life), *him = MK_HDR_LIVE(f->him, f->his_life);
    if (me == 0 || him == 0 || ++f->ticks > 120) return -1;
    float x = him->pos.value.x - f->was.x, z = him->pos.value.z - f->was.z, far = g_game_info.players[!f->side].pdata->state == 0x605 ? along(0.05f) : 0, went = sqrtf(x * x + z * z);
    f->was = him->pos.value;
    if (f->ticks > 3 && went < far * 0.5f) f->owed += far - went;
    float step = f->owed < along(0.1f) ? f->owed : along(0.1f), d;
    x = me->pos.value.x - him->pos.value.x; z = me->pos.value.z - him->pos.value.z; d = sqrtf(x * x + z * z);
    if (step > 0 && d > 0.01f) { me->pos.value.x += x / d * step; me->pos.value.z += z / d * step; f->owed -= step; }
    return 1;
}
static void hao_flings(void) {
    Fling* f = 0;
    if (_create_mkproc_generic_nostack(0xA05E, 0x20, p_fling, sizeof *f, &f) == 0 || f == 0) return;
    f->side = plyr_pdata->plyr_num; f->me = plyr_obj; f->my_life = plyr_obj->hdr.instance; f->him = him()->mirror_a; f->his_life = f->him->hdr.instance; f->was = f->him->pos.value; f->owed = 0; f->ticks = 0;
}
static void hao_claps(void) {
    Clap* c = 0;
    if (_create_mkproc_generic_nostack(0xA053, 0x20, p_clap, sizeof *c, &c) && c) {
        c->obj = plyr_obj; c->life = plyr_obj->hdr.instance; c->ticks = 0;
        flames_start(&c->hdr, &c->wind, c->a, WIND, art_slot(), "DA_SMOKE", 64, 16, 16, 4, -1000);
        flames_start(&c->hdr, &c->flash, c->b, 1, art_slot(), "DA_SPARK", 64, 16, 16, 4, -1000);
        flames_start(&c->hdr, &c->bits, c->c, SPLINTERS, art_slot(), "DA_25", 64, 16, 16, 2, -1000);
    }
    int near_him = collide_cylinder_vs_plyr(him(), &plyr_obj->pos.value, &plyr_obj->ang, 0.1f, 3), far = near_him || collide_cylinder_vs_plyr(him(), &plyr_obj->pos.value, &plyr_obj->ang, 0.1f, 4.5f);
    trial_state_collision_check(far, him()->pdata->plyr_num);
    if (far) { plyr_pdata->collision_result = 0; reaction_xfer_him(near_him ? 8 : CLAP_SOFT, (near_him ? 0.14f : 0.1f) * HIT, 0); if (plyr_pdata->collision_result == 0) plyr_pdata->collision_result = 1; }
    set_my_state(0x4206); set_my_secondary_state(0);
}
float hao_stomp(void) {
    trial_register_attack(plyr_pdata->plyr_num, 3, 0x32);
    set_my_state(0x3202); set_my_secondary_state(0x111);
    init_air_move();
    myvel_my_angle_y(0, 0.1f, 0.1f);
    attack_to_frame_x(plyr_pdata->animation_data[2], 22, 0.1f, 0.8f, 1.2f, 0x10001, 0x30008, 3);
    ani_to_frame_x_col(28, 13, 1, 0, STAMPED, 0.13f * HIT, 0);
    set_my_state(0x4206);
    if (plyr_pdata->collision_result) { if (plyr_pdata->collision_result == 2) set_my_secondary_state(0); stop_me(); ani_to_frame_x(84); }
    else {
        set_my_secondary_state(0); init_ground_move();
        shake_hit_voice(2, 0.02f, 9, their_shout(9));
        ani_to_frame_x(50);
    }
    return go(p_blend_to_stance_in_10);
}
static void computer_stomp(void) { go(hao_stomp); }
/* a red light runs round and round in the middle of his chest */
static void heart(void) {
    static const int bones[] = {0x1000, 0}; AnimPdata* beats = 0;
    MkObj* m = load_named_model_for_player("DA_5", plyr_pdata->plyr_num, 0x5007, 0);
    if (m == 0) return;
    if (build_bones_tbl(m, bones) == 0) { thing_gone(m); return; }
    m->light_flags = 16; insert_fgnd_mkobj(m); mk_insert(&m->hdr, &plyr_obj->child_list); obj_create_sobjs(m);
    BoneMatcherState* on = start_bone_matcher(plyr_obj, 9, m, 0, 0); MkSobj* light = obj_find_sobj_by_id(m, 1);
    if (on) on->flags.preserve_bone_matrix = 1;
    if (on && light) { on->clone_obj = light; on->clone_instance = light->hdr.instance; on->flags.copy_clone_matrix = 1; light->render_flags = 0x20002; }     /* the light that runs round in it, added to the picture */
    /* its picture is marked as nearly see-through (17 of 255), which the console does not look at when it adds this to the picture */
    RpAtomic* a = obj_get_1st_atomic(m); RwTexture* picture = a ? a->geometry->matList.materials[0]->texture : 0;
    if (picture && picture->raster && picture->raster->unk04) { unsigned char* dots = picture->raster->unk04; for (int i = 0; i < picture->raster->unk0C * picture->raster->unk10; i++) dots[4 * i + 3] = 255; }
    if (create_mkproc_anim(0x5002, p_animate, &beats) && beats) { beats->obj = m; beats->obj_instance = m->hdr.instance; set_anim_script(beats, plyr_pdata->animation_data[0], 0); beats->step = 1; }
}
