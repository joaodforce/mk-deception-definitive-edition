/* Konquest's people look at Shujinko when he comes near, as he himself looks where the camera points. Only the picture turns: the game's own
   figures, their animations and what the scripts see of them stay as they are. */
#include "game/konquest_npc.h"
#include "game/konquest_pdata.h"
#include "runtime/mk_obj.h"
#include "native.h"
#include "standins.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { CHEST = 3, HEAD = 10 };                                       /* in the game's own list of these figures' bones */
static const float NEAR_M = 4.5f, LEAVES = 6.0f;           /* he is noticed at one distance and let go at another */
static const float SIDE = 0.95f, UP = 0.3f, BEHIND = 1.9f; /* how far a neck turns, and from where nobody notices him */
static const float QUICK = 0.045f;                         /* at most, each 60th of a second */
typedef struct Look { MkObj* who; unsigned int life; int tick, looks; float side, up, way; } Look;
static Look looks[24];
extern int exec_tick_ctr;
extern MkObj* konquest_hero(void);

static float turned(float a) { while (a > 3.1415927f) a -= 6.2831855f; while (a < -3.1415927f) a += 6.2831855f; return a; }
static float held(float a, float most) { return fmaxf(-most, fminf(most, a)); }
static float towards(float now, float to) { return now + held((to - now) * 0.1f, QUICK); }

static Look* look_of(MkObj* o) {
    Look* old = &looks[0];
    for (int i = 0; i < 24; i++) { if (looks[i].who == o && looks[i].life == o->hdr.instance) return &looks[i]; if (looks[i].tick < old->tick) old = &looks[i]; }
    *old = (Look){o, o->hdr.instance, exec_tick_ctr - 1};
    return old;
}

/* Somebody who speaks makes gestures, and somebody who was hit or whom the story moves does as they are told: then the head belongs to that movement. */
static int busy(const MkObj* o) {
    for (MkPtr* p = konquest_pdata->npc_list; p; p = p->next) if (p->instance == p->hdr->instance) {
        const KonquestNpc* n = (KonquestNpc*)p->hdr;
        if (n->animation && n->animation->object == o) return n->flags_1C_field_bit2 || n->animation->dialog_sequence || n->ignore_events;
    }
    return 0;
}

void native_look_of(const MkObj* o, float* side, float* up, float* way) {
    for (int i = 0; i < 24; i++) if (looks[i].who == o && looks[i].life == o->hdr.instance) { *side = looks[i].side; *up = looks[i].up; *way = looks[i].way; }
}
/* bones: from the model's rest to its pose, in its own space, column vectors, as they go to the renderer; head: which one. */
void native_look_at_hero(MkObj* o, float (*bones)[4][4], int head) {
    MkObj* hero = konquest_hero();
    Look* l = look_of(o);
    float (*m)[4] = bones[head], *way = m[2];              /* they are made looking along z, with y up */
    float size = sqrtf(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
    const float* neck = &o->bones[HEAD]->parent_matrix->pos.x;
    float to_side = 0, to_up = 0;
    if (size < 0.01f) return;
    float (*body)[4] = bones[head + (int)(o->bones[CHEST]->parent_matrix - o->bones[HEAD]->parent_matrix)], chest = atan2f(body[2][0], body[2][2]);
    float now_side = atan2f(way[0], way[2]), now_up = asinf(held(way[1] / size, 1));
    if (hero && !hero->flags.hidden | (hero && native_standin(hero)) && m[1][1] > 0.6f * size) {      /* not somebody who lies down */
        const float* his = &hero->bones[HEAD]->parent_matrix->pos.x;
        float x = hero->pos.value.x - o->pos.value.x, y = hero->pos.value.y + his[1] - o->pos.value.y - neck[1], z = hero->pos.value.z - o->pos.value.z, away = sqrtf(x * x + z * z);
        float side = turned(atan2f(x, z) - o->ang.y - chest);        /* from where the chest faces: some gestures turn the whole body */
        l->looks = away > 0.3f && away < (l->looks ? LEAVES : NEAR_M) && fabsf(side) < BEHIND && !busy(o);
        if (l->looks) {
            to_side = turned(chest + held(side, SIDE) - now_side);
            to_up = held(held(atan2f(y, away), UP) - now_up, 2 * UP);
            if (fabsf(to_side) > 2) to_side = to_up = 0;
        }
    } else l->looks = 0;
    for (int late = exec_tick_ctr - l->tick, i = 0; i < late && i < 30; i++) { l->side = towards(l->side, to_side); l->up = towards(l->up, to_up); }
    l->tick = exec_tick_ctr; l->way = now_side;
    if (getenv("MKD_LOOK_SAY")) printf("look %p neck %.2f %.2f facing %.2f, head %.2f %.2f, away %.2f, looks %d, wants %.2f %.2f, is %.2f %.2f\n", (void*)o, neck[0], neck[2], o->ang.y, now_side, now_up, hero ? hypotf(hero->pos.value.x - o->pos.value.x, hero->pos.value.z - o->pos.value.z) : -1, l->looks, to_side, to_up, l->side, l->up);
    if (fabsf(l->side) + fabsf(l->up) < 0.002f) return;
    /* up or down about the line between the ears, then round */
    float a = now_side, su = sinf(l->up), cu = cosf(l->up), x = cosf(a), z = -sinf(a), ss = sinf(l->side), cs = cosf(l->side);
    for (int c = 0; c < 4; c++) {
        float v[3] = {m[c][0], m[c][1], m[c][2]};
        if (c == 3) for (int k = 0; k < 3; k++) v[k] -= neck[k];
        float along = x * v[0] + z * v[2], f = v[0] * sinf(a) + v[2] * cosf(a);
        float nf = f * cu - v[1] * su, ny = f * su + v[1] * cu;
        float nx = along * x + nf * sinf(a), nz = along * z + nf * cosf(a);
        m[c][0] = nx * cs + nz * ss; m[c][1] = ny; m[c][2] = nz * cs - nx * ss;
        if (c == 3) for (int k = 0; k < 3; k++) m[c][k] += neck[k];
    }
}
