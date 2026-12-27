/* Drahmin's second (src/lent_fatal.c) is Shao Kahn's first, up to the uppercut that sends the victim off. What follows there is a grab for the hammer and a blow with both hands, which
   looks odd without one. Drahmin strikes with a blow of his own style, made for his one club (PG_PUNCH_2: he points at them with the free arm, swings and turns with it), and then goes over
   to what Shao Kahn does afterwards: he lifts the club, but only that, and instead of bowing his head he stands ready again. The script goes by the frames of Shao Kahn's movement: they are counted on here meanwhile. The victim and the camera hurry through the grab. */
enum { UPPERCUT_DONE = 172, WAITS = 240, HURRIES = 24, CLUB_STANCE = 0, CLUB_BLOW = 38, COMES_DOWN = 55 };        /* ticks from the end of the grab until the victim is there */
/* frames of Shao Kahn's: he begins to lift the hammer, has it over his head, and lets it down */
#define LIFTS 424.0f
#define LIFTED 452.0f
#define ENOUGH 553.0f
#define DRAWN 10.5f             /* frames of the blow: the club is as far back as it goes, */
#define STRIKES 16.5f           /* it hits, */
#define BLOW_ENDS 39.0f
#define AHEAD 0.94f             /* how much farther off than Shao Kahn's the victim comes down, and to the side */
#define ASIDE 0.38f
#define FLIES_ON 0.09f         /* a tick, at first */
#define GOES_ALONG 0.65f        /* the camera, as this blow takes him farther */
static struct { int on, jumped, moved, carried; float clock, ticks, gone; AnimScript *blow, *stance, *his, *fist; AnimPdata *anim, *victim; Vec way, ahead; } run;
static float blow_at(float t) {
    if (t < COMES_DOWN - 11) { const float x = 1 - t / (COMES_DOWN - 11); return DRAWN * (1 - x * x); }       /* he draws back, slower and slower, */
    if (t < COMES_DOWN) { const float x = (t - COMES_DOWN + 11) / 11; return DRAWN + (STRIKES - DRAWN) * x * x; }        /* strikes with all he has, */
    t -= COMES_DOWN; if (t < 3) return STRIKES + t * 0.2f;           /* feels it, */
    return fminf(BLOW_ENDS, STRIKES + 0.6f + (t - 3) * 0.8f);   /* and turns with it */
}
/* He lifts the club, and nothing with the other hand: that arm hangs by his side with the fist closed */
static void one_arm_up(float much) {
    enum { SHOULDER_L = 15, SHOULDER_R = 17, ELBOW_LEFT = 20 }; MkObj* o = plyr_obj;
    const Vec left = unit(plus(joint(o, SHOULDER_L), joint(o, SHOULDER_R), -1)), spine = unit(plus(mix(joint(o, SHOULDER_L), joint(o, SHOULDER_R), 0.5f), joint(o, HIPS), -1)), front = unit(cross(left, spine));
    Vec side = left; side.y = 0; const Vec down = {0, -1, 0}, upper = plus(plus(down, unit(side), 0.3f), front, -0.12f), fore = plus(plus(down, unit(side), 0.16f), front, 0.38f);
    const Quat was = beat.face; beat.face = about((Vec){0, 1, 0}, o->ang.y);
    aim(o, SHOULDER_L, ELBOW_LEFT, plus(joint(o, SHOULDER_L), upper, 1), much); aim(o, ELBOW_LEFT, HAND_L, plus(joint(o, ELBOW_LEFT), fore, 1), much);
    *bone_turn(o, HAND_L) = halfway(*bone_turn(o, HAND_L), (Quat){0, 0, 0, 1}, much * 0.8f);
    AnimPdata* h = MK_LIVE(plyr_pdata->left_hand_anim.proc, plyr_pdata->left_hand_anim.instance) ? (AnimPdata*)pdata_of_proc(plyr_pdata->left_hand_anim.proc) : 0; if (h && run.fist) h->hand_anim_script = h->next_hand_script = run.fist;
    settle(o);
    beat.face = was;
}
static void home_run_tick(void) {
    extern void camera_set_speed_scalar(float); AnimPdata* a = plyr_anim_pdata; Vec way;
    if (run.jumped == 0 && a->frame >= UPPERCUT_DONE) {
        run.his = a->script; run.jumped = 1; run.ticks = 0; run.clock = WAITS;
        xz_unit_vector(&way, &plyr_obj->pos.value, &his_obj->pos.value); run.way = way; run.ahead = (Vec){way.x * AHEAD - way.z * ASIDE, 0, way.z * AHEAD + way.x * ASIDE};
        goes_into(run.blow, 0, 24, plyr_obj->ang.y, 0, 0);
    }
    if (run.jumped == 1) {
        a->step = blow_at(run.ticks + 1) - blow_at(run.ticks); run.clock += 0.8f * game_speed; run.ticks += game_speed;
        const float k = fminf(1, run.ticks / HURRIES), more = 6 * k * (1 - k) * (WAITS - UPPERCUT_DONE) / HURRIES, gone = smooth(k), now = gone - run.gone; run.gone = gone;
        if (run.ticks <= HURRIES + 2) { run.victim->step = 0.8f + more; camera_set_speed_scalar(0.8f + more); }
        camera_info.pdata->mat_parent.pos.x += run.ahead.x * now; camera_info.pdata->mat_parent.pos.z += run.ahead.z * now;
        if (!run.moved && run.ticks >= 11) { run.moved = 1; his_obj->pos.value.x += run.ahead.x; his_obj->pos.value.z += run.ahead.z; }         /* nobody sees him now */
        if (run.ticks > COMES_DOWN) {           /* and what is left of him flies farther, or it would come down behind Drahmin */
            const float far = 1 - smooth((run.ticks - COMES_DOWN) / 30); his_obj->pos.value.x += run.way.x * FLIES_ON * far * game_speed; his_obj->pos.value.z += run.way.z * FLIES_ON * far * game_speed;
            const float t = run.ticks - COMES_DOWN, on = GOES_ALONG * (smooth((t + game_speed) / 34) - smooth(t / 34)); camera_info.pdata->mat_parent.pos.x += run.way.x * on; camera_info.pdata->mat_parent.pos.z += run.way.z * on;
        }
        if (a->frame >= BLOW_ENDS - 0.5f) { run.jumped = 2; goes_into(run.his, run.clock, 34, plyr_obj->ang.y, 12, 20); a->step = 0.8f; }
    } else if (run.jumped == 2) {
        run.clock = a->frame;
        if (run.clock >= ENOUGH) {              /* and stands as he does when he fights, half turned to who is watching */
            MkObj* c = MK_HDR_LIVE(camera_item.obj, camera_item.instance); Vec to = c ? unit(plus(c->pos.value, plyr_obj->pos.value, -1)) : run.way; to = plus(run.way, to, 1);
            run.jumped = 3; goes_into(run.stance, 0, 46, gxMathArcTanYX(to.x, to.z), 14, 28); a->step = 0.8f;
        }
    } else if (run.jumped == 3) {
        run.clock += 0.8f * game_speed; if (a->frame >= a->high_frame - 1) { set_anim_script_frame(a, run.stance, 3, 0); a->step = 0.8f; }
    } else run.clock = a->frame;
}
/* instead of ani_to_frame_x in this one */
int home_run(float to) {
    extern int f_fatality_was_done;
    if (!run.on || plyr_anim_pdata != run.anim || !f_fatality_was_done || to <= UPPERCUT_DONE - 10) return 0;
    if (run.jumped == 0) run.clock = plyr_anim_pdata->frame;
    while (run.clock + 0.8f * game_speed <= to) {
        if (run.jumped == 0 && !run.carried && run.clock >= UPPERCUT_DONE - 6) run.carried = 1, carry_starts();
        home_run_tick(); ani_1_frame();
        if (run.jumped == 2 && run.clock > LIFTS) one_arm_up(smooth((run.clock - LIFTS) / (LIFTED - LIFTS)));
        rest(1);
    }
    return 1;
}
void home_run_starts(void) {
    extern const MkFileEntry mkda_drahmin_file_table[]; memset(&run, 0, sizeof run);
    run.blow = clip_load(mkda_drahmin_file_table, "da_iron_club_anims.sec", CLUB_BLOW); run.stance = clip_beside(CLUB_STANCE); run.fist = hand_pose("fist.mka"); run.victim = pdata_of_proc(his_pdata->anim_proc); run.anim = plyr_anim_pdata; run.on = run.blow != 0;
}
