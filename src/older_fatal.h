/* Johnny Cage's and Reptile's second fatalities are the ones they had in Mortal Kombat 4. They move as they did there: the player's own disc has the movement
   (tools/mk4.py puts it into data/mk4.moves), and without it the two have no second one. All that this game's movement does not say is worked out here,
   for a victim of any size, with what src/leg_beat.h has for that. */
enum { CAGE_TEARS, CAGE_STANDS, REPTILE_BITES, BITTEN, OLDER };
static struct { int looked, count[OLDER]; const short (*rows[OLDER])[ROW]; } older;

static int older_load(void) {
    if (older.looked) return older.looked > 0;
    const DiscFile* f = 0; FILE* there = fopen("data/mk4.moves", "rb");
    older.looked = -1;
    if (there) { fclose(there); f = disc_file("mk4.moves"); }
    if (f == 0 || f->data == 0 || f->size < 12 + 4 * OLDER || memcmp(f->data, "MK4M", 4)) return 0;
    const int* head = (const int*)(f->data + 4); const short (*rows)[ROW] = (const short (*)[ROW])(f->data + 12 + 4 * OLDER); size_t all = 0;
    if (head[0] != OLDER || head[1] != ROW) return 0;
    for (int i = 0; i < OLDER; i++) { if (head[2 + i] <= 0 || head[2 + i] > 1000) return 0; older.count[i] = head[2 + i]; older.rows[i] = rows + all; all += head[2 + i]; }
    if (f->size != 12 + 4 * OLDER + all * sizeof *rows) return 0;
    return older.looked = 1;
}
static Pose older_pose(int which, float frame) { return at_frame(older.rows[which], older.count[which], frame, 0); }
static Pose older_loop(int which, float frame) { int n = older.count[which]; return at_frame(older.rows[which], n, fmodf(frame, n), older.rows[which][0]); }

/* ---- what both use ---- */
/* turns `bone` so that the one after it lies towards `to` */
static void aim(MkObj* o, int bone, int child, Vec to, float much) {
    Vec a = joint(o, bone); Quat world = facing(o, before(bone)), by = halfway((Quat){0, 0, 0, 1}, arc(plus(joint(o, child), a, -1), plus(to, a, -1)), much);
    *bone_turn(o, bone) = even(after(undo(world), after(by, after(world, *bone_turn(o, bone))))); settle(o);
}
static Quat axes(Vec up, Vec front) {        /* the turn that has these two for y and z */
    Quat q = arc((Vec){0, 1, 0}, up); up = unit(up); Vec z = turned(q, (Vec){0, 0, 1}); front = unit(plus(front, up, -dot(front, up)));
    return even(after(about(up, atan2f(dot(cross(z, front), up), dot(z, front))), q));
}
static void hands_close(MkObj* o, const Quat* open, float left, float right) { for (int i = 0; i < 22; i++) *bone_turn(o, FINGERS + i) = halfway(open[FINGERS + i], beat.fist[i], i & 1 ? right : left); }
static float between(float f, float in, float out, float takes) { return smooth((f - in) / takes) * (1 - smooth((f - out) / takes)); }
typedef struct Shot { float from; Vec eye, look, eye_to, look_to; } Shot;       /* to the side that both turn to, up, and from him to the victim */
static void film(const Shot* shots, int count) {
    extern void set_camera_position(Vec*), look_at_target(Vec*); int n = 0;
    while (n < count - 2 && beat.frame >= shots[n + 1].from) n++;
    float k = fminf(1, (beat.frame - shots[n].from) / (shots[n + 1].from - shots[n].from));
    Vec eye = mix(shots[n].eye, shots[n].eye_to, k), look = mix(shots[n].look, shots[n].look_to, k); eye.z = -eye.z; look.z = -look.z; eye = placed(eye); look = placed(look);
    set_camera_position(&eye); look_at_target(&look);
}
/* What hangs loose: an elbow and a hand, or a head. Each point has a weight and keeps its distance from the one before */
typedef struct Strand { Vec at[2], was[2]; float far[2]; int bones[3], count; } Strand;
static void strand_begins(Strand* s, MkObj* o, int root, int one, int two) {
    *s = (Strand){.bones = {root, one, two}, .count = two ? 2 : 1};
    for (int i = 0; i < s->count; i++) { s->at[i] = s->was[i] = joint(o, s->bones[i + 1]); s->far[i] = size(plus(s->at[i], joint(o, s->bones[i]), -1)); }
}
static void strand_moves(Strand* s, MkObj* o, float time) {
    Vec before_it = joint(o, s->bones[0]); const float low = g_game_info.ground_height + 0.05f;
    for (int i = 0; i < s->count; i++) {
        Vec now = s->at[i], speed = plus(now, s->was[i], -1); float fast = size(speed); if (fast > 0.3f) speed = plus((Vec){0}, speed, 0.3f / fast);
        s->was[i] = now; now = plus(now, speed, 0.95f * time); now.y -= 0.0045f * time;
        if (now.y < low) { now.y = low; s->was[i].x += (now.x - s->was[i].x) * 0.4f; s->was[i].z += (now.z - s->was[i].z) * 0.4f; }
        now = plus(before_it, unit(plus(now, before_it, -1)), s->far[i]);
        if (now.y < low) now.y = low;
        s->at[i] = before_it = now;
        aim(o, s->bones[i], s->bones[i + 1], now, 1);
    }
}

/* ---- Johnny Cage: he takes his victim by the neck, then by the shoulders, and pulls until the upper half comes off. He holds it up for all to see and
        throws it down behind him. The legs stay where they are ---- */
enum { SPINE_LOW = 3, ARM_L = 15, ARM_R = 17, LOW_L = 20, LOW_R = 21, PULLS = 132, TEARS = 225, UP = 258, LETS_GO = 345, CAGE_DONE = 376 };
static struct { int torn, down; Vec at, speed, ends; Quat turn, turned; Strand loose[3]; MkObj* legs; Vec grip; } tear;

static void torso_put(MkObj* o, Quat turn, float along, Vec to) {       /* turned so, with the place `along` from the waist to the neck at `to` */
    extern void update_mkobj(void*);
    o->flags.launched = 0 /* or it is put on the ground */; o->flags.airborne = 1; o->pos_vel = (Vec){0}; o->ang = (Vec){0, beat.heading, 0};
    *bone_turn(o, 0) = even(after(undo(beat.face), turn)); settle(o);
    Vec is = mix(joint(o, SPINE_LOW), joint(o, NECK), along); o->pos.value = plus(o->pos.value, plus(to, is, -1), 1); update_mkobj(o); settle(o);
}
static void cage_holds(MkObj* he, MkObj* his, float time) {
    const float f = beat.frame; Vec left = palm(he, 1), right = palm(he, -1), middle = mix(left, right, 0.5f), up = {0, 1, 0};
    if (f < LETS_GO) {
        const float over = smooth((f - TEARS - 6) / (UP - TEARS - 6)); Vec along = unit(plus(left, right, -1)), outward = unit(plus(middle, joint(he, CHEST), -1)), at = middle;
        Quat turn = halfway(tear.turned, axes(along, outward), over); at = plus(at, turned(turn, (Vec){0, 0, 1}), 0.1f * over);
        torso_put(his, turn, 0.95f - 0.45f * over, at);
        Vec now = mix(joint(his, SPINE_LOW), joint(his, NECK), 0.5f); if (time > 0) tear.speed = plus((Vec){0}, plus(now, tear.at, -1), 1 / time); tear.at = now; tear.turn = turn;
    } else {
        const float low = g_game_info.ground_height + 0.13f; float fast = size(tear.speed); if (fast > 0.16f) tear.speed = plus((Vec){0}, tear.speed, 0.16f / fast);
        tear.speed.y -= 0.005f * time; tear.at = plus(tear.at, tear.speed, time);
        if (tear.at.y < low) {
            tear.at.y = low;
            if (tear.speed.y < -0.03f) { tear.speed = (Vec){tear.speed.x * 0.45f, -0.22f * tear.speed.y, tear.speed.z * 0.45f}; if (tear.down++ == 0) { tear.ends = tear.at; } }
            else { tear.speed.y = 0; tear.speed = plus((Vec){0}, tear.speed, powf(0.85f, time)); }
        }
        Vec along = turned(tear.turn, up), front = turned(tear.turn, (Vec){0, 0, 1}); along.y = 0;       /* flat, and on whichever side is lower */
        tear.turn = halfway(tear.turn, axes(along, (Vec){0, front.y > 0 ? 1 : -1, 0}), fminf(1, (tear.down ? 0.25f : 0.06f) * time));
        torso_put(his, tear.turn, 0.5f, tear.at);
    }
    for (int i = 0; i < 3; i++) strand_moves(&tear.loose[i], his, time);
}
static void cage_poses(float time) {
    const float f = beat.frame, first = between(f, 18, 58, 8), left = smooth((f - 60) / 8), right = smooth((f - 124) / 8), body = f < 18 ? smooth(f / 18) : 1;
    MkObj *he = beat.he.o, *his = beat.his.o;
    beat.he.p = f < CAGE_DONE - 8 ? older_pose(CAGE_TEARS, f) : both(older_pose(CAGE_TEARS, f), older_loop(CAGE_STANDS, (f - CAGE_DONE + 8) * 0.5f), smooth((f - CAGE_DONE + 8) / 14));
    stand(&beat.he, smooth(f / 7), 0);
    if (!tear.torn) {
        /* the victim stands as before, and the neck goes where he pulls it */
        extern void update_mkobj(void*); const Vec here = placed((Vec){0.18f, 0, -1.12f});
        for (int i = 0; i < (int)his->bone_count && i < BONES; i++) if (his->bones[i]) *bone_turn(his, i) = beat.his.was[i];
        Vec front = turned(*bone_turn(his, 0), (Vec){0, 0, 1}); *bone_turn(his, 0) = after(about((Vec){0, 1, 0}, -0.75f * atan2f(front.x, front.z) * smooth((f - 24) / 40)), *bone_turn(his, 0));     /* he is turned round to him */
        his->ang = (Vec){0, beat.heading, 0}; his->flags.airborne = 1; his->pos_vel = (Vec){0};
        Vec at = mix(beat.his.from, (Vec){here.x, beat.his.from.y, here.z}, body); const float pull = smooth((f - TEARS + 14) / 13), taken = smooth((f - 20) / 10);
        float heave = 0; for (int i = 0; i < 3; i++) { float k = (f - 146 - i * 25) / 20; if (k > 0 && k < 1) heave = sinf(k * 3.14159265f); }       /* the three pulls */
        float up = 0.05f * pull + 0.045f * heave, sag = 0.06f * taken * (1 - pull) * beat.his.tall; at.y += up - sag; his->pos.value = at; update_mkobj(his); settle(his);
        Vec toes[2] = {joint(his, 7), joint(his, 8)}; for (int s = 0; s < 2; s++) { toes[s].y += sag - 0.4f * up; }
        Vec neck = joint(his, NECK), hold = mix(palm(he, 1), palm(he, -1), 0.5f), to = neck;
        if (f >= PULLS) { float k = smooth((f - PULLS) / 12); hold.y -= 0.03f; to = mix(neck, plus(hold, beat.his.from, 0), k); to.y = neck.y + (hold.y - tear.grip.y) * k; to = plus(neck, plus(to, neck, -1), 0.8f); }
        else tear.grip = hold;
        float shiver = taken * 0.012f + 0.02f * heave; to = plus(to, turned(beat.face, (Vec){sinf(f * 0.9f) * shiver, 0, sinf(f * 0.53f) * shiver - 0.05f * taken * (1 - right) + 0.10f * heave}), 1);
        aim(his, SPINE_LOW, NECK, to, 1);
        for (int s = 0; s < 2; s++) reach(his, 1 + s, 4 + s, 7 + s, toes[s], (Vec){1, 0, 0});
        if (pull > 0) { settle(his); }
        /* his hands, and the victim's on them */
        neck = joint(his, NECK); Vec to_him = unit(turned(beat.face, (Vec){0, 0, 1})), throat = plus(neck, to_him, 0.07f), one = joint(his, ARM_L), two = joint(his, ARM_R);
        if (size(plus(one, palm(he, 1), -1)) + size(plus(two, palm(he, -1), -1)) > size(plus(two, palm(he, 1), -1)) + size(plus(one, palm(he, -1), -1))) { Vec x = one; one = two; two = x; }
        one = plus(mix(one, neck, 0.25f), (Vec){0, 1, 0}, 0.05f); two = plus(mix(two, neck, 0.25f), (Vec){0, 1, 0}, 0.05f);
        if (first > 0) hand_to(he, -1, throat, first);
        if (left > 0) hand_to(he, 1, mix(throat, one, right), left);
        if (right > 0) hand_to(he, -1, two, right);
        hands_close(he, beat.he.was, left, fmaxf(first, right));
        const float holds = between(f, 34, TEARS - 14, 12);
        if (holds > 0) {        /* both at the arm that chokes, then one at each */
            Vec a = mix(joint(he, 25), joint(he, 21), 0.25f), b = mix(joint(he, 24), joint(he, 20), 0.25f), l = mix(a, b, left), r = mix(l, a, right); l = plus(l, (Vec){0, 1, 0}, 0.03f * (1 - right));
            hand_to(his, 1, l, holds); hand_to(his, -1, r, holds); hands_close(his, beat.his.was, holds, holds);
        }
        tear.turned = after(beat.face, *bone_turn(his, 0));
    } else {
        const float shut = 1 - smooth((f - LETS_GO + 3) / 8);
        cage_holds(he, his, time); hands_close(he, beat.he.was, shut, shut);
    }
}
static void cage_watches(void) {
    static const Shot shots[] = {{0, {2.7f, 1.35f, 0.4f}, {0.1f, 1.15f, 0.6f}, {2.4f, 1.3f, 0.5f}, {0.1f, 1.2f, 0.6f}}, {62, {2.0f, 1.5f, -0.6f}, {0.15f, 1.3f, 0.75f}, {1.8f, 1.45f, -0.45f}, {0.15f, 1.3f, 0.8f}},
        {PULLS, {2.3f, 0.95f, 1.0f}, {0.15f, 1.15f, 0.75f}, {1.9f, 0.9f, 0.9f}, {0.15f, 1.2f, 0.75f}}, {TEARS - 6, {2.7f, 1.25f, 0.9f}, {0.1f, 1.35f, 0.6f}, {2.9f, 0.8f, 0.35f}, {0.1f, 1.3f, 0.4f}},
        {LETS_GO - 12, {2.9f, 1.35f, -1.1f}, {0.1f, 1.0f, 0}, {2.7f, 1.2f, -1.1f}, {0.1f, 0.75f, -0.1f}}, {LETS_GO + 60}};
    film(shots, sizeof shots / sizeof *shots);
}
static void cage_bleeds(int much) { start_blood_particles(much ? LARGE | RAIN : SPRAY | RAIN, SPINE_LOW, his_pdata, his_obj); }
static void cage_older(void) {
    MkObj* legs = second_body(0); memset(&tear, 0, sizeof tear);
    until(6); random_voice(0); until(24); random_hit(4); random_voice_him(5); shake_camera(2, 0.02f); snd_req(SOUND_GRIP);
    until(66); snd_req(SOUND_GRIP); random_voice_him(5); until(130); snd_req(SOUND_GRIP); random_voice(1);
    for (int i = 0; i < 3; i++) { until(150 + i * 25); random_voice_him(5); snd_req(SOUND_GRIP); shake_camera(2, 0.012f); start_blood_particles(SPRAY, SPINE_LOW, his_pdata, his_obj); }
    until(TEARS);

    random_voice_him(14); snd_req(SOUND_RIP); random_hit(13); shake_camera(5, 0.05f); beat.stop = 3; random_voice(2);
    if (legs) { legs_stand(legs); limb_sever_show_z_meat_chunks(legs, 14, 0); stream(0, his_pdata, legs, 1, none, (Vec){0.1f, 0.5f, 0}); }
    for (unsigned int i = 1; i < his_obj->bone_count; i++) if (his_obj->bones[i] && his_obj->bones[i]->tag != 0x9000 && his_obj->bones[i]->transform_parent && leg(his_obj->bones[i])) obj_set_bone_collapse_flag(his_obj, i);
    limb_sever_show_z_meat_chunks(his_obj, 13, 0); stream(1, his_pdata, his_obj, SPINE_LOW, none, (Vec){0, -0.3f, 0});
    strand_begins(&tear.loose[0], his_obj, ARM_L, LOW_L, 24); strand_begins(&tear.loose[1], his_obj, ARM_R, LOW_R, 25); strand_begins(&tear.loose[2], his_obj, NECK, HEAD, 0);
    tear.at = joint(his_obj, CHEST); tear.torn = 1;
    cage_bleeds(1); meat(his_obj, SPINE_LOW); piece(GUTS, his_obj, SPINE_LOW, 0.04f); piece(LIVER, his_obj, SPINE_LOW, 0.04f); piece(STOMACH, his_obj, SPINE_LOW, 0.03f); for (int i = 0; i < 3; i++) piece(MEAT_SMALL, his_obj, SPINE_LOW, 0.05f);
    until(TEARS + 6); plyr_bleed_large_ext(plyr_pdata, CHEST, his_pdata); big_pool(plus(tear.at, turned(beat.face, (Vec){0, 0, -0.1f}), 1), 0.35f, 6);
    until(UP); random_voice(1); cage_bleeds(0); plyr_bleed_large_ext(plyr_pdata, HEAD, his_pdata);
    for (int i = 0; i < 3; i++) { until(UP + 18 + i * 20); cage_bleeds(0); drops(his_obj, SPINE_LOW); if (i == 1) piece(KIDNEY, his_obj, SPINE_LOW, 0.01f); }
    until(LETS_GO - 8); random_voice(2); until(LETS_GO);
    while (tear.down == 0 && beat.frame < LETS_GO + 60) until(beat.frame + 1);
    f_fatality_finished = 1; random_hit(13); snd_req(SOUND_RIP + 1); shake_camera(4, 0.045f); meat(his_obj, CHEST); cage_bleeds(1); stream_stops(1); big_pool(tear.at, 0.6f, 9);
    until(CAGE_DONE + 330);
}

/* ---- Reptile: he leaps onto his victim and eats the face. What stands there when he jumps off again is a skull, and it takes a while to fall ---- */
enum { HE_LEAPS = 18, HE_LANDS = 40, HE_IS_OFF = 166, STANDS_AGAIN = 192, SITS = 291, LIES = 414 };
static struct { Vec off; int bare; MkObj* skull; Held* face; float jerk; } feast;
static void reptile_poses(float time) {
    const float f = beat.frame, on = between(f, 26, HE_IS_OFF, 14), hold = between(f, HE_LANDS, HE_IS_OFF - 4, 10); MkObj *he = beat.he.o, *his = beat.his.o;
    beat.he.p = older_pose(REPTILE_BITES, f < 338 ? f : 296 + fmodf(f - 296, 42)); beat.his.p = older_pose(BITTEN, f);      /* the last of his is how he stands and waits */
    stand(&beat.his, smooth(f / 10), 0); stand(&beat.he, smooth(f / 7), 0);
    feast.jerk *= powf(0.86f, time);
    if (feast.jerk > 0.01f) { float j = feast.jerk * sinf(f * 1.1f); *bone_turn(his, NECK) = after(*bone_turn(his, NECK), about((Vec){0, 0, 1}, 0.35f * j)); *bone_turn(his, SPINE_LOW) = after(*bone_turn(his, SPINE_LOW), about((Vec){1, 0, 0}, -0.12f * feast.jerk)); settle(his); }
    if (on > 0) {       /* whatever their sizes, his head is as far from the other one as it was there */
        extern void update_mkobj(void*); Vec apart = turned(beat.face, plus(beat.he.p.shaft, beat.his.p.shaft, -1)), is = plus(joint(he, HEAD), joint(his, HEAD), -1);
        he->pos.value = plus(he->pos.value, plus(apart, is, -1), on); update_mkobj(he); settle(he);
    }
    he->flags.launched = f < HE_LEAPS || f > STANDS_AGAIN;
    if (hold > 0) {     /* he holds on to the shoulders */
        Vec one = joint(his, ARM_L), two = joint(his, ARM_R), up = {0, 0.06f, 0}; if (size(plus(one, palm(he, 1), -1)) > size(plus(two, palm(he, 1), -1))) { Vec x = one; one = two; two = x; }
        hand_to(he, 1, plus(one, up, 1), 0.85f * hold); hand_to(he, -1, plus(two, up, 1), 0.85f * hold); hands_close(he, beat.he.was, hold, hold);
    }
    /* and what is left of a face is held by both hands */
    const float grief = between(f, 224, 286, 12);
    if (grief > 0) { Vec front = turned(facing(his, HEAD), (Vec){0, 0, 1}), side = turned(facing(his, HEAD), (Vec){1, 0, 0}), at = plus(joint(his, HEAD), front, 0.17f); at.y += 0.06f;
        float s = dot(side, plus(palm(his, 1), palm(his, -1), -1)) > 0 ? 0.07f : -0.07f; hand_to(his, 1, plus(at, side, s), 0.8f * grief); hand_to(his, -1, plus(at, side, -s), 0.8f * grief); }
}
static void reptile_watches(void) {
    static const Shot shots[] = {{0, {3.4f, 1.3f, 0.6f}, {0, 1.25f, 0.8f}, {3.1f, 1.4f, 0.9f}, {0, 1.4f, 1.1f}}, {46, {1.7f, 1.75f, 0.75f}, {0, 1.55f, 1.6f}, {1.45f, 1.8f, 0.9f}, {0, 1.6f, 1.6f}},
        {97, {-1.3f, 1.3f, 2.9f}, {0, 1.5f, 1.6f}, {-1.5f, 1.35f, 2.6f}, {0, 1.55f, 1.55f}}, {146, {2.9f, 1.3f, 1.4f}, {0, 1.35f, 1.1f}, {3.1f, 1.2f, 1.1f}, {0, 1.3f, 1.1f}},
        {206, {0.75f, 1.6f, 0.55f}, {-0.1f, 1.45f, 2.1f}, {0.6f, 1.55f, 0.85f}, {-0.4f, 1.4f, 2.5f}}, {268, {1.9f, 1.2f, 1.5f}, {-0.6f, 1.05f, 2.7f}, {1.0f, 1.35f, 2.0f}, {-1.35f, 0.2f, 3.6f}},
        {362, {-2.9f, 0.55f, 5.6f}, {-0.75f, 0.7f, 1.8f}, {-2.6f, 0.5f, 5.3f}, {-0.6f, 0.8f, 1.6f}}, {LIES + 200}};
    film(shots, sizeof shots / sizeof *shots);
}
static void bite(int hard) {
    feast.jerk = hard ? 1.4f : 1; snd_req(SOUND_RIP + (hard ? 0 : 1)); old(hard ? 370 : 371); if (hard) random_hit(4); shake_camera(hard ? 4 : 2, hard ? 0.03f : 0.015f); beat.stop = hard ? 3 : 1;
    start_blood_particles(hard ? LARGE | RAIN | SPRAY : SPRAY | RAIN, HEAD, his_pdata, his_obj); plyr_bleed_mouth(plyr_pdata); piece(MEAT_SMALL, his_obj, HEAD, 0.03f);
    if (hard) { shards(his_obj, CHUNKS, (Shards){HEAD, 16, 0, {0, 0.05f, 0.1f}, 0.03f, 3}); plyr_bleed_large_ext(his_pdata, CHEST, his_pdata); plyr_bleed_large_ext(plyr_pdata, CHEST, his_pdata); }
    drops(his_obj, HEAD);
}
static void reptile_older(void) {
    memset(&feast, 0, sizeof feast); feast.skull = own_model("DA_5", 0x8225);
    if (feast.skull) { hide_obj(feast.skull); feast.face = held(feast.skull, his_obj, NECK, none, 0); if (feast.face) feast.face->size = 1.25f; obj_set_color_for_all_materials(feast.skull, his_pdata->character_id == 47 ? &(RwRGBA){170, 190, 95, 255} : &(RwRGBA){225, 120, 105, 255}); }
    until(4); old(1078); until(HE_LEAPS); random_voice(1); random_foot(1);
    until(HE_LANDS); random_hit(4); random_voice_him(5); shake_camera(3, 0.025f); snd_req(SOUND_GRIP);
    until(60); random_voice(12); until(74); bite(0); random_voice_him(14); until(88); bite(1); piece(MEAT_MEDIUM, his_obj, HEAD, 0.04f);
    until(100); bite(0); until(113); bite(0); random_voice_him(5); until(120); bite(1); until(128); bite(0); until(139); bite(0);
    until(150); if (feast.skull) { unhide_obj(feast.skull); obj_set_bone_collapse_flag(his_obj, HEAD); } feast.bare = 1; bite(1); stream(0, his_pdata, his_obj, NECK, none, (Vec){0, 0.05f, 0.12f});
    until(158); bite(1); until(HE_IS_OFF); random_voice(1); random_foot(1); until(188); random_foot(2); shake_camera(2, 0.012f);
    until(212); random_voice_him(5); drops(his_obj, HEAD); until(228); random_voice(12);
    for (int i = 0; i < 4; i++) { until(230 + i * 14); start_blood_particles(SPRAY | RAIN, NECK, his_pdata, his_obj); drops(his_obj, HEAD); if (i == 1) random_voice_him(5); }
    until(SITS); stream_stops(0); random_hit(13); random_foot(3); shake_camera(3, 0.025f); until(352); random_hit(4); f_fatality_finished = 1; big_pool(joint(his_obj, HEAD), 0.55f, 9);
    until(LIES + 240);
}

int older_there(void) { extern int online_leaves_older(void); return older_load() && !online_leaves_older(); }
unsigned int older_sum(void) {          /* what the players at two computers compare; 0 without the file */
    static unsigned int sum;
    if (sum == 0 && older_load()) { const DiscFile* f = disc_file("mk4.moves"); sum = 2166136261u; for (size_t i = 0; i < f->size; i++) sum = (sum ^ f->data[i]) * 16777619u; sum |= 1; }
    return sum;
}
void older_fatality(MkProc* his_proc, MkProc* his_anim_proc, AnimPdata* his_anim, PlyrInfo* him, AnimScript* limp) {
    switch (older_load() ? plyr_pdata->character_id : 0) {
    case 37: take_over(his_proc, his_anim_proc, his_anim, him, older.rows[CAGE_TEARS][0], cage_poses, cage_watches); cage_older(); break;
    case 47: take_over(his_proc, his_anim_proc, his_anim, him, older.rows[REPTILE_BITES][0], reptile_poses, reptile_watches); reptile_older(); break;
    default: leg_beat(his_proc, his_anim_proc, his_anim, him, limp);
    }
}
