/* Scorpion's spear and what stands in its way. In the original it flies through every obstacle, as all projectiles do, and still hits; the one it
   pulls back then hangs on the obstacle until the pull is given up, with the spear left in them. Here a thing that breaks does so as the spear goes
   through it, and round one that does not they are pulled. Called by game/src/game/ncs.c and reactions.c, only for the plain throw. */
#include "game/collision.h"
#include "game/constrain.h"
#include "game/game_info.h"
#include "game/plyr_globals.h"
#include "runtime/mk_obj.h"
#include "runtime/mk_proc.h"
#include "runtime/plyr_pdata.h"
#include "scene.h"
#include <math.h>

enum { BREAKS = 5, STRIKES = 0xD200 };       /* a kind of obstacle; the state of who throws */
#define PULL 0.13f                          /* as fast as r_scorpion_spear_2 */
#define BODY 0.3f                           /* as wide as constrain.c has them */
extern PlyrPdata* his_pdata;
extern int native_touches(const Vec* feet, CollisionObj* thing);
extern void xfer_spearproc_to_retract(MkProc* proc);
int spear_breaks;       /* for stages.c: what falls now throws nobody down, or the spear would miss them */

static int solid(const MkPtr* link) {
    const ArenaObstacle* o = (const ArenaObstacle*)link->hdr;
    return link->instance == o->hdr.instance && !o->flags.disabled && !o->flags.repel;        /* the last one means that it lets everybody through */
}

/* Breaks what is there and can break, as a blow of theirs would. */
void spear_meets(PlyrPdata* by, const Vec* at, const Vec* going) {
    const Vec* from = &by->plyr_info->mirror_a->pos.value;
    Vec feet = {at->x, g_game_info.ground_height, at->z}, middle;
    float l = sqrtf(going->x * going->x + going->z * going->z);
    if (constrain_info.callback == 0 || l == 0) return;
    for (MkPtr* link = constrain_info.obstacles; link; link = link->next) {
        ArenaObstacle* o = (ArenaObstacle*)link->hdr;
        if (!solid(link) || o->type != BREAKS) continue;
        for (MkPtr* s = o->shapes; s; s = s->next) {
            CollisionObj* thing = (CollisionObj*)s->hdr;
            if (s->instance != thing->hdr.instance || !native_touches(&feet, thing)) continue;
            get_shape_center_for_collision_obstacle(thing, &middle);
            if ((middle.x - from->x) * going->x + (middle.z - from->z) * going->z <= 0) continue;      /* beside or behind them */
            Vec push = {going->x / l, 0, going->z / l};
            BgndObstacleEventData blow = {.event_id = o->obstacle_id, .field_04 = o->type, .impact_vector = &push, .player_pdata = by};
            int state = by->state;
            by->state = STRIKES; spear_breaks = 1;
            int gone = constrain_info.callback(&blow);
            by->state = state; spear_breaks = 0;
            if (gone && o->hdr.instance != 0) o->hdr.typed_vtbl->destroy(&o->hdr);
            break;
        }
    }
}

/* One tick of the pull, for the one who is pulled. way is 0 as long as nothing was in the way, and nothing is changed then; after that it is the side on
   which they go round it. */
int spear_pulls(int way) {
    Vec *me = &plyr_obj->pos.value, *to = &his_obj->pos.value;
    float x = to->x - me->x, z = to->z - me->z, l = sqrtf(x * x + z * z), nearest = 1000, cx = 0, cz = 0, room = 0;
    if (l == 0) return way;
    x /= l; z /= l;
    Vec ahead = {me->x + x * 0.2f, me->y, me->z + z * 0.2f}, back = {-x, 0, -z};
    spear_meets(his_pdata, &ahead, &back);
    for (MkPtr* link = constrain_info.obstacles; link; link = link->next) if (solid(link)) for (MkPtr* s = ((ArenaObstacle*)link->hdr)->shapes; s; s = s->next) {
        CollisionObj* thing = (CollisionObj*)s->hdr;
        if (s->instance != thing->hdr.instance || (thing->shape.type & 7) != 2) continue;
        const CollisionCylinder* c = &thing->shape.cylinder;
        float dx = c->center.value.x - me->x, dz = c->center.value.z - me->z, r = c->radius + BODY, along = dx * x + dz * z, aside = dx * z - dz * x;
        if (c->center.value.y > me->y + 1.5f || c->center.value.y + c->height < me->y - 1) continue;       /* on another level */
        if (along <= 0 || along >= l || fabsf(aside) >= r || along >= nearest) continue;
        nearest = along; cx = dx; cz = dz; room = r + 0.03f;
    }
    if (nearest < 1000) {
        float far = sqrtf(cx * cx + cz * cz), sine = far > room ? room / far : 1, cosine = sqrtf(1 - sine * sine);
        if (way == 0) way = cx * z - cz * x > 0 ? 1 : -1;      /* past the side that is nearer */
        cx /= far; cz /= far;
        x = cx * cosine - way * cz * sine; z = cz * cosine + way * cx * sine;
        if (far < room) { x -= cx * 0.3f; z -= cz * 0.3f; }
    }
    if (way == 0) return 0;
    plyr_obj->flags.tightrope_restricted = 0;
    plyr_obj->pos_vel.x = x * PULL; plyr_obj->pos_vel.z = z * PULL;
    return way;
}

/* The pull was given up far away: the spear goes back alone. */
void spear_lets_go(void) {
    MkProc* spear = (MkProc*)MK_HDR_LIVE(his_pdata->spear_proc, his_pdata->spear_proc_instance);
    if (spear) xfer_spearproc_to_retract(spear);
}
