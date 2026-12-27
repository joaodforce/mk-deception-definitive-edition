/* What Scorpion's second fatality (src/mask_off.h) shows besides the two fighters: a head by itself, out of a model that has a whole body, and the skeleton that is left of the victim.
   The skeleton is Deadly Alliance's, which Sub-Zero pulls out there: it has a fighter's own bones, so it stands as the victim stood. Then it falls apart, and each of its bones by itself. */
#include "game/plyr.h"
#include "game/game_info.h"
#include "runtime/plyr_pdata.h"
#include "runtime/plyr_info.h"
#include "runtime/mk_fileinfo.h"
#include "runtime/mk_obj.h"
#include "runtime/mk_obj_bone.h"
#include "runtime/mk_proc.h"
#include "runtime/mk_pdata.h"
#include "runtime/section.h"
#include "runtime/asset.h"
#include "math/mk_math.h"
#include "math/gxMat.h"
#include "rw/rphanim.h"
#include "rw/rpskin.h"
#include "rw/rwengine.h"
#include "assets.h"
#include "deadly.h"
#include "boneman.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern float game_speed, sfrand(float);
extern void insert_fgnd_mkobj(MkObj*); extern void outfit_worn_by(MkObj*, MkObj*); extern void hide_material(RpMaterial* material), show_material(RpMaterial* material), arena_pose(MkObj* object, const RwMatrix* bones);
static RpAtomic* first_atomic(RpAtomic* a, void* to) { RpAtomic** t = to; if (*t == 0) *t = a; return a; }
static RwFrame* find_skeleton(RwFrame* frame, void* found) {
    RpHAnimHierarchy** out = found; if (*out == 0) *out = RpHAnimFrameGetHierarchy(frame);
    if (*out == 0) RwFrameForAllChildren(frame, find_skeleton, found);
    return *out ? 0 : frame;
}
static RpGeometry* shape_of(MkObj* o) { RpAtomic* a = 0; RpClumpForAllAtomics(o->clumps[0], first_atomic, &a); return a ? a->geometry : 0; }
static RpHAnimHierarchy* bones_of(MkObj* o) { RpHAnimHierarchy* h = 0; find_skeleton(o->clumps[0]->object.parent, &h); return h; }
static int node(const RpHAnimHierarchy* h, int bone) { for (int i = 0; h && i < h->numNodes; i++) if ((h->pNodeInfo[i].nodeID & 0xFFFF) == 0x1000 + bone) return i; return -1; }

/* ---- a head ---- */

static int of_head(const RpMaterial* m) { return (MK_MATERIAL_PLUGIN(m)->flags & 0xBFF) / 10 == 1; }
/* shows only the head of `o`, or all but the head, or all */
void head_only(MkObj* o, int what) {
    RpGeometry* g = shape_of(o);
    for (int i = 0; g && i < g->matList.numMaterials; i++) {
        RpMaterial* m = g->matList.materials[i]; const int head = of_head(m);
        if (getenv("MKD_VERBOSE") && head) printf("head: %d %s\n", i, m->texture ? m->texture->name : "-");
        if (what == ALL_BUT_HEAD) { if (head) hide_material(m); } else if (what == ALL_OF_HIM) { if (head) show_material(m); } else if (!head) hide_material(m);
    }
}

/* ---- the skeleton ---- */

enum { PELVIS, CHEST_, SKULL_, THIGH_L, THIGH_R, SHIN_L, SHIN_R, FOOT_L, FOOT_R, UPPER_L, UPPER_R, FORE_L, FORE_R, PALM_L, PALM_R, PARTS };
static const struct { short joint, end; float thick, waits; } parts[PARTS] = {       /* from where to where it goes, and how long it still holds when all gives way */
    {0, 3, 0.07f, 3}, {6, 9, 0.12f, 5}, {16, 16, 0.10f, 9}, {1, 4, 0.045f, 1}, {2, 5, 0.045f, 2}, {4, 7, 0.04f, 0}, {5, 8, 0.04f, 1}, {7, 10, 0.035f, 0}, {8, 11, 0.035f, 0},
    {15, 20, 0.04f, 4}, {17, 21, 0.04f, 6}, {20, 24, 0.035f, 2}, {21, 25, 0.035f, 4}, {24, 24, 0.03f, 0}, {25, 25, 0.03f, 2}};
static int part_of(int bone) {
    switch (bone) {
    case 0: case 3: return PELVIS; case 6: case 9: case 12: case 14: return CHEST_; case 13: case 16: return SKULL_;
    case 1: return THIGH_L; case 2: return THIGH_R; case 4: return SHIN_L; case 5: return SHIN_R; case 7: case 10: return FOOT_L; case 8: case 11: return FOOT_R;
    case 15: case 18: return UPPER_L; case 17: case 19: return UPPER_R; case 20: case 22: return FORE_L; case 21: case 23: return FORE_R; default: return bone & 1 ? PALM_R : PALM_L;
    }
}
/* Where two parts meet, the skin of one goes over to the other. Each triangle is given to one of them, or it would stretch when they part. */
static void part_them(NativeMesh* m, const RpHAnimHierarchy* h) {
    NativeVertex* all = malloc(m->index_count * sizeof *all); if (all == 0 || m->gpu) { free(all); return; }
    for (unsigned int i = 0; i + 2 < m->index_count; i += 3) {
        int has[3]; NativeVertex* v = &all[i];
        for (int k = 0; k < 3; k++) { v[k] = m->vertices[m->indices[i + k]]; const float* w = v[k].weight; has[k] = part_of(h->pNodeInfo[v[k].bone[w[1] > w[0] && w[1] >= w[2] ? 1 : w[2] > w[0] ? 2 : 0]].nodeID & 0xFFF); }
        const int mine = has[1] == has[2] ? has[1] : has[0];
        for (int k = 0; k < 3; k++) {
            float sum = 0; for (int b = 0; b < 3; b++) { if (v[k].weight[b] > 0 && part_of(h->pNodeInfo[v[k].bone[b]].nodeID & 0xFFF) != mine) v[k].weight[b] = 0; sum += v[k].weight[b]; }
            if (sum > 1e-3f) for (int b = 0; b < 3; b++) v[k].weight[b] /= sum;
            else { for (int j = 0; j < 3; j++) if (has[j] == mine) { const NativeVertex* from = &m->vertices[m->indices[i + j]]; int most = from->weight[1] > from->weight[0] ? 1 : from->weight[2] > from->weight[0] ? 2 : 0; v[k].bone[0] = from->bone[most]; } v[k].weight[0] = 1; v[k].weight[1] = v[k].weight[2] = 0; }
        }
    }
    free(m->vertices); m->vertices = all; m->vertex_count = m->index_count; for (unsigned int i = 0; i < m->index_count; i++) m->indices[i] = i;
}

/* ---- the hood that he takes off: his own model once more, of which only the head is seen, as stiff as it was when he took hold of it ---- */

enum { NODES = 256 };
static struct { MkObj *o, *body, *neck; unsigned int life, body_life, neck_life; int nodes, hand, state; Vec at, going; Quat turn; float floor; RwMatrix was[NODES], undo, bones[NODES]; } hood;
enum { IN_HAND, IN_AIR, ON_FLOOR };
static void placed_in(MkObj* body, int i, RwMatrix* to) { RwMatrix all = *(const RwMatrix*)body->field_24; all.pos = (RwV3d){body->pos.value.x, body->pos.value.y, body->pos.value.z}; RwMatrixMultiply(to, &bones_of(body)->pMatrixArray[i], &all); }
/* The part of the model that is the head goes on down into the neck. What moves more with the neck than with the head stays on him, or the skull would float: so there are two copies, one of either part.
   In the classic outfit the whole neck is moved like a head, but has its picture from the body. */
static int of_neck(const RpGeometry* g, unsigned int index) {
    const NativeMesh* m = native_mesh((RpGeometry*)g);
    for (int i = 0; i < m->sub_count; i++) if (index >= m->subs[i].first_index && index < m->subs[i].first_index + m->subs[i].index_count) { const RpMaterial* is = g->matList.materials[m->subs[i].material]; return of_head(is) && is->texture && !strcmp(is->texture->name, "torso"); }
    return 0;
}
static void cut_neck(MkObj* o, int keeps_head) {
    NativeMesh* m = native_mesh(shape_of(o)); const RpHAnimHierarchy* h = bones_of(o); if (m == 0 || h == 0 || m->gpu) return;
    for (unsigned int i = 0; i + 2 < m->index_count; i += 3) {
        float head = 0;
        for (int k = 0; k < 3; k++) { const NativeVertex* v = &m->vertices[m->indices[i + k]]; for (int b = 0; b < 3; b++) { const int id = v->weight[b] > 0 ? h->pNodeInfo[v->bone[b]].nodeID & 0x7FFF : 0x1000; if (id == 0x1010 || id < 0x1000) head += v->weight[b]; } }
        if ((head > 1.5f && !of_neck(shape_of(o), i)) != keeps_head) m->indices[i + 1] = m->indices[i + 2] = m->indices[i];
    }
}
MkObj* hood_loads(MkObj* body, int slot) {
    extern void outfit_worn_by(MkObj*, MkObj*); MkObj* n;
    MkObj* o = load_named_model_from_slot(slot, "COSTUME", 0x500D, 0); memset(&hood, 0, sizeof hood);
    if (o == 0 || shape_of(o) == 0) return 0;
    head_only(o, ONLY_HEAD); for (int i = 0; i < shape_of(o)->matList.numMaterials; i++) { RpMaterial* m = shape_of(o)->matList.materials[i]; if (m->texture && strstr(m->texture->name, "_face")) hide_material(m); }        /* empty: he is not in it */
    o->flags.hidden = 1; o->light_flags = body->light_flags; insert_fgnd_mkobj(o); mk_insert(&o->hdr, &body->child_list); hood.o = o; hood.life = o->hdr.instance; hood.body = body; hood.body_life = body->hdr.instance;
    cut_neck(o, 1);
    if ((n = load_named_model_from_slot(slot, "COSTUME", 0x500D, 0)) != 0 && shape_of(n)) {
        cut_neck(n, 0); head_only(n, ONLY_HEAD); n->flags.hidden = 1; n->light_flags = body->light_flags; insert_fgnd_mkobj(n); mk_insert(&n->hdr, &body->child_list); outfit_worn_by(n, body); hood.neck = n; hood.neck_life = n->hdr.instance;
    }
    return o;
}
void hood_off(int hand) {
    MkObj *o = MK_HDR_LIVE(hood.o, hood.life), *body = MK_HDR_LIVE(hood.body, hood.body_life); const RpHAnimHierarchy* h = body ? bones_of(body) : 0; const int at = node(h, hand); RwMatrix is; if (o == 0 || at < 0) return;
    hood.nodes = h->numNodes < NODES ? h->numNodes : NODES; hood.hand = at; for (int i = 0; i < hood.nodes; i++) placed_in(body, i, &hood.was[i]);
    placed_in(body, at, &is); RwMatrixInvert(&hood.undo, &is); memcpy(hood.bones, hood.was, sizeof hood.was); hood.state = IN_HAND;
    head_only(body, ALL_BUT_HEAD); if (MK_HDR_LIVE(hood.neck, hood.neck_life)) hood.neck->flags.hidden = 0; o->pos.value = (Vec){0, 0, 0}; o->ang = (Vec){0, 0, 0}; o->flags.airborne = 1; o->flags.hidden = 0; o->flags.transform_dirty = 1; update_mkobj(o); arena_pose(o, hood.bones);
}
void hood_thrown(Vec way) {
    const RpHAnimHierarchy* h = MK_HDR_LIVE(hood.body, hood.body_life) ? bones_of(hood.body) : 0; if (h == 0 || hood.state != IN_HAND) return;
    hood.at = *(Vec*)&hood.bones[node(h, 16)].pos; hood.at.y += 0.05f; memcpy(hood.was, hood.bones, sizeof hood.was); hood.undo.pos = (RwV3d){hood.at.x, hood.at.y, hood.at.z}; hood.going = way; hood.turn = (Quat){0, 0, 0, 1}; hood.state = IN_AIR; hood.floor = g_game_info.ground_height + 0.11f;
}

typedef struct Part { Vec at, going, was, end; Quat turn; Vec spin; float ticks; int lies, knocks; } Part;
static struct { MkObj* o; unsigned int life; int nodes, falls; Part part[PARTS]; RwMatrix from[NODES], bones[NODES]; } man;
static Vec add(Vec a, Vec b, float k) { return (Vec){a.x + b.x * k, a.y + b.y * k, a.z + b.z * k}; }
static Vec crossed(Vec a, Vec b) { return (Vec){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static Vec by_turn(Quat q, Vec v) { Vec u = {q.x, q.y, q.z}, t = crossed(u, v); t = (Vec){2 * t.x, 2 * t.y, 2 * t.z}; return add(add(v, t, q.w), crossed(u, t), 1); }
static Quat then(Quat a, Quat b) { Quat q = {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
    float l = 1 / sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w + 1e-12f); return (Quat){q.x * l, q.y * l, q.z * l, q.w * l}; }
static Vec column(const RwV3d v) { return (Vec){v.x, v.y, v.z}; }
static RwV3d back(Vec v) { return (RwV3d){v.x, v.y, v.z}; }

/* true in the tick in which it lands */
int hood_goes_on(void) {
    MkObj *o = MK_HDR_LIVE(hood.o, hood.life), *body = MK_HDR_LIVE(hood.body, hood.body_life); int lands = 0; if (o == 0 || body == 0 || o->flags.hidden || hood.state == ON_FLOOR) return 0;
    if (hood.state == IN_HAND) { RwMatrix is, by; placed_in(body, hood.hand, &is); RwMatrixMultiply(&by, &hood.undo, &is); for (int i = 0; i < hood.nodes; i++) RwMatrixMultiply(&hood.bones[i], &hood.was[i], &by); return 0; }
    hood.going.y -= 0.0026f * game_speed; hood.at = add(hood.at, hood.going, game_speed);
    if (hood.at.y < hood.floor) { hood.at.y = hood.floor; lands = hood.going.y < -0.03f; if (lands) { hood.going.y *= -0.22f; hood.going.x *= 0.4f; hood.going.z *= 0.4f; } else hood.state = ON_FLOOR; }
    const float a = 0.6f * sqrtf(hood.going.x * hood.going.x + hood.going.z * hood.going.z) + 0.02f, l = sqrtf(hood.going.x * hood.going.x + hood.going.z * hood.going.z) + 1e-6f; const float s = sinf(a * game_speed);
    hood.turn = then((Quat){hood.going.z / l * s, 0, -hood.going.x / l * s, cosf(a * game_speed)}, hood.turn);
    for (int i = 0; i < hood.nodes; i++) { const RwMatrix* f = &hood.was[i]; RwMatrix* m = &hood.bones[i]; m->right = back(by_turn(hood.turn, column(f->right))); m->up = back(by_turn(hood.turn, column(f->up))); m->at = back(by_turn(hood.turn, column(f->at)));
        m->pos = back(add(hood.at, by_turn(hood.turn, add(column(f->pos), column(hood.undo.pos), -1)), 1)); }
    return lands;
}
/* before the next fight, or the next look at this one */
void hood_on_again(MkObj* body) { extern void arena_burns(MkObj*, float, const Vec*); if (body) arena_burns(body, 0, 0); if (hood.body == body && body && hood.body_life == body->hdr.instance && hood.nodes) { head_only(body, ALL_OF_HIM); hood.nodes = 0; } }

MkObj* boneman_loads(int slot) {
    static const int bones[] = {0x1000, 0x1001, 0x1002, 0x1003, 0x1004, 0x1005, 0x1006, 0x1007, 0x1008, 0x1009, 0x100A, 0x100B, 0x100C, 0x100D, 0x100E, 0x100F, 0x1010, 0x1011, 0x1012, 0x1013, 0x1014, 0x1015, 0x1016,
        0x1017, 0x1018, 0x1019, 0x101A, 0x101B, 0x101C, 0x101D, 0x101E, 0x101F, 0x1020, 0x1021, 0x1022, 0x1023, 0x1024, 0x1025, 0x1026, 0x1027, 0x1028, 0x1029, 0x102A, 0x102B, 0x102C, 0x102D, 0x1036, 0x1037, 0};
    MkObj* o = load_named_model_from_slot(slot, "DA_SPINE", 0x6005, 0); RpGeometry* g; RpHAnimHierarchy* h;
    memset(&man, 0, sizeof man); if (o == 0 || !build_bones_tbl(o, bones) || (g = shape_of(o)) == 0 || (h = bones_of(o)) == 0) return 0;
    o->flags.airborne = 1;       /* or its place would not count */
    part_them(native_mesh(g), h); man.o = o; man.life = o->hdr.instance; man.nodes = h->numNodes < NODES ? h->numNodes : NODES;
    return o;
}
/* From now on it falls. The matrices of its bones are in the object's own space, and that is the arena's when the object stands at its middle and is not turned. */
void boneman_falls(Vec push) {
    MkObj* o = MK_HDR_LIVE(man.o, man.life); RpHAnimHierarchy* h = o ? bones_of(o) : 0; if (h == 0) return;
    update_mkobj(o); RwMatrix all = *(const RwMatrix*)o->field_24; all.pos = (RwV3d){o->pos.value.x, o->pos.value.y, o->pos.value.z};
    for (int i = 0; i < man.nodes; i++) RwMatrixMultiply(&man.from[i], &h->pMatrixArray[i], &all);
    memcpy(man.bones, man.from, sizeof man.from);
    for (int i = 0; i < PARTS; i++) {
        Part* p = &man.part[i]; const Vec a = column(man.from[node(h, parts[i].joint)].pos), b = column(man.from[node(h, parts[i].end)].pos);
        memset(p, 0, sizeof *p); p->was = p->at = add((Vec){a.x / 2, a.y / 2, a.z / 2}, b, 0.5f); p->end = add(b, p->at, -1); p->turn = (Quat){0, 0, 0, 1}; p->ticks = -parts[i].waits;
        if (i == SKULL_) p->was.y = p->at.y += 0.06f; else if (i == CHEST_) p->was.y = p->at.y += 0.02f;
        const float light = i == SKULL_ || i == CHEST_ || i == PELVIS ? 0.4f : 1;
        p->going = (Vec){push.x + sfrand(0.012f) * light, 0, push.z + sfrand(0.012f) * light}; p->spin = (Vec){sfrand(0.06f) * light, sfrand(0.04f) * light, sfrand(0.06f) * light};
    }
    o->pos.value = (Vec){0, 0, 0}; o->ang = (Vec){0, 0, 0}; o->flags.airborne = 1; o->flags.transform_dirty = 1; update_mkobj(o); arena_pose(o, man.bones); man.falls = 1;
}
static float down(const Part* p, float floor) { const Vec e = by_turn(p->turn, p->end); return p->at.y - fabsf(e.y) - floor; }
/* one tick; how hard the bones knock on the floor, and where the skull is */
float boneman_goes_on(Vec* skull) {
    MkObj* o = MK_HDR_LIVE(man.o, man.life); RpHAnimHierarchy* h = o ? bones_of(o) : 0; float knock = 0;
    if (h == 0 || !man.falls) return 0;
    for (int i = 0; i < PARTS; i++) {
        Part* p = &man.part[i]; const float floor = g_game_info.ground_height + parts[i].thick, t = game_speed;
        if ((p->ticks += t) < 0 || p->lies) continue;
        p->going.y -= 0.0030f * t; p->at = add(p->at, p->going, t);
        const float angle = sqrtf(p->spin.x * p->spin.x + p->spin.y * p->spin.y + p->spin.z * p->spin.z) * t;
        if (angle > 1e-5f) { const float s = sinf(angle / 2) * t / angle; p->turn = then((Quat){p->spin.x * s, p->spin.y * s, p->spin.z * s, cosf(angle / 2)}, p->turn); }
        /* it touches with an end: that end is thrown back, which turns the whole */
        for (int side = -1; side <= 1; side += 2) {
            const Vec e = by_turn(p->turn, p->end); const Vec arm = {e.x * side, e.y * side - parts[i].thick, e.z * side}; const float under = floor - (p->at.y + e.y * side);
            if (under <= 0) continue;
            p->at.y += under * 0.6f; Vec v = add(p->going, crossed(p->spin, arm), 1);
            if (v.y < 0) {
                const float size2 = p->end.x * p->end.x + p->end.y * p->end.y + p->end.z * p->end.z, I = 0.33f * size2 + 0.6f * parts[i].thick * parts[i].thick, hard = -v.y;
                const Vec r = crossed(arm, (Vec){0, 1, 0}); const float gives = 1 / (1 + (r.x * r.x + r.y * r.y + r.z * r.z) / I), keeps = hard > 0.02f ? 0.34f : 0; const float J = (1 + keeps) * hard * gives;
                Vec blow = {0, J, 0}; const float along = sqrtf(v.x * v.x + v.z * v.z), most = fminf(0.45f * J, along * 0.3f); if (along > 1e-5f) { blow.x = -v.x / along * most; blow.z = -v.z / along * most; }
                p->going = add(p->going, blow, 1); const Vec twist = crossed(arm, blow); p->spin = add(p->spin, twist, 1 / I);
                const float fast = sqrtf(p->spin.x * p->spin.x + p->spin.y * p->spin.y + p->spin.z * p->spin.z); if (fast > 0.35f) p->spin = (Vec){p->spin.x * 0.35f / fast, p->spin.y * 0.35f / fast, p->spin.z * 0.35f / fast};
                if (hard > 0.022f && hard > knock) knock = hard;
            }
        }
        if (down(p, floor) < 0.01f) {
            const float slower = powf(i == SKULL_ ? 0.965f : 0.90f, t); p->spin = (Vec){p->spin.x * slower, p->spin.y * slower, p->spin.z * slower}; p->going.x *= slower; p->going.z *= slower;
            const Vec e = by_turn(p->turn, p->end); if (fabsf(p->going.y) < 0.006f && fabsf(e.y) < 0.02f && fabsf(p->spin.x) + fabsf(p->spin.y) + fabsf(p->spin.z) < 0.012f && fabsf(p->going.x) + fabsf(p->going.z) < 0.002f) p->lies = 1;
        }
    }
    for (int i = 0; i < man.nodes; i++) {
        const Part* p = &man.part[part_of(h->pNodeInfo[i].nodeID & 0xFFF)]; const RwMatrix* f = &man.from[i]; RwMatrix* m = &man.bones[i];
        m->right = back(by_turn(p->turn, column(f->right))); m->up = back(by_turn(p->turn, column(f->up))); m->at = back(by_turn(p->turn, column(f->at))); m->pos = back(add(p->at, by_turn(p->turn, add(column(f->pos), p->was, -1)), 1));
    }
    if (skull) *skull = man.part[SKULL_].at;
    return knock;
}

/* ---- Bo' Rai Cho's barrel (Deadly Alliance's costumes): the fire he spits begins with a drink, for which Deception's takes a gourd from his back. This one takes the barrel that he has there.
   It is of one piece with him: so what has its picture is hidden on him, and there are two copies of that, the strap on his back and the barrel in his hand, where the gourd would be. ---- */

static struct { MkObj *o, *strap, *body, *jug; unsigned int life, body_life, jug_life; int nodes, material; RwMatrix was[NODES], undo, bones[NODES]; Vec middle, mouth; int stopper; } barrel;
static const float PALM_AWAY = 0.125f;
extern void get_bone_world_pos(MkObj*, int, Vec*);
static int on_back(const NativeVertex* v) { return v->pos[2] < -0.12f && v->pos[1] > 0 && v->pos[1] < 0.44f; }
static int barrel_at(const NativeMesh* m, unsigned int i) { return on_back(&m->vertices[m->indices[i]]) && on_back(&m->vertices[m->indices[i + 1]]) && on_back(&m->vertices[m->indices[i + 2]]); }
static int barrel_material(MkObj* o) {
    const NativeMesh* m = native_mesh(shape_of(o)); int best = -1, most = 200;
    for (int k = 0; m && k < m->sub_count; k++) { int n = 0; for (unsigned int i = m->subs[k].first_index; i + 2 < m->subs[k].first_index + m->subs[k].index_count; i += 3) n += barrel_at(m, i); if (n > most) { most = n; best = m->subs[k].material; } }
    return best;
}
/* its stopper has a picture of its own: that one just goes, or he would drink through it */
static int stopper_material(MkObj* o) {
    const NativeMesh* m = native_mesh(shape_of(o));
    for (int k = 0; m && k < m->sub_count; k++) { int all = m->subs[k].index_count > 0; for (unsigned int i = m->subs[k].first_index; all && i < m->subs[k].first_index + m->subs[k].index_count; i++) { const NativeVertex* v = &m->vertices[m->indices[i]]; all = on_back(v) && v->pos[0] < -0.22f; } if (all) return m->subs[k].material; }
    return -1;
}
static MkObj* only_this(MkObj* body, int slot, int material, int is_barrel) {
    MkObj* o = load_named_model_from_slot(slot, "COSTUME", 0x500D, 0); NativeMesh* m = o && shape_of(o) ? native_mesh(shape_of(o)) : 0; if (m == 0 || m->gpu) return 0;
    for (int i = 0; i < shape_of(o)->matList.numMaterials; i++) if (i != material) hide_material(shape_of(o)->matList.materials[i]);
    for (int k = 0; k < m->sub_count; k++) if (m->subs[k].material == material) for (unsigned int i = m->subs[k].first_index; i + 2 < m->subs[k].first_index + m->subs[k].index_count; i += 3) if (barrel_at(m, i) != is_barrel) m->indices[i + 1] = m->indices[i + 2] = m->indices[i];
    { RpMaterial *is = shape_of(o)->matList.materials[material], *was = shape_of(body)->matList.materials[material]; material_set_zbias(is, MK_MATERIAL_PLUGIN(was)->z_bias); MK_MATERIAL_PLUGIN(is)->flags = MK_MATERIAL_PLUGIN(was)->flags; }       /* the strap lies on the shirt */
    o->light_flags = body->light_flags; insert_fgnd_mkobj(o); mk_insert(&o->hdr, &body->child_list); return o;
}
static RpAtomic* unseen(RpAtomic* a, void* no) { NativeMesh* m = native_mesh(a->geometry); (void)no; for (unsigned int i = 0; m && !m->gpu && i < m->index_count; i++) m->indices[i] = m->indices[0]; return a; }
static Vec through(const RwMatrix* m, Vec v) { return add(add(add(column(m->pos), column(m->right), v.x), column(m->up), v.y), column(m->at), v.z); }
/* the middle of a vessel and the way its neck points, which is the end where it is thin, as it stands now */
static void vessel(MkObj* o, int only, Vec* middle, Vec* mouth) {
    const NativeMesh* m = native_mesh(shape_of(o)); const RpHAnimHierarchy* h = bones_of(o); const RpSkin* skin = RpSkinGeometryGetSkin(shape_of(o)); static Vec p[4000]; int n = 0; RwMatrix all[NODES];
    for (int i = 0; h && i < h->numNodes && i < NODES; i++) { RwMatrix at; placed_in(o, i, &at); if (skin) RwMatrixMultiply(&all[i], &skin->skinToBoneMatrices[i], &at); else all[i] = at; }
    for (int k = 0; k < m->sub_count; k++) if (only < 0 || m->subs[k].material == only) for (unsigned int i = m->subs[k].first_index; i + 2 < m->subs[k].first_index + m->subs[k].index_count; i += 3) if (only < 0 || barrel_at(m, i))
        for (int q = 0; q < 3 && n < 4000; q++) { const NativeVertex* v = &m->vertices[m->indices[i + q]]; const Vec at = {v->pos[0], v->pos[1], v->pos[2]}; Vec sum = {0, 0, 0}; for (int b = 0; b < 3; b++) if (v->weight[b] > 0) sum = add(sum, through(&all[v->bone[b]], at), v->weight[b]); p[n++] = sum; }
    Vec c = {0, 0, 0}, a = {0.3f, 0.5f, 0.2f}; for (int i = 0; i < n; i++) c = add(c, p[i], 1.0f / n);
    for (int turn = 0; turn < 30; turn++) { Vec next = {0, 0, 0}; for (int i = 0; i < n; i++) { const Vec d = add(p[i], c, -1); next = add(next, d, d.x * a.x + d.y * a.y + d.z * a.z); } const float l = sqrtf(next.x * next.x + next.y * next.y + next.z * next.z) + 1e-9f; a = (Vec){next.x / l, next.y / l, next.z / l}; }
    float low = 0, high = 0; for (int i = 0; i < n; i++) { const Vec d = add(p[i], c, -1); const float t = d.x * a.x + d.y * a.y + d.z * a.z; if (t < low) low = t; if (t > high) high = t; }
    float wide[2] = {0, 0}; for (int i = 0; i < n; i++) { const Vec d = add(p[i], c, -1); const float t = d.x * a.x + d.y * a.y + d.z * a.z, r = sqrtf(fmaxf(0, d.x * d.x + d.y * d.y + d.z * d.z - t * t)); if (t < low * 0.6f && r > wide[0]) wide[0] = r; if (t > high * 0.6f && r > wide[1]) wide[1] = r; }
    if (getenv("MKD_VERBOSE")) printf("vessel: %d corners, from %.2f to %.2f, %.2f and %.2f wide\n", n, low, high, wide[0], wide[1]);
    const float way = wide[0] < wide[1] ? -1 : 1; *mouth = (Vec){a.x * way, a.y * way, a.z * way}; *middle = add(c, a, (low + high) / 2);
}
static void frame(Vec middle, Vec up, Vec side, RwMatrix* m) {
    Vec r = crossed(up, side); const float l = 1 / sqrtf(r.x * r.x + r.y * r.y + r.z * r.z + 1e-12f); r = (Vec){r.x * l, r.y * l, r.z * l}; memset(m, 0, sizeof *m); { static const RwMatrix one = {.right = {1, 0, 0}, .up = {0, 1, 0}, .at = {0, 0, 1}}; *m = one; } m->right = back(r); m->up = back(up); m->at = back(crossed(r, up)); m->pos = back(middle);
}
void barrel_taken(MkObj* body, int slot, MkObj* jug) {
    const RpHAnimHierarchy *h = bones_of(body), *j = jug ? bones_of(jug) : 0; const int which = barrel_material(body); Vec middle, mouth; RwMatrix now, undo;
    memset(&barrel, 0, sizeof barrel); if (which < 0 || h == 0 || j == 0) return;
    if ((barrel.o = only_this(body, slot, which, 1)) == 0) return;
    if ((barrel.strap = only_this(body, slot, which, 0)) != 0) outfit_worn_by(barrel.strap, body);
    barrel.life = barrel.o->hdr.instance; barrel.body = body; barrel.body_life = body->hdr.instance; barrel.jug = jug; barrel.jug_life = jug->hdr.instance; barrel.material = which + 1; barrel.nodes = h->numNodes < NODES ? h->numNodes : NODES;
    hide_material(shape_of(body)->matList.materials[which]); if ((barrel.stopper = stopper_material(body) + 1) != 0) hide_material(shape_of(body)->matList.materials[barrel.stopper - 1]);
   
    for (int i = 0; i < barrel.nodes; i++) placed_in(body, i, &barrel.was[i]);
    vessel(body, which, &middle, &mouth); frame(middle, mouth, (Vec){0.12f, 0.1f, 1}, &now); RwMatrixInvert(&barrel.undo, &now);
    vessel(jug, -1, &middle, &mouth); placed_in(jug, 0, &now); RwMatrixInvert(&undo, &now); barrel.middle = through(&undo, middle); undo.pos = (RwV3d){0, 0, 0}; barrel.mouth = through(&undo, mouth); for (int i = 0; i < jug->clump_count; i++) RpClumpForAllAtomics(jug->clumps[i], unseen, 0);
    barrel.o->pos.value = (Vec){0, 0, 0}; barrel.o->ang = (Vec){0, 0, 0}; barrel.o->flags.airborne = 1; barrel.o->flags.transform_dirty = 1; update_mkobj(barrel.o); barrel_goes_on();
}
int barrel_goes_on(void) {
    MkObj *o = MK_HDR_LIVE(barrel.o, barrel.life), *jug = MK_HDR_LIVE(barrel.jug, barrel.jug_life); RwMatrix now, to, by; if (o == 0 || jug == 0 || barrel.nodes == 0) return 0;
    placed_in(jug, 0, &now); Vec middle = through(&now, barrel.middle), palm; const Vec side = column(now.at); now.pos = (RwV3d){0, 0, 0}; const Vec mouth = through(&now, barrel.mouth);
    /* the gourd is wider: this one goes nearer to the palm, to where it touches it */
Vec d = {0, 0, 0}; float far = 9; for (int hand = 24; hand < 26; hand++) { get_bone_world_pos(barrel.body, hand, &palm); Vec to_it = add(palm, middle, -1); to_it = add(to_it, mouth, -(to_it.x * mouth.x + to_it.y * mouth.y + to_it.z * mouth.z)); const float l = sqrtf(to_it.x * to_it.x + to_it.y * to_it.y + to_it.z * to_it.z); if (l < far) { far = l; d = to_it; } }
    if (far > PALM_AWAY) middle = add(middle, d, fminf(far - PALM_AWAY, 0.12f) / far);
    frame(middle, mouth, side, &to); RwMatrixMultiply(&by, &barrel.undo, &to);
    for (int i = 0; i < barrel.nodes; i++) RwMatrixMultiply(&barrel.bones[i], &barrel.was[i], &by);
    arena_pose(o, barrel.bones); return 1;
}
void barrel_on_again(MkObj* body) { if (body && barrel.material && barrel.body == body && barrel.body_life == body->hdr.instance) { show_material(shape_of(body)->matList.materials[barrel.material - 1]); if (barrel.stopper) show_material(shape_of(body)->matList.materials[barrel.stopper - 1]); } if (barrel.body == body) memset(&barrel, 0, sizeof barrel); }
