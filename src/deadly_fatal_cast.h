/* Part of src/deadly_fatal.c: the fatalities of the thirteen fighters whom tools/deadly_fighters.py brings along whole. Their pictures, models and sounds are among their own, and their animations have the numbers of that game: 33 on for the
   one who does it, 38 on for the victim. */
#define OWN(n) clip[(n) - 33]
extern unsigned int heard(int id, int setting, float volume);
extern void hat_to(PlyrPdata* me, MkObj* hat, const char* place), hair(MkObj* obj, int covered); extern const char* hat_place(const PlyrPdata* me);
extern void swap_active_plyr_proc(void), plyr_bleed_mouth(PlyrPdata* pdata);
static void old(int n) { heard(1170 + n, 3, 1); }       /* a sound by its number there */
static int art_of(PlyrPdata* who) { return get_shared_art_section_for_plyr_pdata(who); }
static MkObj* own_model(const char* name, int kind) {
    MkObj* o = load_named_model_from_slot(art_of(plyr_pdata), name, kind, 0);
    if (o == 0) return 0;
    o->light_flags = 4; insert_fgnd_mkobj(o); mk_insert(&o->hdr, &his_obj->child_list); obj_create_sobjs(o); update_mkobj(o);
    return o;
}
static void idle(MkProc* anim) { xfer_proc(anim, p_anim_idle); }
static float ends_still(void) { idle(plyr_anim_proc); return react_ends(); }
static void he_shakes(int ticks, int hit, int voice, float hard) { swap_active_plyr_proc(); shake_hit_voice(ticks, hard, hit, voice); swap_active_plyr_proc(); }

/* something that is held to a bone, turned by its own angles if it has any */
typedef struct Held { MkHdr hdr; MkObj *obj, *to; unsigned int life, to_life; int bone, turned; Vec from; } Held;
static float p_held(void) {
    Held* h = (Held*)pdata_of_proc(aproc); MkObj *o = MK_HDR_LIVE(h->obj, h->life), *to = MK_HDR_LIVE(h->to, h->to_life); Vec at;
    if (o == 0 || to == 0) return -1;
    get_bone_world_pos(to, h->bone, &at); calc_bone_world_mat(to, h->bone);
    MKMATRIX *bone = &to->bones[h->bone]->matrix, *mine = o->field_24, turn;
    if (h->turned) { YXZ_angles_to_MKMATRIX(&o->ang, &turn); mat_x_mat(mine, &turn, bone); }
    else { mine->right = bone->right; mine->up = bone->up; mine->at = bone->at; }
    v3_x_mat_add_v3(&o->pos.value, &h->from, bone, &at);
    o->flags.airborne = 1; update_mkobj(o);
    return 1;
}
static void held(MkObj* o, MkObj* to, int bone, Vec from, int turned) {
    Held* h = 0;
    if (_create_mkproc_generic_tinystack(0x601C, 0x1B, p_held, sizeof *h, &h) == 0 || h == 0) return;
    h->obj = o; h->life = o->hdr.instance; h->to = to; h->to_life = to->hdr.instance; h->bone = bone; h->turned = turned; h->from = from;
}

/* small pictures out of a bone, along its own directions, or ahead of who has it */
enum { SPEWS = 100 };
typedef struct Spew { const char* picture; int frames, each, ahead; float ticks, size, grow, alpha, fades, falls, lasts, life, wild; Vec from, way; } Spew;
typedef struct Spewer { MkHdr hdr; MkObj* obj; unsigned int life; int bone; Spew how; Cloud cloud; Flame flames[SPEWS]; } Spewer;
static float p_spew(void) {
    Spewer* s = (Spewer*)pdata_of_proc(aproc); const Spew* how = &s->how;
    if (MK_HDR_LIVE(s->obj, s->life) == 0) return -1;
    for (int i = 0; i < s->cloud.count; i++) { Flame* f = &s->cloud.flame[i]; f->speed.y += how->falls * game_speed; if ((f->alpha -= how->fades * game_speed) < 8) s->cloud.flame[i--] = s->cloud.flame[--s->cloud.count]; }
    if (s->how.lasts > 0) {
        Vec at, from, way, no = {0, 0, 0}; s->how.lasts -= game_speed;
        get_bone_world_pos(s->obj, s->bone, &at); calc_bone_world_mat(s->obj, s->bone);
        MKMATRIX* m = how->ahead ? s->obj->field_24 : &s->obj->bones[s->bone]->matrix;
        v3_x_mat_add_v3(&from, &s->how.from, m, &at); v3_x_mat_add_v3(&way, &s->how.way, m, &no);
        for (int i = 0; i < how->each; i++) {
            Flame* f = flame(&s->cloud, from, how->size, how->life); f->alpha = how->alpha; f->grow = how->grow; if (how->ahead) f->angle = 0;
            f->speed = (Vec){way.x + sfrand(how->wild), way.y + sfrand(how->wild), way.z + sfrand(how->wild)};
        }
    }
    cloud_tick(&s->cloud);
    return s->how.lasts > 0 || s->cloud.count ? 1 : -1;
}
static void spew(PlyrPdata* art, MkObj* obj, int bone, Spew how) {
    Spewer* s = 0;
    if (_create_mkproc_generic_tinystack(0xA044, 0x1F, p_spew, sizeof *s, &s) == 0 || s == 0) return;
    s->obj = obj; s->life = obj->hdr.instance; s->bone = bone; s->how = how;
    flames_start(&s->hdr, &s->cloud, s->flames, SPEWS, art_of(art), how.picture, how.frames > 1 ? 64 : 0, how.frames > 1 ? 16 : 0, how.frames, how.ticks, -1000);
}

/* ---- Johnny Cage: he pulls the brain out and holds it up ---- */

static void cage(void) {
    int flipped = plyr_obj->flags.bit0A_6, hand = flipped ? 0x14 : 0x15, fingers = flipped ? HAND_L : HAND_R; Vec at;
    MkObj *neck = own_model("DA_6", 0x8226), *head = own_model("DA_7", 0x8228);
    if (neck) { hide_obj(neck); held(neck, his_obj, HEAD, (Vec){0, 0.06f, 0.11f}, 0); }
    if (head) { hide_obj(head); head->ang = (Vec){0, flipped ? 1.47f : -1.47f, flipped ? 1 : -1}; held(head, plyr_obj, hand, (Vec){flipped ? 0.3f : -0.3f, -0.02f, 0.02f}, 1); }
    plyr_anim_pdata->step = 2;
    ani_to_frame_x(80); random_voice(0); transition_to_anim_script_frame(victim_anim, OWN(38), 3, 0.1f, 176);
    ani_to_frame_x(90); he_shakes(2, 0, 7, 0.02f);
    Vec way; xz_unit_vector(&way, &plyr_obj->pos.value, &his_obj->pos.value);
    his_obj->flags.gravity_enabled = 1; his_obj->pos_vel = (Vec){0.02f * way.x, 0, 0.02f * way.z};
    ani_to_frame_x(130); plyr_anim_pdata->step = 1;
    ani_to_frame_x(150); his_obj->pos_vel = none;
    spray(RAIN, his_obj, HEAD, his_pdata); plyr_bleed_mouth(his_pdata);
    ani_to_frame_x(290); random_voice(1);
    ani_to_end();
    MkObjFlags mine = plyr_obj->flags, his = his_obj->flags;
    idle(victim_anim_proc); his_obj->flags.launched = 0;
    BoneMatcherState* hold = (BoneMatcherState*)plyr_grab_other_flip_states(2, 0);
    if (hold) hold->child_weight = 0;
    plyr_obj->flags.bit0A_6 = his_obj->flags.bit0A_6 = mine.bit0A_6;
    set_anim_script(plyr_anim_pdata, OWN(34), 3);
    ani_to_frame_x(3);
    old(335); if (neck) unhide_obj(neck);
    shards(his_obj, CHUNKS, (Shards){HEAD, 100, 0, {0, 0.01f, 0}, 0.04f, 3}); shake_camera(3, 0.03f); random_voice_him(16);
    spray(LARGE | RAIN, his_obj, HEAD, his_pdata); plyr_bleed_large_ext(his_pdata, HEAD, his_pdata); meat(his_obj, HEAD);
    stream(0, his_pdata, his_obj, HEAD, (Vec){0, 0.05f, -0.05f}, (Vec){0, 0.01f, -0.5f}); plyr_bleed_large_ext(plyr_pdata, fingers, his_pdata);
    ani_to_frame_x(100); spray(RAIN, his_obj, HEAD, his_pdata); old(444);
    ani_to_end();
    old(400); stream_stops(0); release_other_player();
    spray(RAIN, plyr_obj, fingers, his_pdata); plyr_bleed_large_ext(his_pdata, HEAD, his_pdata); plyr_bleed_large_ext(plyr_pdata, fingers, his_pdata); meat(his_obj, HEAD);
    if (head) unhide_obj(head);
    xfer_proc(victim_anim_proc, p_animate); his_obj->flags = his; plyr_obj->flags = mine;
    set_anim_script(plyr_anim_pdata, OWN(35), 3); transition_to_anim_script_frame(victim_anim, OWN(39), 3, 0.1f, 70);
    ani_to_frame_x(40);
    get_bone_world_pos(his_obj, HEAD, &at); big_pool(at, 0.5f, 5); plyr_bleed_large_ext(his_pdata, HEAD, his_pdata);
    f_fatality_finished = 1; xfer_player_proc(victim, player_sleep_forever);
    ani_to_frame_x(80); plyr_bleed_large_ext(plyr_pdata, fingers, his_pdata); plyr_bleed_large_ext(his_pdata, HEAD, his_pdata);
    ani_x_more_frames(80); plyr_bleed_large_ext(plyr_pdata, fingers, his_pdata); plyr_bleed_large_ext(his_pdata, HEAD, his_pdata);
    ani_to_frame_x(200); rest(60);
}

/* ---- Sonya: a kiss that does not agree with him, and her foot on his head ---- */

static void so_voice(int which) { old((plyr_pdata->character_id == 46 ? 136 : am_i_female(plyr_pdata) ? 128 : 132) + which); }
static void so_sick(int chunks) {
    if (plyr_pdata->character_id == 46) { spray(RAIN, plyr_obj, HEAD, plyr_pdata); return; }        /* Cyrax has nothing to bring up but oil */
    spew(his_pdata, plyr_obj, HEAD, (Spew){"DA_18", 16, 2, 0, 6, 0.2f, 0.005f, 255, 0, -0.005f, 100, 30, 0.006f, {0, 0.02f, 0.12f}, {0, 0, 0.03f}});
    if (chunks) spew(his_pdata, plyr_obj, HEAD, (Spew){"DA_20", 16, 1, 0, 2, 0.2f, 0, 255, 0, -0.003f, 60, 40, 0.01f, {0, 0.02f, 0.12f}, {0, 0, 0.03f}});
}
static float so_choked(void) { reacting = 0; blend_to_ani(OWN(39), 0, 0.1f); plyr_anim_pdata->step = 0.5f; for (;;) { plyr_anim_pdata->frame = 0; ani_to_end(); } }
static float so_chokes(void) {
    static const struct { short frame, voice, sound, foot; } steps[] = {{120, 0, 438, 0}, {154, 2, 440, 0}, {222, 1, 436, 0}, {276, -1, 0, 1}, {303, -1, 0, 1}, {339, -1, 0, 1}, {370, -1, 0, 1}, {436, -1, 397, 0}, {475, -1, 399, 0}, {501, 3, 438, 0}};
    plyr_anim_pdata->step = 1.2f;
    for (int i = 0; i < 10; i++) {
        ani_to_frame_x(steps[i].frame);
        if (steps[i].voice >= 0) so_voice(steps[i].voice);
        if (steps[i].sound) old(steps[i].sound);
        if (steps[i].foot) random_foot(1);
        if (i < 3) so_sick(i == 1);
        if (i == 7 || i == 9) spray(RAIN, plyr_obj, HEAD, plyr_pdata);
    }
    ani_x_more_frames(20); spray(RAIN, plyr_obj, HEAD, plyr_pdata);
    ani_to_frame_x(559);
    return go(so_choked);
}
static float so_stomped(void) {
    Vec at, way;
    set_anim_script(plyr_anim_pdata, OWN(40), 3); plyr_anim_pdata->step = 0.75f;
    ani_to_frame_x(15); old(398);
    ani_to_frame_x(58); old(127);
    get_bone_world_pos(plyr_obj, 0, &way); get_bone_world_pos(plyr_obj, NECK, &at); v3_sub_v3(&way, &at, &way);
    spray(LARGE | RAIN | BURST, plyr_obj, NECK, plyr_pdata);
    shards(plyr_obj, SKINS, (Shards){HEAD, 200, 1, {0.1f * way.x, 0.025f, 0.1f * way.z}, 0.03f, 1.75f});
    normalize_xz(&way); big_pool((Vec){at.x + way.x, 0, at.z + way.z}, 0.6f, 6);
    stream(0, plyr_pdata, plyr_obj, NECK, (Vec){0, 0.2f, 0}, (Vec){0, 0.65f, -0.5f});
    obj_set_bone_collapse_flag(plyr_obj, HEAD);
    old(440); ani_x_more_frames(8); old(439); ani_x_more_frames(8); old(438); ani_x_more_frames(8); old(436);
    ani_to_end();
    return ends_still();
}
static float so_twitches(void) {
    set_anim_script(plyr_anim_pdata, OWN(41), 3);
    old(440); ani_x_more_frames(10); old(439); ani_x_more_frames(15); old(438); ani_x_more_frames(10); old(436);
    plyr_anim_pdata->step = 0.5f; ani_to_end(); plyr_anim_pdata->step = 1;
    return ends_still();
}
static void sonya(void) {
    int hand = get_bid_with_flip(plyr_obj, HAND_L); Vec a, b;
    ani_to_end();
    set_anim_script(plyr_anim_pdata, OWN(34), 3);
    ani_to_frame_x(34); old(125);
    ani_to_frame_x(105); old(126);
    spew(plyr_pdata, plyr_obj, hand, (Spew){"DA_5", 1, 4, 1, 1, 0.1f, 0.015f, 150, 3, 0.00005f, 24, 60, 0.004f, {0, 0.05f, 0}, {0, 0, 0.035f}});
    spew(plyr_pdata, plyr_obj, hand, (Spew){"DA_6", 1, 1, 1, 1, 0.2f, 0.008f, 200, 3, 0.00005f, 1, 60, 0, {0, 0.05f, 0.1f}, {0, 0, 0.035f}});
    ani_to_frame_x(129);
    idle(plyr_anim_proc); rest(50); xfer_proc(plyr_anim_proc, p_animate);
    transition_to_anim_script(victim_anim, OWN(38), 3, 0.1f); he_does(so_chokes);
    plyr_obj->flags.head_tracking = 1; plyr_anim_pdata->step = 0.5f; ani_to_blend_frame(10);
    blend_to_ani(OWN(36), 0, 0.1f); plyr_anim_pdata->step = 0.2f;
    do { plyr_anim_pdata->frame = 0; ani_to_end(); } while (reacting);
    plyr_anim_pdata->frame = 0; plyr_anim_pdata->step = 0.5f; ani_to_blend_frame(10);
    plyr_obj->flags.head_tracking = 0; plyr_anim_pdata->step = 0.75f; plyr_obj->flags.launched = 0;
    blend_to_ani(OWN(37), 3, 0.1f); he_does(so_stomped);
    ani_to_frame_x(21); random_voice(11);
    ani_to_frame_x(38);
    get_bone_world_pos(his_obj, CHEST, &a); get_bone_world_pos(plyr_obj, HEAD, &b);
    plyr_obj->pos_vel = (Vec){0.05f * (a.x - b.x), plyr_obj->pos_vel.y, 0.05f * (a.z - b.z)}; plyr_obj->flags.gravity_enabled = 1;
    ani_to_frame_x(58);
    f_fatality_finished = 1; spray(LARGE | BURST, his_obj, 0x11, his_pdata); spray(LARGE | BURST, his_obj, 0x12, his_pdata);
    plyr_obj->pos_vel.x = plyr_obj->pos_vel.z = 0; shake_camera(4, 0.02f);
    ani_to_frame_x(200); he_does(so_twitches); plyr_obj->flags.launched = 1;
    ani_to_end(); plyr_anim_pdata->step = 1;
    while (reacting) rest(10);
}

/* ---- Kung Lao: the hat goes into the head, and its owner comes to get it ---- */

static float kl_first(void) {
    Vec at;
    blend_to_ani(OWN(38), 3, 0.1f); plyr_anim_pdata->step = 0.6f; spray(LARGE | RAIN | BURST | BURST_FAST, plyr_obj, HEAD, plyr_pdata);
    ani_to_frame_x(83); old(427); get_bone_world_pos(plyr_obj, HEAD, &at); spray(LARGE | RAIN, plyr_obj, HEAD, plyr_pdata); big_pool(at, 1, 10);
    ani_to_end();
    return ends_still();
}
static float kl_second(void) { xfer_proc(plyr_anim_proc, p_animate); blend_to_ani(OWN(39), 3, 0.1f); plyr_anim_pdata->step = 0.8f; ani_to_end(); return ends_still(); }
static void kunglao(void) {
    static WeaponDefinition in_him; MkObj* hat = MK_HDR_LIVE(plyr_pdata->aux_weapon_latch.obj, plyr_pdata->aux_weapon_latch.instance); MkObjRef keeps = his_pdata->aux_weapon_latch, stuck = {0, 0};
    int flipped = am_i_flipped() != 0, on_head = !strcmp(hat_place(plyr_pdata), "hat_head_desc");
    ani_to_frame_x(30); if (hat && on_head) { hat_to(plyr_pdata, hat, "hat_hand_desc"); hair(plyr_obj, 0); }
    ani_to_frame_x(33); random_foot(1);
    ani_to_frame_x(38); if (hat && !on_head) hat_to(plyr_pdata, hat, "hat_hand_desc");
    ani_to_frame_x(73); random_voice(11); old(245);
    if (hat) {
        plyr_aux_weapon_release(plyr_pdata); plyr_pdata->aux_weapon_latch.obj = 0;
        in_him = *hat->weapon_definition; in_him.attachment_bone = HEAD; in_him.attachment_position = (Vec){0, 0.2f, 0.25f}; in_him.attachment_child_offset = none; in_him.attachment_rotation = (Vec){0, 0, flipped ? 1.5708f : -1.5708f};
        hat->weapon_definition = &in_him; his_pdata->aux_weapon_latch = stuck; plyr_aux_weapon_grab(his_pdata, hat); stuck = his_pdata->aux_weapon_latch; his_pdata->aux_weapon_latch = keeps;
    }
    ani_to_frame_x(78); old(391); old(246); random_voice_him(16); he_does(kl_first);
    stream(0, his_pdata, his_obj, HEAD, (Vec){0, 0.1f, 0.1f}, (Vec){0, 0.75f, 0.2f});
    ani_to_frame_x(330); plyr_anim_pdata->field_60 = 1.3f;
    ani_to_frame_x(543); plyr_anim_pdata->field_60 = 1;
    ani_to_frame_x(589); f_fatality_finished = 1; old(393); he_does(kl_second);
    if (hat) {
        his_pdata->aux_weapon_latch = stuck; plyr_aux_weapon_release(his_pdata); his_pdata->aux_weapon_latch = keeps;
        hat->pos.value = *(Vec*)&hat->field_24->pos;
        hat->pos_vel = (Vec){0.02f * (plyr_obj->pos.value.x - his_obj->pos.value.x), 0.127f, 0.02f * (plyr_obj->pos.value.z - his_obj->pos.value.z)}; hat->gravity = -0.003f; hat->ang_vel = (Vec){0, 0.25f, 0.2f};
        hat->flags.gravity_enabled = hat->flags.moving = hat->flags.rotation_enabled = 1;
        spray(LARGE | RAIN, his_obj, HEAD, his_pdata);
    }
    ani_x_more_frames(15); stream_stops(0);
    ani_to_frame_x(627);
    if (hat) { hat->flags.gravity_enabled = hat->flags.moving = hat->flags.rotation_enabled = 0; hat_to(plyr_pdata, hat, "hat_hand_desc");
        in_him = *hat->weapon_definition; in_him.attachment_bone = 26; in_him.attachment_position.x *= -1; hat->weapon_definition = &in_him; plyr_aux_weapon_grab(plyr_pdata, hat);      /* he catches it with the other hand */
    }
    ani_to_frame_x(666); if (hat) { hat_to(plyr_pdata, hat, hat_place(plyr_pdata)); hair(plyr_obj, on_head); }
    ani_to_frame_x(719); random_foot(1); ani_to_frame_x(903); random_foot(1); ani_to_frame_x(924); random_foot(1);
    ani_to_end();
}
