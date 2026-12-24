/* Special moves of the fighters from Deadly Alliance that were code there and not only a script: what flies, burns and glows, with that game's numbers. */
#include "deadly_own.h"
#include "outfits.h"
#include "game/ncs.h"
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

enum { HAT_AWAY = 100, BRIM = 20 };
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
    hat_to(t->me, hat, hat_place(t->me)); hair(mine, outfit_look(t->me->plyr_info) == LOOK_DEADLY_2);
    t->thing = 0;
}
static void hat_brim(Tra* t, MkObj* hat, float size, float alpha, float fast) {
    const RwMatrix* m = hat->field_24;
    for (int i = 0; i < BRIM; i++) {
        float a = frand(6.2831853f), x = 0.3f * gxMathCos(a), z = 0.3f * gxMathSin(a);
        Vec by = {m->right.x * x + m->at.x * z, m->right.y * x + m->at.y * z, m->right.z * x + m->at.z * z}, at = {t->at.x + by.x, t->at.y + by.y, t->at.z + by.z};
        Flame* f = flame(&t->fire, at, size, 60); f->r = f->g = f->b = 150; f->alpha = alpha; f->speed = (Vec){by.x * fast, by.y * fast, by.z * fast};
    }
}
static void hat_leaves(Tra* t) {
    MkObj* hat = hat_of(t);
    t->state = FLIES; t->life = 200; t->radius = 0.3f; t->speed = facing(t->obj, 0.2f);
    if (hat) {
        t->at = *(Vec*)&hat->field_24->pos;
        plyr_aux_weapon_release(t->me);
        t->me->aux_weapon_latch.obj = 0;
        hat->flags.airborne = 1; hat->ang = (Vec){0, t->obj->ang.y, 0}; hat->flags.transform_dirty = 1;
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
        if (t->left > 0) { t->left--; hat_brim(t, hat, 0.4f, 255, 0.2f); }
        if (t->fall > 0 && dist_v3_to_v3(&t->at, &camera_obj->pos.value) < 1) { t->fall = 0; noise(425); }
        cloud_fades(&t->fire, 5, 15);
    } else { cloud_fades(&t->fire, 20, 30); hat_brim(t, hat, 0.2f, 255, 0); }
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
    tra_flames(t, "DA_SPARK", 64, 16, 16, 1, 0);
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

/* ---- which number is which ---- */

/* What a fighter has on him when nobody plays him, on the tower and the chess board. */
const char* deadly_worn(const PlyrInfo* who, MkObj* body) {
    int on_head = outfit_look(who) == LOOK_DEADLY_2;
    if (who->player_index == JAX) return "mkda_jax_gun_back_desc";
    if (who->player_index != KUNG_LAO) return 0;
    if (body) hair(body, on_head);
    return on_head ? "hat_head_desc" : "hat_chest_desc";
}
static void holds(const char* place) { WeaponDefinition* d = gun_place(place); if (d) load_aux_weapon(d); }
int deadly_moves(int n) {
    static const struct { int fighter, number; void (*what)(void); } calls[] = {
        {KUNG_LAO, 200 + 14, hat_throw}, {CAGE, 22, cage_zap}, {CAGE, 37, cage_taunt}, {CAGE, 200 + 15, cage_shadow}, {CAGE, 200 + 16, cage_uppercut}, {SONYA, 24, sonya_kiss}, {SONYA, 200 + 21, sonya_kick}};
    int who = plyr_pdata->character_id;
    if (n == STARTS && who == KUNG_LAO) { holds(hat_place(plyr_pdata)); hair(plyr_obj, outfit_look(plyr_pdata->plyr_info) == LOOK_DEADLY_2); return 1; }
    for (int i = 0; i < (int)(sizeof calls / sizeof *calls); i++) if (calls[i].fighter == who && calls[i].number == n) { calls[i].what(); return 1; }
    return 0;
}
