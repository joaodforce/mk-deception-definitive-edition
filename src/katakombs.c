/* Frozen Katakombs: what its makers had not got to before they left it out. The disc has both floors, the hundred pieces that the
   upper one breaks into and the worm below, but no script that does anything with them. The way down follows the Slaughterhouse's
   own script: the first strong blow upwards cracks the ice where the victim lands, the next one breaks it. */
#include "deadly_own.h"
#include "stages.h"
#include "flames.h"
#include "game/bgnd.h"
#include "runtime/cam_shake.h"
#include "runtime/mk_plugins.h"
#include "native.h"
#include <stdio.h>
#include <stdlib.h>
extern NativeMesh* native_mesh(RpGeometry* geometry);
#include "rw/rwframe.h"

extern RwMatrix* RwMatrixRotate(RwMatrix* m, const RwV3d* axis, float degrees, int how);
extern void bgnd_swap_level(int level), bgnd_level_transition_start(void), bgnd_level_transition_end(void), bgnd_takeover_plyr(PlyrInfo* player), bgnd_restore_player(void);
extern void bgnd_reset_players_animation_height(void), run_reaction_cleanup_function(PlyrPdata* p), xfer_player_proc(MkProc* p, MkProcEntryFn next);
extern void bgnd_hide_sobj(unsigned int id), bgnd_unhide_sobj(unsigned int id), bgnd_launch_plyr_up_and_forward(float ground, float gravity, float up, float forward, int duration, float damping, int animation);
extern void camera_runs(void (*what)(void)), camera_set_attacker(MkObj* o), camera_set_victim(MkObj* o), hide_atomic(RpAtomic* a), unhide_atomic(RpAtomic* a);
extern void bgnd_current_rx_set_info(int id, float value), ck_rumble_controller(int player, int strength, int ticks);
extern int exec_tick_ctr;
extern void native_lamp_color(int lamp, float red, float green, float blue);
extern void set_background_color(int red, int green, int blue, int alpha);
extern float r_call_script_function(void);
extern void* get_animation(int id);

enum { FIRST = 70, LAST = 172, PIECES = LAST - FIRST + 1, BELOW = 13, UPPER = 0, LOWER = 1, STAGE_PROC = 0x3061, EDGE = 0x29 };
#define DEPTH 20.0f
static const float MIDDLE = 7.5f, HOLE = 2.7f;
typedef struct Piece { MkSobj* part; RwMatrix rest; Vec middle, at, speed, axis; float turn, turning; int waits, state; } Piece;       /* state: 1 it lies crooked, 2 it falls, 3 it is gone */
static struct {
    int on, cracks, landing, waits, alone;         /* landing: player + 1 whose back is about to crack the ice */
    Piece piece[PIECES];
    MkSobj* below[BELOW]; RwMatrix rest[BELOW];      /* what the lower floor borrows */
    RpAtomic *bowl, *sky[4]; int skies;     /* the lights that the upper floor mirrors; the sky with its mountains */
} k;

int katakombs_on(void) { return k.on; }

/* ---- what is heard and what flies about ---- */
/* From the disc too: Sub-Zero's ice as it bursts, and the Beetle Lair's thunder of stone. */
extern unsigned int mslBankPlayVolPanPitch(void* bank, int id, int track, int priority, float volume, float pan, float pitch, unsigned int flags);
extern void sound_of_setting(int which, float share);
static void *ice_sounds, *cave_sounds;
enum { ICE_CRACKS = 12, ICE_BREAKS = 15, ICE_TINKLES = 16, CAVE_THUNDERS = 8 };
static unsigned int sounds(void* bank, int id, float volume, float pitch) {
    if (bank == 0) return 0;
    sound_of_setting(3, volume);
    return mslBankPlayVolPanPitch(bank, id, -1, 0x20, volume * game_settings.volume[3], 0, pitch, 0);
}

enum { ARENA_PICTURES = 0x2001E, PUFFS = 40, CHIPS = 90 };
typedef struct Air { MkHdr hdr; Cloud puffs, chips; Flame puff[PUFFS], chip[CHIPS]; } Air;       /* of the stage's process */
static Air* air;
static void dust(Vec at, float wide, int many, float up) {        /* snow in a cloud, and bits of ice that jump out of it */
    if (air == 0) return;
    for (int i = 0; i < many; i++) {
        Flame* f = flame(&air->puffs, (Vec){at.x + sfrand(wide), at.y + 0.1f + frand(0.2f), at.z + sfrand(wide)}, 0.5f + frand(0.5f), 70);
        f->alpha = 110; f->fade = 0.96f; f->grow = 0.012f; f->speed = (Vec){sfrand(0.015f), 0.004f + frand(0.012f), sfrand(0.015f)}; f->r = 190; f->g = 215; f->b = 240;
    }
    for (int i = 0; i < many * 3; i++) {
        Flame* f = flame(&air->chips, (Vec){at.x + sfrand(wide), at.y + 0.05f, at.z + sfrand(wide)}, 0.03f + frand(0.05f), 90);
        f->speed = (Vec){sfrand(0.045f), up * (0.4f + frand(1)), sfrand(0.045f)}; f->falls = 1; f->r = 200; f->g = 230; f->b = 255;
    }
}
static void air_tick(void) {
    float floor = g_game_info.ground_height;
    for (int i = 0; i < air->chips.count; i++) { Flame* f = &air->chips.flame[i]; f->speed.y -= 0.004f * game_speed;
        if (f->at.y < floor + 0.02f && f->at.y > floor - 0.3f && f->speed.y < 0) { f->speed.y *= -0.3f; f->speed.x *= 0.6f; f->speed.z *= 0.6f; } }
    cloud_tick(&air->puffs); cloud_tick(&air->chips);
}

/* ---- the ice ---- */
static void place_part(MkSobj* s, const RwMatrix* rest, const Vec* middle, const Vec* at, const Vec* axis, float turn) {      /* turned about its own middle, and that moved by `at` */
    RwMatrix m, whole; RwV3d back = {-middle->x, -middle->y, -middle->z}, to = {middle->x + at->x, middle->y + at->y, middle->z + at->z};
    RwMatrixRotate(&m, (const RwV3d*)axis, turn, 0);
    m.pos.x = back.x * m.right.x + back.y * m.up.x + back.z * m.at.x + to.x;
    m.pos.y = back.x * m.right.y + back.y * m.up.y + back.z * m.at.y + to.y;
    m.pos.z = back.x * m.right.z + back.y * m.up.z + back.z * m.at.z + to.z;
    RwMatrixMultiply(&whole, rest, &m); RwFrameTransform(s->atomic->object.parent, &whole, 0);
}
static void show_piece(Piece* p) { place_part(p->part, &p->rest, &p->middle, &p->at, &p->axis, p->turn); }
static void whole_again(void) {
    k.cracks = k.landing = 0;
    for (int i = 0; i < PIECES; i++) if (k.piece[i].part) {
        Piece* p = &k.piece[i]; p->at = p->speed = (Vec){0, 0, 0}; p->axis = (Vec){0, 1, 0}; p->turn = p->turning = 0; p->state = p->waits = 0;
        show_piece(p); unhide_sobj(p->part);
    }
}
static float away(const Piece* p, const Vec* from) { float x = p->middle.x - from->x, z = p->middle.z - from->z; return sqrtf(x * x + z * z); }

/* The pieces round there sink a little and stay crooked. */
static void crack(const Vec* at) {
    k.cracks++;
    for (int i = 0; i < PIECES; i++) { Piece* p = &k.piece[i]; float d = p->part ? away(p, at) : 9; if (d > 2.4f || p->state) continue;
        float much = 1 - d / 3;
        p->state = 1; p->axis = (Vec){at->z - p->middle.z + 0.01f, 0, p->middle.x - at->x}; normalize_v3(&p->axis);
        p->turn = (2.5f + frand(2)) * much; p->at.y = -(0.05f + frand(0.05f)) * much; show_piece(p);
    }
    sounds(ice_sounds, ICE_CRACKS, 0.8f, 0.85f); shake_camera(3, 0.03f); dust((Vec){at->x, g_game_info.ground_height, at->z}, 0.9f, 12, 0.07f);
}
/* They fall: first those under the victim. Never the one that the attacker stands on. */
static void breaks(const Vec* at, const Vec* spare) {
    for (int i = 0; i < PIECES; i++) { Piece* p = &k.piece[i]; float d = p->part ? away(p, at) : 9; if (d > HOLE + sfrand(0.5f) || away(p, spare) < 1.1f || p->state > 1) continue;
        p->state = 2; p->waits = (int)(d * 5 + frand(4)); p->speed = (Vec){(p->middle.x - at->x) * 0.004f, -0.01f - frand(0.02f), (p->middle.z - at->z) * 0.004f};
        p->axis = (Vec){sfrand(1), sfrand(0.3f), sfrand(1)}; normalize_v3(&p->axis); p->turning = 1 + frand(2.5f);
    }
}
static void pieces(void) {
    for (int i = 0; i < PIECES; i++) { Piece* p = &k.piece[i]; if (p->state != 2) continue;
        if (p->waits > 0) { p->waits--; continue; }
        p->speed.y -= 0.005f * game_speed; v3_x_v_add_v3(&p->at, &p->speed, game_speed); p->turn += p->turning * game_speed; show_piece(p);
        if (p->at.y < -DEPTH - 0.6f) { p->state = 3; hide_sobj(p->part); }
    }
}

/* ---- the stage ---- */
/* The disc has no ground for the lower floor, and gaps in its walls to the north and the south. Its flames burn there just as above, and
   the upper floor's walls fit to the centimetre: so it was to have the same. Nobody sees both at once. */
enum { SLAB = 190 };
static const unsigned char below[BELOW] = {40, 41, 42, 60, SLAB, SLAB + 1, SLAB + 2, SLAB + 3, SLAB + 4, SLAB + 5, SLAB + 6, SLAB + 7, SLAB + 8};
static int in_the_middle(const Vec* at) { return at->x * at->x + at->z * at->z < MIDDLE * MIDDLE; }
static int katakombs_warns(void) { return k.on && k.cracks && g_game_info.active_level == UPPER; }
static float p_stage(void) {
    if (k.landing) { PlyrInfo* who = k.landing == 1 ? &g_game_info.plyr0 : &g_game_info.plyr1; Vec at;
        if (k.waits > 0) k.waits--;
        else if (who->mirror_a) { get_bone_world_pos(who->mirror_a, 0, &at); if (at.y < g_game_info.ground_height + 0.3f) { k.landing = 0; crack(&at); } }
    }
    pieces(); air = (Air*)apdata; if (air) air_tick();
    int thin = katakombs_warns();        /* the light by the life bar: here the next strong blow does more than hurt */
    for (int i = 0; i < 2; i++) { PlyrInfo* p = i ? &g_game_info.plyr1 : &g_game_info.plyr0; if (p->mirror_a) p->fighting_lights.green_trigger = thin && in_the_middle(&p->mirror_a->pos.value); }
    return 1;
}
static RpAtomic* look(RpAtomic* a, void* unused) {
    const NativeMesh* m = native_mesh(a->geometry); int id = MK_ATOMIC_PLUGIN(a)->flags & 0xFFF;
    const RpMaterialList* l = &a->geometry->matList;
    const char* name = l->numMaterials && l->materials[0]->texture ? l->materials[0]->texture->name : "";
    if (!strcmp(name, "KK_Reflection")) k.bowl = a;
    if (!strcmp(name, "KK_Sky") && k.skies < 4) k.sky[k.skies++] = a;
    if (id < FIRST || id > LAST || m == 0) return a;
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
    const RwMatrix* w = RwFrameGetLTM(a->object.parent);
    for (unsigned int i = 0; i < m->vertex_count; i++) for (int c = 0; c < 3; c++) { const float* v = m->vertices[i].pos;
        float at = v[0] * (&w->right.x)[c] + v[1] * (&w->up.x)[c] + v[2] * (&w->at.x)[c] + (&w->pos.x)[c]; lo[c] = fminf(lo[c], at); hi[c] = fmaxf(hi[c], at); }
    k.piece[id - FIRST].rest = *w;
    k.piece[id - FIRST].middle = (Vec){(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2};
    return a;
}
/* The lower floor's walls are open to the east and the west, where the ice ends over the abyss. Nobody walks off it, as in The Pit. */
static void edge(float x) {
    CollisionShape s; float z = x > 0 ? 5.4f : -5.4f, foot = -DEPTH - 0.5f, top = -DEPTH + 5;
    memset(&s, 0, sizeof s); s.type = 4;
    s.quad.vertices[0].value = (Vec){x, foot, z}; s.quad.vertices[1].value = (Vec){x, foot, -z}; s.quad.vertices[2].value = (Vec){x, top, -z}; s.quad.vertices[3].value = (Vec){x, top, z};
    add_shape_to_background_obstacle_list(&s, EDGE);
}
static void tell_walls(void) {
    for (MkPtr* l = constrain_info.obstacles; l; l = l->next) { ArenaObstacle* o = (ArenaObstacle*)l->hdr;
        for (MkPtr* c = o->shapes; c; c = c->next) { CollisionShape* s = &((CollisionObj*)c->hdr)->shape; printf("obstacle %x type %d shape %d:", o->obstacle_id, o->type, s->type);
            if ((s->type & 7) == 4) for (int i = 0; i < 4; i++) { Vec v = s->quad.vertices[i].value; printf("  %.1f %.1f %.1f", v.x, v.y, v.z); } printf("\n"); } }
}
void katakombs_begin(void* ice, void* cave) {
    Air* data = 0; MkObj* place = g_game_info.bgnd_obj;
    memset(&k, 0, sizeof k);
    obj_create_sobjs(place);
    RpClumpForAllAtomics(place->clumps[0], look, 0);
    for (int i = 0; i < PIECES; i++) k.piece[i].part = obj_find_sobj_by_id(place, FIRST + i);
    for (int i = 0; i < BELOW; i++) if ((k.below[i] = obj_find_sobj_by_id(place, below[i]))) k.rest[i] = *RwFrameGetLTM(k.below[i]->atomic->object.parent);
    MkProc* p = _create_mkproc_generic_nostack(STAGE_PROC, 0x1C, p_stage, sizeof *data, &data);
    if (p) {
        mk_insert(&p->hdr, &place->child_list);
        flames_start(&data->hdr, &data->puffs, data->puff, PUFFS, ARENA_PICTURES, "SNOWPUFF", 0, 0, 1, 1, -1000);
        flames_start(&data->hdr, &data->chips, data->chip, CHIPS, ARENA_PICTURES, "SNOWPUFF", 0, 0, 1, 1, -1000);
    }
    ice_sounds = ice; cave_sounds = cave;
    edge(-9.4f); edge(9.4f);
    if (getenv("MKD_WALLS")) tell_walls();
    k.on = 1;
}
void katakombs_ends(void) { k.on = 0; }

/* Each time a floor is entered, a round's start among them. */
void katakombs_level(int level) {
    if (!k.on) return;
    if (level == UPPER) whole_again();
    if (k.bowl) (level == UPPER ? unhide_atomic : hide_atomic)(k.bowl);
    /* Below, its walls leave gaps through which one would see the sky under the horizon. There it is dark. */
    BgndDataTable* s = g_game_info.section;
    for (int i = 0; i < k.skies; i++) (level == UPPER ? unhide_atomic : hide_atomic)(k.sky[i]);
    if (g_game_info.sky) (level == UPPER ? unhide_obj : hide_obj)(g_game_info.sky);
    if (level == UPPER) set_background_color(s->bg_r, s->bg_g, s->bg_b, 255); else set_background_color(5, 8, 13, 255);
    float shine = level == UPPER ? 0.75f : 0.12f; native_lamp_color(0x2008, shine, shine, shine);        /* or it bleaches the sides of the ground's frame */
    for (int i = 0; i < BELOW; i++) if (k.below[i]) {
        static const Vec none = {0, 0, 0}, down = {0, -DEPTH, 0}, up = {0, 1, 0};
        place_part(k.below[i], &k.rest[i], &none, level == UPPER ? &none : &down, &up, 0);
        (level == UPPER && below[i] >= SLAB ? hide_sobj : unhide_sobj)(k.below[i]);
    }
}

/* ---- the way down ---- */
static int side_of(const PlyrPdata* p) { return p == g_game_info.plyr1.pdata; }
static void at_the_edge(void) {        /* the camera from behind the attacker's shoulder, then still */
    camera_special_function(0); camera_set_movement_rate(0); camera_set_rotation_rate(0);
    camera_set_movement_focus_obj(camera_get_attacker()); camera_set_movement_mode(5); camera_set_movement_offset_explicit(-3.17f, 0.18f, -1.039f);
    camera_set_lookat_focus(camera_get_attacker()); camera_set_look_mode(9); camera_set_lookat_offset_explicit(0, 0.75f, 2.5f); camera_set_glitch_flag();
    rest(1); camera_set_movement_mode(0);
    rest(1000);
}
static Vec hole;
static void from_below(void) {          /* he comes down past it */
    float x = hole.x > 0 ? -2.66f : 2.66f, z = hole.z > 0 ? -3.46f : 3.46f;
    camera_special_function(0); camera_set_movement_rate(0); camera_set_rotation_rate(1);
    camera_set_movement_offset_explicit(hole.x + x, -DEPTH + 3.2f, hole.z + z); camera_set_movement_mode(4);
    camera_set_lookat_offset_explicit(0, 0, 0); camera_set_lookat_focus(camera_get_victim()); camera_set_look_mode(9); camera_set_glitch_flag();
    for (int i = 0; i < 400 && k.alone; i++) rest(1);       /* until the other one follows */
    camera_set_movement_mode(0); camera_set_look_mode(0);
}
static void run_camera(void (*what)(void)) { camera_set_attacker(his_obj); camera_set_victim(plyr_obj); camera_runs(what); }

enum { WAITS_IN_STANCE = 0x8E };         /* of the script of all reactions */
static float jumps_after(void) {        /* the attacker */
    bgnd_takeover_plyr(plyr_pdata->plyr_info); stop_me();
    plyr_obj->ground_colls_y = -DEPTH;
    float x = his_obj->pos.value.x, z = his_obj->pos.value.z, far = x > 0 ? -3 : 3;
    plyr_obj->pos.value = (Vec){x + far, -DEPTH + 5, z};
    face_opponent_now(); init_air_move_no_aniproc();
    launch_n_land_ani(get_animation(115), 0, 0, 34, 0, -0.05f, -0.0035f, 0.2f);
    cam_recalc_midpoint(); k.alone = 0; init_ground_move(); bgnd_reset_players_animation_height(); random_hit(1); random_voice(10);
    set_ani_speed(1); ani_to_frame_x(47);
    bgnd_restore_player(); stop_me(); ani_no_pos(); blend_to_stance(0.1f);
    bgnd_level_transition_end();
    return go(j_exit);
}
static void lies(int ticks) { while (ticks-- > 0) { bgnd_reset_players_animation_height(); ani_1_frame(); rest(1); } }

static float falls(void) {              /* the victim */
    int me = plyr_pdata->plyr_num; MkProc* other = get_player_proc(his_obj); unsigned int shout;
    bgnd_level_transition_start();
    bgnd_takeover_plyr(plyr_pdata->plyr_info); bgnd_takeover_plyr(his_pdata->plyr_info);
    run_reaction_cleanup_function(his_pdata);
    get_cmdscript_for_proc(other)->unk28 = WAITS_IN_STANCE; xfer_player_proc(other, r_call_script_function);
    run_camera(at_the_edge);
    face_opponent_now(); init_air_move(); random_voice(19); random_hit(4);
    /* he comes down 2.4 m further, or less far where the ice ends */
    float force = 0.03f; Vec from = plyr_obj->pos.value, way = {from.x - his_obj->pos.value.x, 0, from.z - his_obj->pos.value.z}; normalize_v3(&way);
    while (force > 0 && (fabsf(from.x + way.x * force * 80) > 7 || fabsf(from.z + way.z * force * 80) > 7)) force -= 0.002f;
    if (force > 0) force_away(force, 80, 0, 0);
    launch_n_land_ani(get_animation(215), 0, 0, 28, 0, 0.18f, -0.005f, 0.33f);
    damage_me(0.05f); tightrope_restrictions_off();
    hole = plyr_obj->pos.value; hole.y = 0;
    if (getenv("MKD_WALLS")) printf("breaks at %.2f %.2f %.2f, attacker %.2f %.2f, tick %d\n", plyr_obj->pos.value.x, plyr_obj->pos.value.y, plyr_obj->pos.value.z, his_obj->pos.value.x, his_obj->pos.value.z, exec_tick_ctr);
    breaks(&hole, &his_obj->pos.value); if (k.bowl) hide_atomic(k.bowl);
    sounds(ice_sounds, ICE_BREAKS, 0.9f, 0.8f); sounds(cave_sounds, CAVE_THUNDERS, 0.6f, 1); dust(hole, 1.6f, 20, 0.09f);
    shake_camera(2, 0.03f); ck_rumble_controller(me, 4, 15); head_tracking_off();
    bgnd_launch_plyr_up_and_forward(-DEPTH, -0.004f, 0, 0, 0, 0, 0);
    rest(40);

    k.alone = 1; init_air_move(); run_camera(from_below); rest(1);
    plyr_obj->pos.value = (Vec){hole.x, -2, hole.z}; stop_me();
    his_obj->pos.value.x = 102; his_obj->pos.value.y = -DEPTH; his_obj->ground_colls_y = -DEPTH;
    bgnd_swap_level(LOWER); rest(1);
    shout = plyr_snd_req(69);
    glitch_to_ani_frame(get_animation(202), 64, 0); set_ani_speed(1.5f);
    bgnd_launch_plyr_up_and_forward(-DEPTH, -0.005f, -0.1f, 0, 0, 0, 0);
    for (int i = 0; i < 200 && plyr_obj->pos.value.y > -DEPTH + 0.25f && plyr_obj->flags.moving; i++) {
        ani_1_frame(); rest(1);
        if (i == 55) { blend_to_ani_frame(get_animation(214), 67, 0.1f, 16); set_ani_speed(1); }
    }
    if (shout) snd_stop(shout);
    random_voice(5); random_hit(9); random_hit(5); random_hit(1); sounds(ice_sounds, ICE_TINKLES, 0.5f, 0.8f); shake_camera(3, 0.04f); dust((Vec){hole.x, -DEPTH, hole.z}, 0.8f, 16, 0.05f);
    ck_rumble_controller(me, 8, 25); damage_me(0.05f);
    plyr_obj->pos.value.y = -DEPTH; end_air_move(); stop_me();
    lies(40);
    xfer_player_proc(other, jumps_after);
    if (!do_i_have_life_left()) { head_tracking_off(); while (g_game_info.flag_bits.level_transition_active) lies(1); bgnd_restore_player(); return go(j_getup_back_6); }
    lies(25);
    bgnd_restore_player();
    return go(j_getup_back_6);
}

/* A blow lands. The flags are those of the list of reactions: 0x80 throws him up high. */
MkProcEntryFn katakombs_hit(PlyrPdata* victim, int flags) {
    if (!k.on || g_game_info.active_level != UPPER || g_game_info.flag_bits.level_transition_active || !(flags & 0x80)) return 0;
    if (!in_the_middle(&victim->plyr_info->mirror_a->pos.value)) return 0;
    if (k.cracks) { k.cracks = 0; bgnd_current_rx_set_info(7, 0); return falls; }       /* that says who hit whom, for the script that the attacker waits in */
    k.landing = side_of(victim) + 1; k.waits = 20;
    return 0;
}
