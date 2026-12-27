/* Drahmin's second (src/lent_fatal.c) is Shao Kahn's first. What only makes sense with a hammer is changed here: Shao Kahn's grab for it, where he and his victim are in the end, and
   that both hands hold it. He goes straight from the uppercut into the swing, while the victim and the camera hurry through what is left out. The other arm hangs loose. */
enum { UPPERCUT_DONE = 172, WAITS = 240, HURRIES = 24, SHOULDER_L = 15, ELBOW_LEFT = 20, SHOULDER_R = 17 };
#define CLOSER 0.3f
#define STEP_BACK 0.94f          /* within the grab. He stays, so all the rest comes along: where the victim falls, and the camera */
#define STEP_ASIDE 0.38f
#define ARM_IN 236.0f
#define ARM_OUT 330.0f
#define ARM_LETS 30
typedef struct HomeRun { MkHdr hdr; AnimPdata *anim, *his_anim; MkProc* proc; MkObj *o, *his; unsigned int life, his_life; int jumped, moved; float ticks, gone; float swing; Vec ahead; } HomeRun;
static float p_home_run(void) {
    extern void camera_set_speed_scalar(float);
    HomeRun* h = (HomeRun*)pdata_of_proc(aproc); MkObj *o = MK_HDR_LIVE(h->o, h->life), *he = MK_HDR_LIVE(h->his, h->his_life); Vec way; AnimPdata* a = h->anim;
    if (o == 0 || he == 0 || a->frame > ARM_OUT + ARM_LETS) return -1;
    if (h->jumped < 2 && a->frame >= UPPERCUT_DONE - 6) {
        MkObj *const plyr_was = plyr_obj, *const his_was = his_obj; AnimPdata* const anim_was = plyr_anim_pdata; MkProc* const proc_was = plyr_anim_proc;
        plyr_obj = o; his_obj = he; plyr_anim_pdata = a; plyr_anim_proc = h->proc;
        if (h->jumped == 0) carry_starts(), h->jumped = 1;
        else if (a->frame >= UPPERCUT_DONE) {
            const float step = a->step, low = a->low_frame, high = a->high_frame; const unsigned int flags = a->flags; h->jumped = 2; h->ticks = 0;
            goes_into(a->script, WAITS, HURRIES + 4, o->ang.y, 10, 16); a->step = step; a->low_frame = low; a->high_frame = high; a->flags = flags;
            xz_unit_vector(&way, &o->pos.value, &he->pos.value); h->ahead = (Vec){way.x * STEP_BACK - way.z * STEP_ASIDE, 0, way.z * STEP_BACK + way.x * STEP_ASIDE};
        }
        plyr_obj = plyr_was; his_obj = his_was; plyr_anim_pdata = anim_was; plyr_anim_proc = proc_was;
    }
    if (h->jumped == 2) {
        const float k = h->ticks / HURRIES, more = k < 1 ? 6 * k * (1 - k) * (WAITS - UPPERCUT_DONE) / HURRIES : 0;
        h->his_anim->step = 0.8f + more; camera_set_speed_scalar(0.8f + more); h->ticks += game_speed;
        const float gone = smooth(h->ticks / HURRIES), now = gone - h->gone; h->gone = gone;
        camera_info.pdata->mat_parent.pos.x += h->ahead.x * now; camera_info.pdata->mat_parent.pos.z += h->ahead.z * now; if (k >= 1) h->jumped = 3;
    }
    if (h->jumped > 1 && !h->moved && h->ticks >= 11) {     /* nobody sees him now: he comes down as far from him as ever, but closer by what the club is shorter than the hammer */
        h->moved = 1; xz_unit_vector(&way, &o->pos.value, &he->pos.value); he->pos.value.x += h->ahead.x - way.x * CLOSER; he->pos.value.z += h->ahead.z - way.z * CLOSER;
    }
    /* the free arm hangs loosely from the shoulder, bent at the elbow, and goes along with the body: a little forward as he winds up, back as he strikes */
    const float f = a->frame, much = smooth((f - ARM_IN) / 16) * (1 - smooth((f - ARM_OUT) / ARM_LETS));
    if (h->jumped > 1 && much > 0) {
        const Vec left = unit(plus(joint(o, SHOULDER_L), joint(o, SHOULDER_R), -1)), spine = plus(mix(joint(o, SHOULDER_L), joint(o, SHOULDER_R), 0.5f), joint(o, HIPS), -1);
        const Vec front = unit(cross(left, spine)), down = unit(plus((Vec){0, -1.2f, 0}, unit(spine), -1));
        const float wants = 0.45f * (1 - smooth((f - 268) / 18)) - 0.5f * smooth((f - 268) / 18) * (1 - 0.8f * smooth((f - 292) / 34));
        h->swing += (wants - h->swing) * (1 - powf(0.8f, game_speed));
        const Vec upper = unit(plus(plus(down, left, 0.5f + fmaxf(0, h->swing)), front, h->swing)), fore = unit(plus(plus(down, left, 0.12f + fmaxf(0, h->swing) * 0.8f), front, 0.75f + h->swing * 0.5f));
        const Quat was = beat.face; beat.face = about((Vec){0, 1, 0}, o->ang.y);
        aim(o, SHOULDER_L, ELBOW_LEFT, plus(joint(o, SHOULDER_L), upper, 1), much); aim(o, ELBOW_LEFT, HAND_L, plus(joint(o, ELBOW_LEFT), fore, 1), much);
        *bone_turn(o, HAND_L) = halfway(*bone_turn(o, HAND_L), (Quat){0, 0, 0, 1}, much * 0.8f); settle(o);
        beat.face = was;
    }
    return 1;
}
void home_run_starts(void) {
    HomeRun* h = 0; if (_create_mkproc_generic_nostack(0xA06F, 0xD, p_home_run, sizeof *h, &h) == 0 || h == 0) return;
    h->anim = plyr_anim_pdata; h->his_anim = pdata_of_proc(his_pdata->anim_proc); h->proc = plyr_anim_proc; h->o = plyr_obj; h->life = plyr_obj->hdr.instance; h->his = his_obj; h->his_life = his_obj->hdr.instance; h->jumped = h->moved = 0; h->ticks = h->gone = 0; h->swing = 0;
}
