/* Johnny Cage's and Reptile's second fatalities are the ones they had in Mortal Kombat 4. They move as they did there: the player's own disc has the movement
   (tools/mk4.py puts it into data/mk4.moves, and the sounds into data/sound/mk4.bank), and without it the two have no second one. All that this game's movement does not say is worked out here,
   for a victim of any size, with what src/leg_beat.h has for that. */
enum { CAGE_TEARS, CAGE_STANDS, REPTILE_BITES, BITTEN, SEIZED, TORN_OFF, OLDER };
static struct { int looked, count[OLDER]; const short (*rows[OLDER])[ROW]; } older;

static int older_load(void) {
    if (older.looked) return older.looked > 0;
    const DiscFile* f = 0;
    older.looked = -1;
    if (data_there("data/mk4.moves") && data_there("data/sound/mk4.bank")) f = disc_file("mk4.moves");         /* one without the other is from an older version */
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
enum { GROWL, CHEWS, HITS_FLOOR, SEIZES, CRACKS, PULLS_AT, CRACKS_MORE, RIPS, DROPS, DROPS_TOO, THUMPS, GUSHES, GUSH_KINDS = 6 };       /* in tools/mk4.py's order */
static void sounds(int which) {
    static void* bank; static int asked;
    if (!asked) { static struct { void (*callback)(void*); int status; void* result; } response; asked = 1; mslBankLoadAsync(0, 0, "mk4.msb", &response); bank = response.status ? 0 : response.result; }
    if (bank == 0) return;
    sound_of_setting(3, 1); mslBankPlayVolPanPitch(bank, which, -1, 1, game_settings.volume[3], 0, 1, 1);
}
/* turns `bone` so that the one after it lies towards `to` */
static void aim(MkObj* o, int bone, int child, Vec to, float much) {
    Vec a = joint(o, bone); Quat world = facing(o, before(bone)), by = halfway((Quat){0, 0, 0, 1}, arc(plus(joint(o, child), a, -1), plus(to, a, -1)), much);
    *bone_turn(o, bone) = even(after(undo(world), after(by, after(world, *bone_turn(o, bone))))); settle(o);
}
static void hands_close(MkObj* o, const Quat* open, float left, float right) { for (int i = 0; i < 22; i++) *bone_turn(o, FINGERS + i) = halfway(open[FINGERS + i], beat.fist[i], i & 1 ? right : left); }
static float between(float f, float in, float out, float takes) { return smooth((f - in) / takes) * (1 - smooth((f - out) / takes)); }
typedef struct Shot { float from; Vec eye, look, eye_to, look_to; } Shot;       /* to the side that both turn to, up, and from him to the victim */
static void film(const Shot* shots, int count) {
    extern void set_camera_position(Vec*), look_at_target(Vec*); int n = 0;
    while (n < count - 2 && beat.frame >= shots[n + 1].from) n++;
    float k = fminf(1, (beat.frame - shots[n].from) / (shots[n + 1].from - shots[n].from));
    Vec eye = mix(shots[n].eye, shots[n].eye_to, k), look = mix(shots[n].look, shots[n].look_to, k); eye.z = -eye.z; look.z = -look.z; eye = there(placed(eye)); look = there(placed(look));
    set_camera_position(&eye); look_at_target(&look);
}
/* The pose with which he wins in Deadly Alliance, out of whatever he does at `at`: towards a place, `off` it, as each pose turns him its own way. From then on the poses here leave him alone */
static void wins(float at, Vec towards, float off, float last) {
    extern float p_animate(void); AnimScript *pose = winning_pose(FIRST_STYLE, 0), *loop = winning_pose(FIRST_STYLE, 1); Vec to;
    if (pose == 0 || loop == 0) return;
    until(at - 3); carry_starts(); until(at); posing = 1; to = plus(there(placed(towards)), joint(plyr_obj, HIPS), -1); goes_into(pose, 0, 24, gxMathArcTanYX(to.x, to.z) + off * (plyr_obj->flags.bit0A_6 ? -1 : 1), 0, 0); xfer_proc(plyr_anim_proc, p_animate);
    while (plyr_anim_pdata->frame < plyr_anim_pdata->high_frame - 2 && beat.frame < last) until(beat.frame + 1);
    goes_into(loop, 0, 20, plyr_obj->ang.y, 0, 0);
}
/* The end of a lent move (src/lent_fatal.c): what follows there is only the lender's flourish and standing. While the lender's camera still looks from afar he takes his own pose, only what it
   comes to in the end, turned to where the camera is about to be. Then it cuts to him with the victim beside him, and turns to him until all of him is seen. */
enum { ENDS_CUT = 35 };
static struct { Vec eye, look; int cut; } ends;
static void ends_poses(float time) { (void)time; }
static void ends_watches(void) {
    extern void set_camera_position(Vec*), look_at_target(Vec*), xfer_camera(MkProcEntryFn, int); extern float p_hold_camera_in_place(void);
    if (beat.frame < ENDS_CUT) return;
    if (!ends.cut) { ends.cut = 1; xfer_camera(p_hold_camera_in_place, 1); }
    const float k = smooth((beat.frame - ENDS_CUT) / 100); Vec there = joint(plyr_obj, HIPS), off = plus(ends.eye, there, -1), eye, look = there; off.y = 0;
    eye = plus(there, unit(off), 2.9f); eye.y = g_game_info.ground_height + 1.25f; look.y = g_game_info.ground_height + 1.05f; eye = mix(ends.eye, eye, k); look = mix(ends.look, look, k);
    set_camera_position(&eye); look_at_target(&look);
}
void lent_wins(float turned_by) {
    extern float p_animate(void); MkObj* c = MK_HDR_LIVE(camera_item.obj, camera_item.instance); AnimScript* loop = winning_pose(WEAPON_STYLE, 1);
    memset(&beat, 0, sizeof beat); memset(&ends, 0, sizeof ends); posing = 0; beat.face = (Quat){0, 0, 0, 1}; beat.rate = 1; beat.poses = ends_poses; beat.watches = ends_watches;
    if (c && loop) {
        const float side = plyr_obj->flags.bit0A_6 ? -1 : 1; Vec there = joint(plyr_obj, HIPS), from = plus(c->pos.value, there, -1); from.y = 0;
        Vec to = turned(about((Vec){0, 1, 0}, -0.53f * side), unit(from)); ends.eye = plus(there, to, 3.05f); ends.eye.y = g_game_info.ground_height + 1.25f;
        ends.look = plus(ends.eye, turned(about((Vec){0, 1, 0}, -0.45f * side), to), -3); ends.look.y = g_game_info.ground_height + 0.95f;
        carry_starts(); until(3); plyr_obj->flags.launched = 1; /* that is what keeps his feet on the ground */
        goes_into(loop, 0, 34, gxMathArcTanYX(to.x, to.z) + turned_by * side, 0, 0); xfer_proc(plyr_anim_proc, p_animate);
        while (beat.frame < 700) { if (beat.frame >= 100) f_fatality_finished = 1; until(beat.frame + 1); if (plyr_anim_pdata->frame >= plyr_anim_pdata->high_frame - 1) plyr_anim_pdata->frame = 0; }        /* the pose breathes, and ends as it begins */
    }
    f_fatality_finished = 1; until(beat.frame + 180);
}
/* ---- Johnny Cage: he takes his victim by the neck and spins him round, holds him from behind and pulls until the upper half comes off. He lifts it over
        his head and throws it down behind him, while the legs sink to their knees and fall over. Three movements of that game go on at once, the legs' and the torso's too ---- */
enum { SPINE_LOW = 3, ARM_L = 15, ARM_R = 17, HUGS = 128, TEARS = 225, NAMED = 262, LETS_GO = 339, LANDS = 347, CAGE_DONE = 376 };
static struct { int torn; float clock; Body legs; } tear;

/* That game's bodies hardly move while they hold each other, and as large as here that looks frozen. So on top of its movement he pulls in heaves, each harder than the last,
   and trembles with it, and his victim claws at the arm round the neck and kicks. */
static void bend(MkObj* o, int bone, Vec axis, float much) { *bone_turn(o, bone) = after(*bone_turn(o, bone), about(axis, much)); }
static float heave(float f) {
    static const float pulls[][2] = {{HUGS + 9, 0.5f}, {154, 0.65f}, {172, 0.8f}, {190, 0.9f}, {208, 1}}; float all = 0;
    for (int i = 0; i < 5; i++) all += pulls[i][1] * smooth((f - pulls[i][0]) / 6) * (1 - smooth((f - pulls[i][0] - 7) / 11));
    return all;
}
static void cage_strains(float f) {
    MkObj *he = beat.he.o, *his = beat.his.o; const Vec x = {1, 0, 0}, y = {0, 1, 0}, z = {0, 0, 1}; const float t = tear.clock;
    const float grips = between(f, 33, 66, 6), hugs = between(f, HUGS, TEARS - 1, 7), pull = heave(f), shakes = hugs * (0.35f + 0.65f * pull) * sinf(t * 1.9f) * 0.018f;
    if (grips + hugs < 0.01f) return;
    Vec holds[2]; Quat neck = undo(facing(his, NECK)); for (int s = 0; s < 2; s++) holds[s] = turned(neck, plus(palm(he, s ? -1 : 1), joint(his, NECK), -1));
    bend(he, SPINE_LOW, x, -0.20f * pull + shakes); bend(he, 9, x, -0.11f * pull); bend(he, HEAD, x, -0.10f * pull); bend(he, HEAD, z, 0.05f * hugs * sinf(t * 0.23f));
    /* the head snaps back as he is seized; later he arches with each pull */
    const float hit = smooth((f - 35) / 4) * (1 - smooth((f - 41) / 16));
    bend(his, NECK, x, -0.35f * hit); bend(his, SPINE_LOW, x, -0.12f * hit - 0.22f * pull - shakes); bend(his, 9, x, -0.13f * pull);
    his->pos.value.y += 0.10f * pull; extern void update_mkobj(void*); update_mkobj(his); settle(he); settle(his);        /* each pull takes him off the ground */
    neck = facing(his, NECK); for (int s = 0; s < 2; s++) hand_to(he, s ? -1 : 1, plus(joint(his, NECK), turned(neck, holds[s]), 1), smooth((grips + hugs) * 2));
    /* one hand tears at the wrist that holds him, the other too at first and then beats the air */
    for (int s = 0; s < 2; s++) {
        int side = s ? -1 : 1; Vec one = joint(he, 24), two = joint(he, 25), mine = joint(his, s ? 17 : 15), wrist = size(plus(one, mine, -1)) < size(plus(two, mine, -1)) ? one : two;
        wrist = plus(wrist, (Vec){sinf(t * 0.5f + s * 2), cosf(t * 0.6f + s), sinf(t * 0.44f)}, 0.025f); float much = grips + hugs * (s ? 1 : 0.55f + 0.45f * sinf(t * 0.11f));
        if (much > 0.01f) hand_to(his, side, wrist, 0.9f * fminf(1, much));
    }
}
/* He holds it up twice as if to show it to everybody: down in the knees and up again, with both feet where they are. */
static float shows(float f) { return between(f, 268, 284, 8) + 0.8f * between(f, 303, 316, 7); }

static void cage_poses(float time) {
    tear.clock += time;
    const float f = beat.frame, legs = f < 283 ? f : fminf(309, 283 + (f - 283) * 2); MkObj *he = beat.he.o, *his = beat.his.o;
    beat.rate = 1 - 0.5f * between(f, 255, 334, 10);        /* he takes his time to show it */
    beat.he.p = older_pose(CAGE_TEARS, f);
    if (!posing) {
        extern void update_mkobj(void*); stand(&beat.he, smooth(f / 7), 0); const float low = 0.13f * shows(f);
        if (low > 0.001f) { Vec foot[2] = {joint(he, 7), joint(he, 8)}; Quat sole[2] = {in_world(he, 7), in_world(he, 8)}; he->pos.value.y -= low; update_mkobj(he); settle(he); for (int i = 0; i < 2; i++) foot_stays(he, i, foot[i], sole[i], 1); }
    }
    const float closed = between(f, 22, LETS_GO - 2, 8), left = between(f, 126, LETS_GO - 2, 8); if (!posing) hands_close(he, beat.he.was, left, closed);
    if (!tear.torn) { beat.his.p = older_pose(SEIZED, f); stand(&beat.his, smooth(f / 14), 0); cage_strains(f); return; }
    if (tear.legs.o) { tear.legs.p = older_pose(SEIZED, legs); stand(&tear.legs, 1, 0); }
    /* the torso is as far from him as it was there, and once he lets go it falls by itself */
    extern void update_mkobj(void*); const float flies = smooth((f - LETS_GO) / (LANDS - LETS_GO)), low = g_game_info.ground_height + 0.13f;
    Pose p = older_pose(TORN_OFF, f - TEARS); beat.his.p = p;
    for (int n = 0; n < MOVED; n++) *bone_turn(his, moved[n]) = p.turn[n];
    const float hangs = 1 - smooth((f - LETS_GO) / 6), t = tear.clock; for (int s = 0; s < 2; s++) bend(his, s ? 17 : 15, (Vec){1, 0, 0}, hangs * 0.22f * sinf(t * 0.13f + s * 1.3f)); bend(his, NECK, (Vec){0, 0, 1}, hangs * 0.10f * sinf(t * 0.11f));
    his->ang = (Vec){0, beat.heading, 0}; his->flags.launched = 0; his->flags.airborne = 1; his->pos_vel = (Vec){0};
    const float up = posing ? 0 : 0.14f * between(f, 246, LETS_GO - 8, 14);      /* clear of his head, so that his face is seen */
    Vec with_him = plus(joint(he, HIPS), turned(beat.face, plus(p.hips, beat.he.p.hips, -1)), beat.he.tall), alone = placed(p.hips);
    with_him.y += up; his->pos.value = mix(with_him, alone, flies); update_mkobj(his); settle(his);
    if (up > 0.001f) for (int s = -1; s < 2; s += 2) hand_to(he, s, plus(palm(he, s), (Vec){0, 1, 0}, up), 1);
    float under = 0; static const short touches[] = {SPINE_LOW, 9, 16}; for (int i = 0; i < 3; i++) under = fminf(under, joint(his, touches[i]).y - low);
    his->pos.value.y -= under; update_mkobj(his); settle(his);
}
static void cage_watches(void) {         /* two cuts, both on movement; from the hold on it is one take, round him while he holds it up, so that it is seen from its side and lands in front */
    static const Shot shots[] = {{0, {2.7f, 1.35f, 0.4f}, {0.1f, 1.15f, 0.6f}, {2.4f, 1.3f, 0.5f}, {0.1f, 1.2f, 0.6f}}, {66, {2.0f, 1.5f, -0.6f}, {0.15f, 1.3f, 0.75f}, {1.8f, 1.45f, -0.45f}, {0.15f, 1.3f, 0.8f}}, {HUGS}};
    static const Place take[] = {{HUGS, {2.7f, 0.8f, 1.6f}, {0.1f, 1.0f, 0.75f}}, {205, {2.05f, 0.75f, 1.2f}, {0.1f, 1.02f, 0.7f}}, {232, {2.75f, 0.85f, 0.8f}, {0.1f, 1.25f, 0.55f}}, {262, {2.9f, 0.85f, -0.6f}, {0.1f, 1.55f, 0.3f}},
        {300, {2.2f, 0.75f, -2.7f}, {0.1f, 1.65f, 0.15f}}, {328, {1.6f, 0.95f, -3.3f}, {0.1f, 1.45f, 0}}, {348, {2.0f, 1.15f, -3.0f}, {0.15f, 0.95f, -0.4f}}, {380, {2.5f, 1.25f, -2.6f}, {0.15f, 0.9f, -0.5f}}, {520, {1.9f, 1.2f, -2.6f}, {0.1f, 1.1f, -0.2f}}, {760, {1.7f, 1.2f, -2.5f}, {0.1f, 1.15f, -0.15f}}};
    if (beat.frame < HUGS) film(shots, sizeof shots / sizeof *shots); else glide(take, sizeof take / sizeof *take, 0.75f * smooth((beat.frame - CAGE_DONE) / 70));
}
enum { CRUNCH = 5, CLOTH = 15 };        /* of the game's kinds of hits: breaking bones, and a hand in somebody's clothes. Nothing breaks yet when he only takes hold */
static void cage_bleeds(int much) { start_blood_particles(much ? LARGE | RAIN : SPRAY | RAIN, SPINE_LOW, his_pdata, his_obj); }
static void gushes(void) { sounds(GUSHES + randu0(GUSH_KINDS)); }
static void cage_older(void) {
    MkObj* legs = second_body(0); memset(&tear, 0, sizeof tear); posing = 0;
    until(6); random_voice(0); until(29); random_hit(CLOTH); until(36); random_voice_him(5); shake_camera(2, 0.02f);        /* a sound starts as long before the movement as it takes to its loudest moment */
    until(55); sounds(SEIZES); snd_req(SOUND_GRIP); until(59); random_hit(CRUNCH); until(62); random_voice_him(5); shake_camera(1, 0.012f);        /* he wrenches him round */
    until(HUGS + 11); sounds(CRACKS); random_voice(1); until(156); sounds(PULLS_AT); random_voice_him(5); shake_camera(2, 0.012f);
    until(174); sounds(CRACKS_MORE); start_blood_particles(SPRAY, SPINE_LOW, his_pdata, his_obj);
    until(193); sounds(PULLS_AT); random_voice_him(5); shake_camera(2, 0.015f); start_blood_particles(SPRAY, SPINE_LOW, his_pdata, his_obj);
    until(TEARS);

    random_voice_him(14); sounds(RIPS); snd_req(SOUND_RIP); shake_camera(5, 0.05f); beat.stop = 3; random_voice(2);
    #define EACH(o, i) for (unsigned int i = 1; i < (o)->bone_count; i++) if ((o)->bones[i] && (o)->bones[i]->tag != 0x9000 && (o)->bones[i]->transform_parent)
    if (legs) {
        tear.legs = beat.his; tear.legs.o = beat.third = legs; unhide_obj(legs); EACH(legs, i) if (!leg(legs->bones[i])) obj_set_bone_collapse_flag(legs, i);
        limb_sever_show_z_meat_chunks(legs, 14, 0); stream(0, his_pdata, legs, here(1), none, (Vec){beat.over ? -0.1f : 0.1f, 0.5f, 0});
    }
    EACH(his_obj, i) if (leg(his_obj->bones[i])) obj_set_bone_collapse_flag(his_obj, i);
    #undef EACH
    limb_sever_show_z_meat_chunks(his_obj, 13, 0); stream(1, his_pdata, his_obj, SPINE_LOW, none, (Vec){0, -0.3f, 0}); tear.torn = 1;
    poses(0);         /* both halves are where they belong in the very picture that shows them first */
    cage_bleeds(1); meat(his_obj, SPINE_LOW); piece(GUTS, his_obj, SPINE_LOW, 0.04f); piece(LIVER, his_obj, SPINE_LOW, 0.04f); piece(STOMACH, his_obj, SPINE_LOW, 0.03f); for (int i = 0; i < 3; i++) piece(MEAT_SMALL, his_obj, SPINE_LOW, 0.05f);
    until(TEARS + 6); plyr_bleed_large_ext(plyr_pdata, CHEST, his_pdata); big_pool(plus(legs ? joint(legs, HIPS) : joint(his_obj, HIPS), turned(beat.face, (Vec){0, 0, 0.1f}), 1), 0.35f, 6);
    for (float next = TEARS + 8; next < NAMED - 5; next += 6) { until(next); gushes(); }
    until(NAMED); f_fatality_finished = 1; plyr_bleed_large_ext(plyr_pdata, HEAD, his_pdata); cage_bleeds(0);
    until(280); sounds(DROPS); shake_camera(1, 0.01f); drops(his_obj, SPINE_LOW); until(283); random_voice(1);
    until(295.5f); sounds(THUMPS); shake_camera(2, 0.015f); cage_bleeds(0); if (legs) big_pool(joint(legs, HIPS), 0.4f, 6);
    until(307); drops(his_obj, SPINE_LOW); gushes(); until(320); cage_bleeds(0); piece(KIDNEY, his_obj, SPINE_LOW, 0.01f); gushes(); until(333); random_voice(2);
    until(LANDS); random_hit(13); sounds(DROPS_TOO); snd_req(SOUND_RIP + 1); shake_camera(4, 0.045f); meat(his_obj, CHEST); cage_bleeds(1); stream_stops(1); big_pool(joint(his_obj, CHEST), 0.6f, 9);
    until(362); sounds(DROPS_TOO); shake_camera(1, 0.012f);
    wins(CAGE_DONE - 9, (Vec){1.9f, 0, 2.6f}, 1.1f, CAGE_DONE + 300); until(CAGE_DONE + 330);
}

/* ---- Reptile: he leaps onto his victim and eats the face. What stands there when he jumps off again is a skull, and it takes a while to fall.
        He chews for as long as there, three times round the same movement, and what he does to it runs fifteen pictures ahead of what his victim does ---- */
enum { CHEW = 100, ROUNDS = 40, CHEWED = 120, LATE_BY = 15, HE_LEAPS = 18, HE_LANDS = 40, BARE = 215, HE_IS_OFF = 286, STANDS_AGAIN = 312, REELS = 334, REELS_FROM = 147, SITS = REELS + 291 - REELS_FROM, LIES = REELS + 414 - REELS_FROM };
static struct { Vec off; int bare; MkObj* skull; Held* face; float jerk; } feast;
static Pose chewed(int which, float f, float late) {        /* the same pictures again, joined where they do not meet */
    if (f < CHEW + ROUNDS) return older_pose(which, fmaxf(0, f - late));
    if (f >= CHEW + CHEWED) { Pose p = older_pose(which, f - CHEWED - late); return f < CHEW + CHEWED + 6 ? both(older_pose(which, f - CHEWED + ROUNDS - late), p, smooth((f - CHEW - CHEWED) / 6)) : p; }
    float at = fmodf(f - CHEW, ROUNDS); Pose p = older_pose(which, CHEW + at - late);
    return at < 6 ? both(older_pose(which, CHEW + ROUNDS + at - late), p, smooth(at / 6)) : p;
}
static void reptile_poses(float time) {
    const float f = beat.frame, on = between(f, 26, HE_IS_OFF, 14), hold = between(f, HE_LANDS, HE_IS_OFF - 4, 10), his_is = REELS_FROM + f - REELS; MkObj *he = beat.he.o, *his = beat.his.o;
    float stays = f - CHEWED; beat.he.p = stays < 332 ? chewed(REPTILE_BITES, f, 0) : both(older_pose(REPTILE_BITES, fminf(338, stays)), older_pose(REPTILE_BITES, 296 + fmodf(stays - 332, 42)), smooth((stays - 332) / 6));
    if (stays >= 338 && fmodf(stays - 332, 42) > 36) beat.he.p = both(beat.he.p, older_pose(REPTILE_BITES, 296), smooth((fmodf(stays - 332, 42) - 36) / 6));
    beat.his.p = f < REELS ? chewed(BITTEN, f, LATE_BY) : older_pose(BITTEN, his_is);
    if (f >= REELS && f < REELS + 16) beat.his.p = both(older_pose(BITTEN, f - CHEWED - LATE_BY), beat.his.p, smooth((f - REELS) / 16));
    stand(&beat.his, smooth((f - 6) / 12), 0); if (!posing) stand(&beat.he, smooth(f / 7), 0);
    feast.jerk *= powf(0.86f, time);
    if (feast.jerk > 0.01f) { float j = feast.jerk * sinf(f * 1.1f); *bone_turn(his, NECK) = after(*bone_turn(his, NECK), about((Vec){0, 0, 1}, 0.35f * j)); *bone_turn(his, SPINE_LOW) = after(*bone_turn(his, SPINE_LOW), about((Vec){1, 0, 0}, -0.12f * feast.jerk)); settle(his); }
    if (on > 0) {       /* whatever their sizes, his head is as far from the other one as it was there */
        extern void update_mkobj(void*); Vec apart = turned(beat.face, plus(beat.he.p.shaft, beat.his.p.shaft, -1)), is = plus(joint(he, HEAD), joint(his, HEAD), -1);
        he->pos.value = plus(he->pos.value, plus(apart, is, -1), on); update_mkobj(he); settle(he);
    }
    if (!posing) he->flags.launched = f < HE_LEAPS || f > STANDS_AGAIN;
    if (hold > 0) {     /* he holds on to the shoulders */
        Vec one = joint(his, ARM_L), two = joint(his, ARM_R), up = {0, 0.06f, 0}; if (size(plus(one, palm(he, 1), -1)) > size(plus(two, palm(he, 1), -1))) { Vec x = one; one = two; two = x; }
        hand_to(he, 1, plus(one, up, 1), 0.85f * hold); hand_to(he, -1, plus(two, up, 1), 0.85f * hold); hands_close(he, beat.he.was, hold, hold);
    }
    /* and what is left of a face is held by both hands */
    const float grief = f < REELS ? 0 : between(his_is, 224, 286, 12);
    if (grief > 0) { Vec front = turned(facing(his, HEAD), (Vec){0, 0, 1}), side = turned(facing(his, HEAD), (Vec){1, 0, 0}), at = plus(joint(his, HEAD), front, 0.17f); at.y += 0.06f;
        float s = dot(side, plus(palm(his, 1), palm(his, -1), -1)) > 0 ? 0.07f : -0.07f; hand_to(his, 1, plus(at, side, s), 0.8f * grief); hand_to(his, -1, plus(at, side, -s), 0.8f * grief); }
}
static void reptile_watches(void) {     /* round the two of them as he feeds, always from the same side; one cut, as the other starts to reel; and from where that one falls back to the winner */
    static const Place feeds[] = {{0, {3.3f, 1.3f, 0.6f}, {0, 1.25f, 0.8f}}, {48, {2.3f, 1.5f, 0.8f}, {0, 1.5f, 1.45f}}, {112, {1.55f, 1.7f, 1.2f}, {0, 1.6f, 1.6f}}, {165, {1.4f, 1.45f, 2.35f}, {0, 1.55f, 1.55f}}, {215, {1.6f, 1.4f, 2.5f}, {0, 1.55f, 1.5f}},
        {262, {2.4f, 1.35f, 1.75f}, {0, 1.45f, 1.35f}}, {300, {3.1f, 1.25f, 1.3f}, {0, 1.25f, 1.1f}}, {328, {3.1f, 1.2f, 1.2f}, {0, 1.25f, 1.1f}}},
        falls[] = {{328, {0.75f, 1.6f, 0.55f}, {-0.1f, 1.45f, 2.1f}}, {400, {0.8f, 1.55f, 0.75f}, {-0.35f, 1.4f, 2.45f}}, {SITS - 20, {1.7f, 1.25f, 1.6f}, {-0.6f, 1.05f, 2.8f}}, {SITS + 40, {2.0f, 1.0f, 3.2f}, {-0.8f, 0.45f, 3.0f}}, {SITS + 95, {1.5f, 0.75f, 4.3f}, {-0.45f, 0.65f, 2.0f}},
        {LIES + 12, {1.25f, 0.8f, 3.0f}, {-0.1f, 0.95f, 0.5f}}, {LIES + 120, {1.25f, 0.9f, 2.9f}, {0, 1.05f, 0.2f}}};
    if (beat.frame < 328) glide(feeds, sizeof feeds / sizeof *feeds, 0); else glide(falls, sizeof falls / sizeof *falls, 0.6f * smooth((beat.frame - SITS - 75) / 60));
}
static void bite(int hard) {
    feast.jerk = hard ? 1.4f : 1; if (hard) snd_req(SOUND_RIP + 1); shake_camera(hard ? 3 : 2, hard ? 0.022f : 0.012f); beat.stop = hard ? 2 : 0;
    start_blood_particles(hard ? LARGE | RAIN | SPRAY : SPRAY | RAIN, HEAD, his_pdata, his_obj); plyr_bleed_mouth(plyr_pdata); piece(MEAT_SMALL, his_obj, HEAD, 0.03f);
    if (hard) { shards(his_obj, CHUNKS, (Shards){HEAD, 16, 0, {0, 0.05f, 0.1f}, 0.03f, 3}); plyr_bleed_large_ext(his_pdata, CHEST, his_pdata); plyr_bleed_large_ext(plyr_pdata, CHEST, his_pdata); }
    drops(his_obj, HEAD);
}
#define REPTILE_TURNED 1.3f
static void reptile_older(void) {
    memset(&feast, 0, sizeof feast); posing = 0; feast.skull = own_model("DA_5", 0x8225);
    if (feast.skull) { hide_obj(feast.skull); feast.face = held(feast.skull, his_obj, NECK, none, 0); if (feast.face) feast.face->size = 1.25f; obj_set_color_for_all_materials(feast.skull, his_pdata->character_id == 47 ? &(RwRGBA){170, 190, 95, 255} : &(RwRGBA){225, 120, 105, 255}); }
    until(HE_LEAPS); sounds(GROWL); random_foot(1);
    until(HE_LANDS + 4); random_hit(4); random_voice_him(5); shake_camera(3, 0.025f);
    /* one long growl goes with all of the chewing, over a wet noise every few ticks */
    until(109); sounds(CHEWS); random_voice_him(14); bite(1); piece(MEAT_MEDIUM, his_obj, HEAD, 0.04f);
    float wet = 124; int n = 0;
    for (float t = 118; t < HE_IS_OFF - 4; t += 2) {
        until(t); if (t >= wet) { gushes(); wet += 4 + randu0(4); }
        if (++n % 5 == 0) bite(n % 20 == 0);
        if (n == 27 || n == 62) random_voice_him(5);
        if (!feast.bare && t >= BARE) { feast.bare = 1; if (feast.skull) { unhide_obj(feast.skull); obj_set_bone_collapse_flag(his_obj, HEAD); } bite(1); stream(0, his_pdata, his_obj, NECK, none, (Vec){0, 0.05f, 0.12f}); }
    }
    until(HE_IS_OFF + 11); sounds(GROWL); gushes(); random_foot(1); until(HE_IS_OFF + 22); random_foot(2); shake_camera(2, 0.012f);
    until(REELS + 6); random_voice_him(5); drops(his_obj, HEAD); until(352); f_fatality_finished = 1;
    for (int i = 0; i < 6; i++) { until(362 + i * 14); start_blood_particles(SPRAY | RAIN, NECK, his_pdata, his_obj); drops(his_obj, HEAD); if (i == 3) random_voice_him(5); }
    until(SITS); stream_stops(0); random_foot(3); shake_camera(2, 0.015f); until(SITS + 32); sounds(HITS_FLOOR); shake_camera(3, 0.025f); until(SITS + 48); gushes(); until(SITS + 51); gushes(); big_pool(joint(his_obj, HEAD), 0.55f, 9);
    wins(SITS + 58, (Vec){1.3f, 0, -3.5f}, REPTILE_TURNED, LIES + 210);
    until(LIES + 240);
}

int older_there(void) { extern int online_leaves_older(void); return older_load() && !online_leaves_older(); }
unsigned int older_sum(void) {          /* what the players at two computers compare; 0 without the file */
    static unsigned int sum;
    if (sum == 0 && older_load()) { const DiscFile* f = disc_file("mk4.moves"); sum = 2166136261u; for (size_t i = 0; i < f->size; i++) sum = (sum ^ f->data[i]) * 16777619u; sum |= 1; }
    return sum;
}
void older_fatality(MkProc* his_proc, MkProc* his_anim_proc, AnimPdata* his_anim, PlyrInfo* him, AnimScript* limp) {
    if (deadly_usual(plyr_pdata->character_id) == 0) { extern void mask_off(MkProc*, MkProc*, AnimPdata*, PlyrInfo*); mask_off(his_proc, his_anim_proc, his_anim, him); return; }
    if (plyr_pdata->character_id == ONAGA_PLAYED) { extern void onaga_finishes(MkProc*, MkProc*, AnimPdata*, PlyrInfo*, int); onaga_finishes(his_proc, his_anim_proc, his_anim, him, deadly_which); return; }
    switch (older_load() ? plyr_pdata->character_id : 0) {
    case 37: take_over(his_proc, his_anim_proc, his_anim, him, older.rows[CAGE_TEARS][0], cage_poses, cage_watches); cage_older(); break;
    case 47: take_over(his_proc, his_anim_proc, his_anim, him, older.rows[REPTILE_BITES][0], reptile_poses, reptile_watches); reptile_older(); break;
    default: leg_beat(his_proc, his_anim_proc, his_anim, him, limp);
    }
}
