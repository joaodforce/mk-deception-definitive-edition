/* Shang Tsung's second fatality is João's idea, after the one he had in Mortal Kombat 2: he goes into his victim as a green spirit, as Liu Kang does in his second one here. But he does not
   use the body: he swells inside it until it bursts, and stands there himself. This takes over from the lent script when the victim, all aglow, has risen (src/lent_fatal.c). */
enum { BURSTS_AT = 132, INSIDE_DONE = 520, INNER = 400 };
typedef struct Inside { MkHdr hdr; MkObj* o; unsigned int life; int bones; float clock, level; Vec lies[CARRIED]; Quat plain[CARRIED], made[CARRIED]; Cloud cloud; Flame flames[INNER]; } Inside;
static Inside* within; static unsigned int within_life;
static struct { Vec at, eye, look; float turn, far, side; } sees;

/* how far it has come: three surges that partly go back, and then it does not stop */
static float swollen(float f) {
    static const float surge[][3] = {{8, 0.34f, 0.18f}, {44, 0.58f, 0.36f}, {80, 0.80f, 0.60f}}; float all = 0, was = 0;
    for (int i = 0; i < 3; i++) { const float t = f - surge[i][0]; all += (surge[i][1] - was) * smooth(t / 9) + (surge[i][2] - surge[i][1]) * smooth((t - 12) / 18); was = surge[i][2]; }
    return 1.25f * all + 0.75f * smooth((f - 112) / 20);
}
static void grows(MkObj* o, int bone, float by) { MkBone* b = o->bones[bone]; if (b) { b->flags.scale_controlled = 1; b->scale = (Vec){by, by, by}; } }
static float swells_by(int bone) {
    switch (bone) {
    case 3: return 0.85f; case CHEST: return 0.62f; case HIPS: return 0.42f; case NECK: return 0.45f; case HEAD: return 0.38f;
    case 1: case 2: return 0.40f; case 4: case 5: return 0.24f; case 15: case 17: return 0.52f; case 20: case 21: return 0.42f; case 24: case 25: return 0.25f;
    default: return 0;
    }
}
/* The one goes and the other comes within a tick, and nobody may see that: the light fills all of the body before it bursts, is whitest then, and clears from the middle outwards.
   A row of lights along each limb of whoever stands there */
static void floods(Inside* s, MkObj* o, float wide, float lasts, float white, float out) {
    static const unsigned char along[][2] = {{HEAD, CHEST}, {CHEST, 3}, {3, HIPS}, {1, 4}, {2, 5}, {4, 7}, {5, 8}, {15, 20}, {17, 21}, {20, 24}, {21, 25}}; const Vec mid = joint(o, 3);
    const MkObj* c = MK_HDR_LIVE(camera_item.obj, camera_item.instance); const Vec near = c ? unit(plus(c->pos.value, mid, -1)) : none;       /* in front of the body, which would hide it */
    for (int i = 0; i < 11; i++) {
        const float k = 0.15f + frand(0.7f); Vec at = mix(joint(o, along[i][0]), joint(o, along[i][1]), k), way = unit(plus(at, mid, -1));
        Flame* l = flame(&s->cloud, around(plus(at, near, 0.42f), 0.05f), wide * (i < 7 ? 1 : 0.7f), lasts); l->speed = plus((Vec){0}, way, out); l->r = (unsigned char)(90 + 150 * white); l->b = (unsigned char)(80 + 150 * white); l->alpha = 235; l->fade = 1 - 2.2f / lasts; l->grow = out * 0.35f;
    }
}
static float p_inside(void) {
    Inside* s = (Inside*)pdata_of_proc(aproc); MkObj* o = MK_HDR_LIVE(s->o, s->life);
    if (o == 0) return -1;
    const int whole = o->flags.hidden == 0 && beat.frame < BURSTS_AT; s->clock += game_speed;
    if (whole) {
        static const Vec x = {1, 0, 0}, z = {0, 0, 1}; const float f = beat.frame, k = s->level = swollen(f), t = s->clock, shakes = 0.03f + 0.05f * k; float by[CARRIED];
        /* a joint that the animation did not set again since is still as it was left here */
        for (int i = 0; i < s->bones; i++) if (o->bones[i]) { if (memcmp(bone_turn(o, i), &s->made[i], sizeof(Quat))) s->plain[i] = *bone_turn(o, i); else *bone_turn(o, i) = s->plain[i]; }
        for (int i = 0; i < s->bones; i++) { by[i] = 1; const float much = swells_by(i); if (much > 0 && o->bones[i]) { by[i] = 1 + much * k * (1 + 0.16f * sinf(t * 0.42f + i * 1.9f) + 0.10f * sinf(t * 0.93f + i)); grows(o, i, by[i]); } }
        /* he gets thick and not long: what hangs from a swollen part moves out by a third of it only */
        for (int i = 1; i < s->bones; i++) if (o->bones[i] && !o->bones[i]->flags.cloth_candidate && o->bones[i]->transform_parent) {
            const MkBone* up = o->bones[i]->transform_parent; const float w = up->flags.scale_controlled ? up->scale.x : 1; o->bones[i]->translation.value = plus((Vec){0}, s->lies[i], (1 + 0.38f * (w - 1)) / w);
        }
        /* it throws his head back and shakes all of him */
        bend(o, SPINE_LOW, x, -0.13f * fminf(1.2f, k) + shakes * 0.5f * sinf(t * 1.7f)); bend(o, CHEST, x, -0.12f * fminf(1.2f, k) + shakes * 0.5f * sinf(t * 1.3f)); bend(o, CHEST, z, shakes * 0.6f * sinf(t * 0.61f));
        bend(o, HEAD, x, -0.24f * fminf(1, k) + shakes * sinf(t * 1.9f)); bend(o, HEAD, z, 1.6f * shakes * sinf(t * 0.8f));
        for (int i = 0; i < 4; i++) { static const unsigned char arm[] = {15, 17, 20, 21}; bend(o, arm[i], x, shakes * 1.4f * sinf(t * (1.1f + 0.13f * i) + i * 2)); bend(o, arm[i], z, shakes * 1.2f * sinf(t * (0.9f + 0.17f * i) + i)); }
        for (int i = 0; i < s->bones; i++) if (o->bones[i]) s->made[i] = *bone_turn(o, i);
        settle(o);
        /* the light gets out where it can */
        static const unsigned char from[] = {CHEST, 3, HEAD, 15, 17, 0, 1, 2, 20, 21, 4, 5};
        for (int i = frand(1) < 0.35f + k ? 1 + (int)(2.6f * k) : 0; i > 0; i--) {
            Vec at = joint(o, from[randu0(12)]), out = {sfrand(0.012f), 0.004f + frand(0.016f), sfrand(0.012f)};
            Flame* l = flame(&s->cloud, around(at, 0.10f), 0.34f + 0.34f * k, 26); l->speed = plus((Vec){0}, out, 0.6f + k); l->r = 110; l->b = 90; l->alpha = 150 + 100 * fminf(1, k); l->fade = 0.93f; l->grow = 0.004f;
        }
    }
    if (whole && beat.frame > BURSTS_AT - 16) for (int i = beat.frame > BURSTS_AT - 7 ? 2 : 1; i > 0; i--) floods(s, o, 0.34f + 0.30f * smooth((beat.frame - BURSTS_AT + 16) / 14), 12, smooth((beat.frame - BURSTS_AT + 10) / 9), 0.004f);
    cloud_tick(&s->cloud);
    return whole || s->cloud.count || beat.frame < BURSTS_AT + 4 ? 1 : -1;
}
static void inside_starts(void) {
    within = 0; MkProc* p = _create_mkproc_generic_nostack(0x6018, 0xC, p_inside, sizeof *within, &within);
    if (p == 0 || within == 0) return;
    within_life = ((MkHdr*)within)->instance; within->o = his_obj; within->life = his_obj->hdr.instance; within->clock = within->level = 0; memset(within->made, 0, sizeof within->made); within->bones = his_obj->bone_count < CARRIED ? his_obj->bone_count : CARRIED;
    for (int i = 0; i < within->bones; i++) if (his_obj->bones[i]) within->lies[i] = his_obj->bones[i]->translation.value;
    flames_start(&within->hdr, &within->cloud, within->flames, INNER, art_of(plyr_pdata), "DA_SOUL", 0, 0, 1, 1, -1000);
}
/* The whole move is seen from the side from which the script looked on, without a cut: angle, distance and height, and how high the middle of the picture is */
static void inside_watches(void) {
    static const Place way[] = {{0}, {60, {0.16f, 2.8f, 0.9f}, {1.12f}}, {118, {0.30f, 2.5f, 0.75f}, {1.2f}}, {BURSTS_AT + 22, {0.34f, 3.7f, 1.0f}, {1.05f}}, {BURSTS_AT + 120, {0.16f, 3.3f, 1.0f}, {1.05f}}, {BURSTS_AT + 260, {0, 2.7f, 1.15f}, {1.15f}}};
    enum { LAST = sizeof way / sizeof *way - 1 }; extern void set_camera_position(Vec*), look_at_target(Vec*); int n = 0;
    Place first = {0, {0, sees.far, sees.eye.y - g_game_info.ground_height}, {sees.look.y - g_game_info.ground_height}};
    while (n < LAST - 1 && beat.frame >= way[n + 1].at) n++;
    const Place *b = n ? &way[n] : &first, *c = &way[n + 1], *a = n > 1 ? &way[n - 1] : &first, *d = n + 1 < LAST ? c + 1 : c; const float now = c->at - b->at, k = fminf(1, (beat.frame - b->at) / now);
    Vec eye = flow(a->eye, b->eye, c->eye, d->eye, b->at - a->at, now, d->at - c->at, k, n == 0, n + 1 == LAST), look = flow(a->look, b->look, c->look, d->look, b->at - a->at, now, d->at - c->at, k, n == 0, n + 1 == LAST);
    if (beat.frame > BURSTS_AT + 2) { Vec he = joint(plyr_obj, HIPS); const float k2 = 1 - powf(0.93f, game_speed); sees.at.x += (he.x - sees.at.x) * k2; sees.at.z += (he.z - sees.at.z) * k2; }
    Vec from = {sees.at.x + eye.y * sinf(sees.turn + sees.side * eye.x), g_game_info.ground_height + eye.z, sees.at.z + eye.y * cosf(sees.turn + sees.side * eye.x)}, to = {sees.at.x, g_game_info.ground_height + look.x, sees.at.z}, off = plus(sees.look, sees.at, -1);
    off.y = 0; to = plus(to, off, 1 - smooth(beat.frame / 60)); set_camera_position(&from); look_at_target(&to);
}
static void bursts_open(void) {
    static const struct { short bone; float up; } from[] = {{HEAD, 0.06f}, {CHEST, 0.05f}, {3, 0.04f}, {4, 0.03f}, {5, 0.03f}}; Vec at = joint(his_obj, 3);
    for (int i = 0; within && i < within->bones; i++) if (his_obj->bones[i]) { if (i) his_obj->bones[i]->translation.value = within->lies[i]; if (swells_by(i) > 0) grows(his_obj, i, 1); }        /* the pieces are as large as he was */
    settle(his_obj);
    for (int i = 0; i < 5; i++) spew(plyr_pdata, his_obj, from[i].bone, (Spew){"DA_21", 12, 20, 1, 2, 0.08f, 0, 255, 2, -0.002f, 2, 180, 0.13f, {0, 0, 0}, {0, from[i].up, 0}});
    extern void limb_sever_explode_apart(PlyrInfo*, float, float, float, int); limb_sever_explode_apart(victim_info, 1, 0.03f, 0.3f, 3);
    for (int i = 0; i < 15; i++) { MkObj* limb = MK_HDR_LIVE(his_pdata->severed_limbs[i].obj, his_pdata->severed_limbs[i].instance); if (limb) limb->pos_vel = plus((Vec){0}, limb->pos_vel, 1.35f); }
    meat(his_obj, CHEST); meat(his_obj, HEAD); piece(HEART, his_obj, CHEST, 0.07f); piece(RIBS, his_obj, CHEST, 0.06f); piece(GUTS, his_obj, 3, 0.05f); piece(STOMACH, his_obj, 3, 0.06f); piece(LIVER, his_obj, 3, 0.07f); piece(KIDNEY, his_obj, 3, 0.07f);
    for (int i = 0; i < 6; i++) { piece(MEAT_MEDIUM, his_obj, CHEST, 0.08f); piece(MEAT_SMALL, his_obj, CHEST, 0.09f); }
    spray(BURST | BURST_FAST, his_obj, CHEST, his_pdata); big_pool(at, 0.9f, 10); random_hit(5); snd_req(SOUND_RIP); old(215); shake_camera(5, 0.06f);
    if (within) for (int i = 0; i < 46; i++) {       /* and all of the spirit with it */
        const float a = i * 2.4f, up = sfrand(1); Flame* l = flame(&within->cloud, plus(at, (Vec){0, 1, 0}, 0.2f + 0.4f * up), 0.7f, 50); const float fast = 0.03f + frand(0.06f);
        l->speed = (Vec){fast * cosf(a), 0.03f * up, fast * sinf(a)}; l->r = 110; l->b = 90; l->alpha = 255; l->fade = 0.93f; l->grow = 0.012f;
    }
}
/* what he wears hangs as it should, and does not fly after him from where he went away */
static void hangs_down(MkObj* o) {
    for (unsigned int i = 0; i < o->cloth_bone_count; i++) {
        ClothBone* c = &o->cloth_bones[i]; const MkBone* up = c->bone ? c->bone->transform_parent : 0; if (up == 0) continue;
        const Vec v = c->local_cloth_position, r = *(const Vec*)&up->matrix.right, u = *(const Vec*)&up->matrix.up, a = *(const Vec*)&up->matrix.at, p = *(const Vec*)&up->matrix.pos;
        *(Vec*)&c->bone->matrix.pos = plus(plus(plus(p, r, v.x), u, v.y), a, v.z); c->velocity = (Vec){0};
    }
}
void from_inside(MkProc* his_proc, MkProc* his_anim_proc, AnimPdata* his_anim, PlyrInfo* him) {
    extern void* get_animation(int); extern float p_animate(void), p_hold_camera_in_place(void); extern void xfer_camera(MkProcEntryFn, int), show_player(PlyrPdata*), lent_body_returns(MkObj*), shang_laughs(void);
    AnimScript *pose = get_animation(30), *loop = get_animation(31); MkObj* c = MK_HDR_LIVE(camera_item.obj, camera_item.instance);
    victim = his_proc; victim_anim_proc = his_anim_proc; victim_anim = his_anim; victim_info = him; reacting = 0; memset(streams, 0, sizeof streams); memset(&beat, 0, sizeof beat); memset(&sees, 0, sizeof sees);
    if (c == 0 || pose == 0 || loop == 0) return;
    xfer_player_proc(victim, player_sleep_forever); xfer_proc(victim_anim_proc, p_animate); victim_anim->step = 0.3f; his_obj->pos_vel = none;
    beat.face = (Quat){0, 0, 0, 1}; beat.rate = 1; beat.poses = ends_poses; beat.watches = inside_watches;
    Vec ahead = {sinf(c->ang.y) * cosf(c->ang.x), -sinf(c->ang.x), cosf(c->ang.y) * cosf(c->ang.x)}, off;
    sees.at = joint(his_obj, HIPS); sees.eye = c->pos.value; off = plus(sees.eye, sees.at, -1); off.y = 0; sees.far = size(off); sees.look = plus(sees.eye, ahead, sees.far); sees.turn = atan2f(off.x, off.z); sees.side = plyr_obj->flags.bit0A_6 ? -1 : 1;
    xfer_camera(p_hold_camera_in_place, 1); inside_starts();
    until(8); snd_req(SOUND_GRIP); random_voice_him(5); shake_camera(1, 0.01f);
    until(44); random_voice_him(5); random_hit(5); shake_camera(2, 0.016f);
    until(80); snd_req(SOUND_GRIP); random_voice_him(14); shake_camera(3, 0.022f); start_blood_particles(SPRAY, HEAD, his_pdata, his_obj);
    until(112); random_hit(5); start_blood_particles(SPRAY | LARGE, CHEST, his_pdata, his_obj); shake_camera(3, 0.028f);
    until(BURSTS_AT);
    bursts_open(); beat.stop = 3;
    /* he is where the other one was, and looks at who looks on */
    Vec stands = {sees.at.x, plyr_obj->pos.value.y, sees.at.z}, face = {0, sees.turn, 0}; const float side = plyr_obj->flags.bit0A_6 ? -1.4f : 1.4f;       /* his pose looks past his shoulder */ stands.y = g_game_info.ground_height;
    lent_body_returns(plyr_obj); move_player(plyr_obj, &stands, &face); plyr_obj->pos_vel = none; plyr_obj->flags.launched = 1; carry = 0;
    goes_into(pose, 0, 0, sees.turn + side, 0, 0); hangs_down(plyr_obj); xfer_proc(plyr_anim_proc, p_animate); show_player(plyr_pdata);
    if (within && within_life == within->hdr.instance) for (int i = 0; i < 9; i++) floods(within, plyr_obj, 0.80f - 0.03f * i, 13 + 3 * i, 1 - 0.12f * i, 0.005f + 0.0035f * i);
    f_fatality_finished = 0;
    until(BURSTS_AT + 14); random_voice(11);
    while (plyr_anim_pdata->frame < plyr_anim_pdata->high_frame - 5 && beat.frame < BURSTS_AT + 220) until(beat.frame + 1);
    carry_starts(); until(beat.frame + 3); goes_into(loop, 0, 20, plyr_obj->ang.y, 0, 0);
    int laughed = 0;
    while (beat.frame < INSIDE_DONE) {
        if (beat.frame >= BURSTS_AT + 110 && !laughed) { laughed = 1; shang_laughs(); f_fatality_finished = 1; }
        until(beat.frame + 1); if (plyr_anim_pdata->frame >= plyr_anim_pdata->high_frame - 1) plyr_anim_pdata->frame = 0;
    }
}
