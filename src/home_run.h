/* Drahmin's second (src/lent_fatal.c) is Shao Kahn's first. What only makes sense with a hammer is changed here: Shao Kahn's grab for it, where he and his victim are in the end, and
   that both hands hold it. He goes straight from the uppercut into the swing, while the victim and the camera hurry through what is left out. The other arm balances the club. */
enum { UPPERCUT_DONE = 172, WAITS = 240, HURRIES = 24, SHOULDER_L = 15, ELBOW_LEFT = 20, SHOULDER_R = 17 };
#define CLOSER 0.3f
#define STEP_BACK 0.94f          /* within the grab. He stays, so all the rest comes along: where the victim falls, and the camera */
#define STEP_ASIDE 0.38f
#define ARM_IN 236.0f
#define ARM_OUT 306.0f
typedef struct HomeRun { MkHdr hdr; AnimPdata *anim, *his_anim; MkProc* proc; MkObj *o, *his; unsigned int life, his_life; int jumped, moved; float ticks, gone; Vec arm, ahead; } HomeRun;
static float p_home_run(void) {
    extern void camera_set_speed_scalar(float);
    HomeRun* h = (HomeRun*)pdata_of_proc(aproc); MkObj *o = MK_HDR_LIVE(h->o, h->life), *he = MK_HDR_LIVE(h->his, h->his_life); Vec way; AnimPdata* a = h->anim;
    if (o == 0 || he == 0 || a->frame > 360) return -1;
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
    /* the arm lies opposite the club, never through the body */
    const float much = smooth((a->frame - ARM_IN) / 14) * (1 - smooth((a->frame - ARM_OUT) / 26));
    if (h->jumped > 1 && much > 0) {
        const Vec left = unit(plus(joint(o, SHOULDER_L), joint(o, SHOULDER_R), -1)); Vec club = plus(joint(o, HAND_R), joint(o, SHOULDER_R), -1), to; club.y = 0; to = plus((Vec){0}, unit(club), -1);
        const float side = dot(to, left); if (side < 0.45f) to = plus(to, left, 0.45f - side);
        to.y = -0.12f; to = unit(to); if (h->arm.x == 0 && h->arm.z == 0) h->arm = to;
        h->arm = unit(mix(h->arm, to, 1 - powf(0.72f, game_speed)));
        const Quat was = beat.face; beat.face = about((Vec){0, 1, 0}, o->ang.y);
        aim(o, SHOULDER_L, ELBOW_LEFT, plus(joint(o, SHOULDER_L), h->arm, 1), much); Vec fore = h->arm; fore.y += 0.2f; aim(o, ELBOW_LEFT, HAND_L, plus(joint(o, ELBOW_LEFT), unit(fore), 1), much);
        beat.face = was;
    }
    return 1;
}
void home_run_starts(void) {
    HomeRun* h = 0; if (_create_mkproc_generic_nostack(0xA06F, 0xD, p_home_run, sizeof *h, &h) == 0 || h == 0) return;
    h->anim = plyr_anim_pdata; h->his_anim = pdata_of_proc(his_pdata->anim_proc); h->proc = plyr_anim_proc; h->o = plyr_obj; h->life = plyr_obj->hdr.instance; h->his = his_obj; h->his_life = his_obj->hdr.instance; h->jumped = h->moved = 0; h->ticks = h->gone = 0; h->arm = (Vec){0};
}
