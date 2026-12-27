/* Frost's second fatality is João's idea, after Sub-Zero's ice grenade in Mortal Kombat 2: she freezes her victim as Sub-Zero does in his first one here, and what he does
   next is not for her. She draws the cold together into one ball of ice above her hand, throws it, and the frozen body bursts. The freeze is still the lent script; this takes over
   at the picture where he would walk up to his victim (src/lent_fatal.c), and moves her by what Deadly Alliance has of her own. */
enum { DRAWS = 66, GATHERS = 72, OVERHEAD = 91, PRESSED = 122, WINDS_UP = 138, LEAVES = 152, STANDS_THERE = 450, DONE = 540, FLIES = 18, COLD = 160 };      /* frames of the throw */
enum { ICE_CRACKS = 846, ICE_BURSTS = 850, ICE_GROWS = 853 };           /* Sub-Zero's own sounds */
enum { NO_BALL, HELD_UP, IN_FLIGHT, GONE };
typedef struct Mist { MkHdr hdr; float more; Cloud cloud; Flame flames[COLD]; } Mist;
static AnimScript* throws;
static struct { MkObj* o; unsigned int life; int state; MkSobj* tail; float size, ticks; Vec at, from, to; } ball;

static float p_mist(void) {                 /* what hangs round the ball, and stays behind it as it flies */
    Mist* m = (Mist*)pdata_of_proc(aproc); const int flies = ball.state == IN_FLIGHT;
    if (MK_HDR_LIVE(ball.o, ball.life) == 0 && m->cloud.count == 0) return -1;
    if (ball.state == HELD_UP || flies) for (m->more += (flies ? 5 : 0.7f) * game_speed; m->more >= 1; m->more -= 1) {
        Vec at = flies ? mix(ball.at, ball.from, frand(0.12f)) : ball.at; const float wide = 0.07f * ball.size;
        Flame* f = flame(&m->cloud, near_to(at, wide, wide, wide), (flies ? 0.34f : 0.2f) * ball.size, flies ? 26 : 34); f->alpha = flies ? 110 : 60; f->fade = 0.94f; f->grow = 0.004f;
        f->speed = (Vec){sfrand(0.006f), flies ? sfrand(0.006f) : -0.004f - frand(0.006f), sfrand(0.006f)};
    }
    cloud_tick(&m->cloud);
    return 1;
}
static void ball_appears(void) {
    MkObj* o = load_named_model_from_slot(LENT_ART, "ICEBALL", 0x6005, 0); Mist* m = 0; memset(&ball, 0, sizeof ball);
    if (o == 0) return;
    insert_fgnd_mkobj(o); mk_insert(&o->hdr, &his_obj->child_list);
    o->light_flags = 4; o->flags.airborne = 1; o->flags.scale_active = 1; o->scale = (Vec){0.01f, 0.01f, 0.01f};
    /* the ball, the tail and the glow, as the game itself sets them up */
    extern MkSobj* obj_create_sobjs_by_id(MkObj*, int); MkSobj* s;
    if ((s = obj_create_sobjs_by_id(o, 1))) { s->flags.ang_enabled = s->flags.angular_velocity_enabled = 1; s->ang_vel.x = 0.12f; s->z_offset = -50; }
    if ((s = ball.tail = obj_create_sobjs_by_id(o, 2))) { s->flags.scale_enabled = 1; s->scale = (Vec){0.01f, 0.01f, 0.01f}; s->flags.ang_dirty = 1; s->flags.bit09_7 = 1; s->flags.bit08_0 = 0; }
    if ((s = obj_create_sobjs_by_id(o, 3))) { s->flags.bit09_5 = 1; s->flags.bit09_7 = 1; s->z_offset = -50; }
    ball.o = o; ball.life = o->hdr.instance; ball.state = HELD_UP;
    if (_create_mkproc_generic_nostack(0x6015, 0x1F, p_mist, sizeof *m, &m) && m) { m->more = 0; flames_start(&m->hdr, &m->cloud, m->flames, COLD, art_of(plyr_pdata), "DA_18", 0, 0, 1, 1, -2000); }
}
static int her_hand(void) { return plyr_obj->flags.bit0A_6 ? HAND_L : HAND_R; }
static void ball_goes_on(float time) {
    if (beat.frame >= DRAWS) plyr_anim_pdata->step = beat.rate = 0.5f + 0.5f * smooth((beat.frame - 72) / 10) - 0.25f * between(beat.frame, 92, PRESSED + 6, 10);      /* time for the ball to grow */
    MkObj* o = MK_HDR_LIVE(ball.o, ball.life); const float f = beat.frame;
    if (o == 0) return;
    if (ball.state == HELD_UP) {        /* it grows out of the cold, and then she presses it together */
        Vec hand = joint(plyr_obj, her_hand()), other = joint(plyr_obj, her_hand() == HAND_L ? HAND_R : HAND_L), arm = unit(plus(hand, joint(plyr_obj, her_hand() == HAND_L ? 0x14 : 0x15), -1));
        const float both = smooth((f - OVERHEAD + 14) / 14);
        ball.size = 1.9f * smooth((f - GATHERS) / 44) - 1.0f * smooth((f - PRESSED + 6) / 14) + 0.1f * sinf(f * 0.5f) * between(f, 80, PRESSED - 8, 10);
        ball.at = mix(plus(hand, arm, 0.1f + 0.07f * ball.size), plus(mix(hand, other, 0.5f), (Vec){0, 1, 0}, 0.16f + 0.1f * ball.size), both);
    } else if (ball.state == IN_FLIGHT) {
        ball.ticks += time; float k = fminf(1, ball.ticks / FLIES); ball.at = mix(ball.from, ball.to, k); ball.at.y += 0.5f * k * (1 - k);
    }
    o->pos.value = ball.at; float s = fmaxf(0.01f, ball.size); o->scale = (Vec){s, s, s}; extern void update_mkobj(void*); update_mkobj(o);
}
/* One take from the freeze to the end: a cut while her body goes from one movement into the other broke it in two. The camera leaves from where Sub-Zero's has it and flows through these places */
typedef struct Place { float at; Vec eye, look; } Place;
static Place seen_from[] = {{DRAWS}, {75, {1.95f, 1.0f, 0.1f}, {0, 1.05f, 0.75f}}, {90, {2.1f, 0.95f, 0.8f}, {0, 1.2f, -0.05f}}, {120, {1.45f, 0.95f, 0.8f}, {0, 1.4f, -0.4f}}, {150, {3.0f, 1.1f, 1.45f}, {0, 1.1f, 1.0f}}, {200, {3.3f, 1.1f, 2.0f}, {0, 1.05f, 1.5f}},
    {300, {2.6f, 0.9f, 0.2f}, {0, 1.1f, -0.1f}}, {STANDS_THERE, {2.1f, 1.0f, -2.0f}, {0, 1.25f, -0.3f}}, {DONE, {1.8f, 1.0f, -1.85f}, {0, 1.3f, -0.3f}}};
static Vec other_way(Vec v) { if (plyr_obj->flags.bit0A_6) v.x = -v.x; v.z = -v.z; return v; }       /* on the other side she moves the other way round */
static void watch_from_here(void) {
    MkObj* c = MK_HDR_LIVE(camera_item.obj, camera_item.instance); if (c == 0) { seen_from[0].eye = seen_from[1].eye; seen_from[0].look = seen_from[1].look; return; }
    Vec eye = c->pos.value, ahead = {sinf(c->ang.y) * cosf(c->ang.x), -sinf(c->ang.x), cosf(c->ang.y) * cosf(c->ang.x)}, look = plus(eye, ahead, 2);
    seen_from[0].eye = other_way(turned(undo(beat.face), plus(eye, beat.origin, -1))); seen_from[0].look = other_way(turned(undo(beat.face), plus(look, beat.origin, -1)));
}
static Vec flow(Vec a, Vec b, Vec c, Vec d, float before, float now, float next, float k, int first, int last) {        /* from b to c, without a stop at either */
    Vec in = first ? (Vec){0} : plus((Vec){0}, plus(c, a, -1), now / (before + now)), out = last ? (Vec){0} : plus((Vec){0}, plus(d, b, -1), now / (now + next)); const float k2 = k * k, k3 = k2 * k;
    return plus(plus(plus(plus((Vec){0}, b, 2 * k3 - 3 * k2 + 1), in, k3 - 2 * k2 + k), c, 3 * k2 - 2 * k3), out, k3 - k2);
}
static void grenade_watches(void) {
    enum { LAST = sizeof seen_from / sizeof *seen_from - 1 }; extern void set_camera_position(Vec*), look_at_target(Vec*); int n = 0;
    if (beat.frame < DRAWS) return;
    while (n < LAST - 1 && beat.frame >= seen_from[n + 1].at) n++;
    const Place *b = &seen_from[n], *c = b + 1, *a = n ? b - 1 : b, *d = n + 1 < LAST ? c + 1 : c; const float now = c->at - b->at, k = fminf(1, (beat.frame - b->at) / now);
    Vec eye = placed(other_way(flow(a->eye, b->eye, c->eye, d->eye, b->at - a->at, now, d->at - c->at, k, n == 0, n + 1 == LAST))), look = placed(other_way(flow(a->look, b->look, c->look, d->look, b->at - a->at, now, d->at - c->at, k, n == 0, n + 1 == LAST)));
    set_camera_position(&eye); look_at_target(&look);
}
static void bursts(void) {
    static const char* const fog[] = {"dryice", "dryice_leg_lt", "dryice_leg_rt", "dryice_knee_lt", "dryice_knee_rt", "dryice_elbow_lt", "dryice_elbow_rt"};
    for (int i = 0; i < 7; i++) { extern void reset_effect(const char*); reset_effect(fog[i]); }        /* what rose from the ice */
    static const struct { short bone; float up; } from[] = {{HEAD, 0.06f}, {CHEST, 0.05f}, {3, 0.04f}, {4, 0.03f}, {5, 0.03f}};
    Vec way = unit(plus(ball.to, ball.from, -1)), at = joint(his_obj, 3);
    for (int i = 0; i < 5; i++) spew(plyr_pdata, his_obj, from[i].bone, (Spew){"DA_21", 12, 20, 1, 2, 0.07f, 0, 255, 2, -0.002f, 2, 180, 0.1f, {0, 0, 0}, {0, from[i].up, 0}});
    spew(plyr_pdata, his_obj, CHEST, (Spew){"DA_20", 1, 2, 1, 1, 0.9f, 0.01f, 70, 0.7f, 0, 14, 110, 0.04f, {0, 0, 0}, {0, 0.01f, 0}});
    pfx_spawn_at_bid("icecubes", his_obj, 3); pfx_spawn_at_bid("icecubes", his_obj, HEAD); pfx_spawn_at_bid("snow", his_obj, CHEST);
    extern void limb_sever_explode_apart(PlyrInfo*, float, float, float, int); limb_sever_explode_apart(victim_info, 1, 0.03f, 0.3f, 3);
    for (int i = 0; i < 15; i++) { MkObj* limb = MK_HDR_LIVE(his_pdata->severed_limbs[i].obj, his_pdata->severed_limbs[i].instance); if (limb) limb->pos_vel = plus(plus((Vec){0}, limb->pos_vel, 1.15f), way, 0.02f); }
    meat(his_obj, CHEST); piece(HEART, his_obj, CHEST, 0.05f); piece(RIBS, his_obj, CHEST, 0.05f); piece(GUTS, his_obj, 3, 0.05f); for (int i = 0; i < 4; i++) { piece(MEAT_MEDIUM, his_obj, CHEST, 0.06f); piece(MEAT_SMALL, his_obj, CHEST, 0.07f); }
    spray(BURST, his_obj, CHEST, his_pdata); big_pool(at, 0.7f, 8); old(215); snd_req(ICE_BURSTS); shake_camera(5, 0.05f);
}
void ice_grenade_loads(void) { extern const MkFileEntry nightwolf_file_table[]; throws = clip_load(nightwolf_file_table, "fat_anims_axethrow.sec", 0); }
void ice_grenade(MkProc* his_proc, MkProc* his_anim_proc, AnimPdata* his_anim, PlyrInfo* him) {
    victim = his_proc; victim_anim_proc = his_anim_proc; victim_anim = his_anim; victim_info = him; reacting = 0; memset(streams, 0, sizeof streams); memset(&beat, 0, sizeof beat);
    if (throws == 0) return;
    /* he is ice, and stays as he is. She gathers the cold with a sweep of the arm, lifts it over her head and throws, all in one movement of Nightwolf's */
    xfer_player_proc(victim, player_sleep_forever); victim_anim->step = 0; xfer_proc(victim_anim_proc, player_sleep_forever); his_obj->pos_vel = none;
    Vec he = joint(his_obj, HIPS), she = joint(plyr_obj, HIPS), way; xz_unit_vector(&way, &she, &he);
    beat.heading = gxMathArcTanYX(-way.x, -way.z); beat.face = about((Vec){0, 1, 0}, beat.heading); beat.origin = she; beat.origin.y = g_game_info.ground_height; beat.rate = 1; beat.poses = ball_goes_on; beat.watches = grenade_watches;
    extern void xfer_camera(MkProcEntryFn, int); extern float p_hold_camera_in_place(void); xfer_camera(p_hold_camera_in_place, 1);
    carry_starts(); until(2);
    goes_into(throws, DRAWS, 26, gxMathArcTanYX(way.x, way.z), 22, 16); xfer_proc(plyr_anim_proc, p_animate); watch_from_here(); beat.frame = DRAWS;
    Gather* g = 0; old(216);
    if (_create_mkproc_generic_nostack(0x6014, 0x1F, p_gather, sizeof *g, &g) && g) {
        g->obj = plyr_obj; g->life = plyr_obj->hdr.instance; g->bone = her_hand(); g->ticks = 85; g->more = 0; g->rate = 3;
        flames_start(&g->hdr, &g->cloud, g->flames, COLD_AIR, art_of(plyr_pdata), "DA_18", 0, 0, 1, 1, -2000);
    }
    until(GATHERS); ball_appears(); snd_req(ICE_GROWS);
    until(PRESSED); snd_req(ICE_CRACKS); shake_camera(1, 0.008f);
    until(WINDS_UP); random_voice(1);
    until(LEAVES); if (ball.o) ball.o->ang.y = beat.heading - 1.5708f; if (ball.tail) ball.tail->scale = (Vec){1, 1, 1};
    ball.from = ball.at; ball.to = joint(his_obj, CHEST); ball.state = IN_FLIGHT; ball.ticks = 0; random_hit(17);
    while (ball.ticks < FLIES) until(beat.frame + 1);
    ball.state = GONE; if (MK_HDR_LIVE(ball.o, ball.life)) ball.o->hdr.typed_vtbl->destroy(&ball.o->hdr);
    bursts(); beat.stop = 4; f_fatality_finished = 1;
    until(DONE);
}
