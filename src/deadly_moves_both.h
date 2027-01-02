/* Included by deadly_moves.c: Scorpion, Sub-Zero, Raiden, Kenshi, Li Mei and Bo' Rai Cho as they fight in Deadly Alliance. */

/* ---- what clings to a whole body, along its arms, legs and trunk ---- */

enum { ON_BODY = 360, SPARKLES = 0, GLOWS, FUMES_ON, ICE_UNDER, COLD_UNDER };
typedef struct Body { MkHdr hdr; MkObj* obj; unsigned int life; int kind, side; float left, holds; Cloud cloud; Flame flames[ON_BODY]; } Body;
static Vec on_body(MkObj* obj, int side, int i, float wide) {
    static const unsigned char from[2][12] = {{24, 7, 7, 4, 10, 15, 17, 8, 8, 5, 11, 17}, {15, 4, 4, 1, 10, 15, 21, 8, 8, 5, 11, 17}}, to[2][12] = {{20, 4, 4, 1, 7, 1, 21, 5, 5, 2, 8, 2}, {20, 7, 7, 4, 7, 1, 25, 5, 5, 2, 8, 2}};
    Vec a, b, at; get_bone_world_pos(obj, from[side & 1][i % 12], &a); get_bone_world_pos(obj, to[side & 1][i % 12], &b);
    interp_v3(&at, &a, &b, frand(1)); return wide > 0 ? around(at, wide) : at;
}
static float p_body(void) {
    Body* s = (Body*)pdata_of_proc(aproc);
    if (MK_HDR_LIVE(s->obj, s->life) == 0) return -1;
    if (s->left > 0) {
        static const struct { int many; float size, alpha; } born[] = {{24, 0.25f, 255}, {12, 0.7f, 150}, {12, 0.2f, 100}, {5, 0.5f, 255}, {8, 0.2f, 255}};
        for (int i = 0; i < born[s->kind].many; i++) {
            Flame* f = flame(&s->cloud, on_body(s->obj, s->side, i, s->kind == SPARKLES || s->kind == FUMES_ON ? 0.13f : 0), born[s->kind].size, 1000);
            f->alpha = born[s->kind].alpha;
            if (s->kind == SPARKLES || s->kind == GLOWS) f->angle = 0;
            if (s->kind == GLOWS) f->r = f->g = 150;
            if (s->kind == FUMES_ON) { f->speed.y = 0.005f; f->grow = 0.05f; }
            if (s->kind == ICE_UNDER) f->at.y = g_game_info.ground_height + 0.01f;
            if (s->kind == COLD_UNDER) { f->at.y = g_game_info.ground_height + 0.01f + frand(0.05f); f->speed.y = 0.04f; }
        }
        s->side ^= 1; s->left -= game_speed;
    }
    cloud_tick(&s->cloud);
    if (s->kind == SPARKLES || s->kind == GLOWS) {         /* these stay on him, somewhere else each time */
        for (int i = 0; i < s->cloud.count; i++) s->cloud.flame[i].at = on_body(s->obj, s->side, i, s->kind == SPARKLES ? 0.13f : 0);
        if (s->holds > 0) s->holds -= game_speed; else cloud_fades(&s->cloud, 10, 20);
    } else if (s->kind == FUMES_ON) {
        for (int i = 0; i < s->cloud.count; i++) if (s->cloud.flame[i].size > 0.5f) s->cloud.flame[i].grow = 0;
        cloud_fades(&s->cloud, 5, 15);
    } else cloud_fades(&s->cloud, s->kind == ICE_UNDER ? 25 : 15, 15);
    return s->left > 0 || s->cloud.count ? 1 : -1;
}
static void body_from(int slot, MkObj* obj, int kind, float ticks, float holds) {
    static const struct { const char* picture; int frames; float ticks; } how[] = {{"DA_SPARK", 16, 4}, {"DA_18", 1, 1}, {"DA_SMOKE", 16, 4}, {"DA_18", 1, 1}, {"DA_19", 1, 1}};
    Body* s = 0;
    if (_create_mkproc_generic_nostack(0xA055, 0x1F, p_body, sizeof *s, &s) == 0 || s == 0) return;
    s->obj = obj; s->life = obj->hdr.instance; s->kind = kind; s->side = 0; s->left = ticks; s->holds = holds;
    flames_start(&s->hdr, &s->cloud, s->flames, kind == SPARKLES ? 72 : kind == GLOWS ? 24 : ON_BODY, slot, how[kind].picture, how[kind].frames > 1 ? 64 : 0, how[kind].frames > 1 ? 16 : 0, how[kind].frames, how[kind].ticks, -1000);
    if (kind == ICE_UNDER) cloud_flat(&s->cloud);
}

static void body(MkObj* obj, int kind, float ticks, float holds) { body_from(art_slot(), obj, kind, ticks, holds); }

/* ---- Scorpion: the fire under the other, and the light behind his kick. His spear is the one of game/src/game/ncs.c ---- */

WeaponDefinition* deadly_spear_place(const PlyrPdata* who, int in_hand) {
    if (who->character_id != DA_SCORPION) return 0;
    const char* name = in_hand ? "spear_hand_desc" : "spear_hip_desc"; ScriptSlot* s = who->cmo;
    for (unsigned int i = 1; i <= s->max_table; i++) if (!strcmp(get_name_of_table(s, i), name)) return native_weapon(get_data_table(s, i));
    return 0;
}
int deadly_spear_noise(const PlyrPdata* who, int old) { if (who->character_id != DA_SCORPION) return 0; noise(old); return 1; }
extern float throw_spear(void);
static void computer_spear(void) { go(throw_spear); }

enum { BURST = 40, BLAST = 20 };
typedef struct Burst { MkHdr hdr; Vec at; float ticks; Cloud fire, blast; Flame a[BURST], b[BLAST]; } Burst;
static float p_burst(void) {
    Burst* s = (Burst*)pdata_of_proc(aproc);
    if (s->ticks < 21) for (int i = 0; i < 3; i++) {
        float turn = frand(6.2831853f), r = 0.005f + frand(0.01f); Vec v = {r * gxMathSin(turn), 0.06f + frand(0.06f), r * gxMathCos(turn)};
        Flame* f = flame(&s->fire, plus(s->at, v), 0.6f, 90); f->speed = v; f->grow = 1.2f / 91; f->angle = 0;
    }
    if (s->ticks < 10) for (int i = 0; i < 10; i++) {
        float turn = frand(6.2831853f); Vec v = {0.075f * gxMathSin(turn), 0, 0.075f * gxMathCos(turn)};
        Flame* f = flame(&s->blast, (Vec){s->at.x + v.x, s->at.y + 0.175f, s->at.z + v.z}, 0.35f, 60); f->speed = v; f->grow = 0.7f / 61; f->alpha = 128; f->g = 239; f->b = 128;
    }
    s->ticks += game_speed;
    for (int i = 0; i < s->fire.count; i++) s->fire.flame[i].speed.y -= along(0.0003f);
    cloud_fades(&s->fire, 255.0f / 91, 3); cloud_fades(&s->blast, 128.0f / 61, 3); cloud_tick(&s->fire); cloud_tick(&s->blast);
    return s->ticks < 21 || s->fire.count || s->blast.count ? 1 : -1;
}
static void summoned_fire(void) {
    Burst* s = 0;
    if (_create_mkproc_generic_nostack(0xA056, 0x1F, p_burst, sizeof *s, &s) == 0 || s == 0) return;
    s->at = (Vec){plyr_pdata->summon_position_x, g_game_info.ground_height, plyr_pdata->summon_position_z}; s->ticks = 0;
    flames_start(&s->hdr, &s->fire, s->a, BURST, art_slot(), "DA_20", 64, 16, 16, 2, -1000);
    flames_start(&s->hdr, &s->blast, s->b, BLAST, art_slot(), "DA_21", 64, 16, 16, 3, -1000);
    noise(150);
}
static void summoned_hits(void) {
    float x = his_obj->pos.value.x - plyr_pdata->summon_position_x, z = his_obj->pos.value.z - plyr_pdata->summon_position_z;
    if (his_pdata->state_flags.projectile_invulnerable) return;
    int hits = local_collision_allowed(plyr_pdata) && x * x + z * z < 0.25f;
    trial_state_collision_check(hits, his_pdata->plyr_num);
    if (hits) reaction_xfer_him(0xB3, 0.13f * HIT, 2);
}
static void scorpion_says(void) { noise(151); }
static void flame_kick(void) { for (int foot = 10; foot < 12; foot++) smoke_on(plyr_obj, foot, (Puffs){"DA_21", 16, 1, 0.4f, 5, 0.005f, 35}); }

/* ---- Sub-Zero: the ball of ice, the cold around him, the slide on ice ---- */

static RpAtomic* wears(RpAtomic* a, void* picture) { for (int i = 0; i < a->geometry->matList.numMaterials; i++) RpMaterialSetTexture(a->geometry->matList.materials[i], picture); return a; }
static MkObj* thing_of(Tra* t) { return MK_HDR_LIVE(t->thing, t->thing_life); }
static void carries(Tra* t, MkObj* m) { if (m) { t->thing = m; t->thing_life = m->hdr.instance; m->pos.value = t->at; m->ang = (Vec){0, t->obj->ang.y, 0}; mk_insert(&m->hdr, &aproc->pdata_list_b); } }

enum { COLD_MIST = 240, COLD_TAIL = 148, COLD_BITS = 80 };
static Vec out_of(float least, float most) {        /* somewhere around, that far away */
    Vec way = around((Vec){0, 0, 0}, 1); normalize_v3(&way); scale_v3(&way, &way, least + frand(most - least)); return way;
}
static float left_of(const Flame* f, float whole) { return f->age < whole ? 1 : f->age >= f->life ? 0 : 1 - (f->age - whole) / (f->life - whole); }
typedef struct Cold { MkHdr hdr; MkObj* ball; unsigned int life; Vec at, way; float bits, ticks; int hits; Cloud mist, tail, bit; Flame a[COLD_MIST], b[COLD_TAIL], c[COLD_BITS]; } Cold;
static float p_cold(void) {
    Cold* s = (Cold*)pdata_of_proc(aproc); MkObj* ball = MK_HDR_LIVE(s->ball, s->life);
    if (ball) {
        s->at = ball->pos.value; s->hits = ball->flags.hidden;
        for (int i = 0; i < 8; i++) flame(&s->mist, plus(s->at, out_of(0.05f, 0.2f)), 0.28f, 30)->speed = out_of(0.005f, 0.02f);
        for (int i = 0; i < 2; i++) { Flame* f = flame(&s->tail, plus(s->at, out_of(0.05f, 0.15f)), 0.1f, 240); f->r = 95; f->g = 230; f->b = 247; f->speed = out_of(0.005f, 0.01f); }
    }
    if ((ball == 0 || s->hits) && s->bits < 4) {    /* they fly on past him */
        s->ball = 0; s->bits += game_speed;
        for (int i = 0; i < 20; i++) flame(&s->bit, around(s->at, 0.2f), 0.2f, 60)->speed = plus(s->way, around((Vec){0, 0, 0}, 0.08f));
    }
    s->ticks += game_speed;
    for (int i = 0; i < s->mist.count; i++) { Flame* f = &s->mist.flame[i]; f->at.y += along(0.0003f * s->ticks); f->size = 0.28f * left_of(f, 9); f->alpha = 50 * left_of(f, 9); }
    for (int i = 0; i < s->tail.count; i++) { Flame* f = &s->tail.flame[i]; f->at.y -= along(0.0003f * s->ticks); f->alpha = 76 * left_of(f, 192); }
    for (int i = 0; i < s->bit.count; i++) { Flame* f = &s->bit.flame[i]; f->size *= 1 - along(0.05f); if (f->size < 0.07f) f->life = 0; }
    cloud_tick(&s->mist); cloud_tick(&s->tail); cloud_tick(&s->bit);
    return s->ball || s->mist.count || s->tail.count || s->bit.count ? 1 : -1;
}
static void cold_behind(MkObj* ball, Vec way, int slot) {
    Cold* s = 0;
    if (_create_mkproc_generic_nostack(0xA057, 0x1F, p_cold, sizeof *s, &s) == 0 || s == 0) return;
    s->ball = ball; s->life = ball->hdr.instance; s->at = ball->pos.value; s->way = way; s->bits = s->ticks = 0; s->hits = 0;
    flames_start(&s->hdr, &s->mist, s->a, COLD_MIST, slot, "DA_19", 0, 0, 1, 1, -2000);
    flames_start(&s->hdr, &s->tail, s->b, COLD_TAIL, slot, "DA_21", 0, 0, 1, 1, -2000);
    flames_start(&s->hdr, &s->bit, s->c, COLD_BITS, slot, "DA_22", 64, 16, 16, 2, -2000);
}
extern int is_plyr_blocking(PlyrPdata* player);
extern void configure_iceball(MkObj* iceball);
static void iceball_moves(Tra* t) {
    MkObj* m = thing_of(t);
    if (t->state == WAITS) {
        t->state = FLIES; t->life = 120; t->speed = facing(t->obj, 0.14f);
        m = own_thing(t->me, "DA_5", 0x600B, 1.3f);
        if (m == 0) return;
        carries(t, m); m->ang.y += 1.57f; configure_iceball(m); cold_behind(m, t->speed, get_shared_art_section_for_plyr_pdata(t->me));
    }
    if (t->state == SPENT) return;
    flies(t); if (m) { m->pos.value = t->at; update_mkobj(m); }
}
static void iceball_lands(Tra* t) { thing_gone(thing_of(t)); t->thing = 0; t->life = 2; }
static void iceball(void) {
    Tra* t = throws(am_i_flipped() ? HAND_R : HAND_L, FROZEN, 0, 0.2f, 120, 0, iceball_moves);
    if (t) { t->offset = (Vec){0, 0, 0}; t->bursts = iceball_lands; }
}

enum { DRAWN = 100 };
typedef struct Drawn { MkHdr hdr; MkObj* obj; unsigned int life; int bone; float left; Cloud cloud; Flame flames[DRAWN]; } Drawn;
static float p_drawn(void) {                        /* light that comes together in his hand */
    Drawn* s = (Drawn*)pdata_of_proc(aproc); Vec hand;
    if (MK_HDR_LIVE(s->obj, s->life) == 0) return -1;
    get_bone_world_pos(s->obj, s->bone, &hand);
    for (int i = 0; i < 10 && s->left > 0; i++, s->left--) { Flame* f = flame(&s->cloud, plus(hand, out_of(1.3f, 1.3f)), 0.1f, 30); f->r = f->g = 150; }
    for (int i = 0; i < s->cloud.count; i++) { Flame* f = &s->cloud.flame[i]; interp_v3(&f->at, &hand, &f->at, along(0.15f)); f->alpha = 255 * left_of(f, 18); }
    cloud_tick(&s->cloud);
    return s->left > 0 || s->cloud.count ? 1 : -1;
}
static void draws_cold(void) {
    Drawn* s = 0;
    if (_create_mkproc_generic_nostack(0xA058, 0x1F, p_drawn, sizeof *s, &s) == 0 || s == 0) return;
    s->obj = plyr_obj; s->life = plyr_obj->hdr.instance; s->bone = am_i_flipped() ? HAND_R : HAND_L; s->left = DRAWN;
    flames_start(&s->hdr, &s->cloud, s->flames, DRAWN, art_slot(), "DA_21", 0, 0, 1, 1, -2000);
}
/* His breath, for 45 ticks out of 105. The cold that comes off his arms is in src/outfits.c: both games' Sub-Zero have it in these clothes. */
enum { BREATH_OUT = 100 };
typedef struct Chill { MkHdr hdr; MkObj* obj; unsigned int life; PlyrPdata* me; float ticks; Cloud cloud; Flame flames[BREATH_OUT]; } Chill;
static float p_chill(void) {
    Chill* s = (Chill*)pdata_of_proc(aproc);
    if (MK_HDR_LIVE(s->obj, s->life) == 0) return -1;
    if (s->me->state != 0x4200 && s->me->state != 0x4203 && !s->obj->flags.hidden) {
        if ((s->ticks += game_speed) > 105) s->ticks = 0;
        RwMatrix m = bone_frame(s->obj, 16); const RwMatrix* b = &m;
        for (int i = 0; i < 2 && s->ticks <= 45; i++) {
            Flame* f = flame(&s->cloud, plus(*(Vec*)&b->pos, turned(b, 0, 0.05f, 0.13f)), 0.01f, 46);
            f->speed = turned(b, -0.001f + frand(0.003f), -0.004f + frand(0.002f), 0.002f + frand(0.002f)); f->r = f->g = f->b = 200;
        }
    }
    for (int i = 0; i < s->cloud.count; i++) { Flame* f = &s->cloud.flame[i]; f->size = 0.01f + 0.1f * f->age / 46; f->alpha = 3 + 97 * (1 - f->age / 46); }
    cloud_tick(&s->cloud);
    return 1;
}
static void chill(void) {
    Chill* s = 0;
    if (_create_mkproc_generic_nostack(0xA060, 0x1F, p_chill, sizeof *s, &s) == 0 || s == 0) return;
    s->obj = plyr_obj; s->life = plyr_obj->hdr.instance; s->me = plyr_pdata; s->ticks = 0;
    flames_start(&s->hdr, &s->cloud, s->flames, BREATH_OUT, art_slot(), "DA_MIST", 0, 0, 1, 1, -1000);
}
float throw_ice(void) {
    trial_register_attack(plyr_pdata->plyr_num, 3, 0x33);
    noise(161);
    blend_to_ani(plyr_pdata->animation_data[5], 3, 0.1f);
    set_ani_speed(2);
    ani_to_end();
    plyr_pdata->shared_attack_until = exec_tick_ctr + 7; plyr_pdata->attack_counter++;
    set_my_state(0x1200);
    set_my_secondary_state(0x101);
    draws_cold();
    blend_to_ani(plyr_pdata->animation_data[7], 3, 0.1f);
    set_ani_speed(1.5f);
    ani_to_frame_x(18);
    noise(161);
    iceball();
    ani_to_end();
    blend_to_ani(plyr_pdata->animation_data[8], 0, 0.1f);
    ani_loop_more_frames(20);
    blend_to_ani(plyr_pdata->animation_data[9], 3, 0.1f);
    ani_to_blend_frame(15);
    blend_to_stance(0.15f);
    disable_this_move_exec(0x1205, 100);
    return go(j_exit);
}
static void computer_ice(void) { go(throw_ice); }

/* Cold air gathers around him and freezes who comes near. */
enum { CHARGE = 240 };
typedef struct Charge { MkHdr hdr; PlyrPdata* me; MkObj* obj; unsigned int life; float left; Cloud cloud; Flame flames[CHARGE]; } Charge;
static float p_charge(void) {
    Charge* s = (Charge*)pdata_of_proc(aproc);
    if (MK_HDR_LIVE(s->obj, s->life) == 0) return -1;
    if ((s->me->collision_result > 0 || s->me->secondary_state != 0x103) && s->left > 0) s->left = 0;
    if (s->left > 0) {
        s->left -= game_speed;
        for (int i = 0; i < 5; i++) {
            Flame* f = flame(&s->cloud, around(s->obj->pos.value, 0.1f), 0.35f, 100); f->at.y += 0.4f; f->speed = around((Vec){0, 0, 0}, 0.03f); f->grow = -0.005f;
        }
    }
    for (int i = 0; i < s->cloud.count; i++) if (s->cloud.flame[i].size < 0.15f) s->cloud.flame[i].grow = 0;
    cloud_fades(&s->cloud, 5, 15); cloud_tick(&s->cloud);
    return s->left > 0 || s->cloud.count ? 1 : -1;
}
static void charges(void) {
    Charge* s = 0;
    if (_create_mkproc_generic_nostack(0xA059, 0x1F, p_charge, sizeof *s, &s) == 0 || s == 0) return;
    s->me = plyr_pdata; s->obj = plyr_obj; s->life = plyr_obj->hdr.instance; s->left = 200;
    flames_start(&s->hdr, &s->cloud, s->flames, CHARGE, art_slot(), "DA_19", 0, 0, 1, 1, -1000);
    shake_camera(20, 0.008f);
}
float shaker(void) {
    trial_register_attack(plyr_pdata->plyr_num, 3, 0x34);
    set_my_secondary_state(0x103);
    set_my_state(0x1200);
    attack_to_frame_x(plyr_pdata->animation_data[1], 17, 0.1f, 1, 1, 0x10000, 0x120008, 3);
    noise(163);
    blend_to_ani(plyr_pdata->animation_data[2], 0, 0.1f);
    set_ani_speed(1.3f);
    charges();
    plyr_pdata->collision_result = -1;
    ani_to_frame_x_col(15, 10, 2, 0.2f, FROZEN, 0, 0);
    for (int i = 1; i < 8 && plyr_pdata->collision_result <= 0; i++) {
        trial_register_attack(plyr_pdata->plyr_num, 3, 0x34);
        plyr_pdata->collision_result = -1;
        glitch_to_ani(plyr_pdata->animation_data[2], 0);
        set_ani_speed(1.3f);
        ani_to_frame_x_col(15, 10, 2, 0.2f, FROZEN, 0, 0);
    }
    trial_clear_provision();
    set_my_secondary_state(0);
    blend_to_ani(plyr_pdata->animation_data[3], 0, 0.1f);
    set_ani_speed(0.75f);
    ani_to_blend_frame(10);
    disable_this_move_exec(0x1205, 100);
    blend_to_stance(0.1f);
    return go(j_exit);
}
static void computer_shaker(void) { go(shaker); }

enum { TRACK = 120, HAZE = 240 };
typedef struct Slick { MkHdr hdr; MkObj* obj; unsigned int life; float left; Cloud ice, haze; Flame a[TRACK], b[HAZE]; } Slick;
static float p_slick(void) {                        /* ice where his feet have been */
    Slick* s = (Slick*)pdata_of_proc(aproc);
    if (MK_HDR_LIVE(s->obj, s->life) == 0) return -1;
    if (s->left > 0) {
        s->left -= game_speed;
        for (int foot = 10; foot < 12; foot++) {
            Vec at; get_bone_world_pos(s->obj, foot, &at);
            if (at.y > g_game_info.ground_height + 0.35f) continue;
            at.y = g_game_info.ground_height + 0.01f;
            flame(&s->ice, at, 0.75f, 60);
            for (int i = 0; i < 4; i++) { Vec by = around(at, 0.12f); by.y = at.y + frand(0.1f); Flame* f = flame(&s->haze, by, 0.4f, 60); f->alpha = 100; f->speed = around((Vec){0, 0.004f, 0}, 0.004f); }
        }
    }
    cloud_fades(&s->ice, 4.2f, 5); cloud_fades(&s->haze, 1.7f, 5); cloud_tick(&s->ice); cloud_tick(&s->haze);
    return s->left > 0 || s->ice.count || s->haze.count ? 1 : -1;
}
static void slides_on_ice(void) {
    Slick* s = 0;
    if (_create_mkproc_generic_nostack(0xA05A, 0x1F, p_slick, sizeof *s, &s) == 0 || s == 0) return;
    s->obj = plyr_obj; s->life = plyr_obj->hdr.instance; s->left = 30;
    flames_start(&s->hdr, &s->ice, s->a, TRACK, art_slot(), "DA_18", 0, 0, 1, 1, -2000); cloud_flat(&s->ice);
    flames_start(&s->hdr, &s->haze, s->b, HAZE, art_slot(), "DA_19", 0, 0, 1, 1, -2000);
}
static void surfs(void) { body(plyr_pdata->his_obj, ICE_UNDER, 90, 0); body(plyr_pdata->his_obj, COLD_UNDER, 90, 0); }
static int touches(int region) {
    if (his_pdata->collision_disabled) return 0;
    set_plyr_attack_region(region, 1, 0);
    return collide_plyr_vs_plyr() == 1;
}
static void propels(void) {
    int me = plyr_pdata == g_game_info.plyr0.pdata;
    plyr_pdata->collision_result = 0;
    start_plyr_attack(0);
    for (int i = 0; i < 20; i++, rest(1)) {
        if (!touches(7)) continue;
        int blocks = is_plyr_blocking(his_pdata);
        trial_state_collision_check(1, me);
        plyr_pdata->collision_result = 1; reaction_xfer_him(8, 0.12f * HIT, 4);
        stop_me();
        rest(blocks ? 16 : 8);
        break;
    }
    if (plyr_pdata->collision_result == 0) trial_state_collision_check(0, me);
    xfer_proc(plyr_anim_proc, p_anim_idle);
}

/* ---- Raiden: lightning from his hand, and all over whom he holds ---- */

/* Deadly Alliance sees two bodies in each other a tick later than Deception, so his step in throws the other a good step back before the lightning leaves the hand,
   and it hits. Here he is still beside the hand then, and it would begin behind him: if he is on his way back, what counts is the hand itself.
   Against a wall he can't go back, and there it misses in Deadly Alliance as well. */
static int goes_back(Tra* t) {
    if (MK_HDR_LIVE(t->his_obj, t->his_life) == 0) return 0;
    Vec to = t->his_obj->pos.value, from = t->obj->pos.value; float x = to.x - t->there.x, z = to.z - t->there.z, ax = to.x - from.x, az = to.z - from.z, moved = sqrtf(x * x + z * z);
    return moved > 0.008f * game_speed && x * ax + z * az > 0.95f * moved * sqrtf(ax * ax + az * az);
}
static int bolt_meets(Tra* t) {
    Vec *mine = &t->obj->pos.value, *his = &t->his_obj->pos.value; int way = simple_3d_projectile_collision(mine, his, &t->at, 0, t->radius, 225, 0);
    if (way != 0 && t->left && simple_3d_projectile_collision(mine, his, &t->base, 0, t->radius, 225, 0) == 0) { t->at = t->base; way = 0; }
    t->left = 0; return way;
}
static void bolt_moves(Tra* t) {
    MkObj* m = thing_of(t);
    if (t->state == WAITS) {
        if (t->ticks < 2) { if (MK_HDR_LIVE(t->his_obj, t->his_life)) t->there = t->his_obj->pos.value; return; }
        t->base = t->at; t->left = goes_back(t);
        t->state = FLIES; t->life = 120; t->speed = facing(t->obj, 0.2f);
        m = own_thing(t->me, "DA_7", 0x600B, 1.4f);
        if (m) carries(t, m);
    }
    if (t->state != SPENT) {
        flies(t);
        if (m) {
            char name[8] = "DA_28"; name[4] = "890123"[(int)(t->turn += along(0.8f)) % 6]; if (name[4] < '8') name[3] = '3';
            RwTexture* now = load_named_tga_from_slot(get_shared_art_section_for_plyr_pdata(t->me), name);
            if (now) RpClumpForAllAtomics(m->clumps[0], wears, now);
            m->pos.value = t->at; update_mkobj(m);
        }
        for (int i = 0; i < 2; i++) flame(&t->fire, around(t->at, 0.1f), 0.25f, 60)->angle = 0;
    }
    cloud_fades(&t->fire, 10, 20);
}
static void bolt_lands(Tra* t) {
    if (!t->blocked) body_from(get_shared_art_section_for_plyr_pdata(t->me), t->his_obj, SPARKLES, 3, 30);
    thing_gone(thing_of(t)); t->thing = 0; t->life = 40;
    for (int i = 0; i < 30; i++) { Flame* f = flame(&t->fire, plus(t->at, (Vec){frand(0.1f), frand(0.1f), frand(0.1f)}), 0.25f, 60); f->speed = around((Vec){0, 0, 0}, 0.1f); f->angle = 0; }
}
static void bolt(void) {
    Tra* t = throws(am_i_flipped() ? HAND_R : HAND_L, PROJECTILE_HIT, 0.13f, 0.12f, 120, 0, bolt_moves);
    if (t == 0) return;
    t->offset = (Vec){0, 0, 0}; t->duckable = 1; t->bursts = bolt_lands; t->meets = bolt_meets;
    tra_flames(t, "DA_SPARK", 64, 16, 16, 4, 0);
}
static void lit_both(float ticks) { body(plyr_obj, SPARKLES, 3, ticks); body(plyr_pdata->his_obj, SPARKLES, 3, ticks); }
static void lit_touch(void) { lit_both(60); }
static void lit_throw(void) { lit_both(70); }
static void lit_self(void) { body(plyr_obj, SPARKLES, 3, 20); }

/* ---- Kenshi: his mind pushes, throws and slams the other ---- */

typedef struct Mind { MkHdr hdr; MkObj* obj; unsigned int life; int bone[3]; float left; Cloud cloud; Flame flames[3]; } Mind;
static float p_mind(void) {
    Mind* s = (Mind*)pdata_of_proc(aproc);
    if (MK_HDR_LIVE(s->obj, s->life) == 0) return -1;
    for (int i = 0; i < s->cloud.count; i++) { Flame* f = &s->cloud.flame[i]; if (f->falls < 3) { get_bone_world_pos(s->obj, s->bone[f->falls], &f->at); if (f->falls == 0) f->at.y += 0.1f; } }
    if (s->left > 0) s->left -= game_speed; else cloud_fades(&s->cloud, 10, 20);
    cloud_tick(&s->cloud);
    return s->cloud.count ? 1 : -1;
}
static void mind(int hands, float ticks) {
    Mind* s = 0;
    if (_create_mkproc_generic_nostack(0xA05B, 0x1F, p_mind, sizeof *s, &s) == 0 || s == 0) return;
    s->obj = plyr_obj; s->life = plyr_obj->hdr.instance; s->left = ticks; s->bone[0] = 16; s->bone[1] = hands == 2 || am_i_flipped() ? 39 : 38; s->bone[2] = 38;
    flames_start(&s->hdr, &s->cloud, s->flames, 3, art_slot(), "DA_18", 0, 0, 1, 1, -1000);
    for (int i = 0; i <= hands; i++) { Flame* f = flame(&s->cloud, plyr_obj->pos.value, i ? 0.4f : 0.8f, 10000); f->alpha = 150; f->r = f->g = 150; f->angle = 0; f->falls = i; }
}
static void mind_lets_go(void) {
    for (MkPtr* p = active_proc_list; p; p = p->next) { MkProc* q = (MkProc*)p->hdr; if (q->pid == 0xA05B) { Mind* s = (Mind*)pdata_of_proc(q); if (s && s->obj == plyr_obj && s->left > 40) s->left = 40; } }
}
static int mind_reaches(int reaction, float harm, int kind) {
    if (!local_collision_allowed(plyr_pdata) || !collide_cylinder_vs_plyr(him(), &plyr_obj->pos.value, &plyr_obj->ang, 0.2f, 3.5f)) return 0;
    trial_state_collision_check(1, plyr_pdata == g_game_info.plyr0.pdata);
    plyr_pdata->collision_result = is_plyr_blocking(his_pdata) ? 2 : 1;
    reaction_xfer_him(reaction, harm * HIT, kind);
    return 1;
}
enum { MIND_LIFTS = 166, MIND_THROWS, MIND_PUSHES = 170, MIND_SLAMS = 181 };
float mind_push(void) {
    trial_increment_state_value(plyr_pdata->plyr_num, 7, 0);
    plyr_pdata->block_requirement = 0;
    set_my_secondary_state(0x10D);
    trial_register_attack(plyr_pdata->plyr_num, 3, 0x34);
    init_ground_move();
    noise(176);
    plyr_pdata->collision_result = 0;
    blend_to_ani(plyr_pdata->animation_data[0], 3, 0.1f);
    ani_to_end();
    blend_to_ani(plyr_pdata->animation_data[1], 3, 0.1f);
    mind(1, 20);
    for (int i = 0; i < 20 && !mind_reaches(MIND_PUSHES, 0.12f, 4); i++) { ani_1_frame(); rest(1); }
    if (plyr_pdata->collision_result == 0) trial_state_collision_check(0, plyr_pdata == g_game_info.plyr0.pdata);
    set_my_state(0x4206);
    ani_loop_more_frames(20);
    blend_to_ani(plyr_pdata->animation_data[2], 3, 0.1f);
    plyr_pdata->script_exit_value_int = 0;
    return to_stance(15);
}
float mind_throw(void) {
    trial_increment_state_value(plyr_pdata->plyr_num, 7, 0);
    plyr_pdata->block_requirement = 0;
    set_my_secondary_state(0x10D);
    trial_register_attack(plyr_pdata->plyr_num, 3, 0x33);
    mind(2, 100);
    noise(176);
    plyr_pdata->collision_result = 0;
    blend_to_ani(plyr_pdata->animation_data[6], 3, 0.1f);
    set_ani_speed(1.5f);
    ani_to_frame_x(20);
    for (int i = 0; i < 4; i++) {
        if (mind_reaches(MIND_LIFTS, 0, 4)) { noise(174); if (plyr_pdata->collision_result == 1) body(his_obj, GLOWS, 2, 100); break; }
        rest(1); ani_1_frame();
    }
    ani_to_end();
    if (plyr_pdata->collision_result == 1) {
        special_move_cam_setup(0.35f, 6, 2, -2.67f, 0.2f, 1, 70, 0);
        blend_to_ani(plyr_pdata->animation_data[7], 3, 0.1f);
        ani_loop_more_frames(30);
        init_3d_move();
        blend_to_ani(plyr_pdata->animation_data[8], 3, 0.1f);
        ani_to_frame_x(12);
        noise(175);
        reaction_xfer_him(MIND_THROWS, 0, 2);
        ani_to_blend_frame(20);
        blend_to_stance(0.05f);
        return go(j_exit);
    }
    if (plyr_pdata->collision_result == 0) trial_state_collision_check(0, plyr_pdata->plyr_num);
    mind_lets_go();
    set_my_secondary_state(0);
    set_my_state(0x4206);
    ani_to_end();
    blend_to_ani(plyr_pdata->animation_data[7], 3, 0.1f);
    ani_loop_more_frames(50);
    blend_to_stance(0.05f);
    return go(j_exit);
}
static void computer_push(void) { go(mind_push); }
static void computer_throw(void) { go(mind_throw); }
static void mind_glows(void) { mind(1, 60); }
static void mind_slam(void) {
    for (int i = 0; i < 4; i++) {
        if (collide_cylinder_vs_plyr(him(), &plyr_obj->pos.value, &plyr_obj->ang, 0.5f, 3)) {
            trial_state_collision_check(1, plyr_pdata == g_game_info.plyr0.pdata);
            plyr_pdata->collision_result = is_plyr_blocking(his_pdata) || (his_obj->pos_vel.y != 0 && his_obj->gravity != 0) ? 2 : 1;
            reaction_xfer_him(MIND_SLAMS, 0, 4);
            if (plyr_pdata->collision_result == 1) { special_move_cam_setup(1.57f, 3, 1, -1.17f, -0.25f, 20, 70, 0); body(his_obj, GLOWS, 2, 60); noise_later(174, 2); noise_later(409, 50); }
            return;
        }
        rest(1); ani_1_frame();
    }
    plyr_pdata->collision_result = 0; noise(176);
    trial_state_collision_check(0, his_pdata->plyr_num);
}

/* ---- Li Mei: a star that sparkles ---- */

static void star_moves(Tra* t) {
    if (t->state == WAITS) {
        if (t->ticks == 1) flame(&t->ball, t->at, 0.8f, 1000)->angle = 0;
        if (t->ticks < 3) { t->ball.flame->at = t->at; return; }
        t->state = FLIES; t->life = 200; t->speed = facing(t->obj, 0.15f); noise(320);
    }
    if (t->ball.count) {
        flies(t); Flame* f = t->ball.flame; f->at = t->at; f->angle += along(0.2f); if ((f->size += along(0.05f)) > 0.9f) f->size = 0.9f;
        for (int i = 0; i < 5; i++) {
            Vec at = t->at; v3_x_v_add_v3(&at, &t->speed, -1.3f);
            f = flame(&t->fire, around(at, 0.08f), 0.2f, 120); f->speed = (Vec){sfrand(0.015f), -0.01f + sfrand(0.02f), sfrand(0.015f)}; f->g = f->b = 200; f->fade = 0.96f;
        }
    }
    for (int i = 0; i < t->fire.count; i++) { Flame* f = &t->fire.flame[i]; if (f->at.y < g_game_info.ground_height + 0.05f) { f->at.y = g_game_info.ground_height + 0.05f; f->speed = (Vec){0, 0, 0}; } }
    cloud_fades(&t->fire, t->ball.count ? 2 : 8, 20);
}
static void star_lands(Tra* t) {
    t->ball.count = 0; t->life = 65;
    if (t->fire.count > 100) t->fire.count = 100;
    for (int i = 0; i < 120; i++) { Flame* f = flame(&t->fire, t->at, 0.3f, 60); f->speed = around((Vec){0, 0, 0}, 0.13f); f->g = f->b = 200; }
}
static void star(void) {
    Tra* t = throws(am_i_flipped() ? 0x1B : 0x1A, PROJECTILE_HIT, 0.11f, 0.3f, 200, 0, star_moves);
    if (t == 0) return;
    t->offset = (Vec){0, 0, 0}; t->duckable = 1; t->bursts = star_lands;
    flames_start(&t->hdr, &t->fire, t->flames, SPARKS + 20, art_slot(), "DA_SPARK", 64, 16, 16, 4, -1000);
    flames_start(&t->hdr, &t->ball, t->glow, 1, art_slot(), "DA_5", 128, 64, 4, 5, -2000);
}

/* ---- Bo' Rai Cho: his belly, his foot, and what comes up ---- */

enum { STREAM = 250, POOL = 55, LUMPS = 18, STEAMS = 90, PUDDLE = 192 };
typedef struct Sick { MkHdr hdr; MkObj* obj; unsigned int life; float ticks, lies; Vec at; Cloud stream, pool, lumps, steam; Flame a[STREAM], b[POOL], c[LUMPS], d[STEAMS]; } Sick;
static Vec ring(Vec at, float wide) { float turn = frand(6.2831853f), r = frand(wide); return (Vec){at.x + r * gxMathSin(turn), g_game_info.ground_height + 0.01f, at.z + r * gxMathCos(turn)}; }
static float p_sick(void) {
    Sick* s = (Sick*)pdata_of_proc(aproc); MkObj* obj = MK_HDR_LIVE(s->obj, s->life); float floor = g_game_info.ground_height;
    if (obj && s->ticks < 27) {
        RwMatrix head = bone_frame(obj, 16); Vec at = {head.pos.x, head.pos.y, head.pos.z};
        for (int i = 0; i < 10; i++) {
            Flame* f = flame(&s->stream, around(at, 0.005f), randu0(10) ? 0.125f * (0.9f + frand(0.05f)) : 0.05f, 100);
            f->speed = turned(&head, sfrand(0.02f), 0.01f, 0.07f + frand(0.02f)); f->alpha = 175;
        }
    }
    for (int i = 0; i < s->stream.count; i++) {
        Flame* f = &s->stream.flame[i];
        f->speed.y -= along(0.008f); if ((f->size *= 1.06f) > 0.2f) f->size = 0.2f;
        if (f->at.y > floor) continue;
        if (s->lies == 0) { s->lies = 1; s->at = f->at; }
        s->stream.flame[i--] = s->stream.flame[--s->stream.count];
    }
    if (s->lies > 0) {
        if (s->lies < 20) for (int i = 0; i < 5; i++) flame(&s->pool, ring(s->at, 0.7f), 0.07f, 1000);
        if (s->lies < 10) for (int i = 0; i < 2; i++) { Flame* f = flame(&s->lumps, ring(s->at, 0.7f), 0.09f + sfrand(0.02f), 1000); f->speed = (Vec){sfrand(0.04f), 0.1f, sfrand(0.04f)}; }
        if (s->lies < 120) for (int i = 0; i < 2; i++) { Flame* f = flame(&s->steam, ring(s->at, 0.7f), 0.1f, 200); f->r = 215; f->g = 159; f->b = 103; f->speed.y = 0.005f; f->grow = 0.02f; }
        s->lies += game_speed;
    }
    for (int i = 0; i < s->pool.count; i++) { Flame* f = &s->pool.flame[i]; if ((f->size *= 1 + along(0.2f)) > 0.75f) f->size = 0.75f; }
    for (int i = 0; i < s->lumps.count; i++) { Flame* f = &s->lumps.flame[i]; if (f->at.y <= floor && f->speed.y < 0) { f->at.y = floor + 0.01f; f->speed = (Vec){f->speed.x * 0.3f, f->speed.y < -0.04f ? -0.3f * f->speed.y : 0, f->speed.z * 0.3f}; } else if (f->at.y > floor + 0.011f || f->speed.y > 0) f->speed.y -= along(0.009f); }
    for (int i = 0; i < s->steam.count; i++) if (s->steam.flame[i].size > 0.3f) s->steam.flame[i].grow = 0;
    if (s->lies > 100) { cloud_fades(&s->pool, 2, 5); cloud_fades(&s->lumps, 2, 5); }
    cloud_fades(&s->steam, 5, 15);
    s->ticks += game_speed;
    cloud_tick(&s->stream); cloud_tick(&s->pool); cloud_tick(&s->lumps); cloud_tick(&s->steam);
    return s->ticks < 60 || s->stream.count || s->pool.count || s->steam.count ? 1 : -1;
}
static void sick(void) {
    Sick* s = 0;
    if (_create_mkproc_generic_nostack(0xA05C, 0x1F, p_sick, sizeof *s, &s) == 0 || s == 0) return;
    s->obj = plyr_obj; s->life = plyr_obj->hdr.instance; s->ticks = s->lies = 0;
    flames_start(&s->hdr, &s->pool, s->b, POOL, art_slot(), "DA_18", 0, 0, 1, 1, 50); cloud_flat(&s->pool);
    flames_start(&s->hdr, &s->stream, s->a, STREAM, art_slot(), "DA_17", 64, 16, 16, 2, -1000);
    flames_start(&s->hdr, &s->lumps, s->c, LUMPS, art_slot(), "DA_19", 64, 16, 16, 4, -1000);
    flames_start(&s->hdr, &s->steam, s->d, STEAMS, art_slot(), "DA_SMOKE", 64, 16, 16, 3, -1000);
}
/* On its way it is a blow without strength; for the rest of its life it lies there, and who steps in it slips. */
static void puddle_moves(Tra* t) {
    if (t->state == WAITS) {
        Vec way = facing(t->obj, 1.85f);
        t->base = (Vec){t->obj->pos.value.x + way.x, g_game_info.ground_height, t->obj->pos.value.z + way.z};
        t->speed = (Vec){(t->base.x - t->at.x) / 30, (t->base.y - t->at.y) / 30, (t->base.z - t->at.z) / 30}; t->state = FLIES; t->life = 210; t->turn = 0;
    }
    if (t->state != FLIES && t->state != PASSED) return;
    if ((t->turn += game_speed) < 30) flies(t); else { t->at = t->base; t->reaction = PUDDLE; }
}
static int puddle_meets(Tra* t) { static const Vec none = {0, 0, 0}; return collide_cylinder_vs_plyr(t->me == g_game_info.plyr0.pdata ? &g_game_info.plyr1 : &g_game_info.plyr0, &t->at, &none, t->radius, 0.3f) ? 0 : 4; }
static void puddle_ends(Tra* t) { t->life = 0; }
static void puddle(void) {
    Tra* t = throws(16, 0, 0, 0.5f, 210, 0, puddle_moves);
    if (t) { t->offset = (Vec){0, 0, 0.1f}; t->reaction = 0; t->meets = puddle_meets; t->bursts = puddle_ends; }
}

enum { DUST = 200 };
typedef struct Dust { MkHdr hdr; Vec at; float left, far, wait, most, big; int many; Cloud cloud; Flame flames[DUST]; } Dust;
static float p_dust(void) {
    Dust* s = (Dust*)pdata_of_proc(aproc);
    if (s->wait > 0) s->wait -= game_speed;
    else if (s->left > 0) {
        s->left -= game_speed;
        for (int i = 0; i < s->many; i++) {
            float turn = frand(6.2831853f); Vec v = {s->far * gxMathSin(turn), 0, s->far * gxMathCos(turn)};
            Flame* f = flame(&s->cloud, (Vec){s->at.x + v.x, s->at.y + 0.125f, s->at.z + v.z}, s->most, 100); f->speed = v; f->grow = (s->big - s->most) / 20; f->alpha = 150; f->fade = 1;
        }
    }
    float keeps = powf(0.95f, game_speed);
    for (int i = 0; i < s->cloud.count; i++) { Flame* f = &s->cloud.flame[i]; f->speed.x *= keeps; f->speed.z *= keeps; if (f->size > s->big) f->grow = 0; }
    cloud_fades(&s->cloud, 4, 8); cloud_tick(&s->cloud);
    return s->wait > 0 || s->left > 0 || s->cloud.count ? 1 : -1;
}
static void dust(Vec at, const char* picture, int many, float ticks, float far, float wait, float from, float to) {
    Dust* s = 0;
    if (_create_mkproc_generic_nostack(0xA05D, 0x1F, p_dust, sizeof *s, &s) == 0 || s == 0) return;
    s->at = (Vec){at.x, g_game_info.ground_height, at.z}; s->many = many; s->left = ticks; s->far = far; s->wait = wait; s->most = from; s->big = to;
    flames_start(&s->hdr, &s->cloud, s->flames, DUST, art_slot(), picture, picture[3] == 'S' ? 64 : 0, picture[3] == 'S' ? 16 : 0, picture[3] == 'S' ? 16 : 1, 4, -1000);
}
static void stomp_dust(void) {
    Vec at; get_bone_world_pos(plyr_obj, am_i_flipped() ? 11 : 10, &at);
    dust(at, "DA_16", 20, 10, 0.3f, 0, 0.25f, 1.5f); dust(at, "DA_16", 10, 10, 0.1f, 10, 0.25f, 1.5f); noise(191);
}
static void belly_dust(void) { Vec at = plyr_pdata->his_obj->pos.value; dust(at, "DA_SMOKE", 20, 3, 0.2f, 0, 0.2f, 0.4f); dust(at, "DA_SMOKE", 50, 3, 0.2f, 50, 0.5f, 0.7f); }
static void stomp_hits(void) {
    int his = his_pdata->state, misses = his == 0x605 || his == 0x3202 || his == 0xC602 || (his_obj->pos_vel.y != 0 && his_obj->gravity != 0);
    trial_state_collision_check(!misses, him()->pdata->plyr_num);
    if (!misses) reaction_xfer_him(177, 0.13f * HIT, 2);
}
