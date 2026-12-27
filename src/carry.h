/* What makes one movement out of two. When a fighter goes from one animation into another, the body keeps the pose and the speed it had, and what is left of them wears off
   within `ticks`: each joint by itself, the hips where they are in the arena. So no pose stops dead and none jumps, whatever the two animations are. */
enum { CARRIED = 160 };
typedef struct Rests { float far, fast, ticks; Vec way; } Rests;             /* how far off it is, along what, and how fast that changes */
typedef struct Carry { MkHdr hdr; AnimPdata* anim; int seen, bones; float at, ticks; Vec hips[2]; Quat turn[2][CARRIED]; Rests hip, turns[CARRIED]; } Carry;
static Carry* carry; static unsigned int carry_life;

static Rests rests(Vec off, Vec before, float ticks) {
    Rests r = {size(off), 0, ticks, unit(off)};
    r.fast = fminf(0, r.far - dot(before, r.way)); if (r.fast < 0) r.ticks = fmaxf(4, fminf(ticks, -5 * r.far / r.fast));      /* it must not swing past */
    return r;
}
static Vec left(const Rests* r, float t) {
    const float T = r->ticks, x = r->far, v = r->fast; if (t >= T || x < 1e-5f) return (Vec){0};
    const float a = fmaxf(0, (-8 * v * T - 20 * x) / (T * T)), T2 = T * T, T3 = T2 * T;
    const float A = -(a * T2 + 6 * v * T + 12 * x) / (2 * T3 * T2), B = (3 * a * T2 + 16 * v * T + 30 * x) / (2 * T2 * T2), C = -(3 * a * T2 + 12 * v * T + 20 * x) / (2 * T3);
    return plus((Vec){0}, r->way, ((((A * t + B) * t + C) * t + a / 2) * t + v) * t + x);
}
static Vec as_turn(Quat q) { if (q.w < 0) q = (Quat){-q.x, -q.y, -q.z, -q.w}; Vec v = {q.x, q.y, q.z}; float s = size(v); return s < 1e-6f ? (Vec){0} : plus((Vec){0}, v, 2 * atan2f(s, q.w) / s); }
static Quat of_turn(Vec v) { float a = size(v); return a < 1e-6f ? (Quat){0, 0, 0, 1} : about(unit(v), a); }
static float p_carry(void) {
    Carry* c = (Carry*)pdata_of_proc(aproc); MkObj* o = MK_HDR_LIVE(c->anim->obj, c->anim->obj_instance);
    if (o == 0) return -1;
    const Quat stands = about((Vec){0, 1, 0}, o->ang.y); const int n = c->bones = o->bone_count < CARRIED ? o->bone_count : CARRIED;
    o->bones[0]->translation.value = (Vec){0}; settle(o);
    Vec hips = joint(o, 0); Quat turn[CARRIED];
    for (int i = 0; i < n; i++) if (o->bones[i]) turn[i] = i ? *bone_turn(o, i) : after(stands, *bone_turn(o, 0));
    if (c->ticks > 0 && c->at < 0) {            /* the first tick of the new one */
        const int two = c->seen > 1;
        c->hip = rests(plus(c->hips[0], hips, -1), plus(c->hips[two], hips, -1), c->ticks);
        for (int i = 0; i < n; i++) if (o->bones[i]) { Quat back = undo(turn[i]); c->turns[i] = rests(as_turn(after(c->turn[0][i], back)), as_turn(after(c->turn[two][i], back)), c->ticks); }
        c->at = 0;
    }
    if (c->at >= 0) {
        c->at += game_speed; hips = plus(hips, left(&c->hip, c->at), 1);
        for (int i = 0; i < n; i++) if (o->bones[i] && !o->bones[i]->flags.cloth_candidate) turn[i] = even(after(of_turn(left(&c->turns[i], c->at)), turn[i]));
        for (int i = 0; i < n; i++) if (o->bones[i]) *bone_turn(o, i) = i ? turn[i] : after(undo(stands), turn[0]);
        o->bones[0]->translation.value = turned(undo(stands), plus(hips, joint(o, 0), -1)); settle(o);
        if (c->at >= c->ticks) c->at = -1, c->ticks = 0;
    }
    c->hips[1] = c->hips[0]; c->hips[0] = hips; memcpy(c->turn[1], c->turn[0], sizeof c->turn[0]); memcpy(c->turn[0], turn, sizeof turn); c->seen++;
    return 1;
}
/* first it has to see two ticks of what he does before */
static void carry_starts(void) { carry = 0; MkProc* p = _create_mkproc_generic_nostack(0x6017, 0xC, p_carry, sizeof *carry, &carry); if (p && carry) { carry->anim = plyr_anim_pdata; carry->seen = 0; carry->at = -1; carry->ticks = 0; carry_life = carry->hdr.instance; } }
/* into a frame of another animation, from where the hips are */
static void goes_into(AnimScript* clip, float frame, float ticks, float heading) {
    Carry* c = MK_HDR_LIVE(carry, carry_life); Vec was = joint(plyr_obj, HIPS), face = {0, heading, 0}, at;
    set_anim_script_frame(plyr_anim_pdata, clip, 3, frame); plyr_anim_pdata->step = 1;
    move_player(plyr_obj, &plyr_obj->pos.value, &face); extern void update_mkobj(void*); update_mkobj(plyr_obj); plyr_obj->bones[0]->translation.value = (Vec){0}; settle(plyr_obj);
    at = plus(plyr_obj->pos.value, plus(was, joint(plyr_obj, HIPS), -1), 1); at.y = plyr_obj->pos.value.y; move_player(plyr_obj, &at, &face);
    if (c) c->ticks = ticks, c->at = -1;
}
