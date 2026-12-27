/* Kung Lao's hat comes back to him out of the air, as in Mortal Kombat: Shaolin Monks (src/hat_rings.c draws the light). It is his again at once, but not seen until HAT_SEEN */
#include "hat_rings.h"
enum { HAT_SEEN = 22 };
typedef struct Comes { MkHdr hdr; MkObj* hat; unsigned int life; WeaponDefinition* worn; float ticks; int rings, gone; } Comes;
static int rings_at(const MkObj* hat) {
    static int which; int n = 0; for (int i = 1; i < MOST_RINGS; i++) if (!hat_rings[i].used || (hat_rings[n].used && hat_rings[i].age > hat_rings[n].age)) n = i;
    memset(&hat_rings[n], 0, sizeof hat_rings[n]); hat_rings[n].used = 1; hat_rings[n].which = which++ & 7; return n;
}
static Vec hat_way(MkObj* hat, Vec from, Vec offset) { Vec v; get_bone_offset_world_pos(hat, 0, &offset, &v); return plus(v, from, -1); }
/* the hat is turned by its bone, not by the object's own matrix: on his back that lies quite differently */
static void rings_follow(HatRings* h, MkObj* hat) { const Vec at = hat_way(hat, none, none), right = hat_way(hat, at, (Vec){1, 0, 0}), ahead = hat_way(hat, at, (Vec){0, 0, 1}); memcpy(h->at, &at, 12); memcpy(h->right, &right, 12); memcpy(h->ahead, &ahead, 12); }
static float p_hat_comes(void) {
    Comes* c = (Comes*)pdata_of_proc(aproc); MkObj* hat = MK_HDR_LIVE(c->hat, c->life); HatRings* h = &hat_rings[c->rings];
    if (hat == 0) { h->used = 0; return -1; }
    if (hat->weapon_definition != c->worn && !c->gone) { hat->flags.hidden = 0; c->gone = 1; }       /* he has taken it off again */
    if (!c->gone) { if (c->ticks < HAT_SEEN) { hat->flags.hidden = 1; rings_follow(h, hat); } else { hat->flags.hidden = 0; c->gone = 1; } }
    c->ticks += game_speed; h->age = c->ticks - 2;       /* it takes the hat a moment to be at its new place */
    if (h->age < RINGS_LAST) return 1;
    h->used = 0; return -1;
}
static Comes* hat_light(MkObj* hat, int gone) {
    Comes* c = 0; if (_create_mkproc_generic_tinystack(0xA048, 0xC, p_hat_comes, sizeof *c, &c) == 0 || c == 0) return 0;
    c->hat = hat; c->life = hat->hdr.instance; c->worn = hat->weapon_definition; c->ticks = 0; c->gone = gone; c->rings = rings_at(hat); hat->flags.hidden = 1; return c;
}
/* out of his hand: the rings stay where it was */
void hat_vanishes(MkObj* hat) { Comes* c = hat_light(hat, 1); if (c) rings_follow(&hat_rings[c->rings], hat); }
void hat_appears(PlyrPdata* me, MkObj* o, MkObj* hat) { hat_to(me, hat, hat_place(me)); hat_glides(hat, 0); hair(o, !strcmp(hat_place(me), "hat_head_desc")); hat_light(hat, 0); }
