/* Special moves of the fighters from Deadly Alliance that were code there and not only a script: what flies, burns and glows, with that game's numbers. */
#include "deadly_own.h"
#include "outfits.h"
#include "game/ncs.h"
#include "game/trial.h"
#include "runtime/cam_shake.h"
#include "game/blood.h"

extern unsigned short randu0(unsigned short most);
static inline float along(float ticks) { return ticks * game_speed; }

/* Every picture loses `by` of its 255 in a tick, and is gone at `least`. */
void cloud_fades(Cloud* c, float by, float least) {
    for (int i = 0; i < c->count; i++) if ((c->flame[i].alpha -= along(by)) <= least) c->flame[i--] = c->flame[--c->count];
}
static Vec facing(MkObj* obj, float fast) {
    Vec way = {obj->field_24->at.x, 0, obj->field_24->at.z};
    normalize_xz(&way); scale_v3(&way, &way, fast); return way;
}
static int over_floor(const Vec* at) { return sqrtf(at->x * at->x + at->z * at->z) < 12; }        /* the arenas there are as wide as here */

/* ---- what a hand or foot leaves behind ---- */

enum { PUFFS = 100 };
typedef struct Smoke { MkHdr hdr; MkObj* obj; unsigned int life; int bone, puffs; Puffs how; float left; Vec was; Cloud cloud; Flame flames[PUFFS]; } Smoke;
static float p_smoke(void) {
    Smoke* s = (Smoke*)pdata_of_proc(aproc);
    if (MK_HDR_LIVE(s->obj, s->life) == 0) return -1;
    if (s->left > 0) {
        Vec at, by; get_bone_world_pos(s->obj, s->bone, &at);
        s->left -= game_speed;
        if (s->puffs++) { interp_v3(&by, &s->was, &at, 0.5f); flame(&s->cloud, by, s->how.size, 1000)->speed.y = s->how.rises; }
        flame(&s->cloud, at, s->how.size, 1000)->speed.y = s->how.rises; s->was = at;
    }
    for (int i = 0; i < s->cloud.count; i++) { Flame* f = &s->cloud.flame[i]; if (f->size < 0.7f && (f->size += along(0.02f)) > 0.7f) f->size = 0.7f; }
    cloud_tick(&s->cloud); cloud_fades(&s->cloud, s->how.fades, 10);
    return s->left > 0 || s->cloud.count ? 1 : -1;
}
void smoke_on(MkObj* obj, int bone, Puffs how) {
    Smoke* s = 0;
    if (_create_mkproc_generic_tinystack(0xA042, 0x1F, p_smoke, sizeof *s, &s) == 0 || s == 0) return;
    s->obj = obj; s->life = obj->hdr.instance; s->bone = bone; s->puffs = 0; s->how = how; s->left = how.lasts;
    flames_start(&s->hdr, &s->cloud, s->flames, PUFFS, art_slot(), how.picture, how.frames > 1 ? 64 : 0, how.frames > 1 ? 16 : 0, how.frames, how.ticks, -1000);
}

/* What he throws: from this hand, and gone if something stops the movement he makes. */
static Tra* throws(int bone, int reaction, float harm, float radius, float life, void (*starts)(Tra*), void (*moves)(Tra*)) {
    tra_away();
    Tra* t = tra_new(bone, reaction, radius);
    if (t == 0) return 0;
    t->harm = harm; t->life = life; t->starts = starts; t->moves = moves; t->script = plyr_anim_pdata->script; t->offset = (Vec){0, 0, 0};
    return t;
}
static void flies(Tra* t) { v3_x_v_add_v3(&t->at, &t->speed, game_speed); }

/* ---- Kung Lao's hat ---- */

enum { HAT_AWAY = 100, BRIM = 20, HAT_BURST = 50 };
#define HAT_TILT 2.18f        /* it flies on its edge rather than flat, with the crown to the camera: measured in the original */
const char* hat_place(const PlyrPdata* me) { return outfit_look(me->plyr_info) == LOOK_DEADLY_2 ? "hat_head_desc" : "hat_chest_desc"; }     /* in his first outfit it hangs on his back */
static MkObj* hat_of(Tra* t) { return MK_HDR_LIVE(t->thing, t->thing_life); }
/* The hair under it moves by itself when the hat is gone. */
void hair(MkObj* obj, int covered) {
    for (unsigned int i = 0; i < obj->cloth_bone_count; i++) if ((obj->cloth_bones[i].bone->tag & 0xFFF) == 0x1F) obj->cloth_bones[i].bone->flags.collision_disabled = covered;
}
void hat_to(PlyrPdata* me, MkObj* hat, const char* place) {
    PlyrPdata* was = plyr_pdata; plyr_pdata = me;
    WeaponDefinition* d = gun_place(place);
    if (d) {
        hat->flags.airborne = 0; hat->weapon_definition = native_weapon(d); plyr_aux_weapon_grab(me, hat);
    }
    plyr_pdata = was;
}
static void hat_home(Tra* t) {
    MkObj *hat = hat_of(t), *mine = MK_HDR_LIVE(t->obj, t->obj_life);
    if (hat == 0 || mine == 0) return;
    extern void hat_appears(PlyrPdata*, MkObj*, MkObj*); hat_appears(t->me, mine, hat);        /* there it is suddenly back; the light is João's wish */
    t->thing = 0;
}
/* On the PS2 a dot is solid at half of the most it can have, so it glows on for a while before it fades. */
static void hat_brim(Tra* t, MkObj* hat, Cloud* c, int dots, float size, float fast) {
    const RwMatrix* m = hat->field_24;
    for (int i = 0; i < dots; i++) {
        float a = frand(6.2831853f), x = 0.3f * gxMathCos(a), z = 0.3f * gxMathSin(a);
        Vec by = {m->right.x * x + m->at.x * z, m->right.y * x + m->at.y * z, m->right.z * x + m->at.z * z}, at = {t->at.x + by.x, t->at.y + by.y, t->at.z + by.z};
        Flame* f = flame(c, at, size, 60); f->r = f->g = f->b = 150; f->alpha = 2 * 255; f->speed = (Vec){by.x * fast, by.y * fast, by.z * fast};
    }
}
/* What bursts off it at the hit flies out in rings, and what comes down on the floor stays there and glows on. */
static void hat_sparks_land(Cloud* c) {
    float floor = g_game_info.ground_height + 0.05f;
    for (int i = 0; i < c->count; i++) { Flame* f = &c->flame[i]; if (f->at.y <= floor && over_floor(&f->at)) { f->at.y = floor; f->speed = (Vec){0, 0, 0}; } }
}
static void hat_leaves(Tra* t) {
    MkObj* hat = hat_of(t);
    t->state = FLIES; t->life = 200; t->radius = 0.3f; t->speed = facing(t->obj, 0.2f);
    if (hat) {
        t->at = *(Vec*)&hat->field_24->pos;
        plyr_aux_weapon_release(t->me);
        t->me->aux_weapon_latch.obj = 0;
        hat->flags.airborne = 1; hat->ang = (Vec){0, t->obj->ang.y, t->obj->flags.bit0A_6 ? -HAT_TILT : HAT_TILT}; hat->flags.transform_dirty = 1;
    }
    noise(245); random_hit(16);
}
static void hat_moves(Tra* t) {
    MkObj* hat = hat_of(t); AnimPdata* anim = MK_HDR_LIVE(t->anim, t->anim_life);
    if (hat == 0) { t->life = 0; return; }
    if (t->state == WAITS) { if (anim && anim->frame >= 18) hat_leaves(t); else return; }
    else flies(t);
    if (t->ticks >= HAT_AWAY) { hat_home(t); tra_done(t); t->state = SPENT; t->life = 0; return; }
    if (t->state == SPENT) {
        hat->ang.x += t->side.x * game_speed; hat->ang.z += t->side.z * game_speed; hat->flags.transform_dirty = 1;
        cloud_fades(&t->ball, 2 * 5, 2 * 15); hat_sparks_land(&t->ball); cloud_tick(&t->ball);
        if (t->left > 0) { t->left--; hat_brim(t, hat, &t->ball, HAT_BURST, 0.4f, 0.8f); }
        if (t->fall > 0 && dist_v3_to_v3(&t->at, &camera_obj->pos.value) < 1) { t->fall = 0; noise(425); }
    }
    cloud_fades(&t->fire, 2 * 20, 2 * 30); hat_brim(t, hat, &t->fire, BRIM, 0.2f, 0);
    hat->pos.value = t->at; update_mkobj(hat);
}
static void hat_hits(Tra* t) {
    t->life = 200;
    if (!t->blocked) { t->speed.y = 0.05f; t->left = 3; start_blood_particles(1 | 8, 0x10, t->him, t->his_obj); return; }
    Vec way;
    if (randu0(100) > 10) {                         /* off to a side, or into the camera */
        float a = sfrand(75) * 0.0174533f, x = camera_obj->field_24->at.x, z = camera_obj->field_24->at.z, c = gxMathCos(a), s = gxMathSin(a);
        way = (Vec){x * c + z * s, 0.025f, z * c - x * s};
    } else { v3_sub_v3(&way, &camera_obj->pos.value, &t->at); t->fall = 1; }
    normalize_v3(&way);
    t->speed = (Vec){0.2f * way.x, 0.2f * way.y, 0.2f * way.z}; t->side = (Vec){0.2f * way.x, 0, 0.2f * way.z};
}
static void hat_throw(void) {
    MkObj* hat = MK_HDR_LIVE(plyr_pdata->aux_weapon_latch.obj, plyr_pdata->aux_weapon_latch.instance);
    if (hat == 0) return;
    Tra* t = throws(am_i_flipped() ? 0x24 : 0x25, PROJECTILE_HIT, 0.12f, 0, 200, 0, hat_moves);
    random_hit(7);
    if (t == 0) return;
    t->duckable = 1; t->bursts = hat_hits; t->ends = hat_home; t->thing = hat; t->thing_life = hat->hdr.instance;
    flames_start(&t->hdr, &t->fire, t->flames, HAT_TRAIL, art_slot(), "DA_SPARK", 64, 16, 16, 1, -2000);
    flames_start(&t->hdr, &t->ball, t->flames + HAT_TRAIL, HAT_SPARKS - HAT_TRAIL, art_slot(), "DA_SPARK", 64, 16, 16, 3, -2000);        /* the burst when it hits */
    hat_to(plyr_pdata, hat, "hat_hand_desc"); hair(plyr_obj, 0);
}

/* ---- Johnny Cage: the green fireball, the shadow kick, and smoke behind his uppercut ---- */

static void zap_bursts(Tra* t) { t->life = 65; t->left = 3; t->ball.count = 0; scale_v3(&t->speed, &t->speed, 0.88f); }
static void zap_moves(Tra* t) {
    if (t->state == WAITS) { if (t->ticks < 2) return; t->state = FLIES; t->life = 120; t->speed = facing(t->obj, 0.2f); t->speed.y = 0.09f; Flame* f = flame(&t->ball, t->at, 0.5f, 1000); f->angle = 0; }
    Flame* ball = t->ball.flame; float floor = g_game_info.ground_height;
    if (t->ball.count) {
        flies(t); t->speed.y -= along(0.007f); ball->at = t->at; if ((ball->size += along(0.05f)) > 0.9f) ball->size = 0.9f;
        cloud_fades(&t->fire, 20, 30);
        for (int i = 0; i < t->fire.count; i++) if (t->fire.flame[i].size < 0.4f) t->fire.flame[i--] = t->fire.flame[--t->fire.count];
        Flame* f = flame(&t->fire, t->at, 0.8f, 30); f->angle = 0; f->grow = -0.05f;
        if (t->at.y < floor + 0.27f && over_floor(&t->at)) { t->state = SPENT; tra_done(t); zap_bursts(t); }
        return;
    }
    /* two of three go up and fade, the rest jump on the floor: `fade` counts how often */
    if (t->left-- > 0) for (int i = 0; i < 50; i++) {
        Flame* f = flame(&t->fire, t->at, 0.15f, 300); f->speed = (Vec){sfrand(0.15f), sfrand(0.18f), sfrand(0.15f)}; f->angle = i % 3 ? 10 : 0;
        if (i % 3 && f->speed.y < 0) f->speed.y = -f->speed.y;
    }
    for (int i = 0; i < t->fire.count; i++) {
        Flame* f = &t->fire.flame[i];
        if (f->angle != 10) f->speed.y -= along(0.005f);
        if (f->angle < 3 && f->at.y < floor + 0.03f && over_floor(&f->at)) { f->angle++; f->at.y = floor + 0.03f; scale_v3(&f->speed, &f->speed, 0.5f); f->speed.y = -f->speed.y; }
        if (f->angle == 3) f->speed = (Vec){0, 0, 0};
        if ((f->angle >= 3 || f->at.y < floor - 1) && (f->alpha -= along(10)) < 13) { t->fire.flame[i--] = t->fire.flame[--t->fire.count]; }
    }
    scale_v3(&t->speed, &t->speed, 0.88f); flies(t);
}
static void cage_zap(void) {
    Tra* t = throws(am_i_flipped() ? 0x1A : 0x1B, PROJECTILE_HIT, 0.13f, 0.3f, 120, 0, zap_moves);
    if (t == 0) return;
    t->duckable = 1; t->bursts = zap_bursts;
    flames_start(&t->hdr, &t->fire, t->flames, SPARKS, art_slot(), "DA_21", 0, 0, 1, 1, -1000);
    flames_start(&t->hdr, &t->ball, t->glow, 1, art_slot(), "DA_20", 0, 0, 1, 1, -1999);
}
static void cage_taunt(void) { noise(330 + randu0(5)); }

enum { SHADOWS = 216 };
typedef struct Shadow { MkHdr hdr; MkObj* obj; unsigned int life; int flipped; float left; Cloud cloud; Flame flames[SHADOWS]; } Shadow;
static float p_shadow(void) {                       /* along his arms and legs, from joint to joint */
    static const unsigned char from[2][6] = {{17, 21, 17, 2, 5, 16}, {15, 20, 15, 1, 4, 16}}, to[2][6] = {{21, 25, 2, 5, 8, 13}, {20, 24, 1, 4, 7, 13}};
    Shadow* s = (Shadow*)pdata_of_proc(aproc);
    if (MK_HDR_LIVE(s->obj, s->life) == 0) return -1;
    for (int i = 0; i < s->cloud.count; i++) { Flame* f = &s->cloud.flame[i]; f->r = f->g = f->b = (unsigned char)(f->alpha > 13 ? f->alpha - 13 : 0); }
    cloud_fades(&s->cloud, 13, 23);
    if (s->left > 0) {
        s->left -= game_speed;
        for (int i = 0; i < 12; i++) {
            Vec a, b, at; get_bone_world_pos(s->obj, from[s->flipped][i % 6], &a); get_bone_world_pos(s->obj, to[s->flipped][i % 6], &b);
            interp_v3(&at, &a, &b, frand(1)); flame(&s->cloud, at, 0.6f, 100)->angle = 0;
        }
    }
    return s->left > 0 || s->cloud.count ? 1 : -1;
}
static void cage_shadow(void) {
    Shadow* s = 0;
    if (_create_mkproc_generic_tinystack(0xA043, 0x1F, p_shadow, sizeof *s, &s) == 0 || s == 0) return;
    s->obj = plyr_obj; s->life = plyr_obj->hdr.instance; s->flipped = am_i_flipped() != 0; s->left = 25;
    flames_start(&s->hdr, &s->cloud, s->flames, SHADOWS, art_slot(), "DA_21", 0, 0, 1, 1, -1000);
}
static void cage_uppercut(void) { smoke_on(plyr_obj, am_i_flipped() ? 0x1A : 0x1B, (Puffs){"DA_21", 1, 1, 0.6f, 13, 0, 26}); }

/* ---- Sonya: the kiss, which leaves the blind man cold, and her kick ---- */

enum { KENSHI = 12 };
static void kiss_moves(Tra* t) {
    MkObj* mine = MK_HDR_LIVE(t->obj, t->obj_life);
    if (t->state == WAITS && t->ticks >= 2) {
        t->state = FLIES; t->life = 200; t->speed = facing(t->obj, 0.12f);
        if (t->reaction == 0) { t->state = SPENT; tra_done(t); }
    } else if (t->state == FLIES || t->state == PASSED) {
        flies(t); scale_v3(&t->speed, &t->speed, 0.925f);
        if (t->ticks > 50) { t->state = SPENT; tra_done(t); }
    }
    if (t->ticks > 20) cloud_fades(&t->fire, 4, 14);
    for (int i = 0; i < t->fire.count; i++) { Flame* f = &t->fire.flame[i]; f->grow = f->size < 0.4f ? 0.02f : 0; f->speed.x *= 0.925f; f->speed.z *= 0.925f; f->speed.y += along(0.0003f); }
    if (t->ticks > 15 || mine == 0) return;
    Vec hand, way = facing(mine, 1); get_bone_world_pos(mine, t->bone, &hand); hand.y += 0.05f;
    for (int i = 0; i < 10; i++) {
        float fast = frand(0.1f), aside = sfrand(0.009f); Flame* f = flame(&t->fire, hand, 0.01f, 1000);
        f->alpha = 175; f->speed = (Vec){way.x * fast + way.z * aside, sfrand(randu0(10) < 3 ? 0.005f : 0.01f), way.z * fast - way.x * aside};
    }
}
static void kiss_lands(Tra* t) { t->life = 150; }
static void sonya_kiss(void) {
    Tra* t = throws(am_i_flipped() ? 0x19 : 0x18, plyr_pdata->his_plyr_pdata->character_id == KENSHI ? 0 : KISSED, 0, 0.2f, 200, 0, kiss_moves);
    if (t == 0) return;
    t->bursts = kiss_lands;
    tra_flames(t, "DA_5", 0, 0, 1, 1, 0);
}
static void sonya_kick(void) { smoke_on(plyr_obj, am_i_flipped() ? 10 : 11, (Puffs){"DA_SMOKE", 16, 6, 0.6f, 3, 0, 25}); }

/* ---- a model of their own, and drops of blood ---- */

static MkObj* own_thing(const PlyrPdata* owner, const char* name, int pid, float size) {
    MkObj* m = load_named_model_for_player(name, owner->plyr_num, pid, 0);
    if (m == 0) return 0;
    m->flags.airborne = 1; m->flags.scale_active = 1; m->scale = (Vec){size, size, size}; m->light_flags = 4;
    insert_fgnd_mkobj(m);
    return m;
}
static void thing_gone(MkObj* m) { if (m && m->hdr.instance) m->hdr.typed_vtbl->destroy(&m->hdr); }
/* They fall, and some of them leave a stain. */
static void drops(Cloud* c, PlyrPdata* whose, float falls, int stains) {
    for (int i = 0; i < c->count; i++) {
        Flame* f = &c->flame[i];
        if (f->at.y > g_game_info.ground_height) { f->speed.y -= along(falls); continue; }
        if ((int)randu0(100) < stains && over_floor(&f->at)) { Vec at = {f->at.x, g_game_info.ground_height + 0.01f, f->at.z}; spawn_bld_splat("blpuddle", whose, &at); }
        c->flame[i--] = c->flame[--c->count];
    }
}
static Vec turned(const RwMatrix* m, float x, float y, float z) {
    return (Vec){m->right.x * x + m->up.x * y + m->at.x * z, m->right.y * x + m->up.y * y + m->at.y * z, m->right.z * x + m->up.z * y + m->at.z * z};
}
static RwMatrix bone_frame(MkObj* obj, int bone) {      /* where a bone is and how it is turned */
    static const Vec unit[4] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    Vec v[4]; RwMatrix m = *obj->field_24;
    for (int i = 0; i < 4; i++) { Vec u = unit[i]; get_bone_offset_world_pos(obj, bone, &u, &v[i]); }
    for (int i = 1; i < 4; i++) v[i] = (Vec){v[i].x - v[0].x, v[i].y - v[0].y, v[i].z - v[0].z};
    memcpy(&m.pos, &v[0], 12); memcpy(&m.right, &v[1], 12); memcpy(&m.up, &v[2], 12); memcpy(&m.at, &v[3], 12);
    return m;
}
static Vec plus(Vec a, Vec b) { return (Vec){a.x + b.x, a.y + b.y, a.z + b.z}; }
/* Off to a side of what the camera sees, or now and then right at it. */
static Vec bounces(const Vec* from, int at_camera, float rises, int* there) {
    Vec way;
    *there = (int)randu0(100) <= at_camera;
    if (*there) v3_sub_v3(&way, &camera_obj->pos.value, from);
    else {
        float a = sfrand(75) * 0.0174533f, x = camera_obj->field_24->at.x, z = camera_obj->field_24->at.z, c = gxMathCos(a), s = gxMathSin(a);
        way = (Vec){x * c + z * s, rises, z * c - x * s};
    }
    normalize_v3(&way); return way;
}
static void passes_camera(int* there, const Vec* at) { if (*there && dist_v3_to_v3(at, &camera_obj->pos.value) < 1) { *there = 0; noise(425); } }

/* ---- Kitana: her fans, gone until the next round once they are thrown, and the wind that they make ---- */

extern void native_impale(PlyrPdata* victim, int second, MkObj* weapon, WeaponImpaleData* to);
extern MkObj *plyr_weapon_release(PlyrPdata* player), *plyr_weapon2_release(PlyrPdata* player); 
static MkObj* fan_of(Tra* t, int n) { return n ? MK_HDR_LIVE(t->other, t->other_life) : MK_HDR_LIVE(t->thing, t->thing_life); }
static void fans_leave(Tra* t) {
    MkObj *a = fan_of(t, 0), *b = fan_of(t, 1);
    PlyrPdata* was = plyr_pdata; MkObj* mine = plyr_obj;
    plyr_pdata = t->me; plyr_obj = t->obj;
    plyr_weapon_trail_hide(plyr_pdata->mirror_slots);
    plyr_weapon_release(plyr_pdata); plyr_weapon2_release(plyr_pdata);
    snd_req(0xDC1); advance_active_moveset(plyr_pdata);
    plyr_pdata = was; plyr_obj = mine;
    t->me->thrown_fan[0] = (MkObjRef){a, a->hdr.instance}; t->me->thrown_fan[1] = (MkObjRef){b, b->hdr.instance};
    t->state = FLIES; t->life = 200; t->speed = facing(t->obj, 0.23f);
    midpoint_v3(&t->at, (Vec*)&a->field_24->pos, (Vec*)&b->field_24->pos);
    for (int i = 0; i < 2; i++) { MkObj* m = i ? b : a; m->flags.hidden = 0; m->flags.airborne = 1; m->ang = (Vec){0, t->obj->ang.y + i * 3.14159f, 0}; }
    t->side = (Vec){0.2f, 0, 0}; t->there = (Vec){0.4f, 0, 0};              /* how they turn */
}
static void fans_moves(Tra* t) {
    static WeaponImpaleData face[2] = {{9, {0, 0, 0}, {0}, {0, 0, 0.4f}, {3, 0, 0}, {0, 0.33f, 0.95f}}, {16, {0, 0.08f, 0}, {0}, {0, 0, 0.4f}, {3, 0, 0}, {0, 0.4f, 0.7f}}};
    MkObj *a = fan_of(t, 0), *b = fan_of(t, 1);
    if (a == 0 || b == 0) { t->life = 0; return; }
    if (t->state == WAITS) { if (t->ticks < 2) return; fans_leave(t); }
    if (t->me->thrown_fan[0].obj != a) { t->state = SPENT; t->thing = 0; t->life = 0; return; }      /* she has them back: another round */
    if (t->state == SPENT && !t->blocked) {
        if (t->left-- > 0) return;
        if (t->him->state == 0x608 && t->left == -1) {
            t->me->thrown_fan[0].obj = t->me->thrown_fan[1].obj = 0;
            trial_increment_state_value(t->me->plyr_num, 31, 0);        /* a lesson counts it, as impale_him does for blades that stay in the hand until then */
            for (int i = 0; i < 2; i++) { MkObj* m = i ? b : a; m->flags.airborne = 0; m->ang = (Vec){0, 0, 0}; m->flags.transform_dirty = 1; native_impale(t->him, i, m, &face[i]); }
        } else a->flags.hidden = b->flags.hidden = 1;
        t->thing = 0; t->life = 0; return;
    }
    if (t->state == SPENT) {                        /* each goes its own way */
        a->pos.value = plus(a->pos.value, (Vec){t->speed.x * game_speed, t->speed.y * game_speed, t->speed.z * game_speed});
        b->pos.value = plus(b->pos.value, (Vec){t->base.x * game_speed, t->base.y * game_speed, t->base.z * game_speed});
        passes_camera(&t->left, &a->pos.value); passes_camera(&t->twin, &b->pos.value);
        a->ang.z += along(t->side.z); b->ang.z += along(t->there.z);
    } else { flies(t); a->pos.value = b->pos.value = t->at; }
    a->ang.x += along(t->side.x); b->ang.x += along(t->there.x);
    a->flags.transform_dirty = b->flags.transform_dirty = 1; update_mkobj(a); update_mkobj(b);
    if (t->life <= 1) a->flags.hidden = b->flags.hidden = 1;
}
static void fans_hit(Tra* t) {
    t->life = 200; t->left = 2;
    if (!t->blocked) return;
    Vec way = bounces(&t->at, 10, 0.025f, &t->left); scale_v3(&t->speed, &way, 0.23f); t->side = (Vec){0.2f * way.x, 0, 0.2f * way.z};
    way = bounces(&t->at, 10, 0.025f, &t->twin); scale_v3(&t->base, &way, 0.23f); t->there = (Vec){0.2f * way.x, 0, 0.2f * way.z};
}
static void fans_throw(void) {
    PlyrMirrorSlots* hands = plyr_pdata->mirror_slots; if (hands == 0) return;
    MkObj *a = MK_HDR_LIVE(hands->weapon[0].primary.obj, hands->weapon[0].primary.instance), *b = MK_HDR_LIVE(hands->weapon[1].primary.obj, hands->weapon[1].primary.instance);
    if (a == 0 || b == 0) return;
    Tra* t = throws(am_i_flipped() ? 0x19 : 0x18, IN_THE_FACE, 0.09f, 0.2f, 200, 0, fans_moves);
    if (t == 0) return;
    t->duckable = 1; t->bursts = fans_hit; t->thing = a; t->thing_life = a->hdr.instance; t->other = b; t->other_life = b->hdr.instance;
}

enum { WAVES = 10 };
typedef struct Wind { MkHdr hdr; MkObj *obj, *wave[WAVES]; AnimPdata* anim; AnimScript* script; unsigned int life, anim_life, waves_life[WAVES]; int side; Vec from, speed; float size[WAVES], next; int over; } Wind;
static unsigned int wind_sound[2];                  /* it goes round until it is stopped; not among the game's own data, as the same tick may be played again */
static float wind_ends(int side) { if (wind_sound[side] && mslSoundIsValid(wind_sound[side])) snd_stop(wind_sound[side]); wind_sound[side] = 0; return -1; }
static float p_wind(void) {
    Wind* w = (Wind*)pdata_of_proc(aproc); int left = 0;
    AnimPdata* anim = MK_HDR_LIVE(w->anim, w->anim_life);
    if (MK_HDR_LIVE(w->obj, w->life) == 0) return wind_ends(w->side);
    if (anim == 0 || (anim->script != w->script && anim->frame >= 12)) w->over = 1;
    w->next += game_speed;
    for (int i = 0; i < WAVES; i++) {
        MkObj* m = MK_HDR_LIVE(w->wave[i], w->waves_life[i]);
        if (m == 0) continue;
        if (w->size[i] >= 2) { w->size[i] = 0; m->flags.hidden = 1; }
        if (w->size[i] == 0) { if (w->over || w->next < 8) continue; w->next = 0; w->size[i] = 1; m->pos.value = w->from; m->flags.hidden = 0; }
        else { w->size[i] += along(0.02f); m->pos.value = plus(m->pos.value, (Vec){w->speed.x * game_speed, 0, w->speed.z * game_speed}); }
        m->scale = (Vec){w->size[i], w->size[i], w->size[i]}; left++;
    }
    return left ? 1 : wind_ends(w->side);
}
static void wind(void) {
    Wind* w = 0; MkProc* p = _create_mkproc_generic_nostack(0xA044, 0x1C, p_wind, sizeof *w, &w);
    if (p == 0 || w == 0) return;
    memset((char*)w + sizeof(MkHdr), 0, sizeof *w - sizeof(MkHdr));
    w->obj = plyr_obj; w->life = plyr_obj->hdr.instance; w->anim = plyr_anim_pdata; w->anim_life = plyr_anim_pdata->hdr.instance; w->script = plyr_anim_pdata->script;
    get_bone_world_pos(plyr_obj, am_i_flipped() ? 0x1B : 0x1A, &w->from); w->speed = facing(plyr_obj, 0.035f);
    for (int i = 0; i < WAVES; i++) {
        MkObj* m = own_thing(plyr_pdata, "DA_3", 0x600B, 1);
        if (m == 0) continue;
        w->wave[i] = m; w->waves_life[i] = m->hdr.instance; m->ang = (Vec){0, plyr_obj->ang.y + 3.14159f, 0};
        if (i == WAVES - 1) m->flags.hidden = 1;
        else { w->size[i] = 1 + 0.16f * i; m->scale = (Vec){w->size[i], w->size[i], w->size[i]}; m->pos.value = (Vec){w->from.x + 8 * i * w->speed.x, w->from.y, w->from.z + 8 * i * w->speed.z}; }
        mk_insert(&m->hdr, &p->pdata_list_b);
    }
    wind_ends(w->side = plyr_pdata->plyr_num != 0); wind_sound[w->side] = heard(OF_FIGHTS + 262, 3, 1);
}
static void wind_lifts(void) {
    plyr_pdata->collision_result = 0;
    wind();
    for (int i = 0; i < 8; i++) {
        if (plyr_pdata->collision_result == 0 && collide_cylinder_vs_plyr(him(), &plyr_obj->pos.value, &plyr_obj->ang, 0.2f, 2.7f)) {
            trial_state_collision_check(1, him()->pdata->plyr_num);
            reaction_xfer_him(LIFTED, 0, 0);
            if (plyr_pdata->collision_result == 0) plyr_pdata->collision_result = 1;
        }
        rest(1);
    }
    if (plyr_pdata->collision_result == 0) trial_state_collision_check(0, him()->pdata->plyr_num);
    rest(plyr_pdata->collision_result == 0 ? 60 : 10);
}

/* ---- Frost: ice that comes out of the ground, the slide, and the cold around her ---- */

enum { SPIKES = 23, RAY = 100, STEAM = 200 };
typedef struct Hill {
    MkHdr hdr; MkProc* his_proc; unsigned int his_proc_life; PlyrPdata* him; MkObj* his_obj;       /* as a Tra */
    PlyrPdata* me; MkObj *obj, *spike[SPIKES]; AnimPdata* anim; unsigned int life, anim_life, spikes_life[SPIKES];
    float ticks, size[SPIKES], wait[SPIKES], every; int count, melts, met; Vec from, way, ang; Cloud ray, steam; Flame a[RAY], b[STEAM];
} Hill;
static float p_hill(void) {
    Hill* h = (Hill*)pdata_of_proc(aproc); MkObj* mine = MK_HDR_LIVE(h->obj, h->life); AnimPdata* anim = MK_HDR_LIVE(h->anim, h->anim_life); int left = 0;
    float floor = g_game_info.ground_height;
    if (mine == 0) return -1;
    h->ticks += game_speed;
    int casts = anim && (anim->script == h->me->animation_data[1] || anim->script == h->me->animation_data[2]);
    if (!casts && !h->melts) { if (h->count == 0 && h->ticks < 8) return -1; h->melts = 1; }
    if (casts && h->ticks < 32 && (h->every += game_speed) > 1) {
        Vec offset = {-0.1f, -0.04f, 0.15f}, at, way = facing(mine, 1); h->every = 0;
        get_bone_offset_world_pos(mine, 25, &offset, &at); way.y = -1.8f; normalize_v3(&way);
        for (int i = 0; i < 10; i++) {
            float fast = 0.12f + frand(0.12f); Flame* f = flame(&h->ray, at, 0.2f, 100);
            f->speed = (Vec){way.x * fast + sfrand(0.02f), way.y * fast, way.z * fast + sfrand(0.02f)}; f->grow = 0.04f; f->r = 192; f->g = 222;
        }
    }
    for (int i = 0; i < h->ray.count; i++) if (h->ray.flame[i].at.y < floor - 0.1f) h->ray.flame[i--] = h->ray.flame[--h->ray.count];
    if (!h->melts && h->ticks >= 8) {
        if (h->count == 0) { h->from = mine->pos.value; h->way = facing(mine, 1); h->ang = mine->ang; v3_x_v_add_v3(&h->from, &h->way, 1.35f); h->from.y = floor; }
        if (h->count < SPIKES) {
            MkObj* m = own_thing(h->me, "DA_5", 0x600B, 1); int i = h->count++;
            if (m) {
                m->pos.value = h->from; v3_x_v_add_v3(&m->pos.value, &h->way, 0.27f * i); m->ang = (Vec){0, h->ang.y + 3.14159f + 1.1781f, 0};
                h->spike[i] = m; h->spikes_life[i] = m->hdr.instance; h->size[i] = 1; h->wait[i] = 1.5f * i; mk_insert(&m->hdr, &aproc->pdata_list_b);
            }
        }
        if (!h->met && !h->him->state_flags.projectile_invulnerable && collide_cylinder_vs_plyr(h->me == g_game_info.plyr0.pdata ? &g_game_info.plyr1 : &g_game_info.plyr0, &h->from, &h->ang, 0.2f, 0.27f * h->count)) {
            h->met = 1; trial_state_collision_check(1, h->him->plyr_num);
            reaction_xfer_him(FROZEN, 0, 0); noise(213); noise(162);
        }
        if (h->ticks >= 8 + 31) h->melts = 1;
    }
    for (int i = 0; i < h->count; i++) {
        MkObj* m = MK_HDR_LIVE(h->spike[i], h->spikes_life[i]);
        if (m == 0) continue;
        left++;
        if (!h->melts || (h->wait[i] -= game_speed) > 0) continue;
        if ((h->size[i] -= along(0.04f)) <= 0) { h->spike[i] = 0; thing_gone(m); continue; }
        m->scale = (Vec){h->size[i], h->size[i], h->size[i]};
        Flame* f = flame(&h->steam, m->pos.value, 0.38f, 16); f->speed = (Vec){sfrand(0.02f), 0.05f + frand(0.03f), sfrand(0.02f)}; f->r = 178; f->g = 214;
    }
    cloud_tick(&h->ray); cloud_tick(&h->steam);
    return casts || !h->melts || left || h->steam.count || h->ray.count ? 1 : -1;
}
static void hill(void) {
    Hill* h = 0; MkProc* p = _create_mkproc_generic_nostack(TRA, 0x1F, p_hill, sizeof *h, &h);
    if (p == 0 || h == 0) return;
    memset(&h->his_proc, 0, sizeof *h - offsetof(Hill, his_proc));
    h->his_proc = plyr_pdata->player_proc_latch.proc; h->his_proc_life = plyr_pdata->player_proc_latch.instance; h->him = plyr_pdata->his_plyr_pdata; h->his_obj = plyr_pdata->his_obj;
    h->me = plyr_pdata; h->obj = plyr_obj; h->life = plyr_obj->hdr.instance; h->anim = plyr_anim_pdata; h->anim_life = plyr_anim_pdata->hdr.instance;
    flames_start(&h->hdr, &h->ray, h->a, RAY, art_slot(), "DA_17", 0, 0, 1, 1, -2000);
    flames_start(&h->hdr, &h->steam, h->b, STEAM, art_slot(), "DA_SPARK", 64, 16, 16, 1, -2000);
}

enum { FROZEN_FLOOR = 240, COLD = 480 };
typedef struct Slide { MkHdr hdr; MkObj* obj; unsigned int life; int ticks; Cloud ice, cold; Flame a[FROZEN_FLOOR], b[COLD]; } Slide;
static float p_slide(void) {
    Slide* s = (Slide*)pdata_of_proc(aproc);
    if (MK_HDR_LIVE(s->obj, s->life) == 0) return -1;
    const RwMatrix* m = s->obj->field_24;
    if (s->ticks < 40) for (int foot = 10; foot < 12; foot++) {
        Vec at; get_bone_world_pos(s->obj, foot, &at);
        for (int i = -1; i < 2; i++) { Vec by = plus(at, turned(m, 0.15f * i, 0, 0)); by.y = g_game_info.ground_height + 0.001f; flame(&s->ice, by, 0.75f, 60)->angle = 0; }
        if (s->ticks < 30) for (int i = 0; i < 8; i++) { Flame* f = flame(&s->cold, around(at, 0.12f), 0.28f, 60); f->speed = around((Vec){0, 0, 0}, 0.012f); }
    }
    s->ticks++;
    for (int i = 0; i < s->ice.count; i++) { Flame* f = &s->ice.flame[i]; float a = f->age; f->size = 0.75f - 0.375f * a / 60; f->alpha = a < 24 ? 76 * (1 - a / 24) : 2; }
    for (int i = 0; i < s->cold.count; i++) {
        Flame* f = &s->cold.flame[i]; float a = f->age; f->speed.y += along(0.0003f);
        f->size = a < 18 ? 0.28f : 0.28f * (61 - a) / 43; f->alpha = a < 18 ? 30 : a < 30 ? 30 * (30 - a) / 12 : 2;
    }
    cloud_tick(&s->ice); cloud_tick(&s->cold);
    return s->ticks < 40 || s->ice.count || s->cold.count ? 1 : -1;
}
static void slide_leaves_ice(void) {
    Slide* s = 0;
    if (_create_mkproc_generic_nostack(0xA046, 0x1F, p_slide, sizeof *s, &s) == 0 || s == 0) return;
    s->obj = plyr_obj; s->life = plyr_obj->hdr.instance; s->ticks = 0;
    flames_start(&s->hdr, &s->ice, s->a, FROZEN_FLOOR, art_slot(), "DA_19", 0, 0, 1, 1, -2000); cloud_flat(&s->ice);
    flames_start(&s->hdr, &s->cold, s->b, COLD, art_slot(), "DA_20", 0, 0, 1, 1, -2000);
}
float frost_slide(void) {
    int low = randu0(100) < 50;
    trial_increment_state_value(plyr_pdata->plyr_num, low ? 6 : 7, 0); plyr_pdata->block_requirement = !low;
    noise(211);
    trial_register_attack(plyr_pdata->plyr_num, 3, 0x33);
    ejb_call(3);
    init_ground_move();
    plyr_obj->flags.face_opponent = 0;
    attack_to_frame_x(plyr_pdata->animation_data[0], 10, 0.1f, 0.8f, 1, 0x10000, 0x80008, 3);
    ani_col_abort(16, 8, 1, 0.2f, SLID_INTO, 0.08f * HIT, 4);
    if (plyr_pdata->collision_result == 2) {
        set_my_state(0x4206);
        stop_me();
        plyr_anim_pdata->field_60 = 0;
        blend_to_stance(0.05f);
        rest(30);
        disable_this_move_exec(0x1212, 40);
        return go(j_exit);
    }
    plyr_obj->flags.face_opponent = 0;
    ani_to_end();
    rotate_towards_him(0.2f);
    disable_this_move_exec(0x1212, 40);
    return go(j_exit_blend_stance);
}
static void computer_slide(void) { go(frost_slide); }

enum { MIST = 360 };
typedef struct Mist { MkHdr hdr; MkObj* obj; unsigned int life; PlyrPdata* me; Cloud cloud; Flame flames[MIST]; } Mist;
static float p_mist(void) {
    Mist* m = (Mist*)pdata_of_proc(aproc);
    if (MK_HDR_LIVE(m->obj, m->life) == 0) return -1;
    if (m->me->state != 0x4200 && m->me->state != 0x4203 && !m->obj->flags.hidden) {
        RwMatrix head = bone_frame(m->obj, 16); const RwMatrix* b = &head;
        for (int i = 0; i < 5; i++) {
            Vec by = around((Vec){0, 0, 0}, 0.07f), at = plus(*(Vec*)&b->pos, turned(b, by.x, fabsf(by.y) + 0.15f, -fabsf(by.z)));
            Flame* f = flame(&m->cloud, at, 0.1f, 70); f->speed = turned(b, sfrand(0.0025f), frand(0.004f), -frand(0.007f)); f->r = f->g = f->b = 200;
        }
    }
    for (int i = 0; i < m->cloud.count; i++) {
        Flame* f = &m->cloud.flame[i]; float a = f->age; f->speed.y -= along(0.0002f);
        f->size = 0.1f * (1 - a / 71); f->alpha = a < 11 ? 3 + 100 * a / 11 : 3 + 100 * (1 - (a - 10) / 61);
    }
    cloud_tick(&m->cloud);
    return 1;
}
static void mist(void) {
    Mist* m = 0;
    if (_create_mkproc_generic_nostack(0xA047, 0x1F, p_mist, sizeof *m, &m) == 0 || m == 0) return;
    m->obj = plyr_obj; m->life = plyr_obj->hdr.instance; m->me = plyr_pdata;
    flames_start(&m->hdr, &m->cloud, m->flames, MIST, art_slot(), "DA_MIST", 0, 0, 1, 1, -1000);
}

/* ---- Nitara spits a ball of blood ---- */

static void ball_moves(Tra* t) {
    if (t->state == WAITS) {
        if (t->ticks < 2) return;
        MkObj* mine = t->obj; RwMatrix head = bone_frame(mine, 16); const RwMatrix* b = &head;
        t->state = FLIES; t->life = 120; t->speed = facing(mine, 0.13f); noise(336);
        flame(&t->ball, t->at, 0.1f, 1000); t->ball.flame->r = t->ball.flame->g = t->ball.flame->b = 100;
        for (int i = 0; i < 20; i++) { Flame* f = flame(&t->fire, around(t->at, 0.02f), 0.07f + frand(0.07f), 100); f->speed = turned(b, sfrand(0.04f), frand(0.14f), frand(0.02f)); f->falls = 1; }
    }
    if (t->ball.count) {
        flies(t); t->ball.flame->at = t->at; if ((t->ball.flame->size += along(0.02f)) > 0.4f) t->ball.flame->size = 0.4f;
        if (t->ticks > 6) for (int i = 0; i < 10; i++) {
            Vec by = around((Vec){0, 0, 0}, 0.1f), at = t->at; v3_x_v_add_v3(&at, &t->speed, -1.5f);
            Flame* f = flame(&t->fire, plus(at, by), 0.09f, 120); f->speed = (Vec){-0.1f * by.x, -0.1f * by.y, -0.1f * by.z}; f->falls = randu0(100) < 2;
            if (f->falls) f->speed.y = -0.01f;
        }
    }
    for (int i = 0; i < t->fire.count; i++) {
        Flame* f = &t->fire.flame[i];
        if (!f->falls) { if ((f->alpha -= along(20)) < 30) t->fire.flame[i--] = t->fire.flame[--t->fire.count]; continue; }
        f->speed.y -= along(t->ball.count ? 0.005f : 0.008f);
        if (f->at.y > g_game_info.ground_height) continue;
        if (randu0(100) < 20 && over_floor(&f->at)) { Vec at = {f->at.x, g_game_info.ground_height + 0.01f, f->at.z}; spawn_bld_splat("blpuddle", t->me, &at); }
        t->fire.flame[i--] = t->fire.flame[--t->fire.count];
    }
}
static void ball_bursts(Tra* t) {
    t->life = 65; t->ball.count = 0;
    for (int i = 0; i < 100; i++) { Flame* f = flame(&t->fire, t->at, 0.15f, 100); f->speed = (Vec){sfrand(0.1f), 0.05f + sfrand(0.15f), sfrand(0.1f)}; f->falls = 1; }
}
static void blood_ball(void) {
    Tra* t = throws(16, PROJECTILE_HIT, 0.15f, 0.12f, 120, 0, ball_moves);
    if (t == 0) return;
    t->duckable = 1; t->bursts = ball_bursts;
    tra_flames(t, "DA_10", 64, 16, 16, 2, "DA_5");
}

/* ---- Quan Chi's skull, that bites for a while ---- */

enum { FLAMES = 160, FUMES = 72, BITS = 130, BLOOD = 280 };
typedef struct Skull {
    MkHdr hdr; Tra* tra; unsigned int tra_life; PlyrPdata* me; MkObj *model, *his; unsigned int model_life, his_life; PlyrPdata* him;
    int phase, there; float left, ticks, bursts, gone; Vec speed; Cloud fire, fumes, bits, blood; Flame a[FLAMES], b[FUMES], c[BITS], d[BLOOD];
} Skull;
enum { WITH_TRA, TO_HIM, BITES, OFF, GONE };
static float turn_to(Vec way) { return atan2f(way.x, way.z); }
static float p_skull(void) {
    Skull* s = (Skull*)pdata_of_proc(aproc); MkObj *m = MK_HDR_LIVE(s->model, s->model_life), *his = MK_HDR_LIVE(s->his, s->his_life); Tra* t = MK_HDR_LIVE(s->tra, s->tra_life);
    if (m == 0) return -1;
    s->ticks += game_speed;
    if (s->phase == WITH_TRA) {
        if (t) m->pos.value = t->at;
        if (t && t->state == SPENT) {
            if (t->blocked || his == 0) { Vec way = bounces(&t->at, 15, 0, &s->there); scale_v3(&s->speed, &way, 0.14f); s->phase = OFF; m->ang = (Vec){0, turn_to(way), 0}; }
            else { s->phase = TO_HIM; s->left = 3; s->bursts = 11; if (s->speed.x == 0 && s->speed.z == 0) s->speed = t->speed; }
        } else if (t == 0 || t->state != WAITS) s->speed = t ? t->speed : s->speed;
        if (t == 0) s->phase = s->speed.x == 0 && s->speed.z == 0 ? GONE : OFF;
    } else if (his == 0) s->phase = OFF;
    if (s->phase == TO_HIM) {
        Vec at; get_bone_world_pos(his, 9, &at);
        m->pos.value.x += 0.5f * (at.x - m->pos.value.x); m->pos.value.z += 0.5f * (at.z - m->pos.value.z);
        if ((s->left -= game_speed) <= 0) { s->phase = BITES; s->left = 70; }
    } else if (s->phase == BITES) {
        Vec offset = {0, 0, 0.32f}, at; get_bone_offset_world_pos(his, 9, &offset, &at);
        m->pos.value.x = at.x; m->pos.value.z = at.z;
        Vec way = {his->pos.value.x - at.x, 0, his->pos.value.z - at.z}; m->ang.y = turn_to(way);
        Vec l, r; const RwMatrix* b = his->field_24; get_bone_world_pos(his, 17, &l); get_bone_world_pos(his, 15, &r);
        for (int i = 0; i < 6; i++) {
            Vec by; interp_v3(&by, &l, &r, 0.5f + sfrand(0.1f)); by = plus(by, turned(b, sfrand(0.1f), -0.1f + sfrand(0.1f), 0.15f));
            flame(&s->blood, by, 0.1f, 120)->speed = turned(b, sfrand(0.08f), sfrand(0.08f), frand(0.03f));
        }
        if ((s->left -= game_speed) <= 0) { plyr_bleed_large_ext(s->him, 9, s->him); s->phase = OFF; }
    } else if (s->phase == OFF) {
        v3_x_v_add_v3(&m->pos.value, &s->speed, game_speed); m->ang.y = turn_to(s->speed); passes_camera(&s->there, &m->pos.value);
        if (sqrtf(m->pos.value.x * m->pos.value.x + m->pos.value.z * m->pos.value.z) > 18 || (s->gone += game_speed) > 160) s->phase = GONE;
    }
    if (s->phase == GONE) m->flags.hidden = 1;
    else {
        m->flags.transform_dirty = 1; update_mkobj(m);
        RwMatrix b = *m->field_24; b.right = (RwV3d){gxMathCos(m->ang.y), 0, -gxMathSin(m->ang.y)}; b.at = (RwV3d){gxMathSin(m->ang.y), 0, gxMathCos(m->ang.y)}; b.up = (RwV3d){0, 1, 0};
        for (int i = 0; i < 10; i++) { Flame* f = flame(&s->fire, plus(m->pos.value, turned(&b, sfrand(0.15f), sfrand(0.1f) + sfrand(0.1f), -0.1f - frand(0.1f))), 0.2f + frand(0.15f), 60); f->grow = -0.01f; }
        if (s->ticks > 20) { Flame* f = flame(&s->fumes, plus(m->pos.value, turned(&b, sfrand(0.08f), sfrand(0.1f), -0.1f - frand(0.08f))), 0.2f, 100); f->alpha = 150; f->speed.y = 0.005f + frand(0.015f); f->grow = 0.05f; }
    }
    if (s->bursts > 0) { if (s->bursts > 8 || s->bursts <= 3) for (int i = 0; i < 20; i++) flame(&s->bits, m->pos.value, 0.1f + frand(0.15f), 60)->speed = around((Vec){0, 0, 0}, 0.1f); s->bursts -= game_speed; }
    for (int i = 0; i < s->fire.count; i++) if (s->fire.flame[i].size < 0.05f) s->fire.flame[i].grow = 0;
    for (int i = 0; i < s->fumes.count; i++) if (s->fumes.flame[i].size >= 0.5f) s->fumes.flame[i].grow = 0;
    cloud_fades(&s->fire, 15, 25); cloud_fades(&s->fumes, 2, 12); cloud_fades(&s->bits, 15, 12); drops(&s->blood, s->him, 0.005f, 5);
    cloud_tick(&s->fire); cloud_tick(&s->fumes); cloud_tick(&s->bits); cloud_tick(&s->blood);
    return s->phase != GONE || s->fire.count || s->fumes.count || s->bits.count || s->blood.count ? 1 : -1;
}
static void skull_moves(Tra* t) { if (t->state == WAITS) { if (t->ticks < 2) return; t->state = FLIES; t->life = 100; t->speed = facing(t->obj, 0.14f); } if (t->state != SPENT) flies(t); }
static void skull_lands(Tra* t) { t->life = 4; }
static void skull(void) {
    noise(140);
    Tra* t = throws(am_i_flipped() ? 0x1B : 0x1A, SKULL_BITES, 0.13f, 0.1f, 100, 0, skull_moves);
    if (t == 0) return;
    t->duckable = 1; t->bursts = skull_lands;
    Vec l, r; get_bone_world_pos(plyr_obj, 26, &l); get_bone_world_pos(plyr_obj, 27, &r); midpoint_v3(&t->at, &l, &r);
    Skull* s = 0; MkProc* p = _create_mkproc_generic_nostack(0xA048, 0x20, p_skull, sizeof *s, &s);
    if (p == 0 || s == 0) return;
    memset(&s->tra, 0, sizeof *s - offsetof(Skull, tra));
    MkObj* m = own_thing(plyr_pdata, "DA_1", 0x600B, 0.6f);
    if (m == 0) return;
    s->tra = t; s->tra_life = t->hdr.instance; s->me = plyr_pdata; s->him = plyr_pdata->his_plyr_pdata; s->his = plyr_pdata->his_obj; s->his_life = s->his->hdr.instance;
    s->model = m; s->model_life = m->hdr.instance; m->pos.value = t->at; m->ang = (Vec){0, plyr_obj->ang.y, 0}; mk_insert(&m->hdr, &p->pdata_list_b);
    flames_start(&s->hdr, &s->fire, s->a, FLAMES, art_slot(), "DA_5", 128, 32, 16, 1, -1000);
    flames_start(&s->hdr, &s->fumes, s->b, FUMES, art_slot(), "DA_6", 128, 32, 16, 2, -1000);
    flames_start(&s->hdr, &s->bits, s->c, BITS, art_slot(), "DA_7", 128, 32, 16, 2, -1000);
    flames_start(&s->hdr, &s->blood, s->d, BLOOD, get_shared_art_section_for_plyr_pdata(plyr_pdata), "DA_12", 64, 16, 16, 1, -1000);
}

#include "deadly_moves_later.h"
#include "deadly_moves_last.h"
#include "deadly_moves_both.h"
#include "deadly_moves_boss.h"

/* ---- which number is which ---- */

/* What a fighter has on him when nobody plays him, on the tower and the chess board. */
const char* deadly_worn(const PlyrInfo* who, MkObj* body) {
    int on_head = outfit_look(who) == LOOK_DEADLY_2;
    if (who->player_index == JAX) return "mkda_jax_gun_back_desc";
    if (who->player_index == DRAHMIN) return "mask_desc";
    if (who->player_index == DA_SCORPION) return "spear_hip_desc";
    if (who->player_index != KUNG_LAO) return 0;
    if (body) hair(body, on_head);
    return on_head ? "hat_head_desc" : "hat_chest_desc";
}
static void holds(const char* place) { WeaponDefinition* d = gun_place(place); if (d) load_aux_weapon(d); }
int deadly_moves(int n) {
    static const struct { int fighter, number; void (*what)(void); } calls[] = {
        {KUNG_LAO, 200 + 14, hat_throw}, {CAGE, 22, cage_zap}, {CAGE, 37, cage_taunt}, {CAGE, 200 + 15, cage_shadow}, {CAGE, 200 + 16, cage_uppercut}, {SONYA, 24, sonya_kiss}, {SONYA, 200 + 21, sonya_kick},
        {KITANA, 27, fans_throw}, {KITANA, 28, wind_lifts}, {FROST, 3, slide_leaves_ice}, {FROST, 26, hill}, {FROST, 102, computer_slide}, {NITARA, 18, blood_ball}, {NITARA, 200 + 5, blood_ball}, {QUAN_CHI, 200 + 13, skull},
        {DRAHMIN, 16, swarm_ball}, {DRAHMIN, 109, quake}, {KANO, 103, computer_ball}, {KANO, 104, computer_ray},
        {MAVADO, 6, rope_out_l}, {MAVADO, 7, rope_out_r}, {MAVADO, 8, rope_in_l}, {MAVADO, 9, rope_in_r}, {MAVADO, 107, computer_switch}, {REPTILE, 11, reptile_roll}, {REPTILE, 19, reptile_spit},
        {CYRAX, 200 + 6, bomb_far}, {CYRAX, 200 + 7, bomb_near}, {CYRAX, 45, door}, {CYRAX, 46, door}, {CYRAX, 105, computer_spin}, {CYRAX, 106, computer_saw}, {HSU_HAO, 21, hao_claps}, {HSU_HAO, 5000, hao_flings}, {HSU_HAO, 108, computer_stomp},
        {DA_SCORPION, 2, summoned_hits}, {DA_SCORPION, 48, scorpion_says}, {DA_SCORPION, 110, computer_spear}, {DA_SCORPION, 200 + 8, flame_kick}, {DA_SCORPION, 4000 + 4, summoned_fire},
        {DA_SUBZERO, 34, propels}, {DA_SUBZERO, 111, computer_ice}, {DA_SUBZERO, 112, computer_shaker}, {DA_SUBZERO, 200 + 3, surfs}, {DA_SUBZERO, 3000 + 12, slides_on_ice},
        {DA_RAIDEN, 200 + 9, lit_touch}, {DA_RAIDEN, 200 + 10, bolt}, {DA_RAIDEN, 200 + 11, lit_self}, {DA_RAIDEN, 200 + 12, lit_throw},
        {DA_KENSHI, 4, mind_slam}, {DA_KENSHI, 113, computer_push}, {DA_KENSHI, 114, computer_throw}, {DA_KENSHI, 200 + 17, mind_glows}, {DA_LIMEI, 20, star},
        {DA_BORAICHO, 0, stomp_hits}, {DA_BORAICHO, 17, puddle}, {DA_BORAICHO, 200 + 0, sick}, {DA_BORAICHO, 200 + 1, belly_dust}, {DA_BORAICHO, 4000 + 3, stomp_dust}};
    int who = plyr_pdata->character_id;
    if ((who == MOLOCH || his_pdata && his_pdata->character_id == MOLOCH && n == 200 + 26) && moloch_moves(n)) return 1;
    if (n == STARTS && who == KUNG_LAO) { holds(hat_place(plyr_pdata)); hair(plyr_obj, outfit_look(plyr_pdata->plyr_info) == LOOK_DEADLY_2); return 1; }
    if (n == STARTS && who == FROST) { mist(); return 1; }
    if (n == STARTS && who == DA_SUBZERO) { chill(); return 1; }
    if (n == STARTS && who == DRAHMIN) { holds("mask_desc"); swarm(); return 1; }
    if (n == STARTS && who == CYRAX) { holds(arm_place(plyr_pdata->plyr_info)); chest(); return 1; }
    if (n == STARTS && who == HSU_HAO) { heart(); return 1; }
    if (n == STARTS && who == KANO) { eye(); return 1; }
    if (n == STARTS && who == DA_SCORPION) { holds("spear_hip_desc"); return 1; }
    for (int i = 0; i < (int)(sizeof calls / sizeof *calls); i++) if (calls[i].fighter == who && calls[i].number == n) { calls[i].what(); return 1; }
    if (n == 200 + 11 && his_pdata->character_id == DA_RAIDEN) { body_from(get_shared_art_section_for_plyr_pdata(his_pdata), plyr_obj, SPARKLES, 3, 20); return 1; }      /* whom he rams */
    return 0;
}
