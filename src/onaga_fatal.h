/* Onaga's finishing moves, for a player's Onaga only: the original has none for a boss. His own movements are all from Deception's disc. */
enum { S_FLIGHT = 0x7E14 };        /* his other movements */
enum { ROAR = 0x10000 | 463 };
static struct { MkObj *he, *him; float jolt, since; const Place* seen; int last; float stands, up, eye_up, rises, room, look_up, face; int flies; void (*adds)(void); Vec at, from, to; float leaves, lands; } onaga;
/* ---- what all of them use ---- */
typedef struct Puff { MkHdr hdr; Cloud cloud; Flame a[60]; } Puff;
static float p_puff(void) { Puff* p = (Puff*)pdata_of_proc(aproc); if (p->cloud.count == 0) return -1; for (int i = 0; i < p->cloud.count; i++) { Vec* v = &p->cloud.flame[i].speed; v->x *= 0.93f; v->z *= 0.93f; } cloud_tick(&p->cloud); return 1; }
static void ground_dust(Vec at, int many, float fast) {          /* a ring of it runs out over the ground; the pictures are Onaga's, in S_FIRE */
    Puff* p = 0; if (_create_mkproc_generic_nostack(0x601B, 0xC, p_puff, sizeof *p, &p) == 0 || p == 0) return;
    flames_start(&p->hdr, &p->cloud, p->a, 60, S_FIRE, "SOFT_SMOKE", 64, 16, 16, 5, -900); at.y = g_game_info.ground_height + 0.1f;
    for (int i = 0; i < many; i++) { const float a = 6.2832f * (i + frand(0.8f)) / many, v = fast * (0.5f + frand(0.9f)); Flame* f = flame(&p->cloud, plus(at, (Vec){sinf(a), 0, cosf(a)}, 0.3f), 0.35f + frand(0.25f), 46 + frand(24)); f->speed = (Vec){v * sinf(a), 0.004f + frand(0.008f), v * cosf(a)}; f->grow = 0.016f; f->alpha = 200; f->fade = 0.97f; f->angle = sfrand(3.1f); f->r = 190; f->g = 175; f->b = 150; }
}
static void ground_shakes(float much) { onaga.jolt = much; onaga.since = 0; }
static Vec way_aside(Vec eye, Vec look) { const Vec w = unit(plus(look, eye, -1)); return unit((Vec){w.z, 0, -w.x}); }
static void onaga_watches(void) {         /* through its places without a stop, and it shakes with the ground */
    extern void set_camera_position(Vec*), look_at_target(Vec*); int n = 0; while (n < onaga.last - 1 && beat.frame >= onaga.seen[n + 1].at) n++;
    const Place *b = &onaga.seen[n], *c = b + 1, *a = n ? b - 1 : b, *d = n + 1 < onaga.last ? c + 1 : c; const float now = c->at - b->at, k = fminf(1, (beat.frame - b->at) / now);
    Vec eye = placed(other_way(flow(a->eye, b->eye, c->eye, d->eye, b->at - a->at, now, d->at - c->at, k, n == 0, n + 1 == onaga.last))), look = placed(other_way(flow(a->look, b->look, c->look, d->look, b->at - a->at, now, d->at - c->at, k, n == 0, n + 1 == onaga.last)));
    eye.y += onaga.eye_up; look.y += onaga.flies == 1 ? onaga.up : onaga.look_up; onaga.since += game_speed; const float t = onaga.since, much = onaga.jolt * powf(2.7182818f, -t / 11);
    if (much > 0.002f) { const float y = much * cosf(t * 1.35f), z = 0.45f * much * sinf(t * 1.9f + 0.6f); eye.y += y; look.y += 0.35f * y; look = plus(look, way_aside(eye, look), z); eye.y = fmaxf(eye.y, g_game_info.ground_height + 0.12f); }
    set_camera_position(&eye); look_at_target(&look);
}
static float onaga_starts(float apart, const Place* seen, int count, void (*goes_on)(float)) {        /* gives the way he faces */
    extern void xfer_camera(MkProcEntryFn, int); extern float p_hold_camera_in_place(void);
    memset(&onaga, 0, sizeof onaga); onaga.he = plyr_obj; onaga.him = his_obj; onaga.seen = seen; onaga.last = count - 1;
    places(apart); xfer_player_proc(victim, player_sleep_forever); his_obj->pos_vel = plyr_obj->pos_vel = none;
    Vec he = joint(his_obj, HIPS), she = joint(plyr_obj, HIPS), way; xz_unit_vector(&way, &she, &he);
    beat.heading = gxMathArcTanYX(-way.x, -way.z); beat.face = about((Vec){0, 1, 0}, beat.heading); beat.origin = she; beat.origin.y = g_game_info.ground_height; beat.rate = 1; beat.poses = goes_on; beat.watches = onaga_watches;
    xfer_camera(p_hold_camera_in_place, 1); return gxMathArcTanYX(way.x, way.z);
}
static void onaga_into(AnimScript* clip, float frame, float ticks, float to) { carry_starts(); if (MK_HDR_LIVE(carry, carry_life)) carry->adds = onaga.adds; until(beat.frame + 2); goes_into(clip, frame, ticks, to, 0, 0); onaga.face = to; xfer_proc(plyr_anim_proc, p_animate); }
static void onaga_poses(float to, float side, float until_when) {        /* his victory, as in the original */
    AnimScript *pose = clip_of(S_FLIGHT, 10), *loop = clip_of(S_FLIGHT, 11);
    onaga_into(pose, 0, 24, to + side * 1.2f); snd_req(0x10000 | 461);
    while (plyr_anim_pdata->frame < plyr_anim_pdata->high_frame - 3) until(beat.frame + 1);
    onaga_into(loop, 0, 16, plyr_obj->ang.y); until(until_when);
}
/* ---- burned to the bones: he roars, his fire leaves only the skeleton standing, and one stomp of his brings that down ---- */
enum { B_RISE_FROM = 8, B_ROAR = 26, B_FIRE = 50, B_CATCHES = 61, B_CHARS = 70, B_BARE = 160, B_FIRE_ENDS = 164, B_STILL = 206, B_STOMP = 212, B_LIFTS = 4, B_DOWN = 39, B_FALLS = B_STOMP + 2 + B_DOWN - B_LIFTS, B_POSE = B_FALLS + 44, B_DONE = B_POSE + 210 };
static const Place burn_seen[] = {{0, {3.3f, 1.4f, 2.4f}, {0, 1.35f, 0.7f}}, {B_ROAR + 8, {2.5f, 1.1f, 2.7f}, {0, 1.8f, 0.3f}}, {B_FIRE + 10, {3.9f, 1.4f, 2.0f}, {0, 1.35f, 1.7f}}, {B_BARE - 20, {3.5f, 1.25f, 2.6f}, {0, 1.2f, 2.0f}},
    {B_STILL, {3.0f, 0.85f, 3.3f}, {0, 1.25f, 1.9f}}, {B_FALLS, {3.6f, 0.6f, 3.6f}, {0, 1.2f, 1.7f}}, {B_FALLS + 50, {3.6f, 0.6f, 4.3f}, {0, 1.1f, 1.7f}}, {B_DONE, {3.0f, 0.6f, 5.1f}, {0, 1.35f, 1.2f}}};
static void burn_aims(void) { if (mask.looks > 0) looks_at(onaga.he, joint(onaga.him, CHEST), 0.6f * mask.looks); }
static void burn_goes_on(float time) { (void)time; bones_follow(); if (mask.falls) { const float hard = boneman_goes_on(0); if (hard > 0 && beat.frame > mask.knocked + 4) { mask.knocked = beat.frame; noise(BOUNCE + randu0(3)); } } }
static void onaga_burns(void) {
    extern const MkFileEntry dragonking_file_table[], scorpion_file_table[]; extern void hide_obj(void*), arena_burns(MkObj*, float, const Vec*);
    memset(&mask, 0, sizeof mask); mask.he = plyr_obj; mask.him = his_obj;
    mask.breath = clip_from(S_BREATH, dragonking_file_table, "dragon_king_anims.sec", 37); mask.caught = clip_from(S_BURNS, scorpion_file_table, "scorpion_anims.sec", 21); mask.writhes = clip_of(S_BURNS, 22);
    AnimScript *stomp = clip_of(S_BREATH, 24), *stance = clip_of(S_BREATH, 0); clip_from(S_FLIGHT, dragonking_file_table, "dragonking_anims.sec", 10); clip_from(S_FIRE, dragonking_file_table, "sh_dragonking.sec", 0);
    if (!mask.breath || !mask.caught || !mask.writhes || !stomp || !stance) return;
    bones_load();
    burn.lights = -999; burn.fire_at = B_FIRE; burn.fire_ends = B_FIRE_ENDS; burn.catches = B_CATCHES; burn.bare_at = B_BARE; burn.crumbles = B_FALLS; burn.big = 1.7f; burn.mouth = (Vec){0, 0.05f, 0.2f};
    const float to = onaga_starts(3.4f, burn_seen, sizeof burn_seen / sizeof *burn_seen, burn_goes_on), side = plyr_obj->flags.bit0A_6 ? -1 : 1; fire_starts();
    onaga_into(mask.breath, B_RISE_FROM, 14, to); if (MK_HDR_LIVE(carry, carry_life)) carry->adds = burn_aims;
    until(B_ROAR); snd_req(ROAR); ground_shakes(0.03f);
    plyr_anim_pdata->step = (BLOWS_OUT - plyr_anim_pdata->frame) / (B_FIRE - beat.frame);
    until(B_FIRE); snd_req(FIRE_BLAST); ground_shakes(0.05f); plyr_anim_pdata->step = (float)(LUNGES - BLOWS_OUT) / (B_FIRE_ENDS - B_FIRE);
    while (beat.frame < B_CATCHES) { mask.looks = smooth((beat.frame - B_FIRE) / 14); until(beat.frame + 1); }
    transition_to_anim_script(victim_anim, mask.caught, 3, 0.15f); victim_anim->step = 1; xfer_proc(victim_anim_proc, p_animate); snd_req(HELLFIRE); swap_active_plyr_proc(); MslSoundHandle cry = plyr_pdata->character_id == CYRAX ? plyr_snd_req(20) : random_voice(14); swap_active_plyr_proc(); mask.hot = 0.5f;
    for (int state = 0, bare = 0, stamps = 0, roared = 0; beat.frame < B_FALLS; ) {
        const float f = beat.frame; const int bones = MK_HDR_LIVE(mask.bones, mask.bones_life) != 0; const Vec from = {0, 0.30f, 0.12f};
        if (state == 0 && victim_anim->frame >= victim_anim->high_frame - 1.5f) { transition_to_anim_script(victim_anim, mask.writhes, 3, 0.2f); state = 1; } else if (state && victim_anim->frame >= victim_anim->high_frame - 1.1f) victim_anim->frame = 0;
        if (f >= B_CHARS && f < B_BARE) { const float gone = 0.04f + 0.97f * (f - B_CHARS) / (B_BARE - B_CHARS); arena_burns(mask.him, gone, &from); if (bones) { arena_burns(mask.bones, -gone, &from); mask.bones->flags.hidden = 0; } }
        if (f >= B_BARE && !bare) { bare = 1; arena_burns(mask.him, 0, 0); if (bones) arena_burns(mask.bones, 0, 0); hide_obj(mask.him); if (cry) snd_stop(cry); snd_req(HELLFIRE); if (!bones) ground_dust(joint(mask.him, HIPS), 40, 0.04f); }        /* without Deadly Alliance's skeleton nothing is left but smoke */
        if (bare) victim_anim->step = 1 - smooth((f - B_BARE - 6) / (B_STILL - B_BARE - 6));
        if (f >= B_FIRE_ENDS && !roared) { roared = 1; plyr_anim_pdata->step = 0.6f; }
        mask.looks = f < B_FIRE_ENDS ? smooth((f - B_FIRE) / 14) : 1 - smooth((f - B_FIRE_ENDS) / 24); mask.hot = f < B_FIRE_ENDS ? fminf(1, mask.hot + 0.015f) : 1 - 0.9f * smooth((f - B_FIRE_ENDS) / 34);
        if (f >= B_STOMP && !stamps) { stamps = 1; onaga_into(stomp, B_LIFTS, 12, to); shout(6); } else until(f + 1);
    }
    f_fatality_finished = 1; mask.hot = 0; mask.falls = 1; beat.stop = 4; ground_shakes(0.24f); shake_camera(6, 0.06f); noise(SLAM); noise(STOMP); noise(SPINE);
    const Vec foot = joint(plyr_obj, 7), other = joint(plyr_obj, 8); ground_dust(foot.y < other.y ? foot : other, 50, 0.10f);
    if (MK_HDR_LIVE(mask.bones, mask.bones_life)) { const Vec away = unit(plus(joint(mask.him, HIPS), joint(plyr_obj, HIPS), -1)); boneman_falls((Vec){away.x * 0.02f, 0.03f, away.z * 0.02f}); }
    until(B_POSE); onaga_poses(to, side, B_DONE);
}
/* ---- up into the air with him, for the two that follow: the flight is that of his throw ---- */
enum { TAKES_HIM = 34, TAKES_OFF = 44, RISE = 0x10000 | 452, WINGS = 0x10000 | 472, TOUCHES = 0x10000 | 450 };
static AnimScript* flight(int n) { return clip_of(S_FLIGHT, n); }        /* 1 seizes him and crouches, 2 flies with him, 3 lifts him over his head and throws, 4 falls and lands */
static Vec onaga_way(float f) { return mix(onaga.from, onaga.to, smooth(fmaxf(0, fminf(1, (f - onaga.leaves) / (onaga.lands - onaga.leaves))))); }
static void onaga_flies(void) {                 /* by speed and not by place: the clip moves him too, and whom he holds is put to him after that */
    if (onaga.flies == 0 || onaga.flies == 3) return;
    if (onaga.flies == 1) { const float was = onaga.up; onaga.up = fminf(onaga.room, was + onaga.rises * game_speed); plyr_obj->pos_vel = (Vec){0, (onaga.up - was) / game_speed, 0}; onaga.eye_up = 0.45f * fminf(onaga.up, onaga.room - 0.8f); }
    else if (onaga.flies == 2) plyr_obj->pos_vel = plus(onaga_way(beat.frame + 1), onaga_way(beat.frame), -1);
    plyr_obj->flags.launched = plyr_obj->flags.moving = 1; plyr_obj->flags.bit09_6 = 0;        /* as init_air_move has it: else the clip puts him back on the ground */
}
static void onaga_goes(Vec from, Vec to, float leaves, float lands) { onaga.flies = 2; onaga.from = from; onaga.to = to; onaga.leaves = leaves; onaga.lands = lands; }
static const Place lift_seen[] = {{0, {3.5f, 1.35f, 2.3f}, {0, 1.35f, 0.7f}}, {TAKES_HIM, {4.0f, 0.7f, 2.0f}, {0, 1.35f, 0.5f}}, {TAKES_OFF + 8, {4.1f, 0.6f, 1.8f}, {0, 1.6f, 0.4f}}, {600, {4.1f, 0.6f, 1.8f}, {0, 1.6f, 0.4f}}};
static void onaga_seizes(const Place* seen, int count, void (*goes_on)(float)) {        /* up to the tick in which his feet leave the ground */
    extern float arena_ceiling(float, float, float); extern const MkFileEntry dragonking_file_table[];
    clip_from(S_FLIGHT, dragonking_file_table, "dragonking_anims.sec", 10); clip_from(S_FIRE, dragonking_file_table, "sh_dragonking.sec", 0);
    const float ground = g_game_info.ground_height; onaga_starts(1.6f, seen, count, goes_on);
    onaga.stands = plyr_obj->pos.value.y; onaga.rises = 0.2f; onaga.room = 14; for (int i = 0; i < 5; i++) onaga.room = fminf(onaga.room, arena_ceiling(beat.origin.x + (i == 1) - (i == 2), beat.origin.z + (i == 3) - (i == 4), ground + 2.5f) - ground - 3.0f);
    onaga.room = fmaxf(onaga.room, 0.4f);
    two_player_animation(flight(1), 1); random_hit(0); swap_active_plyr_proc(); random_voice(2); swap_active_plyr_proc();
    until(TAKES_HIM - 14); shout(6); until(TAKES_HIM); snd_req(RISE); snd_req(WINGS);
    until(TAKES_OFF); ground_shakes(0.10f); ground_dust(beat.origin, 40, 0.10f); set_anim_script_frame(plyr_anim_pdata, flight(2), 0, 0); plyr_anim_pdata->step = 0.7f; random_hit(8); swap_active_plyr_proc(); random_voice(13); swap_active_plyr_proc();
}
/* Gives the tick at which all is black. Under a low roof that is sooner */
static float onaga_lifts(void (*goes_on)(float)) {
    extern void fade_to_black(int, int); onaga_seizes(lift_seen, sizeof lift_seen / sizeof *lift_seen, goes_on); onaga.flies = 1;
    const float dark = TAKES_OFF + 6 + fminf(24, fmaxf(0, onaga.room / onaga.rises - 14));
    until(dark); fade_to_black(20, 0); until(dark + 15); return dark + 15;
}
/* ---- torn apart in the sky: high up he turns his victim on the back between his hands, pulls until there are two halves, holds them out and drops them ---- */
enum { A_UP = 104, A_LIFTS = 92, A_HAS = A_LIFTS + 30, A_TEARS = A_HAS + 74, A_DROPS = A_TEARS + 74, A_CUT = A_DROPS + 26, A_HITS = A_CUT + 20, A_THUDS = A_HITS + 9, A_FALLS = A_THUDS + 22, A_TOUCHES = A_FALLS + 31, A_POSE = A_TOUCHES + 40, A_DONE = A_POSE + 230 };
typedef struct Half { MkObj* o; Quat w; Vec at, speed, axis; float turns, since; int down, felt; } Half;      /* `at`: the joint it is torn at, or held by */
static struct { MkObj* legs; int on, torn, loose; Quat was; Vec from, right, ahead, middle; float pull, gap, faces[2]; Half half[2]; } rip;
static Quat axes(Vec up, Vec front) {          /* a body whose head is there and whose face looks there, as far as that goes */
    const Quat q = arc((Vec){0, 1, 0}, up); const Vec z = turned(q, (Vec){0, 0, 1}); up = unit(up); front = unit(plus(front, up, -dot(front, up)));
    return after(about(up, atan2f(dot(cross(z, front), up), dot(z, front))), q);
}
static void put_half(MkObj* o, Quat w, int bone, Vec at) {       /* turned like this, with this joint there; more than one bone: the middle of two */
    extern void update_mkobj(void*); const Quat stands = about((Vec){0, 1, 0}, o->ang.y); o->flags.airborne = 1; o->flags.launched = 0; o->pos_vel = none; o->bones[0]->translation.value = (Vec){0};
    *bone_turn(o, 0) = even(after(undo(stands), w)); update_mkobj(o); settle(o); const Vec is = bone < 0 ? mix(mix(joint(o, 1), joint(o, 2), 0.5f), mix(joint(o, 4), joint(o, 5), 0.5f), 0.4f) : joint(o, bone);
    o->pos.value = plus(o->pos.value, plus(at, is, -1), 1); update_mkobj(o); settle(o);
}
static Vec thighs(MkObj* o) { return mix(mix(joint(o, 1), joint(o, 2), 0.5f), mix(joint(o, 4), joint(o, 5), 0.5f), 0.4f); }
static void rip_hand(int side, Vec to, float much) { const Quat was = beat.face; beat.face = about((Vec){0, 1, 0}, onaga.he->ang.y); hand_to(onaga.he, side, to, much); beat.face = was; }
static void rip_lies(Half* h, int upper) {         /* down to the ground, once more a little up, and then it lies there */
    static const signed char top[] = {3, 9, 16, 20, 21, 24, 25}, low[] = {0, 1, 2, 4, 5, 7, 8}; const float ground = g_game_info.ground_height; float under = 9;
    h->speed.y -= 0.006f * game_speed; h->at = plus(h->at, h->speed, game_speed); h->w = even(after(about(h->axis, h->turns * game_speed), h->w));
    if (h->down) { h->since += game_speed; h->w = halfway(h->w, axes(h->axis, (Vec){0, 1, 0}), smooth(h->since / 14)); }
    put_half(h->o, h->w, upper ? 9 : HIPS, h->at); for (int i = 0; i < 7; i++) under = fminf(under, joint(h->o, upper ? top[i] : low[i]).y - ground - (i < 3 ? 0.12f : 0.06f));
    if (under < 0) {
        h->at.y -= under; put_half(h->o, h->w, upper ? 9 : HIPS, h->at);
        if (h->speed.y < -0.04f) {
            h->down++; h->turns = 0; h->axis = unit((Vec){h->speed.x, 0, h->speed.z}); if (upper) h->axis = plus(none, h->axis, 1); else h->axis = plus(none, h->axis, -1);
            h->speed = plus(none, h->speed, 0.3f); h->speed.y = h->down == 1 ? 0.035f : 0;
        } else h->speed = plus(none, h->speed, 0.7f), h->speed.y = 0;
    }
}
/* A clip that has come to its end does not write its pose anew: what was added last time is taken off first */
static struct { Quat made[BONES], plain[BONES]; } rip_was[2];
static void rip_plain(int n, MkObj* o, int adds) {
    for (int i = 1; i < (int)o->bone_count && i < BONES; i++) if (o->bones[i]) { Quat* q = bone_turn(o, i); if (adds) rip_was[n].made[i] = *q; else { if (memcmp(q, &rip_was[n].made[i], sizeof *q) == 0) *q = rip_was[n].plain[i]; rip_was[n].plain[i] = *q; } }
}
static void rip_moves(void);
static void rip_poses(void) {
    if (!rip.on) return;
    extern void update_mkobj(void*); onaga.him->ang.y = rip.faces[1]; update_mkobj(onaga.him); onaga.he->ang.y = onaga.face; update_mkobj(onaga.he);        /* the game turns the two to each other */
    rip_plain(0, onaga.he, 0); rip_plain(1, onaga.him, 0); settle(onaga.he); settle(onaga.him); rip_moves(); rip_plain(0, onaga.he, 1); rip_plain(1, onaga.him, 1);
}
static void rip_moves(void) {
    MkObj *he = onaga.he, *his = onaga.him; const float f = beat.frame, in = smooth((f - A_LIFTS) / (A_HAS - A_LIFTS)); const Vec up = {0, 1, 0}, x = {1, 0, 0};
    const int near = dot(plus(joint(he, 24), joint(he, 25), -1), rip.right) > 0 ? 1 : -1;          /* which hand is on the side of the victim's head */
    if (rip.legs) for (unsigned int i = 1; i < rip.legs->bone_count && i < his->bone_count; i++) if (rip.legs->bones[i] && his->bones[i]) rip.legs->bones[i]->rotation = his->bones[i]->rotation, rip.legs->bones[i]->translation = his->bones[i]->translation;
    if (rip.loose) { rip_lies(&rip.half[0], 1); if (rip.legs) rip_lies(&rip.half[1], 0); return; }
    /* he strains with it */
    const float hold = smooth((f - A_LIFTS) / 12), t = f, heaves = rip.torn ? 0 : rip.pull, shakes = heaves * sinf(t * 1.9f) * 0.012f;
    bend(he, SPINE_LOW, x, -0.10f * heaves + shakes - 0.12f * rip.gap); bend(he, 9, x, -0.10f * heaves - 0.08f * rip.gap); settle(he);
    Vec middle = plus(plus(joint(he, 9), rip.ahead, 0.80f), up, -0.42f + 0.08f * heaves + 0.12f * rip.gap); rip.middle = middle; middle = mix(rip.from, middle, in);
    const Quat across = axes(rip.right, plus(up, rip.ahead, 0.55f));
    if (!rip.torn) {
        bend(his, SPINE_LOW, x, -0.10f * in - 0.16f * heaves + shakes); bend(his, 9, x, -0.08f * in - 0.10f * heaves); bend(his, NECK, x, -0.25f * in - 0.2f * heaves);
        for (int i = 0; i < 2; i++) { const float beats = 0.35f * in * sinf(t * 0.31f + i * 2.1f); bend(his, 4 + i, x, in * (0.55f + 0.4f * sinf(t * 0.27f + i * 2.4f))); bend(his, i ? 17 : 15, x, beats); }
        put_half(his, halfway(rip.was, across, in), SPINE_LOW, middle);
        rip_hand(near, plus(joint(his, NECK), rip.right, 0.02f), hold); rip_hand(-near, thighs(his), hold); return;
    }
    /* two halves: each hangs from the hand that has it */
    const float g = rip.gap, hangs = smooth((f - A_TEARS) / 26), swings = 0.12f * hangs * sinf((f - A_TEARS) * 0.16f) * powf(2.7f, -(f - A_TEARS) / 45);
    Vec top = plus(plus(middle, rip.right, 0.42f + 0.62f * g), up, 0.25f * g), low = plus(plus(middle, rip.right, -0.36f - 0.62f * g), up, 0.22f * g);
    put_half(his, halfway(across, axes(plus(plus(none, up, 1), rip.right, 0.35f + swings), plus(rip.ahead, rip.right, -0.3f)), hangs), NECK, top);
    if (rip.legs) put_half(rip.legs, halfway(across, axes(plus(plus(none, up, 1), rip.right, 0.55f - swings), plus(rip.ahead, rip.right, 0.3f)), hangs), -1, low);
    rip_hand(near, top, 1); rip_hand(-near, low, 1); rip.half[0].at = joint(his, 9); rip.half[1].at = rip.legs ? joint(rip.legs, HIPS) : low;
}
static const Place torn_seen[] = {{0, {3.5f, 1.35f, 2.3f}, {0, 1.35f, 0.7f}}, {TAKES_HIM, {4.0f, 0.7f, 2.0f}, {0, 1.35f, 0.5f}}, {TAKES_OFF + 10, {3.9f, 0.5f, 2.6f}, {0, 1.6f, 0.4f}}, {A_LIFTS, {2.9f, 0.8f, 3.6f}, {0, 1.7f, 0.5f}},
    {A_HAS + 10, {0.8f, 1.3f, 3.9f}, {0, 1.7f, 0.4f}}, {A_TEARS - 8, {0.3f, 1.25f, 2.75f}, {0, 1.6f, 0.4f}}, {A_TEARS + 14, {0.15f, 1.15f, 3.9f}, {0, 1.6f, 0.4f}}, {A_DROPS, {-0.3f, 1.0f, 4.0f}, {0, 1.6f, 0.4f}}, {A_CUT + 4, {-0.4f, 1.1f, 4.3f}, {0, 1.5f, 0.4f}}};
static const Place down_seen[] = {{A_CUT, {0.9f, 0.5f, 4.6f}, {0, 1.9f, 0.4f}}, {A_HITS, {0.8f, 0.5f, 4.6f}, {0, 0.75f, 0.4f}}, {A_FALLS + 8, {0.6f, 0.55f, 4.7f}, {0, 0.9f, 0.4f}}, {A_TOUCHES, {0.6f, 0.6f, 4.7f}, {0, 1.1f, 0.3f}}, {A_POSE, {0.7f, 0.65f, 4.5f}, {0, 1.2f, 0.2f}}, {A_POSE + 90, {0.8f, 0.7f, 4.2f}, {0, 1.3f, 0.2f}}, {A_DONE, {0.9f, 0.7f, 4.1f}, {0, 1.3f, 0.2f}}};
static void torn_goes_on(float time) {
    for (int i = 0; i < 2; i++) {
        Half* h = &rip.half[i]; if (h->felt || h->down == 0) continue;
        h->felt = 1; const int bone = i ? HIPS : CHEST; Vec at = h->at; at.y = g_game_info.ground_height + 0.01f; random_hit(13); snd_req(SOUND_RIP + 1); shake_camera(4, 0.045f); ground_shakes(0.08f);
        meat(h->o, bone); big_pool(at, 0.5f, 8); spray(BURST | BURST_FAST, h->o, bone, his_pdata); for (int n = 0; n < 3; n++) piece(MEAT_SMALL, h->o, bone, 0.04f);
    }
    (void)time; onaga_flies(); if (onaga.flies == 2 && beat.frame < A_CUT) onaga.eye_up = onaga.look_up = onaga_way(beat.frame).y - onaga.from.y;
}
static void onaga_tears(void) {
    extern void release_other_player(void); extern int arena_is(const char*); memset(&rip, 0, sizeof rip); memset(rip_was, 0, sizeof rip_was); rip.legs = second_body(0);
    onaga_seizes(torn_seen, sizeof torn_seen / sizeof *torn_seen, torn_goes_on); const float high = fminf(onaga.room, arena_is("darkprison") || arena_is("netherbelly") ? 0.7f : 9);        /* there is nothing to see above the walls of these two */ const Vec from = plyr_obj->pos.value;
    onaga_goes(from, plus(from, (Vec){0, high, 0}, 1), TAKES_OFF, A_UP);
    until(A_LIFTS); carry_starts(); until(A_LIFTS + 2);
    rip.ahead = (Vec){sinf(plyr_obj->ang.y), 0, cosf(plyr_obj->ang.y)}; rip.right = turned(beat.face, other_way((Vec){1, 0, 0})); rip.was = in_world(his_obj, 0); rip.from = joint(his_obj, SPINE_LOW);
    release_other_player(); xfer_proc(victim_anim_proc, p_animate); victim_anim->step = 0; onaga.adds = carry->adds = rip_poses; rip.on = 1; rip.faces[0] = onaga.face = plyr_obj->ang.y; rip.faces[1] = his_obj->ang.y; shout(6);
    for (int n = 0; beat.frame < A_TEARS; ) {
        static const float pulls[][2] = {{A_HAS, 0.55f}, {A_HAS + 24, 0.75f}, {A_HAS + 48, 1}}; const float f = beat.frame; rip.pull = 0;
        for (int i = 0; i < 3; i++) rip.pull = fmaxf(rip.pull, pulls[i][1] * smooth((f - pulls[i][0]) / 7) * (i == 2 ? 1 : 1 - smooth((f - pulls[i][0] - 9) / 11)));
        if (n < 3 && f >= pulls[n][0] + 3) { n++; random_hit(5); swap_active_plyr_proc(); random_voice(n == 3 ? 14 : 13); swap_active_plyr_proc(); shout(5); shake_camera(2, 0.015f); if (n > 1) spray(SPRAY, his_obj, SPINE_LOW, his_pdata); }
        until(f + 1);
    }
    if (rip.legs) { unhide_obj(rip.legs); for (unsigned int i = 1; i < rip.legs->bone_count; i++) if (rip.legs->bones[i] && rip.legs->bones[i]->tag != 0x9000 && rip.legs->bones[i]->transform_parent && !leg(rip.legs->bones[i])) obj_set_bone_collapse_flag(rip.legs, i); limb_sever_show_z_meat_chunks(rip.legs, 14, 0); stream(0, his_pdata, rip.legs, SPINE_LOW, none, (Vec){0, 0.4f, 0}); }
    for (unsigned int i = 1; i < his_obj->bone_count; i++) if (his_obj->bones[i] && his_obj->bones[i]->tag != 0x9000 && his_obj->bones[i]->transform_parent && leg(his_obj->bones[i])) obj_set_bone_collapse_flag(his_obj, i);
    limb_sever_show_z_meat_chunks(his_obj, 13, 0); stream(1, his_pdata, his_obj, SPINE_LOW, none, (Vec){0, -0.3f, 0}); rip.torn = 1; f_fatality_finished = 1; beat.stop = 5; ground_shakes(0.12f); snd_req(SOUND_RIP); noise(SPINE); random_hit(13); shake_camera(5, 0.05f);
    spray(BURST | BURST_FAST, his_obj, SPINE_LOW, his_pdata); start_blood_particles(LARGE | RAIN, SPINE_LOW, his_pdata, his_obj); meat(his_obj, SPINE_LOW); piece(GUTS, his_obj, SPINE_LOW, 0.04f); piece(LIVER, his_obj, SPINE_LOW, 0.04f); piece(STOMACH, his_obj, SPINE_LOW, 0.03f); for (int i = 0; i < 4; i++) piece(MEAT_SMALL, his_obj, SPINE_LOW, 0.05f);
    transition_to_anim_script(victim_anim, shared_ani[SHARED_ANI_BACK_GETUP_12], 3, 0.06f); victim_anim->step = 0;
    for (float next = A_TEARS + 8, roared = 0; beat.frame < A_DROPS; ) {
        const float x = beat.frame - A_TEARS; rip.gap = 1 - powf(2.7f, -x / 5) * cosf(x * 0.12f); if (beat.frame >= next) { next += 7; start_blood_particles(SPRAY | RAIN, SPINE_LOW, his_pdata, his_obj); }
        if (x > 22 && !roared) { roared = 1; snd_req(ROAR); ground_shakes(0.03f); } until(beat.frame + 1);
    }
    for (int i = 0; i < 2; i++) { Half* h = &rip.half[i]; h->o = i ? rip.legs : his_obj; if (h->o == 0) continue; h->w = in_world(h->o, 0); h->speed = plus((Vec){0, 0.03f, 0}, rip.right, i ? -0.012f : 0.012f); h->axis = rip.ahead; h->turns = i ? 0.05f : -0.05f; }
    rip.loose = 1; random_hit(8); until(A_CUT);
    /* seen from the ground, where they come down; then he does */
    onaga.seen = down_seen; onaga.last = sizeof down_seen / sizeof *down_seen - 1; onaga.eye_up = onaga.look_up = 0; onaga.jolt = 0;
    for (int i = 0; i < 2; i++) { Half* h = &rip.half[i]; const float t = i ? A_THUDS - A_CUT : A_HITS - A_CUT; if (h->o == 0) continue; h->speed.y = -0.13f; h->at = plus(plus(beat.origin, rip.right, i ? -1.25f : 1.15f), rip.ahead, i ? 0.9f : 1.2f); h->at = plus(h->at, h->speed, -t); h->at.y = g_game_info.ground_height + 0.2f + 0.13f * t + 0.003f * t * t; }
    until(A_FALLS); onaga_into(flight(4), 31, 10, rip.faces[0]); { Vec at = plus(from, rip.ahead, -1.6f), face = {0, rip.faces[0], 0}, to = at; at.y += fminf(high, 6); move_player(plyr_obj, &at, &face); onaga_goes(at, to, beat.frame, A_TOUCHES); }
    until(A_TOUCHES); onaga.flies = 0; plyr_obj->pos_vel = none; plyr_obj->flags.moving = 0; plyr_obj->flags.bit09_6 = 1; snd_req(TOUCHES); ground_shakes(0.16f); ground_dust(plyr_obj->pos.value, 40, 0.1f);
    until(A_POSE); onaga_poses(rip.faces[0], plyr_obj->flags.bit0A_6 ? -1.1f : 1.1f, A_DONE);
}
/* ---- the spears of his temple: the screen goes black in the flight, and it goes on over the ring of spears ---- */
enum { S_TEMPLE = 0x7E15, S_SPEARS, T_IN = 200, T_THROW = T_IN + 22, T_LETS_GO = T_THROW + 43, T_SPEARED = T_LETS_GO + 20, T_FALLS = T_SPEARED + 92, T_LANDS = T_FALLS + 31, T_POSE = T_LANDS + 40, T_DONE = T_POSE + 230 };
static const Place spears_seen[] = {{T_IN - 1, {4.9f, 7.4f, -0.6f}, {0, 5.0f, 4.6f}}, {T_THROW + 14, {4.7f, 7.2f, 1.8f}, {0, 6.1f, 6.8f}}, {T_LETS_GO - 3, {4.3f, 6.2f, 3.7f}, {0, 5.9f, 8.0f}}, {T_SPEARED - 2, {2.3f, 1.7f, 8.1f}, {0, 1.0f, 10.3f}},
    {T_SPEARED + 26, {1.75f, 0.95f, 8.7f}, {0, 0.75f, 10.4f}}, {T_SPEARED + 70, {1.95f, 0.75f, 8.5f}, {0, 0.6f, 10.45f}}, {T_FALLS, {2.4f, 0.9f, 8.3f}, {0, 0.8f, 10.0f}},
    {T_LANDS, {4.3f, 1.1f, 7.9f}, {-0.2f, 1.25f, 8.35f}}, {T_POSE + 30, {4.6f, 1.1f, 8.0f}, {-0.2f, 1.2f, 8.75f}}, {T_DONE, {4.9f, 1.1f, 7.7f}, {-0.2f, 1.2f, 8.75f}}};
static Vec over_there(float x, float y, float z) { return placed(other_way((Vec){x, y, z})); }
/* The death trap of the temple leaves a body standing with its hips at the spear's tip, so nothing is seen to go through it. Here the spear is that same one of the ring, but the body
   lies back across it, runs down it and hangs on it by the chest: the turn and the place of the body are ours, its limbs begin with the trap's own movements. */
static const Vec spear_tip = {-0.019f, 0.966f, 10.299f}, spear_way = {0.033f, -0.614f, 0.789f};        /* down the shaft */
static struct { int on, slips; Quat was; Vec from; float floor; } spit;
static Vec on_spear(float far) { Vec v = plus(spear_tip, spear_way, far); v.y += spit.floor; return v; }        /* so far down from its tip */
static float run_down(float t) { return 0.10f + 0.52f * smooth(t / 5) + 0.10f * smooth((t - 48) / 6) + 0.14f * smooth((t - 74) / 30); }
static void aims(MkObj* o, int bone, int next, Vec way, float much) {        /* this limb hangs that way */
    const Quat above = in_world(o, before(bone)); const Quat by = halfway((Quat){0, 0, 0, 1}, arc(plus(joint(o, next), joint(o, bone), -1), way), much);
    *bone_turn(o, bone) = even(after(undo(above), after(by, after(above, *bone_turn(o, bone))))); settle(o);
}
/* The upper joint of the back lies between the shoulders: a spear through that comes out of the throat */
static Vec breast(MkObj* o) { return mix(joint(o, 6), joint(o, CHEST), 0.35f); }
static void put_breast(MkObj* o, Quat w, Vec at) { put_half(o, w, 6, at); put_half(o, w, 6, plus(at, plus(joint(o, 6), breast(o), -1), 1)); }
static void spit_poses(void) {
    if (!spit.on) return;
    MkObj* o = onaga.him; const float t = beat.frame - T_SPEARED; const Vec x = {1, 0, 0};
    extern void update_mkobj(void*); o->ang.y = 3.1415927f; update_mkobj(o); rip_plain(1, o, 0); settle(o);
    const float whip = t < 0 ? 0 : powf(2.7f, -t / 13) * sinf(t * 0.30f), limp = smooth((t - 62) / 20), lives = smooth((t - 6) / 10) * (1 - limp), back = 0.10f * smooth(t / 8) + 0.16f * limp + 0.10f * whip;
    const Vec up = unit(plus(plus(none, (Vec){0, 0.789f, 0.614f}, cosf(back)), (Vec){0, -0.614f, 0.789f}, sinf(back))), front = plus(none, spear_way, -1); const Quat lies = axes(up, front);
    if (t < 0) { const float k = fmaxf(0, 1 + t / (T_SPEARED - T_LETS_GO)); Vec at = mix(spit.from, on_spear(0.10f), k); at.y += 0.6f * k * (1 - k); put_breast(o, halfway(spit.was, lies, smooth(k)), at); rip_plain(1, o, 1); return; }
    const float shakes = lives * 0.05f * sinf(t * 1.7f); put_breast(o, lies, on_spear(run_down(t)));
    bend(o, SPINE_LOW, x, 0.25f * whip + shakes); bend(o, NECK, x, -0.9f * whip + 0.25f * lives + shakes); settle(o);
    /* what weighs on it hangs down, as soon as it has no strength left */
    const Vec down = {0, -1, 0}; const float falls = fmaxf(0.55f * smooth(t / 14), limp);
    for (int i = 0; i < 2; i++) { const float a = i ? 1 : -1, sway = 0.10f * sinf(t * 0.09f + i) * limp; aims(o, 1 + i, 4 + i, (Vec){0.16f * a, -1, -0.30f - 0.10f * i + sway}, 0.8f * falls); aims(o, 4 + i, 7 + i, (Vec){0.05f * a, -1, 0.12f + sway}, 0.85f * falls); }
    for (int i = 0; i < 2; i++) { const int arm = i ? 17 : 15, low = i ? 21 : 20, hand = i ? 25 : 24; Vec out = plus(joint(o, arm), joint(o, i ? 15 : 17), -1); out = plus(down, unit(out), 0.35f); aims(o, arm, low, out, limp); aims(o, low, hand, down, 0.9f * limp); }
    const float grip = smooth((t - 12) / 9) * (1 - smooth((t - 58) / 12)); if (grip > 0) for (int i = -1; i < 2; i += 2) { const Quat was = beat.face; beat.face = about((Vec){0, 1, 0}, o->ang.y); hand_to(o, i, on_spear(run_down(t) - 0.24f - 0.05f * i), grip); beat.face = was; }
    if (limp > 0) aims(o, NECK, HEAD, plus(plus(none, up, 0.7f), (Vec){0, -0.25f, 0.8f}, 1), 0.8f * limp);
    rip_plain(1, o, 1);
}
static void spears_go_on(float time) {
    extern void arena_stains(Vec, Vec, float); (void)time; onaga_flies(); const float t = beat.frame - T_SPEARED;
    if (!spit.on || t < 2) return;
    arena_stains(on_spear(-0.05f), on_spear(run_down(t) + 0.05f + 0.006f * t), 0.13f);        /* its blood stays on the shaft, and runs further down */
    static const float slips[] = {50, 80}; if (spit.slips < 2 && t >= slips[spit.slips]) { spray(spit.slips ? SPRAY : SPRAY | BURST, onaga.him, 6, his_pdata); snd_req(SOUND_RIP + 1); if (!spit.slips) { shake_camera(2, 0.012f); random_hit(5); } spit.slips++; }
}
/* What startup_dka in the temple's script does with its parts that matters here: which is drawn before which, and what is not to be seen */
static MkObj* temple_loads(void) {
    extern MkObj* arena_other(const char*, int); static const unsigned char order[][3] = {{1, 5, 8}, {8, 8, 6}, {9, 9, 19}, {21, 26, 12}, {41, 46, 18}, {61, 66, 9}, {71, 77, 18}, {30, 37, 0}};
    MkObj* o = arena_other("data/dka.ssf", S_TEMPLE); if (o == 0) return 0;
    obj_create_sobjs(o); for (int i = 0; i < (int)(sizeof order / sizeof *order); i++) for (int id = order[i][0]; id <= order[i][1]; id++) { MkSobj* part = obj_find_sobj_by_id(o, id); if (part) { if (order[i][2]) sobj_set_priority(part, order[i][2]); else hide_sobj(part); } }
    /* the kamidogu lie where they were made until the script puts them into the hands, and there they turn */
    extern const void* arena_other_table(int); typedef struct Kamidogu { int part; struct { float x, y, z; } at; int light, hand, sign; float below[3]; float angle; } Kamidogu; const Kamidogu* k = arena_other_table(14);
    for (int i = 0; k && i < 6; i++) { MkSobj* part = obj_find_sobj_by_id(o, k[i].part); Vec at = {k[i].at.x, k[i].at.y, k[i].at.z}; if (part) { sobj_set_pos(part, &at); part->flags.angular_velocity_enabled = 1; part->ang_vel = (Vec){0, 0.03f, 0}; } }
    return o;
}
static void onaga_spears(void) {
    extern float arena_goes_there(void); extern void bgnd_set_new_ground_plane(float), fade_from_black(int, int), release_other_player(void); extern const MkFileEntry dka_file_table[];
    MkObj* temple = temple_loads(); clip_from(S_SPEARS, dka_file_table, "dka_anims.sec", 1);
    const float side = plyr_obj->flags.bit0A_6 ? -1 : 1; onaga_lifts(spears_go_on); if (temple == 0) return;
    const float floor = arena_goes_there(); bgnd_set_new_ground_plane(floor); g_game_info.ground_height = floor;        /* the fighters, their shadows, cloth and the camera each have a floor of their own */ onaga.jolt = 0;
    beat.origin = (Vec){0, floor, 0}; beat.heading = 3.1415927f; beat.face = about((Vec){0, 1, 0}, beat.heading); beat.frame = T_IN; onaga.seen = spears_seen; onaga.last = sizeof spears_seen / sizeof *spears_seen - 1;
    onaga.eye_up = 0; Vec face = {0, 0, 0};
    onaga_goes(over_there(0, 6.2f, 2.4f), over_there(0, 4.9f, 7.0f), T_IN, T_LETS_GO); move_player(plyr_obj, &onaga.from, &face);
    until(T_IN + 4); fade_from_black(18, 0); snd_req(WINGS);
    until(T_THROW); set_anim_script_frame(plyr_anim_pdata, flight(3), 3, 0); plyr_anim_pdata->step = 1; shout(6);
    until(T_LETS_GO); release_other_player(); random_hit(4); snd_req(WINGS); swap_active_plyr_proc(); random_voice(3); swap_active_plyr_proc();
    memset(&spit, 0, sizeof spit); spit.floor = floor; spit.was = in_world(his_obj, 0); spit.from = breast(his_obj);
    transition_to_anim_script(victim_anim, shared_ani[101], 0, 0.1f); victim_anim->step = 1; xfer_proc(victim_anim_proc, p_animate); if (MK_HDR_LIVE(carry, carry_life) == 0) carry_starts(); onaga.adds = spit_poses; if (carry) carry->adds = spit_poses; spit.on = 1;
    until(T_SPEARED);
    extern void cloth_change_ground_plane_for(float), bgnd_set_player_shadow_ground_plane(int, float); cloth_change_ground_plane_for(floor - 26.8f); g_game_info.ground_height = floor - 26.8f; his_obj->ground_colls_y = floor - 26.8f; bgnd_set_player_shadow_ground_plane(his_obj == g_game_info.plyr1.mirror_a, floor - 26.8f);        /* as the trap has it: blood, clothes and shadow find no floor over the pit */
    f_fatality_finished = 1; beat.stop = 6; ground_shakes(0.12f); snd_req(0x10000 | 229); random_hit(5); noise(SPINE); snd_req(SOUND_RIP);
    transition_to_anim_script(victim_anim, clip_of(S_SPEARS, 1), 0, 0.5f); victim_anim->step = 1; swap_active_plyr_proc(); plyr_snd_req(88); swap_active_plyr_proc();
    spray(BURST | BURST_FAST, his_obj, 6, his_pdata); stream(0, his_pdata, his_obj, 6, none, (Vec){0, 0.2f, 0});        /* no pieces of meat: they would lie in the air above the pit */
    for (int n = 1; beat.frame < T_DONE; ) {
        if (n < 4 && victim_anim->frame >= victim_anim->high_frame - 1.5f) { n++; transition_to_anim_script(victim_anim, clip_of(S_SPEARS, n), 3, 0.1f); if (n == 2) { swap_active_plyr_proc(); plyr_snd_req(89); swap_active_plyr_proc(); } }
        if (beat.frame >= T_FALLS - 24) stream_stops(0);
        if (beat.frame >= T_FALLS && onaga.lands != T_LANDS) { onaga_into(flight(4), 31, 10, 0); const Vec at = plyr_obj->pos.value; Vec to = over_there(0, 0, 7.4f); to.y = floor + 1.21f; onaga_goes(at, to, beat.frame, T_LANDS); }
        if (beat.frame >= T_LANDS && onaga.flies == 2) { onaga.flies = 3; g_game_info.ground_height = floor; plyr_obj->pos_vel = none; plyr_obj->flags.moving = 0; plyr_obj->flags.bit09_6 = 1; snd_req(TOUCHES); ground_shakes(0.16f); ground_dust(plyr_obj->pos.value, 40, 0.1f); g_game_info.ground_height = floor - 26.8f; }        /* for this dust only: the last drops still fall */
        if (beat.frame >= T_POSE && onaga.flies == 3) { onaga.flies = 0; onaga_poses(0, side, T_DONE); g_game_info.ground_height = floor; }
        until(beat.frame + 1);
    }
}
void onaga_finishes(MkProc* his_proc, MkProc* his_anim_proc, AnimPdata* his_anim, PlyrInfo* him, int which) {
    victim = his_proc; victim_anim_proc = his_anim_proc; victim_anim = his_anim; victim_info = him; reacting = 0; memset(streams, 0, sizeof streams); memset(&beat, 0, sizeof beat); carry = 0; 
    if (which == 2) onaga_tears(); else if (which == 1) onaga_spears(); else onaga_burns();
}
