/* Quan Chi's from Mortal Kombat 4: he snatches a leg up, sets his foot against its owner and wrenches until it comes off, strikes its owner down with it
   and does not stop. Both move as they did there (src/leg_beat_moves.h, by tools/leg_beat.py). What that game left out is worked out here, for a victim
   of any size: his hands close on the ankle, the one who stands keeps his foot on the ground, the torn leg is loose at the knee, and a blow is felt. */
#include "leg_beat_moves.h"

enum { SOUND_RIP = 520, SOUND_GRIP };
enum { HIPS = 0, THIGH = 2, SHIN = 5, ANKLE = 8, LEG = 9, FINGERS = 26, BONES = 160 };        /* the right leg is the one */
typedef struct Pose { Vec hips, left, right, shaft; Quat turn[MOVED]; } Pose;

static Vec cross(Vec a, Vec b) { return (Vec){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static Vec plus(Vec a, Vec b, float much) { return (Vec){a.x + b.x * much, a.y + b.y * much, a.z + b.z * much}; }
static Vec mix(Vec a, Vec b, float k) { return plus(a, plus(b, a, -1), k); }
static float size(Vec v) { return sqrtf(dot(v, v)); }
static Vec unit(Vec v) { float l = 1 / sqrtf(dot(v, v) + 1e-9f); return (Vec){v.x * l, v.y * l, v.z * l}; }
static float smooth(float x) { x = fmaxf(0, fminf(1, x)); return x * x * (3 - 2 * x); }

static Quat after(Quat a, Quat b) {         /* first b, then a */
    return (Quat){a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
                  a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
static Quat undo(Quat q) { return (Quat){-q.x, -q.y, -q.z, q.w}; }
static Quat even(Quat q) { float l = 1 / sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w + 1e-12f); return (Quat){q.x * l, q.y * l, q.z * l, q.w * l}; }
static Quat halfway(Quat a, Quat b, float k) {
    float s = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0 ? -k : k, r = 1 - k;
    return even((Quat){a.x * r + b.x * s, a.y * r + b.y * s, a.z * r + b.z * s, a.w * r + b.w * s});
}
static Quat about(Vec axis, float angle) { float s = sinf(angle / 2); return (Quat){axis.x * s, axis.y * s, axis.z * s, cosf(angle / 2)}; }
static Vec turned(Quat q, Vec v) { Vec u = {q.x, q.y, q.z}, t = cross(u, v); t = plus((Vec){0}, t, 2); return plus(plus(v, t, q.w), cross(u, t), 1); }
static Quat arc(Vec from, Vec to) {         /* the shortest turn */
    from = unit(from); to = unit(to); Vec c = cross(from, to); float d = 1 + dot(from, to);
    return d < 1e-4f ? (Quat){0, 1, 0, 0} : even((Quat){c.x, c.y, c.z, d});
}

/* ---- the frames ---- */
static Pose at_frame(const short (*rows)[ROW], int count, float frame, const short* next) {
    int i = (int)frame; if (i >= count) i = count - 1;
    const short *a = rows[i], *b = i + 1 < count ? rows[i + 1] : next ? next : a; float k = frame - i; Pose p; float place[12];
    for (int n = 0; n < 12; n++) place[n] = (a[n] + (b[n] - a[n]) * k) / 4096.0f;
    memcpy(&p.hips, place, sizeof place);
    for (int n = 0; n < MOVED; n++) {
        Quat q[2]; for (int w = 0; w < 2; w++) {
            const short* s = (w ? b : a) + 12 + n * 3; float x = s[0] / 32767.0f, y = s[1] / 32767.0f, z = s[2] / 32767.0f;
            q[w] = (Quat){x, y, z, sqrtf(fmaxf(0, 1 - x * x - y * y - z * z))};
        }
        p.turn[n] = halfway(q[0], q[1], k);
    }
    return p;
}
static Pose both(Pose a, Pose b, float k) {
    Pose p = {mix(a.hips, b.hips, k), mix(a.left, b.left, k), mix(a.right, b.right, k), mix(a.shaft, b.shaft, k)};
    for (int n = 0; n < MOVED; n++) p.turn[n] = halfway(a.turn[n], b.turn[n], k);
    return p;
}

/* ---- one of the two ---- */
typedef struct Body { MkObj* o; Quat was[BONES]; Vec from; float tall; Pose p; } Body;
static struct { Body he, his; Vec origin; float heading, frame, rate, stop, jolt, going; Quat face, fist[22];
                struct { MkObj* o; unsigned int life; int begun; Vec shaft, turn, end, going; float bent; } leg; void (*poses)(float time), (*watches)(void); int over; MkObj* third; } beat;        /* `over`: they stand the other way round, see `there` */

static Quat* bone_turn(MkObj* o, int bone) { return (Quat*)&o->bones[bone]->rotation; }
static int before(int bone) { for (int i = 0; i < MOVED; i++) if (moved[i] == bone) return moved_by[i]; return -1; }
static Quat facing(MkObj* o, int bone) { Quat q = {0, 0, 0, 1}; for (; bone >= 0; bone = before(bone)) q = after(*bone_turn(o, bone), q); return after(beat.face, q); }
static Vec joint(MkObj* o, int bone) { Vec v; get_bone_world_pos(o, bone, &v); return v; }
static Vec placed(Vec v) { v = plus(beat.origin, turned(beat.face, v), 1); return v; }
/* That game never turned these over, so whoever won from the right was suddenly seen on the left. Here everything is worked out as if he stood on the left, and what comes of it is turned over
   at the end of each tick: left and right change places on both bodies, and the camera looks from the other side. What a script asks for by a bone or a place goes through these two */
static Vec there(Vec v) { if (beat.over) { const Vec side = turned(beat.face, (Vec){1, 0, 0}); v = plus(v, side, -2 * dot(plus(v, beat.origin, -1), side)); } return v; }
static int here(int bone) { extern MkFlippedBoneMap flipped_human_bones; return beat.over && bone < flipped_human_bones.count ? flipped_human_bones.bone_indices[bone] : bone; }
static Quat other_side(Quat q) { return (Quat){q.x, -q.y, -q.z, q.w}; }
static void settle(MkObj* o) { update_bone_hierarchy(&o->hdr); }
static void turn_over(MkObj* o) {
    extern void update_mkobj(void*); if (o == 0) return;
    for (int n = 0; n < MOVED + 22; n++) {
        const int a = n < MOVED ? moved[n] : FINGERS + n - MOVED, b = here(a); if (a > b || o->bones[a] == 0 || o->bones[b] == 0) continue;
        const Quat one = *bone_turn(o, a), two = *bone_turn(o, b); *bone_turn(o, a) = other_side(two); *bone_turn(o, b) = other_side(one);
    }
    o->pos.value = there(o->pos.value); update_mkobj(o); settle(o);
}
static void begin(Body* b, MkObj* o) {
    b->o = o; b->from = o->pos.value;
    for (int i = 0; i < (int)o->bone_count && i < BONES; i++) if (o->bones[i]) b->was[i] = *bone_turn(o, i);
    Vec knee = o->bones[4]->translation.value, ankle = o->bones[7]->translation.value; b->tall = (size(knee) + size(ankle)) / 0.97f;
    b->was[0] = after(undo(beat.face), after(about((Vec){0, 1, 0}, o->ang.y), b->was[0])); b->from = there(b->from);
    if (beat.over) for (int i = 0; i < FINGERS + 22; i++) { const int j = here(i); if (i > j || o->bones[i] == 0 || o->bones[j] == 0) continue; const Quat one = b->was[i]; b->was[i] = other_side(b->was[j]); b->was[j] = other_side(one); }
}
/* bends at `mid` and turns at `top` until `end` is at `to` */
static void reach(MkObj* o, int top, int mid, int end, Vec to, Vec hinge) {
    Vec a = joint(o, top), m = joint(o, mid), e = joint(o, end); float one = size(plus(m, a, -1)), two = size(plus(e, m, -1)), far = size(plus(to, a, -1));
    far = fmaxf(fabsf(one - two) + 0.02f, fminf((one + two) * 0.995f, far));
    float straight = acosf(fmaxf(-1, fminf(1, (one * one + two * two - far * far) / (2 * one * two))));
    *bone_turn(o, mid) = about(hinge, 3.14159265f - straight); settle(o);
    e = joint(o, end); int by = before(top);
    Quat world = facing(o, by), much = arc(plus(e, a, -1), plus(to, a, -1));
    *bone_turn(o, top) = even(after(undo(world), after(much, after(world, *bone_turn(o, top))))); settle(o);
}
static void stand(Body* b, float in, float jolt) {
    MkObj* o = b->o; Pose* p = &b->p; extern void update_mkobj(void*);
    o->bones[18]->rotation = o->bones[19]->rotation = (Quat){0, 0, 0, 1};
    for (int n = 0; n < MOVED; n++) *bone_turn(o, moved[n]) = in < 1 ? halfway(b->was[moved[n]], p->turn[n], in) : p->turn[n];
    if (jolt != 0) {
        *bone_turn(o, 3) = after(*bone_turn(o, 3), about((Vec){1, 0, 0}, -jolt)); *bone_turn(o, 13) = after(*bone_turn(o, 13), about((Vec){1, 0, 0}, -jolt * 1.6f));
        *bone_turn(o, 1) = after(*bone_turn(o, 1), about((Vec){1, 0, 0}, jolt * 0.7f)); *bone_turn(o, 4) = after(*bone_turn(o, 4), about((Vec){1, 0, 0}, fabsf(jolt)));
    }
    o->ang = (Vec){0, beat.heading, 0}; o->flags.airborne = 1; o->pos_vel = (Vec){0};
    Vec hips = p->hips; hips.y = hips.y * b->tall; o->pos.value = in < 1 ? mix(b->from, placed(hips), in) : placed(hips);
    update_mkobj(o); settle(o);
    /* the hips are where they were in that game; the foot that carries him matters more */
    float up = smooth((p->hips.y - 0.45f) / 0.35f) * in, all = 0.02f, low = g_game_info.ground_height; Vec off = {0};
    for (int s = 0; s < 2; s++) {
        Vec to = s ? p->right : p->left, is = joint(o, s ? 8 : 7); float w = up * powf(2.7182818f, -fmaxf(0, to.y - 0.09f) / 0.05f);
        to = placed(to); to.y = low + (to.y - low) * b->tall; off = plus(off, plus(to, is, -1), w); all += w;
    }
    o->pos.value = plus(o->pos.value, off, 1 / all);
    static const struct { short bone; float thick; } lies[] = {{0, 0.12f}, {9, 0.13f}, {16, 0.11f}, {4, 0.07f}, {5, 0.07f}, {7, 0.07f}, {8, 0.07f}};
    float under = 0;
    settle(o); update_mkobj(o);
    for (int i = 0; i < 7; i++) { float y = joint(o, lies[i].bone).y - low - lies[i].thick; if (y < under) under = y; }
    if (in >= 1) o->pos.value.y -= under;
    o->pos.value.y += fabsf(jolt) * 0.18f * (1 - up);
}
static Vec palm(MkObj* o, int side) { return plus(joint(o, side > 0 ? 24 : 25), turned(facing(o, side > 0 ? 24 : 25), (Vec){(float)side, -0.35f, 0}), 0.085f); }
static void hand_to(MkObj* o, int side, Vec to, float much) {       /* the palm; the wrist keeps how it was turned */
    int hand = side > 0 ? 24 : 25, twist = side > 0 ? 22 : 23; Quat held = facing(o, hand); Vec is = palm(o, side), wrist = joint(o, hand);
    reach(o, side > 0 ? 15 : 17, side > 0 ? 20 : 21, hand, plus(wrist, plus(to, is, -1), much), (Vec){0, (float)-side, 0});
    *bone_turn(o, hand) = even(after(undo(facing(o, twist)), held)); settle(o);
}

/* ---- the torn leg: the shin is held, the thigh has a weight of its own, and the knee folds one way only ---- */
static void three(Vec* to, Vec along, Vec near) { to[0] = unit(along); to[1] = unit(plus(near, to[0], -dot(near, to[0]))); to[2] = cross(to[0], to[1]); }
static Vec inside(MkObj* o, int bone) { RwMatrix* m = o->bones[bone]->parent_matrix; return (Vec){m->pos_row.value.x, m->pos_row.value.y, m->pos_row.value.z}; }
static void swing(Vec at, Vec shaft, float time) {
    MkObj* o = MK_HDR_LIVE(beat.leg.o, beat.leg.life); extern void update_mkobj(void*);
    if (o == 0) return;
    const float ground = g_game_info.ground_height + 0.09f; Vec left = turned(beat.face, (Vec){1, 0, 0}), mine[3], way[3], d;
    /* it folds away from where the blow goes */
    Vec turn = beat.leg.begun ? cross(beat.leg.shaft, shaft) : left; float speed = size(turn);
    if (!beat.leg.begun) beat.leg.turn = turn; else if (speed > 0.03f * time && dot(turn, left) > 0) beat.leg.turn = unit(plus(beat.leg.turn, unit(turn), 0.3f * time));
    Vec side = unit(plus(beat.leg.turn, shaft, -dot(beat.leg.turn, shaft))), behind = cross(shaft, side);
    beat.leg.shaft = shaft;
    const int hip = here(THIGH), bend = here(SHIN), foot = here(ANKLE);
    Vec k = inside(o, bend), h = inside(o, hip), a = inside(o, foot); float shin = size(plus(k, a, -1)), thigh = size(plus(h, k, -1));
    Vec knee = plus(at, shaft, shin), end = plus(knee, shaft, thigh);
    if (beat.leg.begun && time > 0) {
        end = plus(beat.leg.end, beat.leg.going, 0.97f * time); end.y -= 0.0032f * time;
        d = unit(plus(end, knee, -1)); float was = beat.leg.bent, bent = atan2f(dot(d, behind), dot(d, shaft)); if (bent < -2) bent = 2;
        bent = fmaxf(0.06f, fminf(2, bent)); bent = fmaxf(was - 0.45f * time, fminf(was + 0.45f * time, bent));
        float best = bent; for (int i = 0; i <= 40; i++) {           /* and stays on what it hits */
            float try = bent + (i & 1 ? -1 : 1) * ((i + 1) / 2) * 0.05f; if (try < 0.06f || try > 2) continue;
            end = plus(plus(knee, shaft, thigh * cosf(try)), behind, thigh * sinf(try)); if (end.y > ground + (beat.frame > 175 ? 0.17f : 0)) { best = try; break; }
        }
        beat.leg.bent = best; end = plus(plus(knee, shaft, thigh * cosf(best)), behind, thigh * sinf(best));
        d = plus(end, beat.leg.end, -1); float fast = size(d) / time; beat.leg.going = plus((Vec){0}, d, fminf(1, 0.3f / (fast + 1e-6f)) / time);
    }
    if (time > 0 || !beat.leg.begun) beat.leg.end = end;
    beat.leg.begun = 1;
    for (int i = 0; i < (int)o->bone_count; i++) if (o->bones[i]) *bone_turn(o, i) = (Quat){0, 0, 0, 1};
    *bone_turn(o, bend) = about((Vec){1, 0, 0}, beat.leg.bent); *bone_turn(o, foot) = about((Vec){1, 0, 0}, 0.6f);
    settle(o); k = inside(o, bend); a = inside(o, foot); const Vec from = there(at);
    three(mine, plus(k, a, -1), (Vec){beat.over ? -1 : 1, 0, 0}); three(way, plus(there(plus(at, shaft, 1)), from, -1), plus(there(plus(at, side, 1)), from, -1));
    MKMATRIX* m = o->field_24;
#define OF(part, k) m->part.k = mine[0].PART * way[0].k + mine[1].PART * way[1].k + mine[2].PART * way[2].k
#define PART x
    OF(right, x); OF(right, y); OF(right, z);
#undef PART
#define PART y
    OF(up, x); OF(up, y); OF(up, z);
#undef PART
#define PART z
    OF(at, x); OF(at, y); OF(at, z);
#undef PART
#undef OF
    a = plus((Vec){0}, a, -1); v3_x_mat_add_v3(&o->pos.value, &a, m, &from);
    o->flags.airborne = 1; update_mkobj(o);
}

/* ---- both ---- */
static void pose_both(float time) {
    enum { HIMS = 252, BLOW = 30, BACK = 225 }; const float f = beat.frame, late = 1.4f * smooth((f - 200) / 20); float p = f - HIMS;     /* the leg folds, so it comes down a little after his hands */
    if (p < 0) { beat.he.p = at_frame(him_frames, HIMS, f, blow_frames[0]); beat.his.p = at_frame(his_frames, HIMS, f - late, 0); }
    else {              /* what the victim does as the second blow comes, again and again */
        int first = p < BLOW; p = fmodf(p, BLOW); beat.he.p = at_frame(blow_frames, BLOW, p, blow_frames[0]);
        float g = BACK + p - late; Pose now = at_frame(his_frames, HIMS, fminf(g, HIMS - 1), 0);
        if (first && p < 6) now = both(at_frame(his_frames, HIMS, fminf(HIMS + p - late, HIMS - 1), 0), now, smooth(p / 6));
        else if (p > 22) now = both(now, at_frame(his_frames, HIMS, g - BLOW, 0), smooth((p - 22) / 8));
        beat.his.p = now;
    }
    const float grip = smooth((f - 31) / 9), torn = smooth((f - SEVERED) / 7); MkObj *he = beat.he.o, *his = beat.his.o;
    stand(&beat.he, smooth(f / 7), 0); stand(&beat.his, smooth((f - 20) / 14), beat.jolt);
    Vec middle = mix(palm(he, 1), palm(he, -1), 0.5f), shaft = unit(turned(beat.face, beat.he.p.shaft));
    if (f < SEVERED) {
        if (grip > 0) {     /* the leg goes to his hands, and its owner with it when it is too short */
            Vec to = mix(joint(his, ANKLE), plus(middle, shaft, -0.05f), grip), top = joint(his, THIGH), d = plus(to, top, -1);
            float most = 0.985f * (size(plus(joint(his, SHIN), top, -1)) + size(plus(joint(his, ANKLE), joint(his, SHIN), -1))), over = size(d) - most;
            if (over > 0) { Vec flat = {d.x, 0, d.z}; float across = size(flat), need = sqrtf(fmaxf(0, most * most - d.y * d.y)); his->pos.value = plus(his->pos.value, unit(flat), fmaxf(0, across - need)); }
            update_mkobj(his); reach(his, THIGH, SHIN, ANKLE, to, (Vec){1, 0, 0});
            Vec foot = joint(his, ANKLE); shaft = unit(plus(joint(his, SHIN), foot, -1)); middle = mix(middle, plus(foot, shaft, 0.05f), grip);
        }
    }
    if (f > 225) {          /* the blow goes down onto the back, wherever that is */
        const float hit = f < HIMS ? 241.4f : HIMS + 17.4f + BLOW * floorf((f - HIMS) / BLOW), down = smooth((f - hit + 5) / 5) * (1 - smooth((f - hit - 3) / 7));
        if (down > 0) {
            Vec back = mix(joint(his, CHEST), joint(his, HIPS), 0.3f); back.y += 0.17f; middle.y -= 0.16f * down;
            shaft = unit(mix(shaft, unit(plus(back, plus(middle, shaft, -0.1f), -1)), down));
        }
    }
    float much = f < SEVERED ? grip : 1;
    if (much > 0) { hand_to(he, 1, plus(middle, shaft, f < SEVERED ? -0.03f : -0.09f * torn), much); hand_to(he, -1, plus(middle, shaft, 0.06f + 0.05f * torn), much); }
    for (int i = FINGERS; i < FINGERS + 22; i++) *bone_turn(he, i) = halfway(beat.he.was[i], beat.fist[i - FINGERS], smooth((f - 28) / 9));
    if (f >= SEVERED) swing(plus(middle, shaft, -0.09f * torn - 0.05f), shaft, time);
}
typedef struct Place { float at; Vec eye, look; } Place;
static void glide(const Place* p, int count, float follows);        /* src/carry.h */
/* seen from the side that both turn to, and once he strikes from the other, where he turns then: to that side, up, and from him to the victim. Once the victim is down it goes round there: a cut would swap left and right */
static void watch(void) {
    static const Place round[] = {{SEVERED - 2, {3.05f, 1.2f, 0.2f}, {0, 0.95f, 0.6f}}, {SEVERED + 20, {3.0f, 1.1f, 0.6f}, {0, 0.95f, 0.65f}}, {176, {2.75f, 1.0f, 1.3f}, {0, 0.95f, 0.7f}},
        {200, {2.1f, 1.1f, 2.9f}, {-0.05f, 0.9f, 0.85f}}, {228, {0.2f, 1.15f, 4.1f}, {-0.15f, 0.9f, 0.95f}}, {254, {-1.8f, 1.05f, 3.5f}, {-0.3f, 0.95f, 1.0f}}, {252 + 26, {-2.6f, 1.0f, 2.5f}, {-0.3f, 0.95f, 1.05f}}};
    if (beat.frame >= SEVERED - 2 && beat.frame < 252 + 26) { glide(round, sizeof round / sizeof *round, 0); return; }
    static const struct { float from; Vec eye, look, eye_to, look_to; } shots[] = {
        {0,   {2.85f, 1.35f, 0.25f}, {0, 0.95f, 0.55f},    {2.55f, 1.15f, 0.35f}, {0, 0.95f, 0.55f}},
        {70,  {2.35f, 0.8f, -0.95f}, {0, 1.0f, 0.5f},      {2.05f, 0.9f, -0.95f}, {0, 1.05f, 0.45f}},
        {SEVERED - 2, {3.05f, 1.2f, 0.2f}, {0, 0.95f, 0.6f}, {2.75f, 1.05f, 0.4f}, {0, 0.95f, 0.6f}},
        {172, {-2.8f, 1.15f, 2.1f}, {-0.2f, 1.0f, 0.95f},   {-2.6f, 1.0f, 2.6f}, {-0.3f, 0.95f, 1.05f}},
        {252 + 26, {-1.5f, 0.55f, 3.75f}, {-0.3f, 1.0f, 1.0f}, {-1.75f, 0.6f, 3.5f}, {-0.3f, 0.98f, 1.0f}},
        {252 + 86, {-2.9f, 1.4f, 1.1f}, {-0.3f, 0.98f, 1.1f},  {-2.7f, 1.2f, 1.5f}, {-0.3f, 0.95f, 1.1f}},
        {252 + 176, {-1.5f, 0.55f, 3.75f}, {-0.3f, 1.0f, 1.0f}, {-1.9f, 0.65f, 3.4f}, {-0.3f, 0.98f, 1.0f}}, {252 + 600}};
    extern void set_camera_position(Vec*), look_at_target(Vec*); int n = 0;
    while (n < 6 && beat.frame >= shots[n + 1].from) n++;
    float k = fminf(1, (beat.frame - shots[n].from) / (shots[n + 1].from - shots[n].from));
    Vec eye = mix(shots[n].eye, shots[n].eye_to, k), look = mix(shots[n].look, shots[n].look_to, k); eye.z = -eye.z; look.z = -look.z; eye = there(placed(eye)); look = there(placed(look));
    set_camera_position(&eye); look_at_target(&look);
}
static int posing;           /* he goes on by himself, in a pose of this game */
static void poses(float time) {
    MkObj* who[] = {posing ? 0 : beat.he.o, beat.his.o, beat.third};
    if (beat.over) for (int i = 0; i < 3; i++) turn_over(who[i]);
    beat.poses(time);
    if (beat.over) for (int i = 0; i < 3; i++) turn_over(who[i]);
}
static void until(float frame) {
    while (beat.frame < frame) {
        float time = game_speed; rest(1);
        if (beat.stop > 0) { beat.stop -= time; time *= 0.12f; }        /* a blow is felt for a moment */
        beat.frame = fminf(frame, beat.frame + beat.rate * time);
        beat.going += (-beat.jolt * 0.10f - beat.going * 0.22f) * time; beat.jolt += beat.going * time;
        poses(time); beat.watches();
    }
}
static void struck(int hard) {
    beat.stop = hard ? 3 : 2; beat.going = 0.085f;
    random_hit(hard ? 13 : 4); shake_camera(hard ? 4 : 3, hard ? 0.045f : 0.03f);
    for (int i = 0; i < (hard ? 3 : 1); i++) piece(MEAT_SMALL, his_obj, CHEST, 0.035f);        /* two blows a second: more would hide them */
    start_blood_particles(SPRAY | LARGE, CHEST, his_pdata, his_obj); plyr_bleed_large_ext(his_pdata, CHEST, his_pdata);
}

/* What is ours for as long as one of these goes on: both bodies and the camera */
static void take_over(MkProc* his_proc, MkProc* his_anim_proc, AnimPdata* his_anim, PlyrInfo* him, const short* first, void (*poses)(float), void (*watches)(void)) {
    victim = his_proc; victim_anim_proc = his_anim_proc; victim_anim = his_anim; victim_info = him; reacting = 0;
    memset(streams, 0, sizeof streams); memset(&beat, 0, sizeof beat); beat.poses = poses; beat.watches = watches;
    xfer_player_proc(victim, player_sleep_forever);
    /* he faces his victim, and they stand as far apart as that game had them */
    Vec way; xz_unit_vector(&way, &plyr_obj->pos.value, &his_obj->pos.value);
    beat.heading = gxMathArcTanYX(-way.x, -way.z);          /* the victim is at the back of those axes */ beat.face = about((Vec){0, 1, 0}, beat.heading); beat.rate = 1;         /* a frame a tick, as there */
    const MkObj* c = MK_HDR_LIVE(camera_item.obj, camera_item.instance); beat.over = c && dot(plus(c->pos.value, plyr_obj->pos.value, -1), turned(beat.face, (Vec){1, 0, 0})) < 0; posing = 0;
    beat.origin = plus(plyr_obj->pos.value, turned(beat.face, (Vec){(beat.over ? -first[0] : first[0]) / 4096.0f, 0, first[2] / 4096.0f}), -1); beat.origin.y = g_game_info.ground_height;
    begin(&beat.he, plyr_obj); begin(&beat.his, his_obj);
    /* fingers that go round an ankle or a neck: the even bones are the left hand's; knuckles, then the thumb, then the joints after them */
    for (int i = 0; i < 22; i++) {
        float side = i & 1 ? 1 : -1, bend = i < 8 ? 0.95f : i < 10 ? 0.25f : i < 18 ? 1.25f : 0.35f;
        beat.fist[i] = about((Vec){0, 0, 1}, side * bend); if ((i > 7 && i < 10) || i > 17) beat.fist[i] = after(beat.fist[i], about((Vec){0, 1, 0}, -side * 0.45f));
    }
    plyr_anim_pdata->step = victim_anim->step = 0;
    xfer_proc(plyr_anim_proc, player_sleep_forever); xfer_proc(victim_anim_proc, player_sleep_forever);
    plyr_obj->flags.launched = his_obj->flags.launched = 1;

    extern void xfer_camera(MkProcEntryFn entry, int reset_projection); extern float p_hold_camera_in_place(void);
    xfer_camera(p_hold_camera_in_place, 1);
}

static void leg_beat(MkProc* his_proc, MkProc* his_anim_proc, AnimPdata* his_anim, PlyrInfo* him, AnimScript* limp) {
    enum { HITS = 268, BLOW = 30, BLOWS = 60, ENOUGH = 0 };
    take_over(his_proc, his_anim_proc, his_anim, him, him_frames[0], pose_both, watch); const int hip_bone = here(THIGH), limb = beat.over ? 12 : LEG;
    beat.rate = 0.7f;           /* that game takes a frame a tick here too, but with these bodies the leg comes off too fast to follow; the beating keeps its time */
    until(38); random_hit(15);        /* his clothes rustle */
    random_voice_him(5); shake_camera(1, 0.01f);
    until(77); random_hit(1); random_voice_him(5);        /* his foot, against the body */
    shake_camera(2, 0.015f);
    for (int i = 0; i < 3; i++) { until(86 + i * 10); if (i == 0) snd_req(SOUND_GRIP);        /* once: it lasts until the leg is off */
        start_blood_particles(SPRAY, hip_bone, his_pdata, his_obj); }
    until(SEVERED);

    random_voice_him(14); snd_req(SOUND_RIP); shake_camera(4, 0.04f); beat.stop = 3;
    meat(his_obj, hip_bone); start_blood_particles(24, hip_bone, his_pdata, his_obj);
    const Vec hip = his_obj->bones[hip_bone]->translation.value;
    MkProc* moves = plyr_spawn_his_anim_limb(victim_info, limb, 1, limp, 35, p_animate, 0);
    MkObj* leg = MK_HDR_LIVE(his_pdata->severed_limbs[limb].obj, his_pdata->severed_limbs[limb].instance);
    if (moves) moves->hdr.typed_vtbl->destroy(&moves->hdr);
    limb_sever_show_z_meat_chunks(his_obj, limb, 0);
    stream(0, his_pdata, his_obj, hip_bone, none, (Vec){0, -0.1f, 0});
    if (leg && leg->bones[HIPS] && leg->bones[HIPS] != his_obj->bones[HIPS]) leg->bones[HIPS]->translation.value = plus((Vec){0}, hip, -1);      /* the torn end is drawn towards them */
    if (leg) { beat.leg.o = leg; beat.leg.life = leg->hdr.instance; beat.leg.bent = 0.06f; stream(1, his_pdata, leg, hip_bone, none, (Vec){0, 0.5f, 0}); poses(0); }

    until(SEVERED + 12); beat.rate = 0.85f; until(150); beat.rate = 1;
    until(179.5f); struck(1); random_voice_him(5); for (int i = 0; i < 3; i++) piece(MEAT_SMALL, his_obj, HEAD, 0.04f); plyr_bleed_large_ext(his_pdata, HEAD, his_pdata);
    until(188); random_hit(9); shake_camera(2, 0.02f); pool(joint(his_obj, hip_bone));
    until(241.4f); struck(1); pool(joint(his_obj, CHEST));
    for (int blow = 0; blow < BLOWS; blow++) {
        const int hard = blow % 3 == 2;                 /* he never strikes twice alike: he gathers himself longer for every third */
        beat.rate = 1; until(HITS - 11 + blow * BLOW);
        beat.rate = (hard ? 0.7f : 1) + sfrand(0.1f); until(HITS - 4 + blow * BLOW);
        beat.rate = hard ? 1.15f : 1; until(HITS + 1.4f + blow * BLOW); struck(hard);
        if (blow % 2 == 0) pool(plus(joint(his_obj, CHEST), (Vec){sfrand(0.3f), 0, sfrand(0.3f)}, 1));
        if (blow == ENOUGH) f_fatality_finished = 1;
    }
}
