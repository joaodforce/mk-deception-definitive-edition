/* Frozen Katakombs: what its makers had not got to before they left it out. The disc has both floors, the hundred pieces that the
   upper one breaks into and the worm below, but no script that does anything with them. The way down follows the Slaughterhouse's
   own script: the first two strong blows upwards crack the ice where the victim lands, the third one breaks it. */
#include "deadly_own.h"
#include "stages.h"
#include "flames.h"
#include "worm.h"
#include "scene.h"
#include "game/bgnd.h"
#include "runtime/cam_shake.h"
#include "runtime/mk_plugins.h"
#define random game_random         /* stdlib.h has one too */
#include "runtime/utils.h"
#undef random
#include "native.h"
#include "libmkparticle/emitter.h"
#include "libmkparticle/behavior.h"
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
extern void bgnd_level_fatality_start(int which), bgnd_level_fatality_end(void), kill_plyr_life(int player), ani_loop_more_frames(float frames);
extern int are_death_traps_on(void), is_blood_disabled(void);
extern void set_background_color(int red, int green, int blue, int alpha);
extern float r_call_script_function(void);
extern void* get_animation(int id);
extern void bgnd_pulsate_object(int id, int shines, float rises, int rests, float falls), snd_stop(unsigned int sound);
extern unsigned int plyr_snd_req(int which);
extern void sound_softer(unsigned int sound, float share);
extern RwRaster* RwRasterCreate(int width, int height, int depth, int flags);
extern RwTexture* RwTextureCreate(RwRaster* raster);

enum { FIRST = 70, LAST = 172, PIECES = LAST - FIRST + 1, BELOW = 13, CRACKS = 2, UPPER = 0, LOWER = 1, WORM = 180, STAGE_PROC = 0x3061, EDGE = 0x29 };
#define DEPTH 20.0f
static const float MIDDLE = 7.5f, HOLE = 2.7f, EDGE_AT = 7.4f;
typedef struct Piece { MkSobj* part; RwMatrix rest; Vec middle, at, speed, axis; float turn, turning; int waits, state; } Piece;       /* state: 1 it lies crooked, 2 it falls, 3 it is gone */
static struct {
    int on, cracks, landing, waits, alone;         /* landing: player + 1 whose back is about to crack the ice */
    Piece piece[PIECES];
    MkSobj* below[BELOW]; RwMatrix rest[BELOW];      /* what the lower floor borrows */
    MkSobj* worm[2]; WormPose pose; int beast, ticks, rests; float view;       /* what the worm does, for how long, and until it does something */
    RpAtomic *line, *sky[4]; int skies; RwMatrix line_from;     /* the red line at the edges, and where its frame was when it was drawn; the sky with its mountains */
    RpAtomic* trim; NativeMesh* stand;      /* the frame round the ice; the wall with a stand for a torch */
} k;

int katakombs_on(void) { return k.on; }
float katakombs_ice(float* height) {
    static int dull = -1; if (dull < 0) dull = getenv("MKD_NO_ICE") != 0;
    int low = g_game_info.active_level == LOWER; *height = low ? -DEPTH : 0; return !k.on || dull ? 0 : low ? 2 : 1.25f;
}       /* for renderer.c: it mirrors what stands on it. How bright: it is dark down there */

/* ---- what is heard and what flies about ---- */
/* From the disc too: Sub-Zero's ice as it bursts, and the Beetle Lair's thunder of stone. */
extern unsigned int mslBankPlayVolPanPitch(void* bank, int id, int track, int priority, float volume, float pan, float pitch, unsigned int flags);
extern void sound_of_setting(int which, float share);
static void *ice_sounds, *cave_sounds, *roars, *hisses;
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
static void red(void) {                 /* out between the teeth */
    float side = k.pose.x > 0 ? 1 : -1, way = k.view;
    if (air && !is_blood_disabled()) for (int i = 0; i < 32; i++) {
        float lip[3]; worm_lip(&k.pose, i % 4 ? -side * way * (0.15f + frand(0.75f)) : sfrand(0.9f), lip);         /* most of it where it is seen */
        Flame* f = flame(&air->puffs, (Vec){lip[0], lip[1], lip[2]}, 0.15f + frand(0.3f), 55);
        f->alpha = 230; f->fade = 0.965f; f->grow = 0.014f; f->speed = (Vec){-side * frand(0.03f), 0.01f + frand(0.05f), way * (0.01f + frand(0.06f))}; f->falls = 1; f->r = 135; f->g = f->b = 4;
    }
}
static void air_tick(void) {
    float floor = g_game_info.ground_height;
    for (int i = 0; i < air->chips.count; i++) { Flame* f = &air->chips.flame[i]; f->speed.y -= 0.004f * game_speed;
        if (f->at.y < floor + 0.02f && f->at.y > floor - 0.3f && f->speed.y < 0) { f->speed.y *= -0.3f; f->speed.x *= 0.6f; f->speed.z *= 0.6f; } }
    for (int i = 0; i < air->puffs.count; i++) if (air->puffs.flame[i].falls) air->puffs.flame[i].speed.y -= 0.0025f * game_speed;
    cloud_tick(&air->puffs); cloud_tick(&air->chips);
}

/* ---- the ice ---- */
enum { SLAB = 190 };
static const unsigned char below[BELOW] = {40, 41, 42, 60, SLAB, SLAB + 1, SLAB + 2, SLAB + 3, SLAB + 4, SLAB + 5, SLAB + 6, SLAB + 7, SLAB + 8};
static void place_part(RpAtomic* a, const RwMatrix* rest, const Vec* middle, const Vec* at, const Vec* axis, float turn) {      /* turned about its own middle, and that moved by `at` */
    RwMatrix m, whole; RwV3d back = {-middle->x, -middle->y, -middle->z}, to = {middle->x + at->x, middle->y + at->y, middle->z + at->z};
    RwMatrixRotate(&m, (const RwV3d*)axis, turn, 0);
    m.pos.x = back.x * m.right.x + back.y * m.up.x + back.z * m.at.x + to.x;
    m.pos.y = back.x * m.right.y + back.y * m.up.y + back.z * m.at.y + to.y;
    m.pos.z = back.x * m.right.z + back.y * m.up.z + back.z * m.at.z + to.z;
    RwMatrixMultiply(&whole, rest, &m); RwFrameTransform(a->object.parent, &whole, 0);
}
static void show_piece(Piece* p) { place_part(p->part->atomic, &p->rest, &p->middle, &p->at, &p->axis, p->turn); }
/* Until it cracks the ice is nine slabs. Its pieces have sides, which one sees through it. */
static void in_pieces(int yes) {
    for (int i = 0; i < PIECES; i++) if (k.piece[i].part) (yes ? unhide_sobj : hide_sobj)(k.piece[i].part);
    for (int i = 0; i < BELOW; i++) if (k.below[i] && below[i] >= SLAB) (yes ? hide_sobj : unhide_sobj)(k.below[i]);
}
static void whole_again(void) {
    k.cracks = k.landing = 0;
    for (int i = 0; i < PIECES; i++) if (k.piece[i].part) {
        Piece* p = &k.piece[i]; p->at = p->speed = (Vec){0, 0, 0}; p->axis = (Vec){0, 1, 0}; p->turn = p->turning = 0; p->state = p->waits = 0;
        if (FIRST + i == 105 || FIRST + i == 111) p->at.y = -0.004f;        /* these two overlap a neighbour */
        show_piece(p);
    }
    in_pieces(0);
}
static float away(const Piece* p, const Vec* from) { float x = p->middle.x - from->x, z = p->middle.z - from->z; return sqrtf(x * x + z * z); }

/* The pieces round there sink a little and stay crooked, and more so the second time. */
static void crack(const Vec* at) {
    if (k.cracks++ == 0) in_pieces(1);
    for (int i = 0; i < PIECES; i++) { Piece* p = &k.piece[i]; float d = p->part ? away(p, at) : 9; if (d > 2.4f || p->state > 1) continue;
        float much = 1 - d / 3;
        if (p->state == 0) { p->axis = (Vec){at->z - p->middle.z + 0.01f, 0, p->middle.x - at->x}; normalize_v3(&p->axis); }
        p->state = 1; p->turn += (2.5f + frand(2)) * much; p->at.y -= (0.05f + frand(0.05f)) * much; show_piece(p);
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
static int in_the_middle(const Vec* at) { return at->x * at->x + at->z * at->z < MIDDLE * MIDDLE; }
static int katakombs_warns(void) { return k.on && k.cracks >= CRACKS && g_game_info.active_level == UPPER; }
/* ---- the worm ---- */
enum { SLEEPS, LOOKS, EATS };
enum { WORM_ROARS = 14, WORM_CALLS = 12, WORM_HISSES = 0 };
#define DEEP (-DEPTH - 40)
static float ease(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }
static void show_worm(int on) { for (int i = 0; i < 2; i++) if (k.worm[i]) (on ? unhide_sobj : hide_sobj)(k.worm[i]); }
static void wakes(int what) { k.beast = what; k.ticks = 0; show_worm(1); }
static void sleeps(void) { k.beast = SLEEPS; k.rests = 1500 + randu0(2400); show_worm(0); }
static void roar(float volume, float pitch) { sounds(roars, WORM_ROARS, volume, pitch); sounds(hisses, WORM_HISSES, volume * 0.6f, 0.7f); }
static void splinters(void) { dust((Vec){k.pose.x > 0 ? 9.3f : -9.3f, -DEPTH, k.pose.z}, 1.4f, 8, 0.06f); }     /* it brushes the edge of the ice */
/* It peeks over the edge of the ice, side on, so that its jaws open along the gap, and is gone again. */
#define GAP 12.2f               /* the gap between the ice and the walk along the wall is from 9 to 15 wide here, and as long as 5.8 to either side */
static void looks_up(void) {
    WormPose* w = &k.pose; int t = k.ticks; float side = w->x > 0 ? 1 : -1;
    if (t == 1) sounds(cave_sounds, CAVE_THUNDERS, 0.6f, 0.7f);
    if (t == 84) { shake_camera(3, 0.02f); splinters(); }
    if (t == 120) roar(0.75f, 0.62f);
    if (t == 224) sounds(cave_sounds, CAVE_THUNDERS, 0.4f, 1.3f);       /* its jaws meet */
    w->top = DEEP + (-DEPTH + 1.55f - DEEP) * (ease(t / 105.0f) - ease((t - 250) / 110.0f)) + 0.8f * (ease((t - 105) / 35.0f) - ease((t - 215) / 40.0f));
    w->open = 0.05f + ease((t - 108) / 35.0f) * 0.7f - ease((t - 215) / 9.0f) * 0.7f + 0.05f * sinf(t * 0.5f) * ease((t - 140) / 20.0f) * (1 - ease((t - 200) / 10.0f));
    w->back = 0.3f; w->lean_x = -side * 0.2f; w->lean_z = 0.4f * sinf(t * 0.025f); w->wave = t * 0.06f;
    if (t > 365) sleeps();
}
/* Somebody was knocked off the ice. It takes them out of the air. */
enum { MEETS = 58, SHUTS = 67 };
static void eats(void) {
    WormPose* w = &k.pose; int t = k.ticks; float side = w->x > 0 ? 1 : -1, shut = ease((t - MEETS) / (float)(SHUTS - MEETS));
    if (t == 1) sounds(cave_sounds, CAVE_THUNDERS, 0.8f, 0.8f);
    if (t == 30) roar(0.9f, 0.7f);
    if (t == 48) { shake_camera(4, 0.04f); splinters(); }
    if (t == SHUTS - 2) { sounds(cave_sounds, CAVE_THUNDERS, 0.9f, 1.4f); shake_camera(5, 0.05f); }
    w->top = DEEP + (-DEPTH + 4.05f - DEEP) * ease((t + 20) / 80.0f) + 0.8f * ease((t - MEETS) / 26.0f) - (-DEPTH + 4.85f - DEEP) * ease((t - 165) / 80.0f);
    w->open = ease((t - 15) / 25.0f) * (1 - shut) + (0.04f + 0.12f * fmaxf(0, sinf((t - SHUTS) * 0.2f))) * shut * (1 - ease((t - 135) / 15.0f));       /* it chews */
    w->back = 1; w->lean_x = 0; w->lean_z = 1.1f * shut * sinf((t - SHUTS) * 0.13f) * (1 - ease((t - 140) / 30.0f)); w->wave = t * 0.08f;
    if (t > 250) { k.beast = SLEEPS; k.rests = 3000; show_worm(0); }
}
static void worm_ticks(void) {
    if (g_game_info.active_level != LOWER || k.worm[0] == 0 || k.worm[1] == 0) return;
    if (k.beast == SLEEPS) {
        MkObj *a = g_game_info.plyr0.mirror_a, *b = g_game_info.plyr1.mirror_a;
        if (k.rests-- > 0 || a == 0 || b == 0 || g_game_info.flag_bits.level_transition_active || g_game_info.flag_bits.level_fatality_active || g_game_info.flag_bits.controllers_disabled) return;
        float side = a->pos.value.x + b->pos.value.x > 0 ? -1 : 1;       /* where nobody stands: its jaw reaches over the ice */
        const char* e = getenv("MKD_WORM"); if (e) side = atof(e);       /* for tests: on which side */
        else if (a->pos.value.x * side > 4 || b->pos.value.x * side > 4) return;
        wakes(LOOKS); k.pose.x = side * GAP; k.pose.z = sfrand(1); k.pose.turn = randu0(2) ? 1.5708f : -1.5708f; if (getenv("MKD_WORM_Z")) k.pose.z = atof(getenv("MKD_WORM_Z")); if (getenv("MKD_WORM_TURN")) k.pose.turn = atof(getenv("MKD_WORM_TURN"));
    }
    k.ticks++; if (k.beast == EATS) eats(); else looks_up();
    for (int i = 0; i < 2; i++) worm_frame(i, &RwFrameGetLTM(k.worm[i]->atomic->object.parent)->pos.x);
    worm_pose(&k.pose);
}

static void suits_the_floor(int level), show_line(void);
static float p_stage(void) {
    if (k.landing) { PlyrInfo* who = k.landing == 1 ? &g_game_info.plyr0 : &g_game_info.plyr1; Vec at;
        if (k.waits > 0) k.waits--;
        else if (who->mirror_a) { get_bone_world_pos(who->mirror_a, 0, &at); if (at.y < g_game_info.ground_height + 0.3f) { k.landing = 0; crack(&at); } }
    }
    pieces(); worm_ticks(); air = (Air*)apdata; if (air) air_tick();
    static const char* const outside[] = {"snow", "snow_splash"}; static const int most[] = {155, 36};        /* it does not snow in the cavern */
    for (int i = 0; i < 2; i++) { MkPfx* snow = find_pfx_by_name_by_bankowner(outside[i], 4); if (!snow) continue;
        hide_pfx(snow, g_game_info.active_level == LOWER);
        /* As its script has it there are always 800 flakes, through which one hardly sees the fight: they live so long that fewer new ones alone change nothing. */
        PfxVmEmitter* e = pfx_get_emitter(&snow->vm, 0); int many = most[i];
        /* It begins with hundreds, so it is emptied then, all its groups with it (those that fall, those that lie): a group that counts more than there are
           mixes them up, and they hang in the air. */
        if (snow->vm.particles.cursor > many + 30) { snow->vm.particles.cursor = 0; for (int g = 0; g < snow->vm.behavior_count; g++) snow->vm.behavior_list[g]->particle_count = 0; }
        if (e) e->birth_rate = snow->vm.particles.cursor < many ? many / 28.0f : 0;
    }
    suits_the_floor(g_game_info.active_level); show_line();
    int thin = katakombs_warns(), falls_off = g_game_info.active_level == LOWER && !g_game_info.flag_bits.level_fatality_active && are_death_traps_on();        /* the light by the life bar: here the next strong blow does more than hurt */
    for (int i = 0; i < 2; i++) { PlyrInfo* p = i ? &g_game_info.plyr1 : &g_game_info.plyr0; if (p->mirror_a) p->fighting_lights.green_trigger = (thin && in_the_middle(&p->mirror_a->pos.value)) || (falls_off && fabsf(p->mirror_a->pos.value.x) > EDGE_AT); }
    return 1;
}
/* ---- what the lower floor lacks ---- */
/* It has fires in the air to the north, where the stands are missing, and dark lanterns far in the east. And round its ice one looks past the edge into
   the deep, where the upper one has a frame. All that is on the disc: a stand to the south, the flames of the lanterns in the west, and that frame. */
enum { FAR_FLAMES = 19, NEAR_FLAMES = 20 };
static int sub_named(const NativeMesh* m, const RpMaterialList* l, const char* name) {
    for (int s = 0; s < m->sub_count; s++) { const RwTexture* t = l->materials[m->subs[s].material]->texture; if (t && !strcmp(t->name, name)) return s; }
    return -1;
}
static unsigned int whole(const NativeMesh* m, int s) { return (s + 1 < m->sub_count ? m->subs[s + 1].first_index : m->index_count) - m->subs[s].first_index; }
/* The triangles of a part of the mesh once more, each point where `to` puts it. */
static void again(NativeMesh* m, int s, unsigned int count, void (*to)(NativeVertex*, float), float where, int turned) {
    unsigned int first = m->subs[s].first_index, end = first + whole(m, s);
    m->vertices = realloc(m->vertices, (m->vertex_count + count) * sizeof *m->vertices); m->indices = realloc(m->indices, (m->index_count + count) * sizeof *m->indices);
    memmove(m->indices + end + count, m->indices + end, (m->index_count - end) * sizeof *m->indices);
    for (unsigned int i = 0; i < count; i++) {
        unsigned int from = first + (turned ? i / 3 * 3 + 2 - i % 3 : i); NativeVertex v = m->vertices[m->indices[from]];
        to(&v, where); m->vertices[m->vertex_count + i] = v; m->indices[end + i] = m->vertex_count + i;
    }
    for (int k = s + 1; k < m->sub_count; k++) m->subs[k].first_index += count;
    m->vertex_count += count; m->index_count += count; m->subs[s].index_count += count; m->size = 0;
}
static int done(NativeMesh* m) { if (m->rest) return 1; m->rest = calloc(1, sizeof *m->rest); return 0; }        /* the same stage once more */
static void to_the_north(NativeVertex* v, float x) { v->pos[0] = x - v->pos[0]; v->pos[2] = -v->pos[2]; v->normal[0] = -v->normal[0]; v->normal[2] = -v->normal[2]; }
static void to_the_east(NativeVertex* v, float x) { v->pos[0] = -v->pos[0] - 2 * x - 0.18f; v->normal[0] = -v->normal[0]; }
static int stand_sub; static unsigned int stand_points;
static void add_stands(NativeMesh* m, const RpMaterialList* l) {
    int s = sub_named(m, l, "KK_TorchHolder"); if (s < 0 || done(m)) return;
    stand_sub = s; stand_points = m->subs[s].index_count;
    again(m, s, stand_points, to_the_north, 0.03f + 2.83f, 0); again(m, s, stand_points, to_the_north, 0.03f - 2.94f, 0);
}
/* And the torches that are painted on the far walls glow without a flame. These are their tops. */
static const float torch[][2] = {{27.72f, 12.93f}, {28.28f, -13.05f}, {-28.18f, 12.93f}, {-28.74f, -13.05f}, {27.04f, -26.04f}, {27.04f, -39.05f}, {28.87f, -51.93f}, {-27.49f, -26.04f}, {-27.49f, -39.05f}, {-29.33f, -51.93f},
    {25.93f, 25.69f}, {25.93f, 38.79f}, {25.93f, 50.51f}, {25.93f, 60.7f}, {-26.38f, 25.69f}, {-26.38f, 38.79f}, {-26.38f, 50.51f}, {-26.38f, 60.7f}};
static Vec from_lantern; static const float* to_torch;
static void to_the_wall(NativeVertex* v, float x) { v->pos[0] += (to_torch[0] > 0 ? to_torch[0] - 0.15f : to_torch[0] + 0.15f) - x; v->pos[1] += -18.88f - from_lantern.y; v->pos[2] += to_torch[1] - from_lantern.z; }
static void flicker(NativeMesh* m, unsigned int from, int which) { for (unsigned int i = from; i < m->vertex_count; i++) m->vertices[i].uv[1] += which * 0.382f - floorf(which * 0.382f); }        /* so that a row of them does not burn in step */
static void add_flames(NativeMesh* m, const RwMatrix* w) {
    if (done(m)) return;
    unsigned int two = m->subs[0].index_count; float low[3] = {1e9f, 1e9f, 1e9f}, high[3] = {-1e9f, -1e9f, -1e9f};
    for (unsigned int i = 0; i < two / 2; i++) for (int c = 0; c < 3; c++) { float p = m->vertices[m->indices[m->subs[0].first_index + i]].pos[c]; low[c] = fminf(low[c], p); high[c] = fmaxf(high[c], p); }
    from_lantern = (Vec){0, low[1] + w->pos.y, (low[2] + high[2]) / 2 + w->pos.z};
    unsigned int from = m->vertex_count; again(m, 0, two, to_the_east, w->pos.x, 1); flicker(m, from, 1);
    for (unsigned int i = 0; i < sizeof torch / sizeof *torch; i++) { to_torch = torch[i]; from = m->vertex_count; again(m, 0, two / 2, to_the_wall, (low[0] + high[0]) / 2 + w->pos.x, 0); flicker(m, from, i + 2); }
}
/* To the east and the west the ice ends over the abyss. So those sides of the frame go last in its lists, and only the upper floor shows them. */
static int over_the_abyss(const NativeMesh* m, const unsigned int* t) {
    float x = 0, z = 0; for (int i = 0; i < 3; i++) { x += m->vertices[t[i]].pos[0] / 3; z += m->vertices[t[i]].pos[2] / 3; }
    return fabsf(x) > 9 && fabsf(z) < 7;
}
static unsigned int framed[4];
static void frame_below(NativeMesh* m) {
    if (done(m)) return;
    unsigned int* sorted = malloc(m->index_count * sizeof *sorted);
    for (int s = 0; s < m->sub_count && s < 4; s++) {
        unsigned int *from = m->indices + m->subs[s].first_index, count = m->subs[s].index_count, n = 0;
        for (int last = 0; last < 2; last++) { for (unsigned int i = 0; i + 2 < count; i += 3) if (over_the_abyss(m, from + i) == last) { memcpy(sorted + n, from + i, 3 * sizeof *sorted); n += 3; } if (!last) framed[s] = n; }
        memcpy(from, sorted, n * sizeof *sorted);
    }
    free(sorted);
}
static void suits_the_floor(int level) {        /* each tick, as an online guess may have been taken back */
    NativeMesh* m = k.trim ? native_mesh(k.trim->geometry) : 0;
    for (int s = 0; m && s < m->sub_count && s < 4; s++) m->subs[s].index_count = level == UPPER ? whole(m, s) : framed[s];
    if (k.stand && k.stand->rest) k.stand->subs[stand_sub].index_count = level == UPPER ? stand_points : stand_points * 3;
}

/* A red line along each edge that one can be thrown over, as the Sky Temple and others have: as wide, as red, as soft and with the same slow pulse.
   It takes the place of the disc's painted reflection, which the ice does not need, as it mirrors. */
enum { LINE = 299, LINE_POINTS = 11, LINE_PICTURE = 32 };
static const float LINE_AT = 8.65f, LINE_WIDE = 0.45f, LINE_LONG = 10.35f;
static RpAtomic* becomes_line(RpAtomic* a, void* unused) {
    static unsigned char red[LINE_PICTURE * LINE_PICTURE * 4]; static RwTexture* picture;
    RpMaterialList* l = &a->geometry->matList; (void)unused;
    if (l->numMaterials == 0 || l->materials[0]->texture == 0 || (l->materials[0]->texture != picture && strcmp(l->materials[0]->texture->name, "KK_Reflection"))) return a;
    if (picture == 0) {
        for (int i = 0; i < LINE_PICTURE * LINE_PICTURE; i++) {
            float off = fabsf((i / LINE_PICTURE + 0.5f) / LINE_PICTURE - 0.5f) * 2;      /* 0 in the middle of the line, 1 at its rim */
            red[i * 4] = 162; red[i * 4 + 1] = red[i * 4 + 2] = 32; red[i * 4 + 3] = (unsigned char)(215 * (1 - ease((off - 0.35f) / 0.6f)));
        }
        RwRaster* r = RwRasterCreate(LINE_PICTURE, LINE_PICTURE, 32, 0x504 | 0x80);
        r->unk04 = red; r->unk18 = LINE_PICTURE * 4; r->unk28 = r->unk2C = LINE_PICTURE;
        picture = RwTextureCreate(r); picture->filter_flags = 0x3302; strcpy(picture->name, "katakombs line");
    }
    if (l->materials[0]->texture != picture) RpMaterialSetTexture(l->materials[0], picture);     /* which keeps count, so the picture outlives the stage */
    MK_ATOMIC_PLUGIN(a)->flags = (MK_ATOMIC_PLUGIN(a)->flags & ~0xFFFu) | LINE;
    k.line = a; memset(&k.line_from, 0, sizeof k.line_from);
    return a;
}
/* Its points, from where its frame is: the game moves that once the stage stands. */
static void draw_line(void) {
    NativeMesh* m = k.line ? native_mesh(k.line->geometry) : 0; if (m == 0 || m->vertex_count < LINE_POINTS * 4) return;
    const RwMatrix* w = RwFrameGetLTM(k.line->object.parent);
    if (!memcmp(w, &k.line_from, sizeof *w)) return;
    k.line_from = *w;
    unsigned int n = 0;
    for (int side = 0; side < 2; side++) for (int i = 0; i < LINE_POINTS; i++) for (int rim = 0; rim < 2; rim++) {
        NativeVertex* v = &m->vertices[(side * LINE_POINTS + i) * 2 + rim]; float along = i == 0 ? -0.5f : i == LINE_POINTS - 1 ? 0.5f : -0.49f + 0.98f * (i - 1) / (LINE_POINTS - 3);
        float x = (side ? -LINE_AT : LINE_AT) + (rim - 0.5f) * LINE_WIDE - w->pos.x, y = -DEPTH + 0.03f - w->pos.y, z = along * LINE_LONG - w->pos.z;
        for (int c = 0; c < 3; c++) { const RwV3d* axis = c == 0 ? &w->right : c == 1 ? &w->up : &w->at; v->pos[c] = x * axis->x + y * axis->y + z * axis->z; v->normal[c] = axis->y; }
        v->uv[0] = i / (LINE_POINTS - 1.0f); v->uv[1] = rim;
        v->color[0] = v->color[1] = v->color[2] = 128; v->color[3] = i == 0 || i == LINE_POINTS - 1 ? 0 : 255;
        if (rim && i + 1 < LINE_POINTS) { unsigned int a = (side * LINE_POINTS + i) * 2, q[6] = {a, a + 2, a + 1, a + 1, a + 2, a + 3}; memcpy(m->indices + n, q, sizeof q); n += 6; }
    }
    m->subs[0].first_index = 0; m->subs[0].index_count = n; for (int s = 1; s < m->sub_count; s++) m->subs[s].index_count = 0;
    m->size = 0; m->gpu = 0;       /* sent afresh: where it was drawn before, the graphics chip has the reflection's triangles, and those between the line's corners cover the whole picture in red */
}
static void show_line(void) {
    MkSobj* s = k.line ? obj_find_sobj_by_id(g_game_info.bgnd_obj, LINE) : 0; if (s == 0) return;
    (g_game_info.active_level == LOWER && are_death_traps_on() && !g_game_info.flag_bits.level_fatality_active ? unhide_sobj : hide_sobj)(s);
    draw_line();
}

/* A flame moves by its picture sliding up. The disc's script starts that for eight of them, by number, and leaves out the far lanterns. For the four
   lanterns round the ice it names 20, which a heap of snow has too, and it was the snow that slid. */
static const float FLAME_RISES = 0.05f;       /* what the script gives the others */
static void burns(MkObj* place, RpAtomic* a, int id) {
    MkSobj* s = MK_ATOMIC_PLUGIN(a)->sobj;
    if (s && (id == FAR_FLAMES || id == NEAR_FLAMES)) sobj_start_uv_scroll(place, s, 0, FLAME_RISES, 0, 0);
}
static void snow_lies_still(MkObj* place) {
    UvScrollControl* last = find_uv_scroll_control_for_obj(place);
    if (last == 0 || last->atomic == 0) return;
    const RpMaterialList* l = &last->atomic->geometry->matList;
    if (l->numMaterials && l->materials[0]->texture && !strcmp(l->materials[0]->texture->name, "KK_Snow")) last->rateU1 = last->rateV1 = 0;
}

/* The disc's flames are flat and stand one way for good, so from the side one saw a thin line. As in other arenas they turn to the camera and stay
   upright. One part can hold many flames, so each turns about its own middle. Only the picture knows about it: this runs as it is drawn.
   In `rest` lies each point as seen from the front, about its flame's middle, and that middle in place of the normal. */
enum { FIRES = 16 };
static struct { RpAtomic* a; int walls; } fire[FIRES]; static int fires;        /* `walls`: from this point on they hang on a wall */
static const float NEAR_EACH_OTHER = 1.2f, OFF_THE_WALL = 0.3f;
static void fire_stands(NativeMesh* m) {
    int n = (int)m->vertex_count, *of = malloc(n * sizeof *of), first[64], many = 0; float mid[64][2], axis[64][2];
    for (int i = 0; i < n; i++) {
        const float* p = m->vertices[i].pos; int f = 0;
        while (f < many && hypotf(p[0] - m->vertices[first[f]].pos[0], p[2] - m->vertices[first[f]].pos[2]) + fabsf(p[1] - m->vertices[first[f]].pos[1]) * 0.1f > NEAR_EACH_OTHER) f++;
        if (f == many) { if (many == 64) f--; else { first[many++] = i; axis[f][0] = axis[f][1] = 0; } }
        of[i] = f;
    }
    for (int f = 0; f < many; f++) {
        float low[2] = {1e9f, 1e9f}, high[2] = {-1e9f, -1e9f};
        for (int i = 0; i < n; i++) if (of[i] == f) for (int c = 0; c < 2; c++) { low[c] = fminf(low[c], m->vertices[i].pos[c * 2]); high[c] = fmaxf(high[c], m->vertices[i].pos[c * 2]); }
        for (int c = 0; c < 2; c++) mid[f][c] = (low[c] + high[c]) / 2;
    }
    for (unsigned int i = 0; i + 2 < m->index_count; i += 3) {      /* where its sheets face, front or back being the same: twice the angle */
        const float *p = m->vertices[m->indices[i]].pos, *q = m->vertices[m->indices[i + 1]].pos, *r = m->vertices[m->indices[i + 2]].pos; int f = of[m->indices[i]];
        float x = (q[1] - p[1]) * (r[2] - p[2]) - (q[2] - p[2]) * (r[1] - p[1]), z = (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0]), l = hypotf(x, z);
        if (l > 0) { axis[f][0] += (x * x - z * z) / l; axis[f][1] += 2 * x * z / l; }
    }
    m->rest = malloc(n * sizeof *m->rest); memcpy(m->rest, m->vertices, n * sizeof *m->rest);
    for (int i = 0; i < n; i++) {
        int f = of[i]; float turn = atan2f(axis[f][1], axis[f][0]) / 2, nx = cosf(turn), nz = sinf(turn), x = m->vertices[i].pos[0] - mid[f][0], z = m->vertices[i].pos[2] - mid[f][1];
        m->rest[i].pos[0] = x * nz - z * nx; m->rest[i].pos[2] = x * nx + z * nz; m->rest[i].normal[0] = mid[f][0]; m->rest[i].normal[2] = mid[f][1];
    }
    free(of);
}
void katakombs_fires(const float at[3]) {
    static int still = -1; if (still < 0) still = getenv("MKD_STILL_FIRES") != 0;      /* to compare */
    if (!k.on || still) return;
    for (int f = 0; f < fires; f++) {
        NativeMesh* m = native_mesh(fire[f].a->geometry); const RwMatrix* w = RwFrameGetLTM(fire[f].a->object.parent); if (m == 0 || m->rest == 0) continue;
        float dx = at[0] - w->pos.x, dz = at[2] - w->pos.z, ex = dx * w->right.x + dz * w->right.z, ez = dx * w->at.x + dz * w->at.z;       /* the camera as the part sees it: some stand turned */
        for (unsigned int i = 0; i < m->vertex_count; i++) {
            const NativeVertex* r = &m->rest[i]; float x = ex - r->normal[0], z = ez - r->normal[2], l = hypotf(x, z); if (l < 0.01f) continue;
            float deep = r->pos[2] + ((int)i >= fire[f].walls ? OFF_THE_WALL : 0); x /= l; z /= l;
            m->vertices[i].pos[0] = r->normal[0] + r->pos[0] * z + deep * x; m->vertices[i].pos[2] = r->normal[2] - r->pos[0] * x + deep * z;
        }
        m->size = 0; m->moved = 1;
    }
}

static RpAtomic* look(RpAtomic* a, void* place) {
    const NativeMesh* m = native_mesh(a->geometry); int id = MK_ATOMIC_PLUGIN(a)->flags & 0xFFF; const RwMatrix* w = RwFrameGetLTM(a->object.parent);
    const RpMaterialList* l = &a->geometry->matList;
    const char* name = l->numMaterials && l->materials[0]->texture ? l->materials[0]->texture->name : "";
    if (!strcmp(name, "KK_FloorTile03")) rwTextureWriteAddressModes(l->materials[0]->texture, 3);       /* a quarter of the floor's middle, four times over: where they meet it must not take from its other side */
    if (!strcmp(name, "KK_Sky") && k.skies < 4) k.sky[k.skies++] = a;
    if (id == WORM || id == WORM + 1) worm_part((NativeMesh*)m, id - WORM, RwFrameGetLTM(a->object.parent)->pos.y);
    if (!strcmp(name, "KK_FloorTrim") && id == FIRST) { k.trim = a; frame_below((NativeMesh*)m); return a; }       /* it has a piece's number, but is none */
    if (id == below[0]) { k.stand = (NativeMesh*)m; add_stands(k.stand, l); }
    if (!strcmp(name, "KK_Fire") && m) {
        int walls = 1 << 30; static int far_walls;
        if (m->rest == 0) { if (id == FAR_FLAMES) { far_walls = (int)(m->vertex_count + m->subs[0].index_count); add_flames((NativeMesh*)m, w); } free(((NativeMesh*)m)->rest); fire_stands((NativeMesh*)m); }
        if (id == FAR_FLAMES) walls = far_walls;
        if (fires < FIRES) { fire[fires].a = a; fire[fires++].walls = walls; }
        burns(place, a, id);
    }
    if (id < FIRST || id > LAST || m == 0) return a;
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
    for (unsigned int i = 0; i < m->vertex_count; i++) for (int c = 0; c < 3; c++) { const float* v = m->vertices[i].pos;
        float at = v[0] * (&w->right.x)[c] + v[1] * (&w->up.x)[c] + v[2] * (&w->at.x)[c] + (&w->pos.x)[c]; lo[c] = fminf(lo[c], at); hi[c] = fmaxf(hi[c], at); }
    k.piece[id - FIRST].part = MK_ATOMIC_PLUGIN(a)->sobj; k.piece[id - FIRST].rest = *w;
    k.piece[id - FIRST].middle = (Vec){(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2};
    return a;
}
/* The lower floor's walls are open to the east and the west, where the ice ends over the abyss. Nobody walks off it, as in The Pit.
   Such a wall pushes to one side only, and that has to be the inner one. */
static void edge(float x) {
    CollisionShape s; float z = x > 0 ? -5.4f : 5.4f, foot = -DEPTH - 0.5f, top = -DEPTH + 5;
    memset(&s, 0, sizeof s); s.type = 4;
    s.quad.vertices[0].value = (Vec){x, foot, z}; s.quad.vertices[1].value = (Vec){x, foot, -z}; s.quad.vertices[2].value = (Vec){x, top, -z}; s.quad.vertices[3].value = (Vec){x, top, z};
    add_shape_to_background_obstacle_list(&s, EDGE);
}
static void tell_walls(void) {
    for (MkPtr* l = constrain_info.obstacles; l; l = l->next) { ArenaObstacle* o = (ArenaObstacle*)l->hdr;
        for (MkPtr* c = o->shapes; c; c = c->next) { CollisionShape* s = &((CollisionObj*)c->hdr)->shape; printf("obstacle %x type %d shape %d:", o->obstacle_id, o->type, s->type);
            if ((s->type & 7) == 4) for (int i = 0; i < 4; i++) { Vec v = s->quad.vertices[i].value; printf("  %.1f %.1f %.1f", v.x, v.y, v.z); } printf("\n"); } }
}
void katakombs_begin(void* const banks[4]) {
    Air* data = 0; MkObj* place = g_game_info.bgnd_obj;
    memset(&k, 0, sizeof k); fires = 0;
    RpClumpForAllAtomics(place->clumps[0], becomes_line, 0);
    obj_create_sobjs(place);
    snow_lies_still(place);
    RpClumpForAllAtomics(place->clumps[0], look, place);
    for (int i = 0; i < BELOW; i++) if ((k.below[i] = obj_find_sobj_by_id(place, below[i]))) k.rest[i] = *RwFrameGetLTM(k.below[i]->atomic->object.parent);
    for (int i = 0; i < 2; i++) if ((k.worm[i] = obj_find_sobj_by_id(place, WORM + i))) sobj_set_priority(k.worm[i], 0x11);       /* before the ice, which lets one see through */
    MkProc* p = _create_mkproc_generic_nostack(STAGE_PROC, 0x1C, p_stage, sizeof *data, &data);
    if (p) {
        mk_insert(&p->hdr, &place->child_list);
        flames_start(&data->hdr, &data->puffs, data->puff, PUFFS, ARENA_PICTURES, "SNOWPUFF", 0, 0, 1, 1, -1000);
        flames_start(&data->hdr, &data->chips, data->chip, CHIPS, ARENA_PICTURES, "SNOWPUFF", 0, 0, 1, 1, -1000);
    }
    ice_sounds = banks[0]; cave_sounds = banks[1]; roars = banks[2]; hisses = banks[3];
    edge(-9.4f); edge(9.4f);
    if (getenv("MKD_WALLS")) tell_walls();
    bgnd_pulsate_object(LINE, 30, 6, 50, 6);
    MkSobj* line = obj_find_sobj_by_id(place, LINE); if (line) { sobj_set_priority(line, 0x13); hide_sobj(line); }        /* after the ice, which one sees through; show_line() shows it */
    k.on = 1;
}
void katakombs_ends(void) { k.on = 0; }

/* Each time a floor is entered, a round's start among them. */
void katakombs_level(int level) {
    if (!k.on) return;
    if (level == UPPER) whole_again();
    for (int i = 0; i < 2; i++) if (k.worm[i]) {        /* its points are where they are in the world */
        static const RwMatrix rest = {.right = {1, 0, 0}, .up = {0, 1, 0}, .at = {0, 0, 1}}; static const Vec none = {0, 0, 0}, up = {0, 1, 0};
        place_part(k.worm[i]->atomic, &rest, &none, &none, &up, 0);
    }
    sleeps(); if (getenv("MKD_WORM")) k.rests = 60;
    /* Below, its walls leave gaps through which one would see the sky under the horizon. There it is dark. */
    BgndDataTable* s = g_game_info.section;
    for (int i = 0; i < k.skies; i++) (level == UPPER ? unhide_atomic : hide_atomic)(k.sky[i]);
    if (g_game_info.sky) (level == UPPER ? unhide_obj : hide_obj)(g_game_info.sky);
    if (level == UPPER) set_background_color(s->bg_r, s->bg_g, s->bg_b, 255); else set_background_color(5, 8, 13, 255);
    float shine = level == UPPER ? 0.75f : 0.12f; native_lamp_color(0x2008, shine, shine, shine);        /* or it bleaches the sides of the ground's frame */
    for (int i = 0; i < BELOW; i++) if (k.below[i]) {
        static const Vec none = {0, 0, 0}, down = {0, -DEPTH, 0}, up = {0, 1, 0};
        place_part(k.below[i]->atomic, &k.rest[i], &none, level == UPPER ? &none : &down, &up, 0);
        if (level == LOWER || below[i] < SLAB) unhide_sobj(k.below[i]);
    }
    if (k.trim) { static const RwMatrix rest = {.right = {1, 0, 0}, .up = {0, 1, 0}, .at = {0, 0, 1}}; static const Vec none = {0, 0, 0}, down = {0, -DEPTH, 0}, up = {0, 1, 0}; place_part(k.trim, &rest, &none, level == UPPER ? &none : &down, &up, 0); }
    suits_the_floor(level);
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
    breaks(&hole, &his_obj->pos.value);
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

/* ---- off the edge ---- */
static void at_the_abyss(void) {        /* from the ice, along its edge */
    float side = k.pose.x > 0 ? 1 : -1, way = k.view;
    camera_special_function(0); camera_set_movement_rate(0); camera_set_rotation_rate(0.12f);
    camera_set_movement_offset_explicit(side * 2.6f, -DEPTH + 1.9f, k.pose.z + way * 5); camera_set_movement_mode(4);
    camera_set_lookat_offset_explicit(0, 0.4f, 0); camera_set_lookat_focus(camera_get_victim()); camera_set_look_mode(9); camera_set_glitch_flag();
    rest(SHUTS + 100);
    camera_set_look_mode(0); camera_set_movement_mode(0);        /* and it does not follow them into the deep */
    rest(5000);
}
enum { FALLS_FAR = 86 };        /* the long scream with which one falls into The Pit */
static float swallowed(void) {          /* as The Pit's script has it, up to where something waits below */
    int me = plyr_pdata->plyr_num; MkProc* other = get_player_proc(his_obj); Vec* at = &plyr_obj->pos.value;
    float side = at->x > 0 ? 1 : -1, z = fmaxf(-2.2f, fminf(2.2f, at->z)); if (getenv("MKD_WORM_Z")) z = atof(getenv("MKD_WORM_Z"));
    bgnd_level_fatality_start(22);
    bgnd_takeover_plyr(plyr_pdata->plyr_info); bgnd_takeover_plyr(his_pdata->plyr_info);
    run_reaction_cleanup_function(his_pdata);
    get_cmdscript_for_proc(other)->unk28 = WAITS_IN_STANCE; xfer_player_proc(other, r_call_script_function);
    k.view = z > 0 ? -1 : 1; k.pose = (WormPose){.x = side * GAP, .z = z, .top = DEEP, .turn = side > 0 ? 3.14159f : 0}; wakes(EATS);       /* its flat underside to the ice and to the picture */
    run_camera(at_the_abyss);
    face_opponent_now(); init_air_move_no_aniproc(); stop_me(); head_tracking_off(); tightrope_restrictions_off();
    unsigned int scream = plyr_snd_req(FALLS_FAR); random_hit(4); random_hit(5); shake_camera(3, 0.04f); ck_rumble_controller(me, 6, 20);
    blend_to_ani(get_animation(201), 0, 0.1f); set_ani_speed(1);
    if (his_obj->pos.value.x * side > 5.4f) his_obj->pos.value.x = side * 5.4f;     /* the picture has just changed; closer it would go through them */
    Vec from = *at; int caught = 0;
    for (int t = 0; t < 235; t++) {
        float mouth[3]; worm_mouth(&k.pose, mouth);
        if (!caught) {
            float part = t / (float)MEETS;
            *at = (Vec){from.x + (side * GAP - from.x) * (part > 1 ? 1 : part), from.y + 0.165f * t - 0.0027f * t * t, from.z + (z - from.z) * (part > 1 ? 1 : part)};
            if (t >= MEETS - 8 && mouth[1] > at->y - 0.4f) caught = t;
        }
        if (caught) {
            float in = ease((t - caught) / 8.0f); Vec to = {mouth[0], mouth[1] - 1.1f, mouth[2]};
            at->x += (to.x - at->x) * in; at->y += (to.y - at->y) * in; at->z += (to.z - at->z) * in;
        }
        if (t == SHUTS) {
            sound_softer(scream, 0.45f); random_hit(9);        /* from inside, until it is too deep */
            ck_rumble_controller(me, 10, 40);
            red(); kill_plyr_life(me);
        }
        if (t > SHUTS) sound_softer(scream, 0.975f);
        if (t == SHUTS + 120) snd_stop(scream);
        if (t == SHUTS + 2) hide_player(plyr_pdata, 1);        /* the next round shows them again */
        plyr_obj->pos_vel.x = plyr_obj->pos_vel.y = plyr_obj->pos_vel.z = 0; plyr_obj->ground_colls_y = -DEPTH - 80;
        ani_loop_more_frames(1);
    }
    bgnd_level_fatality_end();
    while (1) rest(5000);
}

/* A blow lands. The flags are those of the list of reactions: 0x80 throws him up high. */
MkProcEntryFn katakombs_hit(PlyrPdata* victim, int flags, int power) {
    if (k.on && g_game_info.active_level == LOWER && !g_game_info.flag_bits.level_fatality_active && (flags & 0x100) && power >= 3 && are_death_traps_on()) {
        float x = victim->plyr_info->mirror_a->pos.value.x, his = (side_of(victim) ? &g_game_info.plyr0 : &g_game_info.plyr1)->mirror_a->pos.value.x;
        if (fabsf(x) > EDGE_AT && (x > 0 ? x - his : his - x) > 0.3f) { bgnd_current_rx_set_info(7, 0); return swallowed; }
    }
    if (!k.on || g_game_info.active_level != UPPER || g_game_info.flag_bits.level_transition_active || !(flags & 0x80)) return 0;
    if (!in_the_middle(&victim->plyr_info->mirror_a->pos.value)) return 0;
    if (k.cracks >= CRACKS) { k.cracks = 0; bgnd_current_rx_set_info(7, 0); return falls; }       /* that says who hit whom, for the script that the attacker waits in */
    k.landing = side_of(victim) + 1; k.waits = 20;
    return 0;
}
