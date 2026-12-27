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
typedef struct Held { MkHdr hdr; MkObj *obj, *to; unsigned int life, to_life; int bone, turned; Vec from; float size; } Held;
static float p_held(void) {
    Held* h = (Held*)pdata_of_proc(aproc); MkObj *o = MK_HDR_LIVE(h->obj, h->life), *to = MK_HDR_LIVE(h->to, h->to_life); Vec at;
    if (o == 0 || to == 0) return -1;
    get_bone_world_pos(to, h->bone, &at); calc_bone_world_mat(to, h->bone);
    MKMATRIX *bone = &to->bones[h->bone]->matrix, *mine = o->field_24, turn;
    if (h->turned) { YXZ_angles_to_MKMATRIX(&o->ang, &turn); mat_x_mat(mine, &turn, bone); }
    else { mine->right = bone->right; mine->up = bone->up; mine->at = bone->at; }
    v3_x_mat_add_v3(&o->pos.value, &h->from, bone, &at);
    if (h->size != 1) { scale_v3(&mine->right, &mine->right, h->size); scale_v3(&mine->up, &mine->up, h->size); scale_v3(&mine->at, &mine->at, h->size); }
    o->flags.airborne = 1; update_mkobj(o);
    return 1;
}
static Held* held(MkObj* o, MkObj* to, int bone, Vec from, int turned) {
    Held* h = 0;
    if (_create_mkproc_generic_tinystack(0x601C, 0x1B, p_held, sizeof *h, &h) == 0 || h == 0) return 0;
    h->obj = o; h->life = o->hdr.instance; h->to = to; h->to_life = to->hdr.instance; h->bone = bone; h->turned = turned; h->from = from; h->size = 1;
    return h;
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

/* The hat does not jump from one place to the next but is on its way for a while, as there: so it flies from the hand into the head, and from the air into the hand */
void hat_glides(MkObj* hat, float ticks) {
    BoneMatcherState* m = hat ? (BoneMatcherState*)first_mkhdr(&hat->child_list) : 0; if (m && m->child_obj == hat) m->blend_ticks = ticks;
}
static float kl_first(void) {
    Vec at, way; v3_sub_v3(&way, &plyr_obj->pos.value, &his_obj->pos.value); normalize_xz(&way); const float side = plyr_obj->flags.bit0A_6 ? -0.027f : 0.027f;
    blend_to_ani(OWN(38), 3, 0.1f); plyr_anim_pdata->step = 0.6f;
    /* the hit throws him back further than the way into this animation does here: measured beside the original */
    for (int i = 0; i < 3; i++) { plyr_obj->pos.value.x += 0.049f * way.x + side * way.z; plyr_obj->pos.value.z += 0.049f * way.z - side * way.x; update_obj_pos(plyr_obj); if (i < 2) rest(1); }
    spray(LARGE | RAIN | BURST | BURST_FAST, plyr_obj, HEAD, plyr_pdata);
    ani_to_frame_x(83); old(427); get_bone_world_pos(plyr_obj, HEAD, &at); spray(LARGE | RAIN, plyr_obj, HEAD, plyr_pdata); slow_pool(at, 0.42f, 7, 20);
    ani_to_end();
    return ends_still();
}
static float kl_second(void) { xfer_proc(plyr_anim_proc, p_animate); blend_to_ani(OWN(39), 3, 0.1f); plyr_anim_pdata->step = 0.8f; ani_to_end(); return ends_still(); }
typedef struct Drips { MkHdr hdr; MkObj* from; unsigned int life; int left; } Drips;
static float p_drips(void) {
    Drips* d = (Drips*)pdata_of_proc(aproc); MkObj* o = MK_HDR_LIVE(d->from, d->life); if (o == 0 || d->left-- <= 0) return -1;
    spray(SPRAY, o, 0, victim_info->pdata); return 2;
}
static void drips(MkObj* from, int times) {
    Drips* d = 0; if (_create_mkproc_generic_tinystack(0xA041, 0x27, p_drips, sizeof *d, &d) && d) { d->from = from; d->life = from->hdr.instance; d->left = times; }
}
static void kunglao(void) {
    static WeaponDefinition in_him; MkObj* hat = MK_HDR_LIVE(plyr_pdata->aux_weapon_latch.obj, plyr_pdata->aux_weapon_latch.instance); MkObjRef keeps = his_pdata->aux_weapon_latch, stuck = {0, 0};
    int flipped = am_i_flipped() != 0, on_head = !strcmp(hat_place(plyr_pdata), "hat_head_desc");
    ani_to_frame_x(30); if (hat && on_head) { hat_to(plyr_pdata, hat, "hat_hand_desc"); hat_glides(hat, 3); hair(plyr_obj, 0); }
    ani_to_frame_x(33); random_foot(1);
    ani_to_frame_x(38); if (hat && !on_head) { hat_to(plyr_pdata, hat, "hat_hand_desc"); hat_glides(hat, 10); }
    ani_to_frame_x(73); random_voice(11); old(245);
    if (hat) {
        plyr_aux_weapon_release(plyr_pdata); plyr_pdata->aux_weapon_latch.obj = 0;
        in_him = *hat->weapon_definition; in_him.attachment_bone = HEAD; in_him.attachment_position = (Vec){0, 0.2f, 0.25f}; in_him.attachment_child_offset = none; in_him.attachment_rotation = (Vec){0, 0, flipped ? 1.5708f : -1.5708f};
        hat->weapon_definition = &in_him; his_pdata->aux_weapon_latch = stuck; plyr_aux_weapon_grab(his_pdata, hat); hat_glides(hat, 10); stuck = his_pdata->aux_weapon_latch; his_pdata->aux_weapon_latch = keeps;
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
        spray(LARGE | RAIN, his_obj, HEAD, his_pdata); drips(hat, 17);       /* it drips as it flies */
    }
    ani_x_more_frames(15); stream_stops(0);
    ani_to_frame_x(627);
    if (hat) { hat->flags.gravity_enabled = hat->flags.moving = hat->flags.rotation_enabled = 0; hat_to(plyr_pdata, hat, "hat_hand_desc");
        in_him = *hat->weapon_definition; in_him.attachment_bone = 26; in_him.attachment_position.x *= -1; hat->weapon_definition = &in_him; plyr_aux_weapon_grab(plyr_pdata, hat); hat_glides(hat, 20);     /* he catches it with the other hand */
    }
    ani_to_frame_x(666); if (hat) { hat_to(plyr_pdata, hat, hat_place(plyr_pdata)); hat_glides(hat, 5); hair(plyr_obj, on_head); }
    ani_to_frame_x(719); random_foot(1); ani_to_frame_x(903); random_foot(1); ani_to_frame_x(924); random_foot(1);
    ani_to_end();
}

/* ---- Kitana: a kiss that swells the victim until there is no more room ---- */

typedef struct Stretch { MkHdr hdr; MkObj* obj; unsigned int life; int bones[15]; Vec by[15]; float ticks; } Stretch;
static int stretching;
static float p_stretch(void) {              /* bones grow, or shrink again, by so much a tick */
    Stretch* s = (Stretch*)pdata_of_proc(aproc);
    if (MK_HDR_LIVE(s->obj, s->life) == 0 || s->ticks <= 0) { stretching = 0; return -1; }
    float by = s->ticks < game_speed ? s->ticks : game_speed;
    for (int i = 0; s->bones[i] >= 0; i++) {
        MkBone* b = s->obj->bones[s->bones[i]];
        if (b == 0) continue;
        if (!b->flags.scale_controlled) { b->scale = (Vec){1, 1, 1}; b->flags.scale_controlled = 1; }
        v3_x_v_add_v3(&b->scale, &s->by[i], by);
    }
    s->ticks -= by;
    return 1;
}
static Stretch* stretch(MkObj* obj, float ticks) {
    Stretch* s = 0;
    if (_create_mkproc_generic_tinystack(0x810C, 0x1B, p_stretch, sizeof *s, &s) == 0 || s == 0) return 0;
    s->obj = obj; s->life = obj->hdr.instance; s->ticks = ticks; s->bones[0] = -1; stretching = 1;
    return s;
}
static void swells(float way) {
    static const signed char wide[] = {9, 17, 15, 3, 2, 1, 5, 4}, thick[] = {19, 18, 21, 20, 25, 24};
    Stretch* s = stretch(plyr_obj, 10);
    if (s == 0) return;
    for (int i = 0; i < 8; i++) { s->bones[i] = wide[i]; s->by[i] = (Vec){0.2f * way, 0, 0.2f * way}; }
    for (int i = 0; i < 6; i++) { s->bones[8 + i] = thick[i]; s->by[8 + i] = (Vec){0, 0.2f * way, 0.2f * way}; }
    s->bones[14] = -1; old(way > 0 ? 268 : 269);
    while (stretching) rest(1);
}
static float ki_swells(void) {
    int who = plyr_pdata->character_id;
    ani_to_frame_x(500); random_voice(16); swells(1);
    ani_to_frame_x(600); swells(-1);
    ani_to_frame_x(680); swells(1);
    ani_to_frame_x(770); swells(-1);
    ani_to_frame_x(805); spray(SPRAY | RAIN, plyr_obj, HEAD, plyr_pdata);
    if (who != 46) old(who == 47 || who == 43 ? 276 : am_i_female(plyr_pdata) ? 274 : 275);
    ani_to_frame_x(890); swells(1);
    ani_to_frame_x(960);
    shake_camera(4, 0.02f); hide_player(plyr_pdata, 1);
    shards(plyr_obj, CHUNKS, (Shards){3, 100, 1, {0, 0.05f, 0}, 0.07f, 3}); shards(plyr_obj, CHUNKS, (Shards){CHEST, 100, 0, {0, 0.05f, 0}, 0.07f, 3}); shards(plyr_obj, SKINS, (Shards){6, 100, 1, {0, 0.05f, 0}, 0.07f, 3});
    spray(LARGE | RAIN | BURST | BURST_FAST, plyr_obj, 6, plyr_pdata); old(270); big_pool(plyr_obj->pos.value, 0.5f, 6);
    f_fatality_finished = 1; idle(plyr_anim_proc); rest(60);
    return react_ends();
}
static void kitana(void) {
    transition_to_anim_script_frame(victim_anim, OWN(38), 3, 0.1f, 100);
    ani_to_frame_x(125); old(267);
    ani_to_blend_frame(10); blend_to_ani(OWN(34), 0, 0.1f); he_does(ki_swells);
    while (reacting) rest(1);
    rest(180);
}

/* ---- Frost: he freezes from the feet up, and a kick breaks him off his legs ---- */

extern void native_ice_model(MkObj* obj), freeze_player(void), unfreeze_player(void), pull_bone_hierarchy_mkobj(MkObj* obj);
extern RpMaterial* material_set_color(RpMaterial* material, void* color);
extern RpGeometry* RpGeometryForAllMaterials(RpGeometry* geometry, RpMaterialCallBack callback, void* data);
enum { COLD_AIR = 300, RAY_OF_ICE = 60, ICE_PIECES = 9 };
typedef struct Gather { MkHdr hdr; MkObj* obj; unsigned int life; int bone; float ticks, more, rate; Cloud cloud; Flame flames[COLD_AIR]; } Gather;
static float p_gather(void) {               /* cold that is drawn into her hand */
    Gather* g = (Gather*)pdata_of_proc(aproc); Vec to;
    if (MK_HDR_LIVE(g->obj, g->life) == 0) return -1;
    get_bone_world_pos(g->obj, g->bone, &to); g->ticks += game_speed;
    if (g->ticks < 150) for (g->more += g->rate * game_speed; g->more >= 1; g->more -= 1) {
        float a = sfrand(3.1416f), up = sfrand(1); Vec at = {to.x + cosf(a) * sqrtf(1 - up * up), to.y + up, to.z + sinf(a) * sqrtf(1 - up * up)};
        flame(&g->cloud, at, 0.2f, 45)->alpha = 12;
    }
    float swirl = 1.1781f - 0.015f * g->ticks; if (swirl < 0) swirl = 0;
    for (int i = 0; i < g->cloud.count; i++) {
        Flame* f = &g->cloud.flame[i]; Vec d; v3_sub_v3(&d, &to, &f->at); float c = cosf(swirl), s = sinf(swirl), flat = swirl > 0 ? 0.383f : 1;
        f->speed = (Vec){0.15f * (d.x * c + d.z * s), 0.15f * d.y * flat, 0.15f * (d.z * c - d.x * s)};
        f->size = 0.2f * (1 - f->age / 60); f->alpha = f->age < 10 ? 12 * (f->age + 1) : 120;
    }
    cloud_tick(&g->cloud);
    return g->ticks < 150 || g->cloud.count ? 1 : -1;
}
typedef struct Ray { MkHdr hdr; MkObj* obj; unsigned int life; PlyrPdata* me; Vec way; float far; Cloud cloud; Flame flames[RAY_OF_ICE]; } Ray;
static int ray_on, ice_stage;
static float p_ray(void) {
    Ray* r = (Ray*)pdata_of_proc(aproc); Vec from, elbow, hand;
    if (MK_HDR_LIVE(r->obj, r->life) == 0) return -1;
    get_bone_world_pos(r->obj, 20, &elbow); get_bone_world_pos(r->obj, 24, &hand); get_bone_world_pos(r->obj, 26, &from);
    uv_v3_to_v3(&hand, &elbow, &hand); r->way.y = hand.y < -0.02f ? 0.1f * hand.y : 0;
    if (ray_on) for (int i = 0; i < 3; i++) {
        Flame* f = flame(&r->cloud, (Vec){from.x + sfrand(0.01f), from.y + frand(0.02f), from.z + sfrand(0.01f)}, 0.4f, 20);
        f->speed = (Vec){r->way.x + sfrand(0.03f), r->way.y ? r->way.y + frand(0.03f) : frand(0.01f), r->way.z + sfrand(0.03f)}; f->alpha = 100;
    }
    cloud_tick(&r->cloud);
    return ray_on || r->cloud.count ? 1 : -1;
}
/* the ice around him comes in nine pieces from the floor up, each clearer at first */
typedef struct Ice { MkHdr hdr; MkObj* obj; unsigned int life; int stage; MkSobj* piece[ICE_PIECES]; float alpha[ICE_PIECES], at[ICE_PIECES]; } Ice;
static void ice_colour(Ice* ice, int n) {
    RwRGBA c = {255, 255, 255, (unsigned char)ice->alpha[n]};
    if (ice->piece[n]->atomic) RpGeometryForAllMaterials(ice->piece[n]->atomic->geometry, material_set_color, &c);
}
static void ice_shown(Ice* ice, int n, int on) { ice->piece[n]->pos.y = on ? ice->at[n] : -1000; ice->piece[n]->flags.pos_dirty = 1; }
static float p_ice(void) {
    Ice* ice = (Ice*)pdata_of_proc(aproc);
    if (MK_HDR_LIVE(ice->obj, ice->life) == 0) return -1;
    if (ice_stage > ICE_PIECES) { ice->obj->hdr.typed_vtbl->destroy(&ice->obj->hdr); return -1; }
    if (ice_stage == ICE_PIECES && ice->stage < ICE_PIECES) { ice->stage = ICE_PIECES; for (int i = 4; i < 8; i++) if (ice->piece[i]) ice_shown(ice, i, 0); }     /* what was around the upper body */
    while (ice->stage < ice_stage && ice->stage < ICE_PIECES - 1) if (ice->piece[++ice->stage]) ice_shown(ice, ice->stage, 1);
    int n = ice->stage;
    if (n >= 0 && n < ICE_PIECES - 1 && ice->piece[n]) { ice->alpha[n] = fminf(ice->alpha[n] * powf(1.2f, game_speed), 180); ice_colour(ice, n); }
    update_mkobj(ice->obj);
    return 1;
}
static void ice_around(void) {
    static const float at[] = {0.119f, 0.3749f, 0.6817f, 1.0392f, 1.3339f, 1.3339f, 1.3339f, 1.3339f, 1.1825f}, clear[] = {126, 9, 9, 9, 9, 72, 72, 72, 255};
    static const struct { short who; Vec size; } sizes[] = {{0, {1.05f, 0.93f, 1.2f}}, {33, {1.1f, 1, 1.1f}}, {40, {1, 0.95f, 1}}, {36, {1, 0.95f, 1.3f}}, {9, {0.9f, 0.9f, 1.1f}}, {12, {1.1f, 0.98f, 1.2f}}, {46, {1, 0.93f, 0.95f}},
        {49, {1.15f, 1, 1.55f}}, {38, {0.9f, 0.93f, 1.1f}}, {23, {1.1f, 1, 1.4f}}, {41, {0.9f, 0.93f, 1}}, {35, {1, 0.97f, 1}}, {48, {1, 0.93f, 1}}, {37, {1, 0.95f, 1.1f}}, {42, {0.95f, 0.93f, 0.97f}}, {47, {1, 0.97f, 1.1f}},
        {39, {0.93f, 0.93f, 1}}, {43, {0.98f, 1, 1.2f}}, {3, {1, 0.97f, 1.1f}}, {10, {1.05f, 0.95f, 1.2f}}, {45, {1, 0.93f, 1.15f}}};
    Ice* ice = 0; MkObj* o = own_model("DA_4", 0x600A); Vec size = am_i_female(his_pdata) ? (Vec){0.93f, 0.93f, 1.05f} : (Vec){1.05f, 0.97f, 1.2f};
    if (o == 0) return;
    if (_create_mkproc_generic_tinystack(0x6011, 0x1B, p_ice, sizeof *ice, &ice) == 0 || ice == 0) { hide_obj(o); return; }
    memset(&ice->hdr + 1, 0, sizeof *ice - sizeof ice->hdr);
    for (unsigned int i = 0; i < sizeof sizes / sizeof *sizes; i++) if (sizes[i].who == deadly_usual(his_pdata->character_id)) size = sizes[i].size;
    ice->obj = o; ice->life = o->hdr.instance; ice->stage = -1; o->flags.airborne = 1; o->pos.value = (Vec){0, 0.0001f, 0}; o->ang.y = 0;
    MKMATRIX* m = his_obj->field_24; float turn = his_obj->ang.y; int flipped = his_obj->flags.bit0A_6, n = 0;
    for (MkPtr* p = o->sobj_list; p && n < ICE_PIECES; p = p->next, n++) {
        MkSobj* s = ice->piece[n] = (MkSobj*)p->hdr;
        s->pos = (Vec){his_obj->pos.value.x + 0.1f * sinf(turn) + 0.03f * m->up.x, -1000, his_obj->pos.value.z + 0.1f * cosf(turn) + 0.03f * m->up.z};
        s->ang = (Vec){0, turn + (flipped ? 0.84f : -0.84f), 0}; s->scale = size; if (flipped) s->scale.x = -size.x;
        s->flags.pos_enabled = s->flags.ang_enabled = s->flags.scale_enabled = s->flags.pos_dirty = s->flags.ang_dirty = 1; s->z_offset = -100;
        ice->at[n] = g_game_info.ground_height + size.y * at[n] + 0.03f; ice->alpha[n] = clear[n]; ice_colour(ice, n);
    }
    update_mkobj(o);
}
static void ice_breaks(MkObj* obj, int bone, float up) {
    spew(plyr_pdata, obj, bone, (Spew){"DA_21", 12, 45, 1, 2, 0.05f, 0, 255, 2, -0.002f, 2, 180, 0.08f, {0, 0, 0}, {0, up, 0}});
}
static MkObj* second_body(int icy) {           /* another of him, to stand there without what is above the waist */
    int slot = his_obj->oid == 0x1001 ? 0x3000A : 0x4000A; FighterRuntimeData* r = his_pdata->runtime_data;
    MkObj* o = load_named_model_from_slot(slot, "COSTUME", 0x6005, 1);
    if (o == 0) return 0;
    o->flags.bit0A_6 = his_obj->flags.bit0A_6; o->flipped_bone_map = his_obj->flipped_bone_map;
    obj_create_sobjs(o); specskin_initialize_clump(o->clumps[0]);
    if (build_bones_tbl(o, r->primary_bone_tags) == 0) { hide_obj(o); return 0; }
    insert_fgnd_mkobj(o); pull_bone_hierarchy_mkobj(o); hide_obj(o); limb_sever_hide_z_meat_chunks_all(o); mk_insert(&o->hdr, &his_obj->child_list); if (icy) native_ice_model(o); else o->light_flags = his_obj->light_flags;
    return o;
}
/* Deception's fighters have some bones twice, where they can be cut; what hangs on another (cloth, a face) goes with that. */
static int leg(const MkBone* b) {
    for (; b; b = b->transform_parent) if (b->tag & 0x1000) { int n = b->tag & 0xFFF; return n <= 11 && (0xDB7 >> n & 1); }     /* 0, 1, 2, 4, 5, 7, 8, 10 and 11 */
    return 0;
}
static void legs_stand(MkObj* o) {
    const RwMatrix* waist = his_obj->bones[3]->parent_matrix;
    o->pos = his_obj->pos; o->ang = his_obj->ang;
    for (unsigned int i = 0; i < o->bone_count && i < his_obj->bone_count; i++) {
        MkBone *mine = o->bones[i], *his = his_obj->bones[i];
        if (mine == 0 || his == 0 || mine->parent_matrix == 0 || his->parent_matrix == 0) continue;
        *mine->parent_matrix = *his->parent_matrix;
        if (!leg(his)) { RwMatrix* m = mine->parent_matrix; memset(&m->right, 0, sizeof m->right); memset(&m->up, 0, sizeof m->up); memset(&m->at, 0, sizeof m->at); mine->parent_matrix->pos = waist->pos; }
    }
    *o->field_24 = *his_obj->field_24; RwFrameUpdateObjects(o->frame); unhide_obj(o);
}
static void frost(void) {
    static const float stages[] = {25, 58, 94, 136, 179, 186, 193, 201};
    MkObj* legs = second_body(1); Gather* g = 0; Ray* r = 0; Vec a, b;
    ice_stage = -1; ray_on = 1;
    plyr_anim_pdata->step = 0.5f; old(216);
    if (_create_mkproc_generic_nostack(0x6014, 0x1F, p_gather, sizeof *g, &g) && g) {
        g->obj = plyr_obj; g->life = plyr_obj->hdr.instance; g->bone = plyr_obj->flags.bit0A_6 ? HAND_L : HAND_R; g->ticks = g->more = 0; g->rate = 7;
        flames_start(&g->hdr, &g->cloud, g->flames, COLD_AIR, art_of(plyr_pdata), "DA_18", 0, 0, 1, 1, -2000);
    }
    ani_to_end();
    set_anim_script(plyr_anim_pdata, OWN(34), 0); plyr_anim_pdata->step = 1;
    for (int i = 0; i < 3; i++) { plyr_anim_pdata->frame = 0; ani_to_end(); }
    set_anim_script(plyr_anim_pdata, OWN(35), 3); transition_to_anim_script(victim_anim, OWN(38), 3, 0.1f);
    ani_to_frame_x(20); old(214);
    if (_create_mkproc_generic_nostack(0x6007, 0x1F, p_ray, sizeof *r, &r) && r) {
        get_bone_world_pos(plyr_obj, 0, &a); get_bone_world_pos(his_obj, 0, &b);
        r->obj = plyr_obj; r->life = plyr_obj->hdr.instance; r->way = (Vec){0.05f * (b.x - a.x), 0, 0.05f * (b.z - a.z)};
        flames_start(&r->hdr, &r->cloud, r->flames, RAY_OF_ICE, art_of(plyr_pdata), "DA_19", 0, 0, 1, 1, -2000);
    }
    ice_around(); ice_stage = 0;
    for (int i = 0; i < 8; i++) { ani_to_frame_x(stages[i]); ice_stage++; }
    ray_on = 0; swap_active_plyr_proc(); freeze_player(); swap_active_plyr_proc();
    ani_to_end();
    set_anim_script(plyr_anim_pdata, OWN(36), 3); plyr_anim_pdata->step = 0.75f;
    ani_to_frame_x(15);
    if (legs) legs_stand(legs);
    f_fatality_finished = 1; set_anim_script(victim_anim, OWN(39), 3); old(215);
    plyr_anim_pdata->step = 0.25f; victim_anim->step = 0.5f; his_obj->flags.launched = 0;
    for (unsigned int i = 1; i < his_obj->bone_count; i++) if (his_obj->bones[i] && his_obj->bones[i]->tag != 0x9000 && his_obj->bones[i]->transform_parent && leg(his_obj->bones[i])) obj_set_bone_collapse_flag(his_obj, i);
    ice_stage = ICE_PIECES; ice_breaks(his_obj, 6, 0.04f); shake_camera(3, 0.03f);
    ani_to_frame_x(26);
    old(215); swap_active_plyr_proc(); unfreeze_player(); swap_active_plyr_proc();
    piece(HEART, his_obj, CHEST, 0.05f); piece(RIBS, his_obj, CHEST, 0.05f); for (int i = 0; i < 3; i++) { piece(MEAT_MEDIUM, his_obj, CHEST, 0.05f); piece(MEAT_SMALL, his_obj, CHEST, 0.06f); }
    ice_breaks(his_obj, 6, 0.02f);
    spew(plyr_pdata, his_obj, 6, (Spew){"DA_20", 1, 2, 1, 1, 0.5f, 0, 60, 0.5f, 0, 30, 120, 0.03f, {0, 0, 0}, {0, 0, 0}});
    hide_player(his_pdata, 1);
    ani_to_end(); rest(60);
}

/* ---- Nitara: she jumps on him and drinks ---- */

/* What runs from her as she drinks. Deception's kinds go on for many seconds, long after she is done; there a pour is over after 500 drops, seven a tick, and a small one is only a splash. */
extern void pfx_emitter_reset(PfxVmEmitter* emitter); extern int emitter_id_from_handle(unsigned int handle);
typedef struct Pour { MkHdr hdr; unsigned int of; } Pour;
static float p_pour_ends(void) {
    unsigned int of = ((Pour*)pdata_of_proc(aproc))->of; MkPfx* fx = pfx_from_emitter(of);
    if (fx) pfx_emitter_reset(&fx->vm.emitters[emitter_id_from_handle(of)]);
    return -1;
}
static void drinks(int much) {
    if (!much) { spray(SPRAY, plyr_obj, HEAD, his_pdata); return; }
    static const int kinds[] = {LARGE, RAIN};
    for (int i = 0; i < 2; i++) {
        unsigned int of = start_blood_particles(kinds[i], HEAD, his_pdata, plyr_obj); Pour* q = 0;
        MkProc* p = of ? _create_mkproc_generic_tinystack(0xA049, 0x27, p_pour_ends, sizeof *q, &q) : 0;
        if (p && q) { q->of = of; p->sleep_ticks = 71; }
    }
}
static void bits(MkObj* obj, int bone, float size, int many, Vec from, Vec way) { spew(plyr_pdata, obj, bone, (Spew){"DA_10", 16, 2, 0, 2, size, 0, 255, 2, -0.002f, many, 60, 0.015f, from, way}); }
static void nitara(void) {
    Vec at;
    ani_to_frame_x(20); old(339);
    ani_to_frame_x(121); transition_to_anim_script(victim_anim, OWN(38), 11, 0.2f);
    ani_to_blend_frame(5); plyr_obj->flags.launched = 0; random_voice(11);
    MkObjFlags mine = plyr_obj->flags, his = his_obj->flags;
    his_obj->flags.bit0A_6 = 1; idle(victim_anim_proc);
    plyr_grab_other_flip_states(0, plyr_obj->flags.bit0A_6 ? 2 : 1);
    blend_to_ani(OWN(34), 3, 0.2f);
    ani_to_frame_x(140);
    old(340); random_voice_him(16);
    bits(his_obj, CHEST, 0.09f, 30, (Vec){0, 0.05f, -0.01f}, (Vec){0, 0.1f, -0.01f}); stream(0, his_pdata, his_obj, CHEST, none, (Vec){0, 0.75f, 0});
    drinks(1); plyr_bleed_large_ext(his_pdata, NECK, his_pdata); old(444);
    ani_to_frame_x(220); drinks(1); old(444);
    ani_to_frame_x(300); drinks(0);
    ani_to_frame_x(305); plyr_bleed_mouth(plyr_pdata);
    ani_to_frame_x(340); drinks(0); bits(plyr_obj, HEAD, 0.06f, 15, (Vec){0, 0.05f, 0.05f}, (Vec){0, 0, 0.02f}); old(341);
    ani_to_frame_x(395); old(428); drinks(1); plyr_bleed_large_ext(his_pdata, NECK, his_pdata); old(444); bits(his_obj, CHEST, 0.12f, 30, (Vec){0, 0.05f, -0.01f}, (Vec){0, 0.1f, -0.01f});
    ani_to_frame_x(475); drinks(0);
    ani_to_frame_x(505); old(339); plyr_bleed_mouth(plyr_pdata);
    ani_to_frame_x(650); random_hit(4); stream_stops(0); release_other_player();
    f_fatality_finished = 1; xfer_player_proc(victim, player_sleep_forever); xfer_proc(victim_anim_proc, p_animate); his_obj->flags = his;
    set_anim_script(victim_anim, OWN(39), 3);
    ani_to_end();
    plyr_obj->flags = mine; set_anim_script(plyr_anim_pdata, OWN(35), 3);
    ani_to_frame_x(5); shards(his_obj, CHUNKS, (Shards){HEAD, 60, 0, {0, 0.05f, 0}, 0.03f, 3}); get_bone_world_pos(his_obj, HEAD, &at); big_pool(at, 0.5f, 6);
    ani_to_frame_x(33); plyr_obj->flags.launched = 1; random_voice(12); random_foot(2);
    ani_to_end(); rest(60);
}

/* ---- Quan Chi: he stands on him and pulls until the neck gives, and gives ---- */

static float qu_falls(void) {
    plyr_anim_pdata->step = 0.25f; transition_to_anim_script_frame(plyr_anim_pdata, OWN(39), 3, 0.1f, 20);
    ani_to_frame_x(28); random_hit(9);
    return react_ends();
}
static void quanchi(void) {
    static const struct { short who; float by; } necks[] = {{0, 0.14f}, {33, 0.09f}, {40, 0.14f}, {36, 0.09f}, {9, 0.1f}, {12, 0.09f}, {46, 0.1f}, {49, 0.075f}, {38, 0.1f}, {23, 0.075f}, {41, 0.09f}, {35, 0.09f}, {48, 0.12f}, {37, 0.1f},
        {42, 0.075f}, {47, 0.1f}, {39, 0.075f}, {43, 0.075f}, {3, 0.075f}, {10, 0.12f}, {45, 0.12f}};
    float by = 0.1f;
    for (unsigned int i = 0; i < sizeof necks / sizeof *necks; i++) if (necks[i].who == deadly_usual(his_pdata->character_id)) by = necks[i].by;
    transition_to_anim_script(victim_anim, OWN(38), 11, 0.1f);
    ani_to_frame_x(95); init_air_move(); random_voice(11);
    ani_to_frame_x(135);
    BoneMatcherState* hold = start_bone_matcher(plyr_obj, 11, his_obj, 15, 5); unsigned int life = hold ? hold->hdr.instance : 0;
    if (hold) { hold->child_weight = 1; hold->parent_offset.x = hold->parent_offset.y = -0.05f; }
    ani_to_frame_x(225); old(145); random_voice_him(16);
    Stretch* neck = stretch(his_obj, 75); if (neck) { neck->bones[0] = NECK; neck->by[0] = (Vec){0, by, 0}; neck->bones[1] = -1; }
    ani_to_frame_x(300); stretching = 0;
    ani_to_frame_x(335); if (hold && hold->hdr.instance == life) hold->hdr.typed_vtbl->destroy(&hold->hdr);
    random_voice(11);
    ani_to_frame_x(380); init_ground_move(); random_voice(12); random_foot(2);
    ani_to_frame_x(410); f_fatality_finished = 1; he_does(qu_falls);
    ani_to_end(); rest(60);
}

/* ---- Drahmin: his club takes the head off, and he watches what is left of him fall ---- */

static void drahmin(void) {
    Vec at;
    plyr_obj->flags.bit0A_6 = 0;                /* his club is on one arm only */
    ani_to_frame_x(10); random_voice(13);
    ani_to_frame_x(170); transition_to_anim_script_frame(victim_anim, OWN(38), 3, 0.1f, 180);
    ani_to_frame_x(180);
    shake_camera(3, 0.04f); spray(RAIN | BURST_FAST, plyr_obj, HAND_R, his_pdata); plyr_bleed_large_ext(plyr_pdata, HAND_R, his_pdata);
    shards(his_obj, CHUNKS, (Shards){HEAD, 100, 0, {0, 0, 0}, 0.06f, 2.5f}); shards(his_obj, SKINS, (Shards){HEAD, 100, 1, {0, 0.05f, 0}, 0.04f, 2});
    spray(LARGE | BURST | BURST_FAST, his_obj, HEAD, his_pdata); plyr_bleed_large_ext(his_pdata, NECK, his_pdata);
    obj_set_bone_collapse_flag(his_obj, NECK); old(283);
    stream(0, his_pdata, his_obj, CHEST, none, (Vec){0, 0.75f, 0}); spray(SPRAY | BURST_FAST, plyr_obj, HAND_R, his_pdata);
    ani_to_frame_x(508); shake_camera(3, 0.04f); old(284); transition_to_anim_script(victim_anim, OWN(39), 3, 0.1f);
    ani_to_frame_x(516); old(404); get_bone_world_pos(his_obj, NECK, &at); big_pool(at, 0.8f, 9);
    ani_to_frame_x(570); random_voice(13);
    ani_to_frame_x(700); f_fatality_finished = 1; xfer_player_proc(victim, player_sleep_forever);
    ani_to_end(); rest(60);
}

/* ---- Kano: he pulls out one handful after another, and then sends him off with a kick ---- */

static MkObj* handful(int which, int kind) {
    MkObj* o = load_model_from_slot(0x10005, which, kind);
    if (o == 0) return 0;
    o->light_flags = 4; o->flags.airborne = 1; insert_fgnd_mkobj(o); mk_insert(&o->hdr, &his_obj->child_list); obj_create_sobjs(o); update_mkobj(o); hide_obj(o);
    return o;
}
static Held* ka_takes(MkObj* o, int hand) { if (o == 0) return 0; unhide_obj(o); return held(o, plyr_obj, hand, (Vec){0, -0.075f, 0}, 1); }
static void ka_lands(Path* p) { Vec at = p->obj->pos.value; at.y = g_game_info.ground_height + 0.01f; old(436); spawn_bld_splat("blsplat", victim_info->pdata, &at); }
static void ka_drops(MkObj* o, Held* h, float way, float high) {
    if (h) h->to_life = 0;
    if (o == 0) return;
    Vec to; xz_unit_vector(&to, &plyr_obj->pos.value, &his_obj->pos.value);
    thrown(o, (Vec){way * to.x, -0.08f, way * to.z}, (Vec){0.03f, -0.02f, 0}, -0.004f, 0.47f, high, ka_lands);
}
static void ka_grips(int hand, int sound) { old(sound); spray(LARGE, plyr_obj, hand, his_pdata); spray(SPRAY | BURST, his_obj, CHEST, his_pdata); }
static void ka_there(int hand) { Vec at; get_bone_world_pos(plyr_obj, hand, &at); his_obj->pos.value.x = at.x; his_obj->pos.value.z = at.z; }
static void ka_drips(int hand) { drops(plyr_obj, hand); }
static float ka_kicked(void) {
    idle(plyr_anim_proc); init_air_move_no_aniproc(); set_my_state(0x600);
    plyr_obj->flags.launched = 0; shake_hit_voice(2, 0.02f, 2, -1); face_bleed_me(3);
    myvel_his_angle_y(0, 0.07f, 0.07f);
    launch_n_land_ani(shared_ani[85], 0, 0, 24, 0, 0.1f, -0.007f, 0.2f); old(427);
    land_chores(0, 0, 2, 0.02f); old(426); old(625);
    xfer_proc(plyr_anim_proc, p_animate); plyr_anim_pdata->step = 2; ani_to_end();
    return react_ends();
}
static void kano(void) {
    int flipped = am_i_flipped() != 0, one = flipped ? 36 : 37, other = flipped ? 37 : 36;
    MkObj *heart = handful(HEART, 0x6006), *first = handful(MEAT_LARGE, 0x6007), *second = handful(MEAT_MEDIUM, 0x6008), *third = handful(LIVER, 0x6009); Held *a, *b;
    ani_to_frame_x(35); transition_to_anim_script(victim_anim, OWN(38), 3, 0.1f);
    ani_to_frame_x(49); random_voice_him(16); ka_grips(one, 429);
    ani_to_frame_x(54); ka_there(one);
    ani_to_frame_x(87); old(403); spray(RAIN, plyr_obj, one, his_pdata); spray(LARGE, his_obj, 6, his_pdata); a = ka_takes(heart, one);
    ani_to_frame_x(130); spray(RAIN, his_obj, 6, his_pdata);
    ani_to_frame_x(200); set_anim_script(victim_anim, OWN(39), 3);
    ani_to_frame_x(201); ka_grips(other, 429);
    ani_to_frame_x(206); ka_there(other);
    ani_to_frame_x(248); old(402); spray(RAIN, plyr_obj, other, his_pdata); spray(RAIN, his_obj, 6, his_pdata); b = ka_takes(first, other);
    ani_to_frame_x(311); ka_drips(one); ka_drips(other);
    ani_to_frame_x(362); ka_drops(heart, a, -0.01f, 0.1f); ka_drops(first, b, -0.01f, 0.08f);
    ani_to_frame_x(431); set_anim_script(victim_anim, OWN(40), 3);
    ani_to_frame_x(437); ka_grips(one, 428);
    ani_to_frame_x(440); ka_there(one);
    ani_to_frame_x(482); old(401); spray(RAIN, plyr_obj, one, his_pdata); spray(RAIN, plyr_obj, other, his_pdata); spray(RAIN, his_obj, 6, his_pdata); plyr_bleed_small_cycle_ext(his_pdata, CHEST, his_pdata);
    a = ka_takes(third, one); b = ka_takes(second, other);
    ani_to_frame_x(509); spray(RAIN, his_obj, 6, his_pdata); plyr_bleed_medium_cycle(his_pdata, CHEST);
    ani_to_frame_x(601); f_fatality_finished = 1; he_does(ka_kicked);
    ani_to_frame_x(705); ka_drips(one); ka_drips(other); ka_drops(third, a, 0.02f, 0.08f); ka_drops(second, b, 0.02f, 0.11f);
    ani_to_end(); while (reacting) rest(1);
    rest(60);
}

/* ---- Reptile: acid over the head, and his tongue fetches the skull that is left ---- */

enum { BARF = 400, SPLATS = 400, FUMES = 100, TONGUE = 150 };
typedef struct Barf { MkHdr hdr; MkObj *obj, *on; unsigned int life, on_life; float ticks, steams; Cloud acid, splats, fumes; Flame a[BARF], b[SPLATS], c[FUMES]; } Barf;
static float p_barf(void) {                 /* out of his mouth and down to the floor, and what it does to the head */
    Barf* b = (Barf*)pdata_of_proc(aproc); MkObj* on = MK_HDR_LIVE(b->on, b->on_life);
    if (MK_HDR_LIVE(b->obj, b->life) == 0) return -1;
    for (int i = 0; i < b->acid.count; i++) {
        Flame* f = &b->acid.flame[i]; f->speed.y -= 0.003f * game_speed;
        if (f->at.y >= g_game_info.ground_height) continue;
        Vec at = f->at; at.y = g_game_info.ground_height + 0.01f; if (b->splats.count < SPLATS) { Flame* s = flame(&b->splats, at, 0.25f, 41); s->angle = 0; s->r = s->g = s->b = 170; }
        b->acid.flame[i--] = b->acid.flame[--b->acid.count];
    }
    if (b->ticks > 0) {
        Vec at, no = {0, 0, 0}; b->ticks -= game_speed; get_bone_world_pos(b->obj, HEAD, &at); calc_bone_world_mat(b->obj, HEAD); MKMATRIX* m = &b->obj->bones[HEAD]->matrix;
        for (int i = 0; i < 10; i++) {
            Vec from = {sfrand(0.01f), 0.05f + sfrand(0.01f), 0.15f + sfrand(0.01f)}, way = {sfrand(0.02f), frand(0.03f), frand(0.02f)}, mouth, out;
            v3_x_mat_add_v3(&mouth, &from, m, &at); v3_x_mat_add_v3(&out, &way, m, &no);
            Flame* f = flame(&b->acid, mouth, 0.2f, 1000); f->speed = out; f->r = f->g = f->b = 115; f->angle = 0;
        }
    }
    if (b->steams > 0 && on) {
        b->steams -= game_speed; Vec at = on->pos.value; at.y += 0.03f + frand(0.06f);
        Flame* f = flame(&b->fumes, near_to(at, 0.01f, 0, 0.01f), 0.25f, 61); f->speed = (Vec){sfrand(0.01f), frand(0.02f), sfrand(0.01f)}; f->r = 65; f->g = 108; f->b = 22; f->alpha = 128;
    }
    for (int i = 0; i < b->fumes.count; i++) b->fumes.flame[i].alpha = 128 * (1 - b->fumes.flame[i].age / 61);
    for (int i = 0; i < b->splats.count; i++) b->splats.flame[i].alpha = 255 * (1 - b->splats.flame[i].age / 41);
    cloud_tick(&b->acid); cloud_tick(&b->splats); cloud_tick(&b->fumes);
    return b->ticks > 0 || b->steams > 0 || b->acid.count || b->splats.count || b->fumes.count ? 1 : -1;
}
static Barf* barf(MkObj* on) {
    Barf* b = 0; int art = art_of(plyr_pdata);
    if (_create_mkproc_generic_nostack(0xA04F, 0x1F, p_barf, sizeof *b, &b) == 0 || b == 0) return 0;
    b->obj = plyr_obj; b->life = plyr_obj->hdr.instance; b->on = on; b->on_life = on ? on->hdr.instance : 0; b->ticks = 88; b->steams = 0;
    flames_start(&b->hdr, &b->acid, b->a, BARF, art, "DA_19", 64, 16, 16, 2, -1000);
    flames_start(&b->hdr, &b->splats, b->b, SPLATS, art, "DA_20", 64, 32, 4, 2, -800); cloud_flat(&b->splats);
    flames_start(&b->hdr, &b->fumes, b->c, FUMES, art, "DA_21", 0, 0, 1, 1, -1000);
    return b;
}
typedef struct Tongue { MkHdr hdr; MkObj *obj, *to; unsigned int life, to_life; float far; Cloud cloud; Flame flames[TONGUE]; } Tongue;
static float p_tongue(void) {
    Tongue* t = (Tongue*)pdata_of_proc(aproc); MkObj *me = MK_HDR_LIVE(t->obj, t->life), *to = MK_HDR_LIVE(t->to, t->to_life); Vec at, way;
    if (me == 0 || to == 0) return -1;
    get_bone_world_pos(me, HEAD, &at); at.y += 0.05f; way = to->pos.value; way.y += 0.1f; v3_sub_v3(&way, &way, &at);
    float all = normalize_v3_length(&way), step = 0.25f * game_speed;
    t->far = all > t->far + step ? t->far + step : all < t->far - step ? t->far - step : all;
    t->cloud.count = 0;
    for (float d = 0; d < t->far && t->cloud.count < TONGUE; d += 0.0375f) { Vec knot = at; v3_x_v_add_v3(&knot, &way, d); flame(&t->cloud, knot, 0.05f, 1000)->angle = 0; }
    return 1;
}
static void tongue(MkObj* to) {
    Tongue* t = 0;
    if (to == 0 || _create_mkproc_generic_tinystack(0xA050, 0x1F, p_tongue, sizeof *t, &t) == 0 || t == 0) return;
    t->obj = plyr_obj; t->life = plyr_obj->hdr.instance; t->to = to; t->to_life = to->hdr.instance; t->far = 0;
    flames_start(&t->hdr, &t->cloud, t->flames, TONGUE, art_of(plyr_pdata), "DA_6", 0, 0, 1, 1, -1000);
}
typedef struct Fetched { MkHdr hdr; MkObj *obj, *to; unsigned int life, to_life; int ticks; } Fetched;
static float p_fetched(void) {              /* the skull goes into his mouth */
    Fetched* s = (Fetched*)pdata_of_proc(aproc); MkObj *o = MK_HDR_LIVE(s->obj, s->life), *to = MK_HDR_LIVE(s->to, s->to_life); Vec way;
    if (o == 0 || to == 0) return -1;
    get_bone_world_pos(to, HEAD, &way); v3_sub_v3(&way, &way, &o->pos.value);
    if (s->ticks <= 0 || length_v3(&way) < 0.2f) { o->hdr.typed_vtbl->destroy(&o->hdr); return -1; }
    v3_x_v_add_v3(&o->pos.value, &way, 1.0f / s->ticks--); update_mkobj(o);
    return 1;
}
static void reptile(void) {
    int side = plyr_obj->flags.bit0A_6 ? 1 : 2; Vec at; MkObj* skull = own_model("DA_5", 0x8225); Held* h = 0;
    if (skull) { hide_obj(skull); h = held(skull, his_obj, NECK, none, 0); if (h) h->size = 1.25f; }
    plyr_anim_pdata->step = 0.75f; old(1078);
    ani_to_frame_x(66); plyr_anim_pdata->step = 1;
    ani_to_frame_x(74); plyr_obj->flags.launched = 0; random_voice(11); transition_to_anim_script(victim_anim, OWN(38), 11, 0.25f);
    ani_to_blend_frame(5);
    MkObjFlags mine = plyr_obj->flags, his = his_obj->flags;
    idle(victim_anim_proc); plyr_grab_other_flip_states(side, side);
    blend_to_ani(OWN(34), 3, 0.2f);
    ani_to_frame_x(124); Barf* b = barf(skull); old(369);
    ani_to_frame_x(130); if (b) b->steams = 120; old(368); random_voice_him(16);
    ani_to_frame_x(175); if (skull) unhide_obj(skull); obj_set_bone_collapse_flag(his_obj, HEAD);
    ani_to_end();
    release_other_player(); random_voice(11);
    xfer_proc(victim_anim_proc, p_animate); plyr_obj->flags = mine; his_obj->flags = his;
    set_anim_script(victim_anim, OWN(39), 3); set_anim_script(plyr_anim_pdata, OWN(35), 3);
    ani_to_frame_x(24); plyr_obj->flags.launched = 1; random_voice(12); random_foot(2);
    ani_to_frame_x(124); tongue(skull); old(365);
    ani_to_frame_x(138); old(366);
    ani_to_frame_x(175); old(367); shards(his_obj, CHUNKS, (Shards){NECK, 100, 0, {0, 0.05f, 0}, 0.05f, 3});
    if (h) h->to_life = 0;
    stream(0, his_pdata, his_obj, CHEST, none, (Vec){0, 0.75f, 0}); plyr_bleed_large_ext(his_pdata, 6, his_pdata); plyr_bleed_large_ext(his_pdata, CHEST, his_pdata);
    Fetched* s = 0;
    if (skull && _create_mkproc_generic_tinystack(0x810A, 0x1E, p_fetched, sizeof *s, &s) && s) { s->obj = skull; s->life = skull->hdr.instance; s->to = plyr_obj; s->to_life = plyr_obj->hdr.instance; s->ticks = 10; }
    ani_to_frame_x(185); old(370);
    ani_to_frame_x(220); transition_to_anim_script(victim_anim, OWN(40), 3, 0.1f); victim_anim->step = 0.5f;
    ani_to_frame_x(320); old(371);
    ani_to_frame_x(390); get_bone_offset_world_pos(his_obj, NECK, &(Vec){0, 0.25f, 0}, &at); big_pool(at, 0.6f, 9);
    f_fatality_finished = 1; xfer_player_proc(victim, player_sleep_forever);
    ani_to_end(); rest(60);
}

/* ---- Mavado: he pulls himself back on his ropes and comes with both boots, a hook on each ---- */

extern void rope_to(PlyrPdata* me, MkObj* obj, int bone, Vec to, float takes), rope_in(PlyrPdata* me, int bone, float takes);
static void ma_rope(int bone) {
    Vec way, to; uv_v3_to_v3(&way, &plyr_obj->pos.value, &his_obj->pos.value); get_bone_world_pos(plyr_obj, bone, &to);
    v3_x_v_add_v3(&to, &way, 1.3f); to.y = g_game_info.ground_height; old(257); rope_to(plyr_pdata, plyr_obj, bone, to, 6);
}
static void ma_steps(int bone) { Vec at; random_foot(1); get_bone_world_pos(plyr_obj, bone, &at); big_pool(at, 0.3f, 4); }
static void ma_tears(int bone, int sound) {
    old(sound); random_voice_him(3); spray(LARGE | BURST, plyr_obj, bone, his_pdata); spray(SPRAY | BURST_FAST, plyr_obj, bone, his_pdata);
}
static void ma_drops(MkObj* o, Held* h) { if (h) h->to_life = 0; if (o) thrown(o, (Vec){0, -0.04f, 0}, (Vec){0.01f, -0.02f, 0}, -0.004f, 0.7f, 0.08f, ka_lands); }
static void ma_gone(MkObj* o, Held* h) { if (h) h->to_life = 0; if (o) hide_obj(o); }
static void mavado(void) {
    int flipped = am_i_flipped() != 0, first = flipped ? HAND_L : HAND_R, second = flipped ? HAND_R : HAND_L; Vec at;
    MkObj *hook[2] = {own_model("DA_6", 0x6005), own_model("DA_6", 0x6005)}, *flesh = handful(MEAT_LARGE, 0x6007), *more = handful(MEAT_MEDIUM, 0x6008); Held *on[2] = {0, 0}, *h; const Vec sole = {0, -0.1f, 0.07f}, under = {0, -0.2f, 0};
    for (int i = 0; i < 2; i++) if (hook[i]) hide_obj(hook[i]);         /* the one for bone 7, and the one for bone 8 */
    ani_to_frame_x(25); ma_rope(first);
    ani_to_frame_x(30); old(258);
    ani_to_frame_x(77); ma_rope(second);
    ani_to_frame_x(82); old(258);
    ani_to_blend_frame(10); blend_to_ani(OWN(40), 0, 0.1f);
    ani_to_blend_frame(10); old(259); transition_to_anim_script_frame(plyr_anim_pdata, OWN(34), 0, 0.1f, 40); plyr_anim_pdata->step = 0.75f;
    ani_to_frame_x(105); old(259); ani_to_end(); ani_1_frame(); rest(1);
    ani_to_frame_x(40); old(259);
    ani_to_frame_x(105); old(259); ani_to_end(); ani_1_frame(); rest(1);
    ani_to_frame_x(22); blend_to_ani(OWN(41), 0, 0.1f); plyr_anim_pdata->step = 0.5f; ani_to_end(); ani_1_frame(); rest(1);
    plyr_anim_pdata->step = 0.75f;
    ani_to_blend_frame(10); blend_to_ani(OWN(35), 3, 0.1f); plyr_anim_pdata->step = 1;
    ani_to_blend_frame(10); blend_to_ani(OWN(42), 0, 0.1f);
    for (int i = 0; i < 2; i++) {
        int which = i ^ flipped;
        if (i == 0) ani_to_frame_x(20);
        if (hook[which]) { unhide_obj(hook[which]); on[which] = held(hook[which], plyr_obj, 7 + which, sole, 0); }
        old(258); plyr_anim_pdata->step = i ? 1 : 0.3f; ani_to_end();
        if (i) break;
        blend_to_ani(OWN(36), 3, 0.1f); plyr_anim_pdata->step = 0.2f; plyr_obj->flags.launched = 0; ani_to_end();
        set_anim_script(plyr_anim_pdata, OWN(37), 0); myvel_my_angle_y(0, -0.05f, -0.05f);
    }
    plyr_anim_pdata->frame = 0; old(260); old(422); random_voice(1);
    myvel_my_angle_y(0, 0.2f, 0.2f);
    for (float far = xz_distance_between_players(), now;; far = now) { now = xz_distance_between_players(); if (now > far) break; rest(1); if (now <= 1.25f) break; }
    stop_me();
    idle(victim_anim_proc); plyr_grab_other_flip_states(2, 0);
    set_anim_script(plyr_anim_pdata, OWN(39), 3); plyr_anim_pdata->step = 0.5f; old(256); random_voice_him(16);
    spray(RAIN, plyr_obj, 10, his_pdata);
    stream(0, plyr_pdata, plyr_obj, 10, none, (Vec){0.5f, 0, 0.5f}); stream(1, plyr_pdata, plyr_obj, 11, none, (Vec){-0.5f, 0, 0.5f});
    do { spray(LARGE, his_obj, CHEST, his_pdata); rest(4); } while (plyr_anim_pdata->frame < 9);
    spray(BURST_FAST, his_obj, CHEST, his_pdata); old(427); stream_stops(0); stream_stops(1);
    his_obj->flags.launched = 1; plyr_obj->pos.value.y -= 0.175f;
    rope_in(plyr_pdata, HAND_L, 10); rope_in(plyr_pdata, HAND_R, 10);
    plyr_anim_pdata->step = 1; spray(BURST | BURST_FAST, his_obj, CHEST, his_pdata);
    get_bone_world_pos(his_obj, 6, &at); big_pool(at, 1, 10); old(252);
    ani_to_frame_x(244);
    f_fatality_finished = 1; xfer_player_proc(victim, player_sleep_forever);
    ma_tears(11, 250); if (flesh) unhide_obj(flesh); h = flesh ? held(flesh, plyr_obj, 8, under, 1) : 0;
    ani_to_frame_x(275); ma_drops(flesh, h); plyr_anim_pdata->step = 0.25f; old(436);
    ani_to_frame_x(280); plyr_anim_pdata->step = 0.75f;
    ani_to_frame_x(300); ma_gone(hook[1], on[1]); plyr_anim_pdata->step = 1; old(258);
    ani_to_frame_x(314); ma_steps(11); plyr_obj->flags.launched = 1; plyr_obj->flags.bit09_6 = 1; his_obj->flags.launched = 1;
    ani_to_frame_x(342); ma_tears(10, 248); if (more) unhide_obj(more); h = more ? held(more, plyr_obj, 7, under, 1) : 0;
    ani_to_frame_x(370); ma_drops(more, h); plyr_anim_pdata->step = 0.25f; old(436);
    ani_to_frame_x(375); plyr_anim_pdata->step = 0.75f;
    ani_to_frame_x(385); ma_gone(hook[0], on[0]); plyr_anim_pdata->step = 1; old(258);
    ani_to_frame_x(397); ma_steps(10);
    ani_to_frame_x(444); ma_steps(11);
    ani_to_end(); rest(60);
}

/* ---- Cyrax: the arm out of his chest takes the head, beats him on the floor, pulls him in, and what is left comes out again ---- */

static void cy_shrinks(int a, int b) {
    Stretch* s = stretch(his_obj, 10);
    if (s) { s->bones[0] = a; s->bones[1] = b; s->bones[2] = -1; s->by[0] = s->by[1] = (Vec){-0.02f, -0.1f, -0.02f}; }
}
typedef struct Sized { MkHdr hdr; Held* it; unsigned int life; float to, by; MkObj* obj; } Sized;
static float p_sized(void) {
    Sized* s = (Sized*)pdata_of_proc(aproc);
    if (s->it->hdr.instance != s->life) return -1;
    s->it->size += s->by * game_speed;
    if (s->by > 0 ? s->it->size < s->to : s->it->size > s->to) return 1;
    s->it->size = s->to; if (s->to < 0.005f) hide_obj(s->obj);
    return -1;
}
static void cy_arm_grows(Held* h, MkObj* arm, float to, float by) {
    Sized* s = 0;
    if (h && _create_mkproc_generic_tinystack(0x601D, 0x1B, p_sized, sizeof *s, &s) && s) { s->it = h; s->life = h->hdr.instance; s->to = to; s->by = by; s->obj = arm; }
}
static void cy_gore(void) { spray(LARGE, plyr_obj, CHEST, his_pdata); spray(BURST, plyr_obj, CHEST, his_pdata); shards(plyr_obj, CHUNKS, (Shards){CHEST, 20, 0, {0, 0.02f, 0}, 0.03f, 2}); }
static void cy_slammed(float wide) {
    Vec at; his_obj->flags.launched = 1; old(231); random_voice_him(7); random_hit(1); plyr_bleed_small_cycle_ext(his_pdata, NECK, his_pdata);
    get_bone_world_pos(his_obj, NECK, &at); big_pool(at, wide, 8); shake_camera(2, 0.02f);
}
static void cy_lifted(void) { his_obj->flags.launched = 0; plyr_bleed_small_cycle_ext(his_pdata, NECK, his_pdata); old(229); }
static void cyrax(void) {
    static const int bones[] = {0x1000, 0x1001, 0x1002, 0x1004, 0x1005, 0x1006, 0x1007, 0x1008, 0x1009, 0x100A, 0x100B, 0};
    int second = outfit_look(plyr_pdata->plyr_info) == LOOK_DEADLY_2, from = second ? 6 : CHEST; const Vec heart = {0, 0.1f, 0.25f}; Vec at, way;
    MkObj* arm = own_model("DA_6", 0x6005); AnimPdata* moves = 0; Held* h = 0;
    if (arm && !build_bones_tbl(arm, bones)) { hide_obj(arm); arm = 0; }
    if (arm && create_mkproc_anim(0x5002, p_animate, &moves) && moves) {
        moves->obj = arm; moves->obj_instance = arm->hdr.instance; set_anim_script(moves, OWN(34), 3); moves->step = 1; moves->obj_movement_weight = 1; moves->field_60 = 0;
        arm->light_flags = plyr_obj->light_flags; hide_obj(arm);
        h = held(arm, plyr_obj, from, second ? (Vec){0, -0.02f, 0.13f} : (Vec){0, -0.036f, 0.1228f}, 0); if (h) h->size = 0.001f;
    }
    ani_to_frame_x(50); random_foot(1); old(217); if (arm) { unhide_obj(arm); cy_arm_grows(h, arm, 1, 0.05f); }
    ani_to_frame_x(71); old(227);
    ani_to_frame_x(82);
    set_anim_script(victim_anim, OWN(38), 3); victim_anim->frame = 82; his_obj->ang.y = plyr_obj->ang.y;
    BoneMatcherState* hold = arm ? start_bone_matcher(arm, 4, his_obj, HEAD, 5) : 0; unsigned int life = hold ? hold->hdr.instance : 0;
    if (hold) hold->parent_offset = (Vec){0, 0.2f, 0.2f};
    static const Vec ways[] = {{0, 0.1f, 0.25f}, {0, 0.1f, -0.25f}, {0.25f, 0.1f, 0}, {-0.25f, 0.1f, 0}};
    for (int i = 0; i < 4; i++) stream(i, his_pdata, his_obj, NECK, none, ways[i]);
    old(228); random_voice_him(3);
    ani_to_frame_x(100); old(229);
    ani_to_frame_x(110); his_obj->flags.launched = 0; for (int i = 0; i < 4; i++) stream_stops(i); old(230);
    ani_to_frame_x(187); cy_slammed(0.6f);
    ani_to_frame_x(193); cy_lifted();
    ani_to_frame_x(200); plyr_bleed_small_cycle_ext(his_pdata, NECK, his_pdata); old(230);
    ani_to_frame_x(293); cy_slammed(0.7f);
    ani_to_frame_x(299); cy_lifted();
    ani_to_frame_x(307); plyr_bleed_small_cycle_ext(his_pdata, NECK, his_pdata); old(230);
    ani_to_frame_x(401); cy_slammed(0.8f); get_bone_world_pos(his_obj, 3, &at); big_pool(at, 0.6f, 6);
    ani_to_frame_x(407); if (hold && hold->hdr.instance == life) hold->hdr.typed_vtbl->destroy(&hold->hdr);
    cy_lifted();
    ani_to_frame_x(426); plyr_bleed_small_cycle_ext(his_pdata, NECK, his_pdata);
    ani_to_frame_x(490); old(232); cy_arm_grows(h, arm, 0.001f, -0.03f);
    ani_to_frame_x(519); cy_gore(); old(428);
    ani_to_frame_x(522); obj_set_bone_collapse_flag(his_obj, HEAD); cy_gore();
    ani_to_frame_x(525); obj_set_bone_collapse_flag(his_obj, CHEST); old(429);
    ani_to_frame_x(529); obj_set_bone_collapse_flag(his_obj, 6);
    ani_to_frame_x(531); random_foot(1); cy_gore(); old(429);
    ani_to_frame_x(532); obj_set_bone_collapse_flag(his_obj, 3);
    ani_to_frame_x(536); start_bone_matcher(plyr_obj, 6, his_obj, 0, 5); cy_shrinks(1, 2); old(428);
    ani_to_frame_x(545); cy_shrinks(4, 5);
    ani_to_frame_x(555); old(217); random_foot(1); cy_gore();
    ani_to_frame_x(557); cy_shrinks(7, 8);
    ani_to_frame_x(560); xfer_player_proc(victim, player_sleep_forever); hide_player(his_pdata, 1); if (arm) hide_obj(arm); if (h) h->to_life = 0;
    ani_to_frame_x(573); random_foot(1); old(233);
    stream(0, his_pdata, plyr_obj, 6, none, heart);
    ani_x_more_frames(30); stream_stops(0);
    for (int i = 0; i < 3; i++) { plyr_bleed_small_cycle_ext(plyr_pdata, 6, his_pdata); ani_x_more_frames(30); }
    stream(0, his_pdata, plyr_obj, 6, none, heart);
    ani_to_frame_x(742); f_fatality_finished = 1; stream_stops(0);
    ani_to_frame_x(761); random_foot(1);
    ani_to_frame_x(773); old(217);
    stream(0, his_pdata, plyr_obj, 6, none, (Vec){0, 0, 1}); stream(1, his_pdata, plyr_obj, 6, none, (Vec){-0.2f, 0.5f, 1}); stream(2, his_pdata, plyr_obj, 6, none, (Vec){0.2f, 0.5f, 1});
    ani_to_frame_x(781); old(234); random_foot(1); cy_gore();
    way = (Vec){0.2f * gxMathSin(plyr_obj->ang.y), 0.05f, 0.2f * gxMathCos(plyr_obj->ang.y)};
    shards(plyr_obj, SKINS, (Shards){CHEST, 120, 1, way, 0.05f, 3}); piece(RIBS, plyr_obj, CHEST, 0.03f); piece(GUTS, plyr_obj, CHEST, 0.03f);
    ani_x_more_frames(20); shards(plyr_obj, CHUNKS, (Shards){CHEST, 120, 1, way, 0.05f, 3});
    ani_to_frame_x(840); old(222); for (int i = 0; i < 3; i++) stream_stops(i);
    ani_to_frame_x(878); random_foot(1);
    ani_to_end(); rest(60);
}

/* ---- Hsu Hao: a red ray out of his heart burns through the victim's waist, and the legs stay where they are ---- */

enum { RAY = 100, REEK = 250, SEARED = 25 };
static int hh_on;                       /* 1 the ray, 2 the smoke */
typedef struct Laser { MkHdr hdr; MkObj *obj, *to; unsigned int life, to_life; Cloud ray, reek, seared; Flame a[RAY], b[REEK], c[SEARED]; } Laser;
static float p_laser(void) {
    Laser* l = (Laser*)pdata_of_proc(aproc); MkObj *me = MK_HDR_LIVE(l->obj, l->life), *to = MK_HDR_LIVE(l->to, l->to_life); Vec at, way;
    if (me == 0 || to == 0) return -1;
    l->ray.count = 0;
    get_bone_world_pos(me, CHEST, &at); at.y -= 0.08f;
    if (hh_on & 1) {
        way = to->pos.value; way.y = at.y; v3_sub_v3(&way, &way, &at); float far = normalize_v3_length(&way);
        for (float d = 0.05f; d <= far && l->ray.count < RAY; d += 0.05f) { Vec p = at; v3_x_v_add_v3(&p, &way, d); Flame* f = flame(&l->ray, p, 0.4f, 1000); f->alpha = 100; f->angle = 0; }
        Vec hit = at; v3_x_v_add_v3(&hit, &way, far - 0.15f);
        Flame* f = flame(&l->seared, near_to(hit, 0.1f, 0.05f, 0.1f), 0.08f, 16); f->speed = (Vec){sfrand(0.02f), frand(0.03f), sfrand(0.02f)};
    }
    if (hh_on & 2) for (int i = 0; i < 2; i++) {
        Flame* f = flame(&l->reek, near_to(to->pos.value, 0.3f, 0.1f, 0.2f), 0.4f, 125); f->speed = (Vec){sfrand(0.015f), frand(0.02f), sfrand(0.015f)};
    }
    for (int i = 0; i < l->reek.count; i++) { Flame* f = &l->reek.flame[i]; f->speed.y += 0.0005f * game_speed; f->alpha = f->age < 16 ? 250 * f->age / 16 : 250 * (1 - (f->age - 16) / 110); }
    cloud_tick(&l->reek); cloud_tick(&l->seared);
    return hh_on || l->reek.count || l->seared.count ? 1 : -1;
}
static void hh_laser(void) {
    Laser* l = 0; int art = art_of(plyr_pdata); hh_on = 1;
    if (_create_mkproc_generic_nostack(0xA054, 0x1F, p_laser, sizeof *l, &l) == 0 || l == 0) return;
    l->obj = plyr_obj; l->life = plyr_obj->hdr.instance; l->to = his_obj; l->to_life = his_obj->hdr.instance;
    flames_start(&l->hdr, &l->ray, l->a, RAY, art, "DA_8", 0, 0, 1, 1, -2000);
    flames_start(&l->hdr, &l->reek, l->b, REEK, art, "DA_SMOKE", 64, 16, 16, 8, -2000);
    flames_start(&l->hdr, &l->seared, l->c, SEARED, art, "DA_9", 64, 16, 16, 1, -2000);
}
static MkObj* hh_torso;
static float hh_burns(void) {
    ani_to_frame_x(20); random_voice(16); hh_on |= 2;
    ani_to_end(); reacting = 0;
    blend_to_ani(OWN(39), 0, 0.1f); ani_to_blend_frame(10);
    for (;;) ani_to_end();
}
static void hh_pool(float wide, int many) { big_pool(plyr_obj->pos.value, wide, many); }
static float hh_falls(void) {
    old(239); reacting = 1;
    if (hh_torso) { unhide_obj(hh_torso); held(hh_torso, plyr_obj, 0, (Vec){0, -0.1f, 0}, 0); }
    blend_to_ani(OWN(40), 3, 0.1f); plyr_obj->flags.launched = 0; plyr_anim_pdata->step = 0.4f;
    for (int i = 1; i <= 11; i++) if (0xDB6 >> i & 1) obj_set_bone_collapse_flag(plyr_obj, i);      /* both legs, all the way down */
    ani_to_frame_x(18); f_fatality_finished = 1; shake_hit_voice(2, 0.02f, 9, 10); hh_on = 0; plyr_anim_pdata->step = 0.7f; hh_pool(0.5f, 6);
    ani_to_frame_x(37); shake_hit_voice(2, 0.02f, 9, 10);
    ani_to_frame_x(40); hh_pool(0.5f, 6); plyr_obj->flags.launched = 1;
    ani_to_end(); set_anim_script(plyr_anim_pdata, OWN(41), 3);
    for (float at = 30; at < plyr_anim_pdata->high_frame; at += 30) { hh_pool(0.1f, 2); ani_to_frame_x(at); }
    ani_to_end(); set_anim_script(plyr_anim_pdata, OWN(42), 3); ani_to_end();
    return ends_still();
}
static void hsuhao(void) {
    MkObj* legs = second_body(0); hh_torso = own_model("DA_7", 0x600D); if (hh_torso) hide_obj(hh_torso);
    transition_to_anim_script(victim_anim, OWN(38), 3, 0.1f); he_does(hh_burns);
    plyr_anim_pdata->step = 0.5f; victim_anim->step = 0.25f; ani_to_end(); victim_anim->step = 0.75f;
    set_anim_script(plyr_anim_pdata, OWN(34), 0); MslSoundHandle hum = heard(1170 + 238, 3, 1); hh_laser();
    do { plyr_anim_pdata->frame = 0; ani_to_end(); } while (reacting);
    if (legs) { legs_stand(legs); stream(0, his_pdata, legs, 1, none, (Vec){0.3f, 0.5f, 0}); }
    hh_on &= ~1; he_does(hh_falls); if (hum) snd_stop(hum);
    set_anim_script(plyr_anim_pdata, OWN(35), 3); ani_x_more_frames(10);
    if (legs) stream(1, his_pdata, legs, 2, none, (Vec){-0.3f, 0.5f, 0});
    ani_to_end();
    while (reacting) rest(10);
    stream_stops(0); stream_stops(1); rest(60);
}
