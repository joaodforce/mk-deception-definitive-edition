/* The second fatality of Deadly Alliance's Scorpion is João's idea, after the one he had in the first Mortal Kombat games: he takes his hood off, and under it is the burning skull. He leans back,
   breathes fire over his victim until only the skeleton stands there, and that falls to pieces.
   The hand at the head is from Liu Kang's second fatality, the breath is Onaga's, and the victim writhes as in the flames that this game's Scorpion calls up. */
#include "boneman.h"
enum { S_WRENCH = 0x7E10, S_BREATH, S_BURNS, S_FIRE };                      /* slots of their own */
enum { REACHES = 392, GRABS = 420, HOLDS_OUT = 486, LETS_GO_OF_IT = 498 };   /* frames of the wrench */
enum { CROUCHES = 22, LEANS_BACK = 40, BLOWS_OUT = 56, LUNGES = 110, BREATH_LAST = 131 };     /* and of the breath: between the last but one he bends down to the ground, which is left out */
enum { FIRE_BLAST = 0x10000 | 453, HELLFIRE = 0x10000 | 715 };      /* Onaga's fire without his roar, which João did not want here, and Scorpion's when he calls the flames up */
enum { OFF_AT = 30, THROWS_AT = 104, BREATHES = 124, BENDS = 150, FIRE_AT = 166, LIGHTS = 88, CATCHES = 181, CHARS = 190, BARE_AT = 276, FIRE_ENDS = 274, STILL_AT = 322, CRUMBLES = 338, POSES_AT = 388, ALL_DONE = 616 };   /* ticks */
/* when it all happens, from where the fire comes, and how much larger it is than Scorpion's: Onaga burns another to the bones too, in src/onaga_fatal.h */
static struct { float lights, fire_at, fire_ends, catches, bare_at, crumbles, big; Vec mouth; } burn;
static struct { AnimScript *wrench, *breath, *caught, *writhes; MkObj *skull, *bones, *he, *him; unsigned int skull_life, bones_life; int slot, already, own, falls; float hot, knocked, looks; } mask;

/* ---- the fire ---- */
enum { STREAM = 640, ON_HIM = 460, SMOKES = 120, GLOW = 160 };
typedef struct Breath { MkHdr hdr; MkObj* o; unsigned int life; float owed; Cloud fire, burning, reek, bits; Flame a[STREAM], b[ON_HIM], c[SMOKES], d[GLOW]; } Breath;
static MkObj* who_burns(void) { MkObj* b = MK_HDR_LIVE(mask.bones, mask.bones_life); return b && !b->flags.hidden ? b : mask.him; }
static Vec mouth(void) { const Quat q = in_world(mask.he, HEAD); return plus(joint(mask.he, HEAD), turned(q, burn.mouth), 1); }
static float p_breath(void) {
    static const unsigned char from[] = {CHEST, CHEST, 3, 3, HEAD, 15, 17, 0, 1, 2, 20, 21, 4, 5, 24, 25};
    Breath* b = (Breath*)pdata_of_proc(aproc); if (MK_HDR_LIVE(b->o, b->life) == 0) return -1;
    const float f = beat.frame, t = game_speed; MkObj* him = who_burns();
    const float blows = f >= burn.fire_at && f < burn.fire_ends ? smooth((f - burn.fire_at) / 6) * (1 - smooth((f - burn.fire_ends + 14) / 14)) : 0;
    if (blows > 0) {
        const Vec at = mouth(), to = joint(him, CHEST), way = plus(to, at, -1); const float far = size(way); Vec ahead = unit(way); ahead.y += 0.012f * sinf(f * 0.23f); const Vec side = {ahead.z, 0, -ahead.x}; ahead = unit(plus(ahead, side, 0.012f * sinf(f * 0.17f)));
        for (b->owed += 10 * blows * t; b->owed >= 1; b->owed -= 1) {
            const float fast = 0.115f + frand(0.03f), lasts = (far + 0.25f) / fast; Flame* l = flame(&b->fire, plus(around(at, 0.012f * burn.big), ahead, 0.0115f * fminf(10, b->owed - 1 + frand(1)) - 0.10f), burn.big * (0.055f + frand(0.06f)), lasts + frand(9));
            l->speed = plus(around((Vec){0}, 0.0055f), ahead, fast); l->speed.y += 0.002f; l->grow = burn.big * (0.011f + frand(0.009f)); l->alpha = 190; l->fade = 0.985f; l->angle = sfrand(3.1f); l->age = 3 + frand(6); l->life += l->age;      /* the picture's first round flash is left out */
        }
        for (int i = 0; i < b->fire.count; i++) { Flame* l = &b->fire.flame[i]; if (l->age > l->life - 9) l->speed = plus((Vec){0, 0.002f, 0}, l->speed, 0.84f); }       /* it breaks on him */
        if (frand(1) < 0.5f) { Flame* l = flame(&b->bits, plus(at, ahead, frand(far)), 0.05f + frand(0.06f), 40); l->speed = plus(around((Vec){0, 0.01f, 0}, 0.012f), ahead, 0.04f); }
    }
    if (mask.own && f >= burn.lights && f < burn.lights + 12) for (int i = 0; i < 4; i++) {      /* the monster's head goes up in flames at once */
        Flame* l = flame(&b->burning, around(joint(mask.he, HEAD), 0.07f), 0.14f + frand(0.16f), 14 + frand(14)); l->at.y += 0.06f; l->speed = (Vec){sfrand(0.009f), 0.010f + frand(0.020f), sfrand(0.009f)}; l->alpha = 200; l->fade = 0.96f; l->angle = sfrand(3.1f); l->age = 4 + frand(5); l->life += l->age;
        if (i == 0) { l = flame(&b->bits, around(joint(mask.he, HEAD), 0.1f), 0.05f + frand(0.05f), 45); l->speed = (Vec){sfrand(0.02f), 0.012f + frand(0.02f), sfrand(0.02f)}; }
    }
    if (mask.hot > 0 && !mask.falls) {
        for (float n = (f < burn.bare_at ? 4.5f : 7) * mask.hot * t; n > 0 && frand(1) < n; n -= 1) {
            Flame* l = flame(&b->burning, around(joint(him, from[randu0(16)]), 0.09f), 0.13f + frand(0.20f), 16 + frand(14)); l->speed = (Vec){sfrand(0.004f), 0.010f + frand(0.016f), sfrand(0.004f)}; l->alpha = 190; l->fade = 0.97f; l->angle = sfrand(3.1f); l->age = 5 + frand(6); l->life += l->age;
        }
        if (frand(1) < 0.16f + 0.2f * mask.hot) { Flame* l = flame(&b->reek, around(joint(him, HEAD), 0.18f), 0.25f, 70 + frand(30)); l->speed = (Vec){sfrand(0.004f), 0.014f + frand(0.01f), sfrand(0.004f)}; l->grow = 0.008f; l->alpha = 120; l->fade = 0.975f; }
    } else if (mask.falls && f < burn.crumbles + 150 && frand(1) < 0.10f) {       /* and what lies there smokes on */
        Flame* l = flame(&b->reek, around(joint(mask.him, HIPS), 0.4f), 0.2f, 80); l->at.y = g_game_info.ground_height + 0.08f; l->speed = (Vec){sfrand(0.002f), 0.007f + frand(0.006f), sfrand(0.002f)}; l->grow = 0.006f; l->alpha = 80; l->fade = 0.98f;
    }
    cloud_tick(&b->fire); cloud_tick(&b->burning); cloud_tick(&b->reek); cloud_tick(&b->bits);
    return 1;
}
static void fire_starts(void) {
    Breath* b = 0; if (_create_mkproc_generic_nostack(0x601A, 0xC, p_breath, sizeof *b, &b) == 0 || b == 0) return;
    b->o = plyr_obj; b->life = plyr_obj->hdr.instance; b->owed = 0;
    flames_start(&b->hdr, &b->reek, b->c, SMOKES, S_FIRE, "SOFT_SMOKE", 64, 16, 16, 5, -900); flames_start(&b->hdr, &b->fire, b->a, STREAM, S_FIRE, "SHANGFIRE", 64, 16, 16, 2, -1000);
    flames_start(&b->hdr, &b->burning, b->b, ON_HIM, S_FIRE, "SHANGFIRE", 64, 16, 16, 2, -1100); flames_start(&b->hdr, &b->bits, b->d, GLOW, S_FIRE, "EMBER", 64, 16, 16, 2, -1000);
}

/* ---- all of it is one take ---- */
static Place mask_seen[] = {{0, {2.3f, 1.35f, 1.5f}, {0, 1.2f, 0.3f}}, {OFF_AT + 4, {1.25f, 1.55f, 1.15f}, {0, 1.5f, 0.02f}}, {THROWS_AT - 14, {1.35f, 1.5f, 1.35f}, {0, 1.42f, 0.05f}}, {FIRE_AT - 6, {2.7f, 1.25f, 1.0f}, {0, 1.0f, 0.9f}},
    {BARE_AT - 26, {3.1f, 1.2f, 1.9f}, {0, 0.95f, 1.75f}}, {STILL_AT, {2.0f, 1.15f, 1.9f}, {0, 1.0f, 2.75f}}, {CRUMBLES + 26, {2.2f, 0.9f, 1.7f}, {0, 0.6f, 2.75f}}, {CRUMBLES + 100, {2.4f, 0.75f, 3.3f}, {0, 0.7f, 1.2f}}, {ALL_DONE, {1.45f, 0.6f, 3.9f}, {0.1f, 0.98f, 0.6f}}};
static void mask_watches(void) {
    enum { LAST = sizeof mask_seen / sizeof *mask_seen - 1 }; extern void set_camera_position(Vec*), look_at_target(Vec*); int n = 0;
    while (n < LAST - 1 && beat.frame >= mask_seen[n + 1].at) n++;
    const Place *b = &mask_seen[n], *c = b + 1, *a = n ? b - 1 : b, *d = n + 1 < LAST ? c + 1 : c; const float now = c->at - b->at, k = fminf(1, (beat.frame - b->at) / now);
    Vec eye = placed(other_way(flow(a->eye, b->eye, c->eye, d->eye, b->at - a->at, now, d->at - c->at, k, n == 0, n + 1 == LAST))), look = placed(other_way(flow(a->look, b->look, c->look, d->look, b->at - a->at, now, d->at - c->at, k, n == 0, n + 1 == LAST)));
    if (mask.own) { const float close = 0.34f * (1 - smooth((beat.frame - LIGHTS - 22) / 34)); eye = plus(eye, plus(look, eye, -1), close); look.y += 0.62f * close; eye.y += 0.3f * close; }
    set_camera_position(&eye); look_at_target(&look);
}
/* his jaw, as an angle: shut under the hood, a little open as he leans back, wide while the fire comes */
static float jaw(float f) { return 0.05f * smooth((f - OFF_AT - 6) / 20) + 0.13f * smooth((f - BREATHES) / 24) + 0.40f * smooth((f - FIRE_AT + 16) / 14) * (1 + 0.05f * sinf(f * 0.9f)) - 0.52f * smooth((f - FIRE_ENDS + 6) / 34); }
/* His head and half his neck turn to `to`, whatever the clip does with them: Onaga sweeps his from side to side. The burning skull looks where its fire goes */
static void looks_at(MkObj* o, Vec to, float much) {
    const Vec w = unit(plus(to, joint(o, HEAD), -1)); const Quat q = after(about((Vec){0, 1, 0}, atan2f(w.x, w.z)), about((Vec){1, 0, 0}, -asinf(w.y) - 0.14f));       /* the middle of the open mouth lies below where the eyes look */
    const Quat below = in_world(o, before(NECK)), neck = halfway(in_world(o, NECK), q, 0.5f * much), head = halfway(in_world(o, HEAD), q, much);
    *bone_turn(o, NECK) = even(after(undo(below), neck)); *bone_turn(o, HEAD) = even(after(undo(neck), head)); settle(o);
}
/* The skeleton is in him from the moment he starts to burn, joint for joint, and comes to light as he goes */
static void bones_follow(void) {
    MkObj *b = MK_HDR_LIVE(mask.bones, mask.bones_life), *o = mask.him; if (b == 0 || beat.frame < burn.catches || mask.falls) return;
    b->ang = o->ang; b->pos.value = o->pos.value;
    for (int i = 0; i < 26 && i < (int)b->bone_count && i < (int)o->bone_count; i++) if (b->bones[i] && o->bones[i]) *bone_turn(b, i) = *bone_turn(o, i);
    b->bones[0]->translation.value = o->bones[0]->translation.value; b->flags.transform_dirty = 1; settle(b);
}
/* The monster lowers his head, and throws it back as it catches fire */
static void head_nods(void) {
    const float f = beat.frame, down = 0.62f * smooth((f - LIGHTS + 38) / 26) * (1 - smooth((f - LIGHTS + 3) / 8)), up = 0.42f * smooth((f - LIGHTS + 1) / 9) * (1 - smooth((f - LIGHTS - 16) / 22));
    MkObj* o = mask.he; const Quat turn = after(after(beat.face, about((Vec){1, 0, 0}, up - down)), undo(beat.face)), half = halfway((Quat){0, 0, 0, 1}, turn, 0.5f);
    const Quat below = in_world(o, before(NECK)), neck = after(half, in_world(o, NECK)), head = after(turn, in_world(o, HEAD));
    *bone_turn(o, NECK) = even(after(undo(below), neck)); *bone_turn(o, HEAD) = even(after(undo(neck), head)); settle(o);
}
static void head_aims(void) { if (mask.looks > 0) looks_at(mask.he, joint(mask.him, CHEST), mask.looks); }
static void mask_goes_on(float time) {
    extern void outfit_skull_opens(MkObj*, float), outfit_fire_back(const PlyrInfo*, float); (void)time; outfit_fire_back(plyr_pdata->plyr_info, mask.looks);
    if (MK_HDR_LIVE(mask.skull, mask.skull_life)) outfit_skull_opens(mask.skull, jaw(beat.frame));
    if (hood_goes_on()) { random_hit(15); }
    bones_follow();
    if (mask.falls) { const float hard = boneman_goes_on(0); if (hard > 0 && beat.frame > mask.knocked + 4) { mask.knocked = beat.frame; noise(BOUNCE + randu0(3)); } }
}
static void bones_load(void) {
    AnimScript* none_of[CLIPS]; const unsigned int* words;
    if (fatality_load(2, none_of, CLIPS, &words) && (mask.bones = boneman_loads(FATALITY_SLOT)) != 0) {
        MkObj* b = mask.bones; mask.bones_life = b->hdr.instance; b->flags.hidden = 1; b->light_flags = his_obj->light_flags; insert_fgnd_mkobj(b); mk_insert(&b->hdr, &his_obj->child_list);
    }
}
static int mask_loads(void) {
    extern const MkFileEntry liukang_file_table[], dragonking_file_table[], scorpion_file_table[]; extern MkObj* outfit_skull(PlyrInfo*, int*); extern int outfit_is_skull(const PlyrInfo*), outfit_is_monster(const PlyrInfo*), outfit_fire_slot(const PlyrInfo*);
    AnimScript* none_of[CLIPS]; const unsigned int* words;
    memset(&mask, 0, sizeof mask); mask.he = plyr_obj; mask.him = his_obj; mask.already = outfit_is_skull(plyr_pdata->plyr_info);
    if (outfit_is_monster(plyr_pdata->plyr_info) && (mask.slot = outfit_fire_slot(plyr_pdata->plyr_info)) >= 0) mask.already = mask.own = 1;       /* João: his head looks like a skull as it is, so he keeps it and sets it on fire */
    mask.wrench = clip_from(S_WRENCH, liukang_file_table, "fat_anims_liukang_headrip.sec", 4); mask.breath = clip_from(S_BREATH, dragonking_file_table, "dragon_king_anims.sec", 37);
    mask.caught = clip_from(S_BURNS, scorpion_file_table, "scorpion_anims.sec", 21); mask.writhes = clip_of(S_BURNS, 22); clip_from(S_FIRE, dragonking_file_table, "sh_dragonking.sec", 0);
    if (!mask.wrench || !mask.breath || !mask.caught || !mask.writhes) return 0;
    if (!mask.already) { hood_loads(plyr_obj, (plyr_pdata->plyr_num == 0 ? 0x3000A : 0x4000A)); mask.skull = outfit_skull(plyr_pdata->plyr_info, &mask.slot); if (mask.skull) mask.skull_life = mask.skull->hdr.instance; }
    bones_load(); return 1;
}
void mask_off(MkProc* his_proc, MkProc* his_anim_proc, AnimPdata* his_anim, PlyrInfo* him) {
    extern void hide_obj(void*), arena_burns(MkObj*, float, const Vec*), xfer_camera(MkProcEntryFn, int), outfit_skull_burns(PlyrInfo*, int); extern float p_hold_camera_in_place(void);
    victim = his_proc; victim_anim_proc = his_anim_proc; victim_anim = his_anim; victim_info = him; reacting = 0; memset(streams, 0, sizeof streams); memset(&beat, 0, sizeof beat); carry = 0;
    if (!mask_loads()) return;
    burn.lights = LIGHTS; burn.fire_at = FIRE_AT; burn.fire_ends = FIRE_ENDS; burn.catches = CATCHES; burn.bare_at = BARE_AT; burn.crumbles = CRUMBLES; burn.big = 1; burn.mouth = (Vec){0, 0.043f, 0.085f};
    places(2.75f); xfer_player_proc(victim, player_sleep_forever); his_obj->pos_vel = plyr_obj->pos_vel = none;
    Vec he = joint(his_obj, HIPS), she = joint(plyr_obj, HIPS), way; xz_unit_vector(&way, &she, &he); const float to = gxMathArcTanYX(way.x, way.z), side = plyr_obj->flags.bit0A_6 ? -1 : 1;
    beat.heading = gxMathArcTanYX(-way.x, -way.z); beat.face = about((Vec){0, 1, 0}, beat.heading); beat.origin = she; beat.origin.y = g_game_info.ground_height; beat.rate = 1; beat.poses = mask_goes_on; beat.watches = mask_watches;
    xfer_camera(p_hold_camera_in_place, 1); fire_starts();
    const int hand = plyr_obj->flags.bit0A_6 ? HAND_R : HAND_L;
    if (!mask.already) {
        carry_starts(); until(2); goes_into(mask.wrench, REACHES, 14, to - side * 2.2f, 0, 0); xfer_proc(plyr_anim_proc, p_animate); random_hit(15);
        until(2 + GRABS - REACHES); hood_off(hand);
        if (MK_HDR_LIVE(mask.skull, mask.skull_life)) { mask.skull->flags.hidden = 0; outfit_skull_burns(plyr_pdata->plyr_info, mask.slot); }
        random_hit(15); snd_req(HELLFIRE); shake_camera(1, 0.01f);
        until(THROWS_AT); hood_thrown(turned(beat.face, other_way((Vec){-0.013f, 0.012f, -0.004f})));
    }
    else if (mask.own) {
        beat.frame = LIGHTS - 48; carry_starts(); if (MK_HDR_LIVE(carry, carry_life)) carry->adds = head_nods;
        until(LIGHTS); outfit_skull_burns(plyr_pdata->plyr_info, mask.slot); random_hit(15); snd_req(HELLFIRE); shake_camera(1, 0.012f);
    }
    else beat.frame = BREATHES - 40;       /* a skull already: no more than a look */
    until(BREATHES - 2); carry_starts(); until(BREATHES); goes_into(mask.breath, CROUCHES, 22, to, 0, 0); xfer_proc(plyr_anim_proc, p_animate);
    until(BENDS - 2); carry_starts(); if (MK_HDR_LIVE(carry, carry_life)) carry->adds = head_aims; until(BENDS); goes_into(mask.breath, LUNGES, 16, to, 0, 0); xfer_proc(plyr_anim_proc, p_animate); plyr_anim_pdata->step = (float)(BREATH_LAST - LUNGES) / (FIRE_ENDS - BENDS);
    while (beat.frame < FIRE_AT) { mask.looks = smooth((beat.frame - BENDS) / 14); until(beat.frame + 1); }
    mask.looks = 1; snd_req(FIRE_BLAST); shake_camera(1, 0.01f);
    until(CATCHES); transition_to_anim_script(victim_anim, mask.caught, 3, 0.15f); victim_anim->step = 1; xfer_proc(victim_anim_proc, p_animate); snd_req(HELLFIRE); swap_active_plyr_proc(); MslSoundHandle cry = plyr_pdata->character_id == CYRAX ? plyr_snd_req(20) : random_voice(14); swap_active_plyr_proc(); mask.hot = 0.5f;
    for (int state = 0, bare = 0; beat.frame < CRUMBLES; ) {
        const float f = beat.frame;
        if (state == 0 && victim_anim->frame >= victim_anim->high_frame - 1.5f) { transition_to_anim_script(victim_anim, mask.writhes, 3, 0.2f); state = 1; } else if (state && victim_anim->frame >= victim_anim->high_frame - 1.1f) victim_anim->frame = 0;
        if (f >= CHARS && f < BARE_AT) { const float gone = 0.04f + 0.97f * (f - CHARS) / (BARE_AT - CHARS); const Vec from = {0, 0.30f, 0.12f}; arena_burns(mask.him, gone, &from); if (MK_HDR_LIVE(mask.bones, mask.bones_life)) { arena_burns(mask.bones, -gone, &from); mask.bones->flags.hidden = 0; } }
        if (f >= BARE_AT && !bare) { bare = 1; arena_burns(mask.him, 0, 0); if (MK_HDR_LIVE(mask.bones, mask.bones_life)) arena_burns(mask.bones, 0, 0); hide_obj(mask.him); if (cry) snd_stop(cry); snd_req(HELLFIRE); shake_camera(2, 0.012f); }
        if (bare) victim_anim->step = 1 - smooth((f - BARE_AT - 14) / (STILL_AT - BARE_AT - 14));
        if (plyr_anim_pdata->frame > BREATH_LAST) plyr_anim_pdata->frame = BREATH_LAST;
        mask.looks = 1 - smooth((f - FIRE_ENDS - 4) / 30); mask.hot = f < FIRE_ENDS ? fminf(1, mask.hot + 0.012f) : 1 - 0.9f * smooth((f - FIRE_ENDS) / 40); until(f + 1);
    }
    mask.hot = 0; mask.falls = 1; noise(SPINE); boneman_falls((Vec){way.x * 0.004f, 0, way.z * 0.004f}); shake_camera(2, 0.012f);
    AnimScript *pose = winning_pose(FIRST_STYLE, 0), *loop = winning_pose(FIRST_STYLE, 1);
    until(POSES_AT - 2); carry_starts(); until(POSES_AT); f_fatality_finished = 1; goes_into(pose, 0, 26, to + side * 1.45f, 0, 0);
    while (plyr_anim_pdata->frame < plyr_anim_pdata->high_frame - 4 && beat.frame < ALL_DONE - 60) until(beat.frame + 1);
    carry_starts(); until(beat.frame + 2); goes_into(loop, 0, 20, plyr_obj->ang.y, 0, 0); until(ALL_DONE);
}
