/* What makes one movement out of two. When a fighter goes from one animation into another, the body keeps the pose and the speed it had, and what is left of them wears off
   within `ticks`: each joint by itself, the hips where they are in the arena. So no pose stops dead and none jumps, whatever the two animations are. */
enum { CARRIED = 160 };
typedef struct Rests { float far, fast, ticks; Vec way; } Rests;             /* how far off it is, along what, and how fast that changes */
typedef struct Carry { MkHdr hdr; AnimPdata* anim; int seen, bones; float at, ticks; Vec hips[2], foot[2]; float holds, eases; Quat sole[2], turn[2][CARRIED]; Rests hip, turns[CARRIED];   void (*adds)(void); } Carry;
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
/* The feet stay where they stand for `holds` ticks and then go over to where the new movement has them within `eases`: the knee bends as much as that takes, in the plane it is bent in. */
static Quat in_world(MkObj* o, int bone) { const Quat was = beat.face; beat.face = about((Vec){0, 1, 0}, o->ang.y); Quat q = facing(o, bone); beat.face = was; return q; }
static void foot_stays(MkObj* o, int side, Vec to, Quat sole, float much) {
    const int hip = 1 + side, knee = 4 + side, ankle = 7 + side; Quat was = in_world(o, ankle), by; Vec a = joint(o, hip), m = joint(o, knee), e = joint(o, ankle);
    to = mix(e, to, much); float one = size(plus(m, a, -1)), two = size(plus(e, m, -1)), far = fmaxf(fabsf(one - two) + 0.02f, fminf((one + two) * 0.997f, size(plus(to, a, -1))));
    Vec up = unit(plus(a, m, -1)), down = unit(plus(e, m, -1)), pin = cross(up, down); if (size(pin) < 1e-3f) return;
    float is = acosf(fmaxf(-1, fminf(1, dot(up, down)))), wants = acosf(fmaxf(-1, fminf(1, (one * one + two * two - far * far) / (2 * one * two))));
    by = in_world(o, hip); *bone_turn(o, knee) = even(after(undo(by), after(about(unit(pin), wants - is), after(by, *bone_turn(o, knee))))); settle(o);
    e = joint(o, ankle); by = in_world(o, 0); *bone_turn(o, hip) = even(after(undo(by), after(arc(plus(e, a, -1), plus(to, a, -1)), after(by, *bone_turn(o, hip))))); settle(o);
    *bone_turn(o, ankle) = even(after(undo(in_world(o, knee)), halfway(was, sole, much))); settle(o);
}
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
        const float much = 1 - smooth((c->at - c->holds) / (c->eases + 0.01f));
        if (c->holds > 0 && much > 0) { for (int i = 0; i < 2; i++) foot_stays(o, i, c->foot[i], c->sole[i], much); for (int i = 1; i < n; i++) if (o->bones[i]) turn[i] = *bone_turn(o, i); }
        if (c->at >= c->ticks && c->at >= c->holds + c->eases) c->at = -1, c->ticks = 0;
    }
    c->hips[1] = c->hips[0]; c->hips[0] = hips; memcpy(c->turn[1], c->turn[0], sizeof c->turn[0]); memcpy(c->turn[0], turn, sizeof turn); c->seen++;
    if (c->adds && c == carry) c->adds();         /* the clip writes its pose anew every tick, so what is posed on top of it goes on here */
    return 1;
}
/* first it has to see two ticks of what he does before */
static void carry_starts(void) { carry = 0; MkProc* p = _create_mkproc_generic_nostack(0x6017, 0xC, p_carry, sizeof *carry, &carry); if (p && carry) { carry->anim = plyr_anim_pdata; carry->seen = 0; carry->at = -1; carry->ticks = 0; carry->adds = 0; carry_life = carry->hdr.instance; } }
/* into a frame of another animation, from where the hips are, or with `holds` from where the foot in front stands */
static void goes_into(AnimScript* clip, float frame, float ticks, float heading, float holds, float eases) {
    extern void update_mkobj(void*); Carry* c = MK_HDR_LIVE(carry, carry_life); Vec face = {0, heading, 0}, at, way = {sinf(heading), 0, cosf(heading)}, feet[2] = {joint(plyr_obj, 7), joint(plyr_obj, 8)};
    const int on = holds > 0 ? 7 + (dot(plus(feet[1], feet[0], -1), way) * dot(plus(joint(his_obj, HIPS), feet[0], -1), way) > 0) : HIPS; Vec was = joint(plyr_obj, on);
    if (c) for (int i = 0; i < 2; i++) c->foot[i] = feet[i], c->sole[i] = in_world(plyr_obj, 7 + i);
    set_anim_script_frame(plyr_anim_pdata, clip, 3, frame); plyr_anim_pdata->step = 1;
    move_player(plyr_obj, &plyr_obj->pos.value, &face); update_mkobj(plyr_obj); plyr_obj->bones[0]->translation.value = (Vec){0}; settle(plyr_obj);
    at = plus(plyr_obj->pos.value, plus(was, joint(plyr_obj, on), -1), 1); at.y = plyr_obj->pos.value.y; move_player(plyr_obj, &at, &face);
    if (c) c->ticks = ticks, c->at = -1, c->holds = holds, c->eases = eases;
}
/* ---- a camera that never cuts: it flows through these places ---- */
static Vec flow(Vec a, Vec b, Vec c, Vec d, float before, float now, float next, float k, int first, int last) {        /* from b to c, without a stop at either */
    Vec in = first ? (Vec){0} : plus((Vec){0}, plus(c, a, -1), now / (before + now)), out = last ? (Vec){0} : plus((Vec){0}, plus(d, b, -1), now / (now + next)); const float k2 = k * k, k3 = k2 * k;
    return plus(plus(plus(plus((Vec){0}, b, 2 * k3 - 3 * k2 + 1), in, k3 - 2 * k2 + k), c, 3 * k2 - 2 * k3), out, k3 - k2);
}
/* as seen from him: to the side that both turn to, up, and from him to the victim */
static void glide(const Place* p, int count, float follows) {          /* `follows`: how much of the look goes to the winner instead */
    int n = 0; while (n < count - 2 && beat.frame >= p[n + 1].at) n++;
    const Place *b = &p[n], *c = b + 1, *a = n ? b - 1 : b, *d = n + 2 < count ? c + 1 : c; const float now = c->at - b->at, k = fmaxf(0, fminf(1, (beat.frame - b->at) / now));
    Vec eye = flow(a->eye, b->eye, c->eye, d->eye, b->at - a->at, now, d->at - c->at, k, n == 0, n + 2 == count), look = flow(a->look, b->look, c->look, d->look, b->at - a->at, now, d->at - c->at, k, n == 0, n + 2 == count);
    extern void set_camera_position(Vec*), look_at_target(Vec*); eye.z = -eye.z; look.z = -look.z; eye = there(placed(eye)); look = there(placed(look)); if (follows > 0) look = mix(look, joint(plyr_obj, 9), follows); set_camera_position(&eye); look_at_target(&look);
}
