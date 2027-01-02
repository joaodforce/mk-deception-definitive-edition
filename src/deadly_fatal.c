/* A third fatality for the six fighters who are in Deadly Alliance too, and the only one of those who come from there (thirteen of them in src/deadly_fatal_cast.h): the one they had there. The animations, models, cameras and sounds come from
   data/fatalities.ssf (tools/deadly_fatalities.py); that game had the order of events in its code, and here it is again, by the frames of the animation.
   Blood, chunks of meat and shaking are Deception's own. Each runs in the process of the one who does it, and what the victim does in his. */
#include "deadly.h"
#include "tables.h"
#include "platform/main.h"
#include "game/anim_tables.h"
#include "game/game_info.h"
#include "game/ejb.h"
#include "game/fatality.h"
#include "game/blood.h"
#include "game/ncs.h"
#include "game/moves.h"
#include "game/plyr.h"
#include "game/plyr_globals.h"
#include "game/projectile.h"
#include "game/reactions.h"
#include "game/settings.h"
#include "math/gxMath.h"
#include "math/mk_math.h"
#include "libmkparticle/fields.h"
#include "libmkparticle/particle_render.h"
#include "runtime/anim_api_ext.h"
#include "runtime/anim_pdata.h"
#include "runtime/asset.h"
#include "runtime/bone_matcher.h"
#include "runtime/cam.h"
#include "runtime/cam_shake.h"
#include "runtime/mk_obj.h"
#include "runtime/mk_obj_bone.h"
#include "runtime/mk_particle.h"
#include "runtime/mk_pdata.h"
#include "runtime/mk_proc.h"
#include "runtime/plyr_anim_pdata.h"
#include "runtime/plyr_pdata.h"
#include "runtime/section.h"
#include "runtime/sound.h"
#include "flames.h"
#include "files.h"
#include "outfits.h"
#include "bosses.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { F = 1, B, U, D };
enum { RAIDEN, SCORPION, SUBZERO, LIMEI, KENSHI, BORAICHO, SHANG, JAX, KUNGLAO, CAGE, SONYA, KITANA, FROST, NITARA, QUANCHI, DRAHMIN, KANO, REPTILE, MAVADO, CYRAX, HSUHAO, ALL };
/* The buttons are Deadly Alliance's; `apart` is how far from each other it puts the two. */
static const struct { int fighter, button, directions[4]; float apart; } fatalities[] = {
    [RAIDEN] = {23, 2, {B, F, F, F}, 1.3f}, [SCORPION] = {0, 3, {B, B, D, B}, 2.6f}, [SUBZERO] = {3, 2, {B, F, F, D}, 1.4f},
    [LIMEI] = {9, 3, {F, F, D, F}, 1.5f}, [KENSHI] = {12, 2, {F, B, F, D}, 2.25f}, [BORAICHO] = {10, 3, {B, B, B, D}, 2.5f},
    [SHANG] = {40, 1, {U, D, U, D}, 1.2f}, [JAX] = {33, 1, {D, F, F, D}, 2.25f},
    [KUNGLAO] = {36, 3, {D, U, B, 0}, 2.25f}, [CAGE] = {37, 2, {B, F, F, D}, 2.3f}, [SONYA] = {38, 2, {B, F, F, D}, 2.25f},
    [KITANA] = {42, 2, {D, U, F, F}, 1.8f}, [FROST] = {41, 1, {F, B, U, D}, 2.25f}, [NITARA] = {39, 1, {U, U, F, 0}, 2}, [QUANCHI] = {35, 3, {B, B, F, B}, 1.7f},
    [DRAHMIN] = {43, 3, {B, F, F, D}, 2}, [KANO] = {45, 1, {F, U, U, D}, 1.7f},
    [REPTILE] = {47, 3, {U, U, U, F}, 2}, [MAVADO] = {48, 1, {B, B, U, U}, 2.25f},
    [CYRAX] = {46, 2, {F, F, U, 0}, 2.25f}, [HSUHAO] = {49, 2, {F, B, D, D}, 2.25f}};
static int fatality_of(int fighter) { fighter = deadly_usual(fighter); for (int i = 0; i < ALL; i++) if (fatalities[i].fighter == fighter) return i; return -1; }

int deadly_fatality_inputs(int fighter, int* directions, float* to) {
    int n = fatality_of(fighter);
    if (n < 0 || disc_file("fatalities.ssf") == 0) return -1;
    memcpy(directions, fatalities[n].directions, sizeof fatalities[n].directions); directions[4] = 0;
    *to = 4;
    return fatalities[n].button;
}

struct AnimScript* deadly_fatality_clip(int fighter) {        /* what he does in his own */
    struct AnimScript* c = 0; const unsigned int* unused;
    return fatality_load(fatality_of(fighter), &c, 1, &unused) > 0 ? c : 0;
}

/* ---- what they all use ---- */

extern float sfrand(float max), frand(float max), p_animate(void), p_anim_idle(void), player_sleep_forever(void);
extern int f_fatality_finished, exec_tick_ctr;
extern void transition_to_anim_script(AnimPdata* anim, AnimScript* script, unsigned int flags, float frames);
extern unsigned short randu0(unsigned short most);
extern MkFlippedBoneMap flipped_human_bones;
extern void obj_set_color_for_all_materials(MkObj* obj, const RwRGBA* color);
extern int am_i_female(PlyrPdata* fighter);
extern void obj_set_bone_collapse_flag(MkObj* obj, int bone), obj_clear_bone_collapse_flag(MkObj* obj, int bone), random_voice_him(int group);
extern unsigned int mslBankPlayVolPanPitch(void* bank, int id, int track, int priority, float volume, float pan, float pitch, unsigned int flags);
extern void mslBankLoadAsync(void* system, unsigned int flags, char* file, void* response), sound_of_setting(int which, float share);

enum { HAND_R = 0x19, HAND_L = 0x18, HEAD = 0x10, CHEST = 9, NECK = 0xD, CLIPS = 18 };
static AnimScript* clip[CLIPS];         /* first those of who does it, then the victim's */
static const unsigned int* camera; static int camera_length, reacting, dark;       /* dark: it is the dark Raiden, whose lightning is red */
static MkProc *victim, *victim_anim_proc; static AnimPdata* victim_anim; static PlyrInfo* victim_info;

int deadly_fatality_load(void) {
    int n = fatality_of(plyr_pdata->character_id);
    memset(clip, 0, sizeof clip);
    dark = outfit_dark_raiden(plyr_pdata->plyr_num);
    return n >= 0 && (camera_length = fatality_load(n, clip, CLIPS, &camera)) > 0;
}

static void rest(float ticks) { _mkproc_sleep_ticks = ticks; aproc->vtbl->sleep(); }
static float go(MkProcEntryFn next) { aproc->vtbl->jump_sleep(next, 1); return 1; }
static float react_ends(void) { reacting = 0; return go(player_sleep_forever); }
static void he_does(MkProcEntryFn what) { reacting = 1; xfer_player_proc(victim, what); }

enum { DEEP, ZAP, CRACKLE, SCREAM, FRY = SCREAM + 5, SPINE, SKULL = SPINE + 7, TUG, TUG2, TORN, BOUNCE, KICK = BOUNCE + 3, SNAP, SNAP2, SWING, SWING2, FORCE, FORCE2, MIND, POP, TWIST, EYE, EYE2, OUT, SLAM, STOMP, BELLY, BEAM, GUSH, GUSH2, WAIL, FALLS, FALLS2, DEVOURS, RIP, PUNCH = RIP + 3 };
static MslSoundHandle noise(int id) {
    static void* bank; static int asked;
    if (!asked) {
        static struct { void (*callback)(void*); int status; void* result; } response;
        asked = 1; mslBankLoadAsync(0, 0, "fatalities.msb", &response); bank = response.status ? 0 : response.result;
    }
    if (bank == 0) return 0;
    float volume = id == SWING || id == SWING2 ? 0.5f : 1;
    sound_of_setting(3, volume);
    return mslBankPlayVolPanPitch(bank, id, -1, 1, volume * game_settings.volume[3], 0, 1, 1);
}
typedef struct Later { MkHdr hdr; int sound; } Later;
static float p_noise_later(void) { noise(((Later*)pdata_of_proc(aproc))->sound); return -1; }
static void noise_later(int id, int ticks) {
    Later* l = 0; MkProc* p = _create_mkproc_generic_tinystack(0xA03A, 0x27, p_noise_later, sizeof *l, &l);
    if (p && l) { l->sound = id; p->sleep_ticks = ticks; }
}

/* blood: sprays by the bits of Deception's kinds, and streams that go on until they are stopped */
/* The shouts stand in groups, and from the fourth on the two games number those differently as well: 16 is a death scream there and a taunt in Deception.
   It has a cry for a middling blow to the head (3) and to the body (6), which Deception keeps in one group with the light one's. */
int their_shout(int group) { static const signed char ours[] = {0, 1, 2, 2, 3, 4, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}; return group < 0 || group > 17 ? -1 : ours[group]; }
static void shout(int theirs) { random_voice(their_shout(theirs)); }
static void he_shouts(int theirs) { random_voice_him(their_shout(theirs)); }
/* The two games number their blood differently, so a number of Deadly Alliance's must not be used as it is. Its 1 (10 ticks) is SPRAY, its 8 (71 ticks) is LARGE
   (70 here), 2 is BURST, 4 is BURST_FAST and 16 is GLOP. Deception's own 4, RAIN, never ends by itself: from a victim's torn neck only, not from whoever is still to pose. */
enum { SPRAY = 1, LARGE = 2, RAIN = 4, BURST = 8, BURST_FAST = 16, GLOP = 32 };
static void spray(int kinds, MkObj* obj, int bone, PlyrPdata* owner) { start_blood_particles(kinds, bone, owner, obj); }
typedef struct Stream { MkHdr* it; unsigned int life; } Stream;
static Stream streams[4];
static void stream(int which, PlyrPdata* owner, MkObj* obj, int bone, Vec at, Vec way) {
    GusherPdata* g = start_gusher(heart_beat, owner, obj, bone, &at, &way);
    streams[which] = (Stream){(MkHdr*)g, g ? ((MkHdr*)g)->instance : 0};     /* its header comes first */
}
static void stream_stops(int which) {
    MkHdr* g = streams[which].it;
    if (g && g->instance == streams[which].life) g->typed_vtbl->destroy(g);
    streams[which].it = 0;
}
static void pool(Vec at) { at.y = g_game_info.ground_height + 0.01f; spawn_bld_splat("blpuddle2", victim_info->pdata, &at); }
typedef struct Pool { MkHdr hdr; Vec at; float wide; int many, done, every; } Pool;
static float p_pool(void) {
    Pool* p = (Pool*)pdata_of_proc(aproc); float a = p->done * 2.4f, far = p->wide * sqrtf((float)p->done / p->many);
    Vec at = {p->at.x + far * cosf(a), g_game_info.ground_height + 0.01f, p->at.z + far * sinf(a)};
    spawn_decal_emitter("blpuddle2", victim_info->pdata, &at, 0, frand(6.2f) + 0.01f);
    return ++p->done > p->many ? -1 : p->every;
}
static void slow_pool(Vec at, float wide, int many, int every) {     /* several that run into each other */
    Pool* p = 0;
    if (_create_mkproc_generic_tinystack(0xA041, 0x27, p_pool, sizeof *p, &p) && p) { p->at = at; p->wide = wide; p->many = many; p->done = 0; p->every = every; }
}
static void big_pool(Vec at, float wide, int many) { slow_pool(at, wide, many, 2); }
static void drops(MkObj* obj, int bone) { Vec at; get_bone_world_pos(obj, bone, &at); at.y = g_game_info.ground_height + 0.01f; spawn_bld_splat("blsplat", victim_info->pdata, &at); }
static void meat(MkObj* obj, int bone) { pfx_spawn_at_bid("meatchunk", obj, bone); }
/* pieces that fly and stay on the floor; Deception has some of each */
enum { DRUMSTICK = 0x20007, HEART = 0x20008, KIDNEY, LIVER, MEAT_LARGE, MEAT_MEDIUM, MEAT_SMALL, RIBS, STOMACH, GUTS };
static void piece(int which, MkObj* obj, int bone, float fast) {
    Vec speed = {sfrand(fast), fast + frand(fast), sfrand(fast)}, turn = {sfrand(0.2f), sfrand(0.2f), sfrand(0.2f)};
    start_gore2_pebbles(which, bone, obj, victim_info->pdata, &speed, &turn, 0, 0, -0.004f, -0.4f, 3);
}

/* an object that is thrown, bounces and comes to rest */
typedef struct Path { MkHdr hdr; MkObj* obj; unsigned int life; Vec speed, turn; float gravity, keeps, high; int bounces; void (*lands)(struct Path*); } Path;
static float p_path(void) {
    Path* p = (Path*)pdata_of_proc(aproc);
    MkObj* o = MK_HDR_LIVE(p->obj, p->life);
    if (o == 0) return -1;
    p->speed.y += p->gravity * game_speed;
    v3_x_v_add_v3(&o->pos.value, &p->speed, game_speed);
    float floor = g_game_info.ground_height + p->high; int still = 0;
    if (o->pos.value.y <= floor && p->speed.y < 0) {
        o->pos.value.y = floor; p->speed.y *= -p->keeps; p->speed.x *= p->keeps; p->speed.z *= p->keeps; scale_v3(&p->turn, &p->turn, p->keeps);
        if (p->lands) p->lands(p);
        p->bounces++;
        still = p->speed.y < 0.01f || p->bounces > 5;
    }
    o->ang.x += p->turn.x * game_speed; o->ang.y += p->turn.y * game_speed; o->ang.z += p->turn.z * game_speed;
    update_mkobj(o);
    return still ? -1 : 1;
}
static Path* thrown(MkObj* obj, Vec speed, Vec turn, float gravity, float keeps, float high, void (*lands)(Path*)) {
    Path* p = 0;
    if (_create_mkproc_generic_tinystack(0x601C, 0x1B, p_path, sizeof *p, &p) == 0 || p == 0) return 0;
    p->obj = obj; p->life = obj->hdr.instance; p->speed = speed; p->turn = turn; p->gravity = gravity; p->keeps = keeps; p->high = high; p->bounces = 0; p->lands = lands;
    return p;
}
static MkObj* model(const char* name, int kind) {
    MkObj* o = load_named_model_from_slot(FATALITY_SLOT, name, kind, 0);
    if (o == 0) return 0;
    o->light_flags = 4; o->flags.airborne = 1;
    insert_fgnd_mkobj(o); mk_insert(&o->hdr, &his_obj->child_list);
    return o;
}

/* Both take their places, and then move together if that is too near the edge. The middle is the floor's, once the arena has had its say; where that
   allows more room than most, as on the Lost Warriors' lower floor, whose middle it gives wrong, so do we. */
extern float fatality_middle[2], fatality_radius;
static void stay_inside(void) {
    Vec a = plyr_obj->pos.value, b = his_obj->pos.value, face = plyr_obj->ang, back = his_obj->ang; const float most = fmaxf(10, fatality_radius);
    const float mx = fatality_middle[0], mz = fatality_middle[1], one = sqrtf((a.x - mx) * (a.x - mx) + (a.z - mz) * (a.z - mz)), two = sqrtf((b.x - mx) * (b.x - mx) + (b.z - mz) * (b.z - mz)), long_way = fmaxf(one, two);
    if (long_way > most) { const Vec* far = two > one ? &b : &a; float x = (far->x - mx) * (long_way - most) / long_way, z = (far->z - mz) * (long_way - most) / long_way; a.x -= x; a.z -= z; b.x -= x; b.z -= z; }
    move_player(plyr_obj, &a, &face); move_player(his_obj, &b, &back);       /* also where the arena has moved them: or they would walk there from where they were, and stop at walls between, as on the ship's lower deck */
}
static void stand_apart(float apart) {
    if (his_obj->flags.bit0A_6 == plyr_obj->flags.bit0A_6) his_obj->flags.bit0A_6 ^= 1;
    pose_anim(victim_anim, 1);
    Vec way, a = plyr_obj->pos.value, b = his_obj->pos.value, face = plyr_obj->ang, back = his_obj->ang;
    xz_unit_vector(&way, &a, &b);
    face.y = gxMathArcTanYX(way.x, way.z); back.y = norm_angle(face.y + 3.14159265f);
    b.x = a.x + way.x * apart; b.z = a.z + way.z * apart;
    move_player(plyr_obj, &a, &face); move_player(his_obj, &b, &back);
}
static void places(float apart) { stand_apart(apart); stay_inside(); }

/* ---- Raiden: his hands go into the chest and all that he has follows ---- */

enum { SPARK, ARC, SMOKE, BURNT, CHUNKS, SKINS, BURSTS, MOST = 200 };
static const struct { const char* picture; int wide, one, high, frames; float ticks, depth; int loops; } looks[] = {      /* as Deadly Alliance has them */
    {"DA_SPARK", 64, 16, 16, 16, 8, -1000, 0}, {"DA_ARC", 64, 16, 16, 16, 1, -1000, 1}, {"DA_SMOKE", 64, 16, 16, 16, 4, -1000, 0},
    {"DA_BURNT", 64, 16, 16, 16, 4, -1010, 1}, {"DA_CHUNKS", 128, 32, 32, 16, 2, -1020, 1}, {"DA_SKINS", 128, 32, 32, 16, 2, -1020, 1}, {"DA_BURST", 128, 42, 64, 6, 5, -1030, 0}};
typedef struct Effect { MkHdr hdr; MkObj* obj; unsigned int life; int kind, wild; Vec at, way; float size, range; Cloud cloud; Flame flames[MOST]; unsigned char bounces[MOST]; float lies[MOST]; } Effect;
static int effects;                     /* which of them go on, by bits */
static Vec near_to(Vec at, float x, float y, float z) { return (Vec){at.x + sfrand(x), at.y + sfrand(y), at.z + sfrand(z)}; }
static void effect_more(Effect* e, int n) {
    while (n-- > 0 && e->cloud.count < e->cloud.most) {
        int i = e->cloud.count; Flame* f = 0; Vec at = e->at;
        e->bounces[i] = 0; e->lies[i] = 0;
        switch (e->kind) {
        case SPARK: f = flame(&e->cloud, near_to(at, 0.6f, 0.2f, 0.6f), 0.2f, 1e6f); f->speed = (Vec){sfrand(0.02f), 0.02f + frand(0.04f), sfrand(0.02f)}; f->r = f->g = 200; break;
        case ARC: at.y += 0.05f + frand(0.02f); f = flame(&e->cloud, near_to(at, 0.3f, 0, 0.3f), 0.2f, 30); f->speed = (Vec){sfrand(0.02f), -frand(0.002f), sfrand(0.02f)}; break;
        case SMOKE: f = flame(&e->cloud, near_to(at, 0.6f, 0.2f, 0.6f), 0.75f, 60); f->speed = (Vec){sfrand(0.04f), 0.01f + frand(0.04f), sfrand(0.04f)}; break;
        case BURNT: case CHUNKS: case SKINS:
            f = flame(&e->cloud, e->wild ? near_to(at, 0.3f, 0.1f, 0.2f) : near_to(at, 0.2f, 0.05f, 0.2f), e->size * (1 + frand(e->range)), 1e6f);
            f->speed = e->wild ? (Vec){sfrand(0.05f), frand(0.15f) - 0.05f, sfrand(0.05f)} : (Vec){sfrand(0.1f), frand(0.03f), sfrand(0.1f)};
            v3_x_v_add_v3(&f->speed, &e->way, 1); f->age = randu0(20); if (e->kind == BURNT) f->r = f->g = f->b = 200;
            break;
        default: f = flame(&e->cloud, near_to(at, 0.3f, 0.1f, 0.3f), 0.25f, 60); f->speed = (Vec){sfrand(0.05f), frand(0.05f), sfrand(0.05f)}; f->r = f->g = f->b = 200;
        }
        f->angle = 0;
    }
}
static float p_effect(void) {
    Effect* e = (Effect*)pdata_of_proc(aproc);
    if (MK_HDR_LIVE(e->obj, e->life) == 0) return -1;
    int on = effects >> e->kind & 1, pieces = e->kind >= BURNT && e->kind <= SKINS, stays = pieces ? e->kind == BURNT ? 3 : 5 : 3;
    float drag = powf(0.98f, game_speed), floor = g_game_info.ground_height;
    for (int i = 0; i < e->cloud.count; i++) {
        Flame* f = &e->cloud.flame[i]; int lies = 0;
        if (pieces || e->kind == SPARK) {
            if (f->at.y < floor + (pieces ? 0.5f * f->size : 0.1f) && f->speed.y < 0) { e->bounces[i]++; f->speed.y *= -0.3f; }
            lies = e->bounces[i] >= stays;
            if (lies) { f->speed = (Vec){0, 0, 0}; if (!pieces) { e->lies[i] += game_speed; f->alpha = 255 * (1 - e->lies[i] / 91); } }
            else { if (pieces) { f->speed.x *= drag; f->speed.z *= drag; } f->speed.y -= (pieces ? 0.003f : 0.002f) * game_speed; }
        } else if (e->kind == BURSTS) { f->speed.y -= 0.002f * game_speed; f->size = 0.25f * (1 + 2 * f->age / 61); f->alpha = 255 * (1 - f->age / 61); }
        else if (e->kind == SMOKE) {
            float left = 1 - f->age / 13; f->r = f->g = left * 150 < 100 ? 100 : (unsigned char)(left * 150); f->b = left * 255 < 100 ? 100 : (unsigned char)(left * 255);
            if (dark) { unsigned char blue = f->b; f->b = f->r; f->r = blue; }
            f->alpha = 200 * (1 - f->age / 61);
        }
        v3_x_v_add_v3(&f->at, &f->speed, game_speed);
        if (!lies || !pieces) f->age += game_speed;
        if (f->age >= f->life || e->lies[i] >= 90) { int last = --e->cloud.count; e->cloud.flame[i] = e->cloud.flame[last]; e->bounces[i] = e->bounces[last]; e->lies[i--] = e->lies[last]; }
    }
    if (on) {
        if (e->kind == ARC) get_bone_world_pos(e->obj, CHEST, &e->at); else e->at = e->obj->pos.value;
        effect_more(e, e->kind == SMOKE ? 2 : e->kind == ARC ? randu0(5) == 1 : 1);
    }
    return on || e->cloud.count ? 1 : -1;
}
typedef struct Shards { int bone, many, wild; Vec way; float size, range; } Shards;
static void shards(MkObj* obj, int kind, Shards how) {
    Effect* e = 0;
    if (_create_mkproc_generic_tinystack(0xA03B, 0x1F, p_effect, sizeof *e, &e) == 0 || e == 0) return;
    e->obj = obj; e->life = obj->hdr.instance; e->kind = kind; e->wild = how.wild; e->way = how.way; e->size = how.size; e->range = how.range;
    flames_start(&e->hdr, &e->cloud, e->flames, how.many, FATALITY_SLOT, looks[kind].picture, looks[kind].wide, looks[kind].one, looks[kind].frames, looks[kind].ticks, looks[kind].depth);
    MkPfx* fx = e->cloud.pfx;
    if (fx) {
        PfxTextureAnim* a = &fx->vm.texture_anim; float high = (float)looks[kind].high / looks[kind].wide; int across = looks[kind].wide / looks[kind].one;
        a->mode = looks[kind].loops; a->v_step = high;
        for (int i = 0; i < looks[kind].frames; i++) a->frames[i].v = i / across * high;
    }
    if (kind < BURNT) effects |= 1 << kind;
    else { get_bone_world_pos(obj, how.bone, &e->at); effect_more(e, how.many); }
}
static void effect(MkObj* obj, int kind) { shards(obj, kind, (Shards){3, kind == SPARK ? 200 : kind == BURSTS ? 50 : 100, 0, {0, 0.04f, 0}, 0.1f, 2}); }
typedef struct Burn { MkHdr hdr; MkObj* obj; unsigned int life; int ticks; } Burn;
static float p_burn(void) {                 /* he turns black */
    Burn* b = (Burn*)pdata_of_proc(aproc);
    if (MK_HDR_LIVE(b->obj, b->life) == 0) return -1;
    float left = 1 - b->ticks++ / 60.0f; unsigned char c = (unsigned char)(255 * (left < 0.12f ? 0.12f : left));
    RwRGBA colour = {c, c, c, 255};
    obj_set_color_for_all_materials(b->obj, &colour);
    return left <= 0.12f ? -1 : 1;
}
static void raiden(void) {
    int hand = get_bid_with_flip(plyr_obj, HAND_R), other = get_bid_with_flip(plyr_obj, HAND_L);
    transition_to_anim_script(victim_anim, clip[1], 3, 0.1f);
    ani_to_frame_x(23);
    BoneMatcherState* held = start_bone_matcher(plyr_obj, HAND_R, his_obj, CHEST, 3);
    unsigned int held_life = held ? held->hdr.instance : 0;
    if (held) held->child_weight = 0.8f;
    ani_to_frame_x(26);
    spray(LARGE, his_obj, CHEST, his_pdata); plyr_bleed_large_ext(his_pdata, CHEST, his_pdata);
    obj_set_bone_collapse_flag(plyr_obj, hand); noise(DEEP); random_voice_him(5);
    ani_to_frame_x(62);
    spray(LARGE, his_obj, CHEST, his_pdata); noise(DEEP);
    obj_set_bone_collapse_flag(plyr_obj, other); random_voice_him(5);
    ani_to_frame_x(120);
    his_obj->flags.launched = 0; if (held) held->child_weight = 0.2f;
    ani_to_frame_x(130);
    plyr_bleed_large_ext(plyr_pdata, HAND_R, plyr_pdata); plyr_bleed_large_ext(plyr_pdata, HAND_L, plyr_pdata);
    ani_to_frame_x(160);
    effects = 0; effect(his_obj, SPARK); effect(his_obj, ARC); noise(ZAP); noise(CRACKLE);
    ani_to_frame_x(180);
    effect(his_obj, SMOKE);
    noise(SCREAM + (his_pdata->character_id == 33 ? 0 : am_i_female(his_pdata) ? 1 : 2));
    ani_to_frame_x(200);
    noise(CRACKLE);
    Burn* burn = 0;
    if (_create_mkproc_generic_tinystack(0xA03C, 0x1F, p_burn, sizeof *burn, &burn) && burn) { burn->obj = his_obj; burn->life = his_obj->hdr.instance; burn->ticks = 0; }
    ani_to_frame_x(260);
    noise(ZAP);
    for (int i = 0; i < 5; i++) { plyr_anim_pdata->frame -= 60; victim_anim->frame -= 60; ani_to_frame_x(260); }
    ani_to_frame_x(310);
    noise(FRY);
    obj_clear_bone_collapse_flag(plyr_obj, hand); obj_clear_bone_collapse_flag(plyr_obj, other);
    if (held && held->hdr.instance == held_life) held->hdr.typed_vtbl->destroy(&held->hdr);
    effects &= ~(1 << ARC);
    Vec at; get_bone_world_pos(his_obj, 3, &at);
    effect(his_obj, BURNT); effect(his_obj, CHUNKS); effect(his_obj, BURSTS); spray(BURST_FAST | GLOP, his_obj, 3, his_pdata);
    hide_player(his_pdata, 1); pool(at);
    f_fatality_finished = 1;
    ani_to_frame_x(330); effects = 0;
    ani_to_end();
    rest(60);
}

/* ---- Scorpion: the spear takes the head off, and what comes back is the skull ---- */

static void skull_lands(Path* p) {
    static const float up[] = {0.04f, 0.03f, 0.02f};
    Vec at = p->obj->pos.value; at.y = g_game_info.ground_height + 0.01f;
    if (p->bounces > 2) { p->speed = (Vec){0, 0, 0}; return; }
    spawn_bld_splat("blsplat", victim_info->pdata, &at); noise(BOUNCE + p->bounces);
    p->speed.y = up[p->bounces]; p->gravity = -0.002f;
}
static const Vec none = {0, 0, 0};
static void head_streams(int bone, Vec way) { stream(0, plyr_pdata, plyr_obj, bone, none, way); way.x = -way.x; stream(1, plyr_pdata, plyr_obj, bone, none, way); }
static float sc_hangs(void) {
    stream_stops(0); stream_stops(1);
    blend_to_ani(clip[2], 0, 0.1f);
    for (;;) { ani_to_end(); ani_1_frame(); rest(1); }
}
static float sc_hit(void) {
    random_voice(14); spray(LARGE, plyr_obj, HEAD, plyr_pdata);
    head_streams(HEAD, (Vec){0.75f, 0.1f, 0});
    blend_to_ani(clip[1], 3, 0.1f); ani_to_frame_x(10); ani_to_blend_frame(10);
    return go(sc_hangs);
}
static float sc_tugged(void) {
    head_streams(HEAD, (Vec){0.75f, 0.1f, 0});
    blend_to_ani(clip[3], 3, 0.1f); ani_to_frame_x(20); ani_to_blend_frame(10);
    return go(sc_hangs);
}
static float sc_falls(void) {
    stream_stops(0); stream_stops(1);
    head_streams(NECK, (Vec){0.25f, 0.75f, 0});
    blend_to_ani(clip[4], 3, 0.1f); ani_to_frame_x(90);
    plyr_obj->ang.y = norm_angle(plyr_obj->ang.y - 3.14159265f);
    set_anim_script(plyr_anim_pdata, clip[5], 3); plyr_obj->flags.bit09_4 = 1;
    ani_to_frame_x(53); random_hit(9); shake_camera(2, 0.015f);
    ani_to_frame_x(73); random_hit(9); shake_camera(2, 0.015f);
    pool(plyr_obj->pos.value);
    ani_to_end();
    return react_ends();
}
int deadly_spear; MkObj* deadly_spear_through;
void deadly_spear_hits(void) { he_does(sc_hit); }
static void scorpion(void) {
    Vec hand, head, way;
    his_obj->ang.y = plyr_obj->ang.y; his_obj->flags.bit0A_6 ^= 1;      /* the victim's animations are made for one who has his back to him, and is pulled around */
    plyr_anim_pdata->step = 0.75f;
    ani_to_frame_x(105);
    noise(SKULL); plyr_anim_pdata->step = 1;
    get_bone_world_pos(plyr_obj, get_bid_with_flip(plyr_obj, HAND_R), &hand); get_bone_world_pos(his_obj, HEAD, &head);
    v3_sub_v3(&way, &head, &hand); scale_v3(&way, &way, 0.14f);
    deadly_spear = 1; deadly_spear_through = 0;
    MkProc* spear = fire_sc_spear(plyr_pdata, &way, HEAD, 1, 0, 0); unsigned int spear_life = spear ? spear->instance : 0;
    ani_to_frame_x(330); he_does(sc_tugged); random_voice_him(3); noise(TUG);
    ani_to_frame_x(430); he_does(sc_tugged); random_voice_him(3); noise(TUG2);
    ani_to_frame_x(548);
    if (spear && spear->instance == spear_life) xfer_proc(spear, p_sc_spear_retract);
    deadly_spear = 0; deadly_spear_through = 0;
    ani_to_frame_x(550);
    f_fatality_finished = 1; shake_camera(3, 0.04f);
    get_bone_world_pos(his_obj, HEAD, &head);
    he_does(sc_falls); random_voice_him(3); noise(TORN);
    ani_1_frame();
    obj_set_bone_collapse_flag(his_obj, HEAD);
    get_bone_world_pos(plyr_obj, get_bid_with_flip(plyr_obj, HAND_R), &hand);
    v3_sub_v3(&way, &hand, &head); scale_v3(&way, &way, 0.014f); way.y = 0.06f;
    MkObj* skull = model("DA_SKULL", 0x6005);
    if (skull) {
        skull->pos.value = head; skull->ang.y = his_obj->ang.y; skull->flags.scale_active = 1; skull->scale = (Vec){1.7f, 1.7f, 1.7f};
        thrown(skull, way, (Vec){0.06f + sfrand(0.02f), 0.1f + sfrand(0.02f), 0}, -0.004f, 0.7f, 0.18f, skull_lands);
    }
    meat(his_obj, NECK); spray(BURST, his_obj, NECK, his_pdata);
    ani_to_frame_x(615); ani_to_end();
    while (reacting) rest(5);
    stream_stops(0); stream_stops(1);
}

/* ---- Sub-Zero: he takes the spine out ---- */

static void subzero(void) {
    static const int bones[] = {0x1000, 0x1001, 0x1002, 0x1003, 0x1004, 0x1005, 0x1006, 0x1007, 0x1008, 0x1009, 0x100A, 0x100B, 0x100C, 0x100D, 0x100E, 0x100F, 0x1010, 0x1011, 0x1012, 0x1013, 0x1014, 0x1015, 0x1016,
        0x1017, 0x1018, 0x1019, 0x101A, 0x101B, 0x101C, 0x101D, 0x101E, 0x101F, 0x1020, 0x1021, 0x1022, 0x1023, 0x1024, 0x1025, 0x1026, 0x1027, 0x1028, 0x1029, 0x102A, 0x102B, 0x102C, 0x102D, 0x1036, 0x1037,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 0x2001, 0x2002, 0x2003, 0x2004, 0x2005, 0x2006, 0x2007, 0x2008, 0x2009, 0x200A, 0x200B, 0x200C, 0x200D, 0};
    static const int at[] = {152, 250, 333, 430}, kinds[] = {LARGE | GLOP, SPRAY, SPRAY, LARGE};
    int hand = get_bid_with_flip(plyr_obj, HAND_R); BoneMatcherState* held = 0; unsigned int held_life = 0; Vec p;
    transition_to_anim_script(victim_anim, clip[1], 3, 0.1f);
    MkObj* spine = load_named_model_from_slot(FATALITY_SLOT, "DA_SPINE", 0x6005, 0);
    AnimPdata* moves = 0;
    if (spine && !build_bones_tbl(spine, bones)) spine = 0;
    if (spine && create_mkproc_anim(0x5002, p_animate, &moves)) {
        spine->flipped_bone_map = &flipped_human_bones; spine->flags.hidden = 1; spine->flags.bit0A_6 = his_obj->flags.bit0A_6; spine->light_flags = his_obj->light_flags;
        spine->pos.value = his_obj->pos.value; spine->ang = his_obj->ang;
        moves->obj = spine; moves->obj_instance = spine->hdr.instance;
        set_anim_script(moves, clip[2], 3); moves->step = 1;
        insert_fgnd_mkobj(spine); mk_insert(&spine->hdr, &his_obj->child_list);
    }
    ani_to_frame_x(45);
    plyr_obj->pos_vel.x = plyr_obj->pos_vel.z = 0;
    for (int i = 0; i < 4; i++) {
        ani_to_frame_x(at[i]);
        random_voice_him(i == 0 ? 4 : i == 3 ? 14 : 5);
        if (i == 0) { shake_camera(2, 0.02f); held = start_bone_matcher(plyr_obj, HAND_R, his_obj, 3, 10); held_life = held ? held->hdr.instance : 0; meat(plyr_obj, hand); }
        spray(kinds[i], plyr_obj, hand, his_pdata); drops(plyr_obj, hand);
        noise(SPINE + (i ? i + 1 : 0)); if (i == 0) noise_later(SPINE + 1, 30); if (i == 3) noise_later(SPINE + 5, 10);
    }
    ani_to_frame_x(449);
    f_fatality_finished = 1; noise(SPINE + 6);
    if (held && held->hdr.instance == held_life) held->hdr.typed_vtbl->destroy(&held->hdr);
    held = 0;
    if (spine) { spine->pos.value = his_obj->pos.value; spine->flags.hidden = 0; held = start_bone_matcher(plyr_obj, HAND_R, spine, 3, 0); held_life = held ? held->hdr.instance : 0; }
    spray(LARGE, plyr_obj, hand, his_pdata); meat(his_obj, 3);
    piece(HEART, his_obj, 3, 0.03f); piece(MEAT_MEDIUM, his_obj, 3, 0.03f); piece(MEAT_LARGE, his_obj, 3, 0.03f); piece(MEAT_SMALL, his_obj, 3, 0.04f);
    ani_to_frame_x(710);
    if (held && held->hdr.instance == held_life) held->hdr.typed_vtbl->destroy(&held->hdr);
    get_bone_world_pos(his_obj, 3, &p); pool(p);
    ani_to_end();
    rest(60);
}

/* ---- Li Mei: a spin that carries the victim along, and a kick that takes the head ---- */

static float lm_falls(void) {
    shake_hit_voice(2, 0.02f, 2, -1); force_away(0.2f, 6, 0.8f, 8);
    blend_to_ani(clip[4], 3, 0.5f); set_ani_speed(0.5f); ani_to_frame_x(20);
    blend_to_ani(clip[3], 3, 0.05f);
    ani_to_frame_x(53); random_hit(9);
    ani_to_frame_x(73); random_hit(9); pool(plyr_obj->pos.value);
    ani_to_end();
    return react_ends();
}
static void both_ways(PlyrPdata* owner, MkObj* obj, int bone, Vec at, Vec way) { stream(0, owner, obj, bone, at, way); way.x = -way.x; stream(1, owner, obj, bone, at, way); }
static void limei(void) {
    static const Vec sides = {0.2f, 0.7f, 0.2f};
    int foot = get_bid_with_flip(plyr_obj, 8); float faced; const RwV3d* ahead; Vec at;
    ani_to_frame_x(48); random_hit(7); random_voice(10);
    ani_to_frame_x(132); random_hit(7); ani_to_frame_x(161); random_hit(7); ani_to_frame_x(170); random_hit(7);
    ani_to_frame_x(178); random_voice(1);
    at.x = his_obj->pos.value.x - plyr_obj->field_24->at.x * 1.25f - plyr_obj->pos.value.x; at.z = his_obj->pos.value.z - plyr_obj->field_24->at.z * 1.25f - plyr_obj->pos.value.z;
    plyr_obj->pos_vel.x = at.x * 0.125f; plyr_obj->pos_vel.z = at.z * 0.125f; plyr_obj->flags.moving = 1;
    ani_to_frame_x(186);
    noise(KICK); plyr_obj->pos_vel.x = plyr_obj->pos_vel.y = plyr_obj->pos_vel.z = 0;
    victim_anim->frame = victim_anim->high_frame - 2;
    transition_to_anim_script_frame(victim_anim, clip[2], 3, 0.5f, 186);
    faced = his_obj->ang.y; his_obj->ang.y = norm_angle(faced + 3.14159265f);
    spray(LARGE | GLOP, plyr_obj, foot, his_pdata); ahead = &plyr_obj->field_24->at; shards(his_obj, SKINS, (Shards){3, 200, 1, {0.1f * ahead->x, 0.1f * ahead->y, 0.1f * ahead->z}, 0.07f, 1.75f});
    ani_x_more_frames(10); random_voice_him(14);
    get_bone_world_pos(plyr_obj, foot, &at); his_obj->pos.value.x = at.x; his_obj->pos.value.z = at.z;
    ani_to_frame_x(199); spray(SPRAY | BURST_FAST, plyr_obj, foot, his_pdata); both_ways(his_pdata, his_obj, 6, none, sides);
    ani_to_frame_x(245); noise(SWING); noise(SNAP); stream_stops(0); stream_stops(1); spray(SPRAY, plyr_obj, foot, his_pdata);
    ani_to_frame_x(337); spray(SPRAY, plyr_obj, foot, his_pdata); noise(SWING2);
    ani_to_frame_x(357); noise(SWING); noise(SNAP2); ahead = &plyr_obj->field_24->at; shards(his_obj, SKINS, (Shards){3, 200, 0, {-0.05f * ahead->x, -0.05f * ahead->y, -0.05f * ahead->z}, 0.05f, 0.75f}); spray(SPRAY | BURST_FAST, plyr_obj, foot, his_pdata); both_ways(his_pdata, his_obj, 6, none, sides);
    ani_to_frame_x(380); get_bone_world_pos(plyr_obj, foot, &at); pool(at);
    ani_to_blend_frame(10); stream_stops(0); stream_stops(1);
    xfer_proc(plyr_anim_proc, p_anim_idle); rest(60); xfer_proc(plyr_anim_proc, p_animate);
    plyr_anim_pdata->step = 0.7f; blend_to_ani(clip[1], 3, 0.1f);
    ani_to_frame_x(11);
    f_fatality_finished = 1; random_voice(0); ahead = &plyr_obj->field_24->at; shards(his_obj, CHUNKS, (Shards){HEAD, 200, 1, {0.1f * ahead->x, 0.01f, 0.1f * ahead->z}, 0.08f, 2}); plyr_anim_pdata->step = 0.5f;
    obj_set_bone_collapse_flag(his_obj, HEAD); for (int i = 0; i < 5; i++) piece(i < 2 ? MEAT_MEDIUM : MEAT_SMALL, his_obj, NECK, 0.04f);
    his_obj->ang.y = faced; he_does(lm_falls);
    spray(SPRAY | BURST_FAST | GLOP, plyr_obj, foot, his_pdata); both_ways(his_pdata, his_obj, NECK, none, sides);
    ani_to_end();
    while (reacting) rest(10);
    rest(60);
}

/* ---- Kenshi: his mind does it, one part after the other ---- */

enum { AURA = 90, RINGS = 10 };
typedef struct Aura { MkHdr hdr; MkObj* obj; unsigned int life; int ticks; Cloud cloud; Flame flames[AURA]; } Aura;
static float p_aura(void) {
    static const unsigned char bones[] = {0x10, 9, 3, 0x14, 0x15, 0x18, 0x19, 4, 5, 7, 8};
    Aura* a = (Aura*)pdata_of_proc(aproc); Vec at;
    if (MK_HDR_LIVE(a->obj, a->life) == 0) return -1;
    if (a->ticks++ < 850) for (int i = 0; i < 2; i++) {
        get_bone_world_pos(a->obj, bones[randu0(sizeof bones)], &at);
        Flame* f = flame(&a->cloud, around(at, 0.06f), 0.3f, 24); f->alpha = 90; f->speed.y = 0.01f; f->fade = 0.95f;
    }
    cloud_tick(&a->cloud);
    return a->ticks < 850 || a->cloud.count ? 1 : -1;
}
static void aura(MkObj* obj) {
    Aura* a = 0;
    if (_create_mkproc_generic_tinystack(0xA03D, 0x1F, p_aura, sizeof *a, &a) == 0 || a == 0) return;
    a->obj = obj; a->life = obj->hdr.instance; a->ticks = 0;
    flames_start(&a->hdr, &a->cloud, a->flames, AURA, FATALITY_SLOT, "DA_AURA", 0, 0, 1, 1, -1000);
}
typedef struct Beam { MkHdr hdr; MkObj *from, *to, *ring[RINGS]; unsigned int from_life, to_life, ring_life[RINGS]; float ticks, far; int bone; } Beam;     /* far: Shang Tsung's does not end at the victim but so far away */
static int beam_on;
static float p_beam(void) {                 /* rings from his forehead to the victim, wider as they go */
    Beam* b = (Beam*)pdata_of_proc(aproc); Vec from, to, way;
    int live = beam_on && MK_HDR_LIVE(b->from, b->from_life) && MK_HDR_LIVE(b->to, b->to_life);
    if (live) { get_bone_world_pos(b->from, HEAD, &from); get_bone_world_pos(b->to, b->bone, &to); v3_sub_v3(&way, &to, &from); }
    b->ticks += game_speed;
    for (int i = 0; i < RINGS; i++) {
        MkObj* o = MK_HDR_LIVE(b->ring[i], b->ring_life[i]);
        if (o == 0) continue;
        if (!live) { o->hdr.typed_vtbl->destroy(&o->hdr); continue; }
        float s = fmodf(i / (float)RINGS + b->ticks * 0.02f, 1), size = 0.15f + 0.6f * s;
        o->pos.value = (Vec){from.x + way.x * s, from.y + way.y * s, from.z + way.z * s};
        if (b->far) {
            Vec one = way; normalize_v3(&one); v3_to_xy_ang(&o->ang, &one);
            s = fmodf(i * 0.3f + b->ticks * 0.05f, b->far); size = 2 * s / b->far + 0.5f; o->pos.value = from; v3_x_v_add_v3(&o->pos.value, &one, s);
        } else o->ang.y = gxMathArcTanYX(way.x, way.z);
        o->scale = (Vec){size, size, size}; update_mkobj(o);
    }
    return live ? 1 : -1;
}
static void beam(const char* name, int bone, float far) {
    Beam* b = 0;
    if (_create_mkproc_generic_tinystack(0xA03E, 0x1B, p_beam, sizeof *b, &b) == 0 || b == 0) return;
    memset(&b->hdr + 1, 0, sizeof *b - sizeof b->hdr);
    b->from = plyr_obj; b->from_life = plyr_obj->hdr.instance; b->to = his_obj; b->to_life = his_obj->hdr.instance; beam_on = 1; b->bone = bone; b->far = far;
    for (int i = 0; i < RINGS; i++) {
        MkObj* o = b->ring[i] = model(name, 0x6010);
        if (o == 0) continue;
        if (far > 0) obj_set_color_for_all_materials(o, &(RwRGBA){128, 128, 128, 255});
        obj_create_sobjs(o); o->flags.scale_active = 1; b->ring_life[i] = o->hdr.instance;
        MkSobj* s = obj_first_sobj(o); if (s) { s->render_flags = 0x20002; s->z_offset = -1000; }
    }
}
static int hangs_in;                        /* which animation he hangs in */
static float ke_hangs(void) { blend_to_ani(clip[hangs_in], 0, 0.1f); for (;;) { plyr_anim_pdata->frame = 0; ani_to_end(); } }
static float ke_part(int which, float frame, int sound, int voice) {
    blend_to_ani(clip[which], 3, 0.1f); ani_to_frame_x(frame); noise(sound); random_voice(voice);
    if (which == 13) spray(BURST_FAST, plyr_obj, CHEST, plyr_pdata);
    ani_to_blend_frame(10); plyr_anim_pdata->step = 1; hangs_in = which + 1;
    return go(ke_hangs);
}
static float ke_lifted(void) { spray(BURST, plyr_obj, 0x11, plyr_pdata); spray(BURST, plyr_obj, 0x12, plyr_pdata); random_voice(9); ani_to_frame_x(109); hangs_in = 6; return go(ke_hangs); }
static void eye_lands(Path* p) {
    Vec at = p->obj->pos.value; at.y = g_game_info.ground_height + 0.01f;
    if (p->bounces < 2) spawn_bld_splat("blsplat", victim_info->pdata, &at);
    noise(p->bounces ? EYE : EYE2); p->gravity = -0.007f;
}
static void eye(float side) {
    extern int camera_get_mirror_flag(void);
    MkObj* o = load_named_model_from_slot(FATALITY_SLOT, "DA_EYE", 0x6005, 0);
    if (o == 0) return;
    Vec local = {side, 0.08f, 0.1f}, head, way = {plyr_obj->field_24->at.x * 0.02f, 0.005f, plyr_obj->field_24->at.z * 0.02f};
    get_bone_world_pos(plyr_obj, HEAD, &head); calc_bone_world_mat(plyr_obj, HEAD);
    o->light_flags = 4; o->flags.airborne = 1; insert_fgnd_mkobj(o); mk_insert(&o->hdr, &plyr_obj->child_list);
    v3_x_mat_add_v3(&o->pos.value, &local, &plyr_obj->bones[HEAD]->matrix, &head); o->ang.y = norm_angle(plyr_obj->ang.y + (camera_get_mirror_flag() ? -1.5708f : 1.5708f));      /* they lie facing the camera, which is on his other side when its path is mirrored */
    thrown(o, way, (Vec){sfrand(0.05f), sfrand(0.05f), 0}, -0.002f, 0.7f, 0.08f, eye_lands); noise(OUT);
}
static float ke_eyes(void) {
    blend_to_ani(clip[7], 3, 0.1f); ani_to_frame_x(20); random_voice(2);
    eye(-0.05f); ani_x_more_frames(10); eye(0.05f); ani_x_more_frames(30);
    stream(2, plyr_pdata, plyr_obj, HEAD, (Vec){-0.05f, 0.08f, 0.1f}, (Vec){0, 0.2f, 1}); stream(3, plyr_pdata, plyr_obj, HEAD, (Vec){0.05f, 0.08f, 0.1f}, (Vec){0, 0.2f, 1});
    ani_to_blend_frame(10); plyr_anim_pdata->step = 1; hangs_in = 8;
    return go(ke_hangs);
}
static float ke_right_arm(void) { return ke_part(9, 13, POP, 3); }
static float ke_left_arm(void) { return ke_part(11, 31, POP, 3); }
static float ke_torso(void) { return ke_part(13, 27, TWIST, 4); }
static float ke_right_leg(void) { return ke_part(15, 29, POP, 2); }
static float ke_left_leg(void) {
    plyr_anim_pdata->step = 1; plyr_obj->flags.launched = 0;
    blend_to_ani(clip[17], 3, 0.1f); ani_to_frame_x(17); noise(POP);
    xfer_proc(plyr_anim_proc, p_anim_idle);
    Vec by = {plyr_obj->field_24->right.x * 0.05f, plyr_obj->field_24->right.y * 0.05f, plyr_obj->field_24->right.z * 0.05f};
    for (int i = 30; i > 0; i--) { float way = i & 1 ? -1 : 1; v3_x_v_add_v3(&plyr_obj->pos.value, &by, way); rest(2); }
    stream_stops(2); stream_stops(3);
    xfer_proc(plyr_anim_proc, p_animate);
    ani_to_frame_x(42); noise(SLAM); ani_to_frame_x(58); plyr_obj->flags.launched = 1; pool(plyr_obj->pos.value); ani_to_end();
    return react_ends();
}
static void kenshi(void) {
    static const struct { MkProcEntryFn what; float frame, step; int sound; } blows[] = {{ke_eyes, 24, 2, FORCE2}, {ke_right_arm, 26, 1, FORCE}, {ke_left_arm, 16.5f, 2, FORCE}, {ke_torso, 25.5f, 2, FORCE2},
        {ke_right_leg, 24.5f, 2, FORCE}, {ke_left_leg, 22, 1, FORCE}};
    aura(plyr_obj); aura(his_obj);
    ani_to_frame_x(15); noise(MIND);
    transition_to_anim_script(victim_anim, clip[5], 3, 0.1f); he_does(ke_lifted); victim_anim->step = 1;
    ani_to_blend_frame(10); beam("DA_MIND", CHEST, 0);
    for (int i = 0; i < 6; i++) {
        blend_to_ani(clip[1], 0, 0.1f);
        if (i < 2) { plyr_anim_pdata->frame = 0; ani_to_end(); while (hangs_in != (i ? 8 : 6)) { plyr_anim_pdata->frame = 0; ani_to_end(); } plyr_anim_pdata->frame = 0; }
        ani_to_blend_frame(10);
        if (i == 5) f_fatality_finished = 1;
        blend_to_ani(clip[2], 3, 0.1f); ani_to_frame_x(blows[i].frame);
        noise(blows[i].sound); victim_anim->step = blows[i].step; he_does(blows[i].what);
        if (i < 5) ani_to_blend_frame(10);
    }
    ani_to_end(); beam_on = 0;
    blend_to_ani(clip[3], 3, 0.1f); plyr_anim_pdata->step = 0.1f; ani_to_end();
    blend_to_ani(clip[4], 0, 0.1f); plyr_anim_pdata->step = 1;
    do { plyr_anim_pdata->frame = 0; ani_to_end(); } while (reacting);
    rest(60);
}

/* ---- Bo' Rai Cho: three stomps, and he throws himself on the victim twice ---- */

typedef struct Leap { MkHdr hdr; MkObj* obj; unsigned int life; Vec from, way; float ticks, takes, after; } Leap;
static float p_leap(void) {
    Leap* l = (Leap*)pdata_of_proc(aproc);
    MkObj* o = MK_HDR_LIVE(l->obj, l->life);
    if (o == 0) return -1;
    l->ticks += game_speed;
    if (l->ticks < l->takes) {
        float half = sqrtf(l->way.x * l->way.x + l->way.z * l->way.z) / 2, s = l->ticks / l->takes, away = (2 * s - 1) * half;
        o->pos.value = (Vec){l->from.x + l->way.x * s, l->from.y + l->way.y * s + half * half - away * away, l->from.z + l->way.z * s};
    } else {                                    /* and up once more from where he lies */
        float t = l->ticks - l->takes; if (t > l->after) t = l->after;
        o->pos.value = (Vec){l->from.x + l->way.x, l->from.y + l->way.y + 0.003f * t * (l->after - t), l->from.z + l->way.z};
        if (t == l->after) return -1;
    }
    update_mkobj(o);
    return 1;
}
/* A forearm or a lower leg flies off, out from the middle; who is of one piece just loses it. */
static void limb_gone(int bone, int wound, Vec at, Vec way) {
    extern struct NcsLimbUpdatePdata* limb_sever_find_existing_update_proc(PlyrInfo*, int, int); extern void obj_set_ang_vel(MkObj*, Vec*);
    extern MkObj* limb_sever_set_motion(MkObj*, int, Vec*, float, struct NcsLimbUpdatePdata*, int, float, int, float, int, int);
    const int arm = bone > 13, limb = arm ? (bone & 1 ? 3 : 6) : bone & 1 ? 9 : 12; Vec from, out;      /* by the game's own numbers: under a robe a knee belongs to the hips, which then flew off with both legs */ struct NcsLimbUpdatePdata* all; MkObj* o = 0;
    get_bone_world_pos(his_obj, bone, &from); get_bone_world_pos(his_obj, arm ? CHEST : 3, &out); out.y = from.y; xz_unit_vector(&out, &out, &from);
    Vec speed = {out.x * (arm ? 0.045f : 0.02f), arm ? 0.07f : 0.03f, out.z * (arm ? 0.045f : 0.02f)}, turn = {0, bone & 1 ? 0.06f : -0.06f, 0};
    if ((all = limb_sever_find_existing_update_proc(victim_info, limb, 0x6020)) != 0) o = limb_sever_set_motion(his_obj, limb, &speed, -0.004f, all, 1, arm ? 0.05f : 0.09f, 2, 0.3f, 0xD2, 1);
    if (o) { obj_set_ang_vel(o, &turn); limb_sever_show_z_meat_chunks(his_obj, limb, 0); } else { obj_set_bone_collapse_flag(his_obj, bone); piece(arm ? MEAT_LARGE : DRUMSTICK, his_obj, bone, 0.05f); }
    start_gusher(heart_beat, his_pdata, his_obj, wound, &at, &way);
}
enum { DUSTS = 200 };
typedef struct Dusty { MkHdr hdr; MkObj* obj; unsigned int life; Vec at; float ticks; Cloud cloud; Flame flames[DUSTS]; } Dusty;
static float p_dusty(void) {                /* a ring of dust runs out along the floor */
    Dusty* r = (Dusty*)pdata_of_proc(aproc); const float slower = powf(0.95f, game_speed);
    if (MK_HDR_LIVE(r->obj, r->life) == 0) return -1;
    for (int i = 0; i < r->cloud.count; i++) { Flame* f = &r->cloud.flame[i]; scale_v3(&f->speed, &f->speed, slower); f->alpha = 110 * (1 - f->age / 41); f->size = 0.25f + 1.25f * f->age / 41; }
    cloud_tick(&r->cloud);
    if (r->ticks < 10) for (int i = 0; i < 20; i++) {
        const float a = frand(6.2831853f); const Vec v = {0.3f * cosf(a), 0, 0.3f * sinf(a)}; Flame* f = flame(&r->cloud, (Vec){r->at.x + v.x, r->at.y + 0.125f, r->at.z + v.z}, 0.25f, 40); f->speed = v; f->alpha = 110;
    }
    return (r->ticks += game_speed) < 10 || r->cloud.count ? 1 : -1;
}
static void slams(int kind) {
    static const Vec up = {0, 0.05f, 0}; Dusty* r = 0;
    noise(BELLY); random_hit(9); shards(his_obj, kind, (Shards){CHEST, 200, 0, up, 0.04f, 3});
    if (_create_mkproc_generic_nostack(0xA040, 0x1F, p_dusty, sizeof *r, &r) == 0 || r == 0) return;
    r->obj = plyr_obj; r->life = plyr_obj->hdr.instance; r->at = (Vec){plyr_obj->pos.value.x, g_game_info.ground_height, plyr_obj->pos.value.z}; r->ticks = 0;
    flames_start(&r->hdr, &r->cloud, r->flames, DUSTS, FATALITY_SLOT, "DA_SMOKE", 64, 16, 16, 4, -1000);
}
static void boraicho(void) {
    static const int stomps[] = {122, 237, 345};
    static const Vec down = {0, -0.3f, 0}, out = {0, -0.75f, 0.01f}, side = {0.7f, 0, 0}, other = {-0.7f, 0, 0};
    for (int i = 0; i < 3; i++) { ani_to_frame_x(stomps[i]); shake_camera(2, 0.02f); noise(STOMP); }
    ani_to_frame_x(460);
    plyr_obj->flags.launched = 0; plyr_anim_pdata->flags |= 0x40;
    Leap* l = 0;
    if (_create_mkproc_generic_tinystack(0xA03F, 0x1B, p_leap, sizeof *l, &l) && l) {
        l->obj = plyr_obj; l->life = plyr_obj->hdr.instance; l->from = plyr_obj->pos.value; l->ticks = 0; l->takes = 0x39; l->after = 0x3C;
        Vec hips; get_bone_world_pos(plyr_obj, 0, &hips);       /* Deadly Alliance counts from the hips: they come down 0.2 above the ground */
        l->way = (Vec){1.1f * (his_obj->pos.value.x - l->from.x), 1.1f * (g_game_info.ground_height + 0.2f - hips.y), 1.1f * (his_obj->pos.value.z - l->from.z)};
    }
    random_voice(9);
    ani_to_frame_x(513); set_anim_script(victim_anim, clip[3], 3); victim_anim->step = 2.5f;
    ani_to_frame_x(517); shake_camera(4, 0.05f); xfer_proc(victim_anim_proc, p_anim_idle); victim_anim->step = 1;
    slams(SKINS); limb_gone(0x14, 0xF, down, side); limb_gone(5, 2, down, out); piece(RIBS, his_obj, CHEST, 0.04f);
    plyr_bleed_large_ext(his_pdata, CHEST, his_pdata); slow_pool(his_obj->pos.value, 0.9f, 14, 5);
    ani_to_end();
    set_anim_script(plyr_anim_pdata, clip[1], 0);
    ani_to_frame_x(27); shake_camera(1, 0.01f); slams(CHUNKS);
    transition_to_anim_script_frame(plyr_anim_pdata, clip[2], 3, 0.1f, 40);
    limb_gone(0x15, 0x11, down, other); limb_gone(4, 1, down, out);
    ani_to_frame_x(70);
    f_fatality_finished = 1; plyr_obj->flags.launched = 1;
    ani_to_end();
    rest(60);
}

/* ---- Shang Tsung: a beam lifts the victim and drops him three times, and the souls that come out go to him ---- */

enum { SOULS = 20, TAILS = 500, RING = 200 };
typedef struct Souls { MkHdr hdr; unsigned int life; MkObj* to; Cloud heads, tails; Flame head[SOULS], tail[TAILS]; } Souls;
static int souls_wait, souls_on; static Vec souls_from;
static float p_souls(void) {
    Souls* s = (Souls*)pdata_of_proc(aproc);
    if (MK_HDR_LIVE(s->to, s->life) == 0) return -1;
    for (; souls_wait > 0; souls_wait--) { Flame* f = flame(&s->heads, souls_from, 0.75f, 1e6f); f->speed = (Vec){sfrand(0.2f), frand(0.1f), sfrand(0.2f)}; f->angle = 0; }
    float slower = powf(0.97f, game_speed);
    for (int i = 0; i < s->heads.count; i++) {
        Flame* f = &s->heads.flame[i]; Vec way; v3_sub_v3(&way, &s->to->pos.value, &f->at);
        float far = sqrtf(way.x * way.x + way.y * way.y + way.z * way.z);
        if (far < 0.2f) { s->heads.flame[i--] = s->heads.flame[--s->heads.count]; continue; }
        v3_x_v_add_v3(&f->speed, &way, 0.01f * game_speed / far); scale_v3(&f->speed, &f->speed, slower); v3_x_v_add_v3(&f->at, &f->speed, game_speed);
        Flame* t = flame(&s->tails, f->at, 0.75f, 10); t->grow = -0.75f / 11; t->angle = 0;
    }
    for (int i = 0; i < s->tails.count; i++) s->tails.flame[i].alpha = 255 * (1 - s->tails.flame[i].age / 11);
    cloud_tick(&s->tails);
    return souls_on || s->heads.count || s->tails.count ? 1 : -1;
}
static void souls_start(void) {
    Souls* s = 0; souls_wait = 0; souls_on = 1;
    if (_create_mkproc_generic_tinystack(0xA03F, 0x1F, p_souls, sizeof *s, &s) == 0 || s == 0) return;
    s->to = plyr_obj; s->life = plyr_obj->hdr.instance;
    flames_start(&s->hdr, &s->tails, s->tail, TAILS, FATALITY_SLOT, "DA_SOUL_TAIL", 0, 0, 1, 1, -1000);
    flames_start(&s->hdr, &s->heads, s->head, SOULS, FATALITY_SLOT, "DA_SOUL", 0, 0, 1, 1, -1000);
}
static void souls_out(int n, Vec from) { souls_from = from; souls_wait = n; noise(WAIL); }
typedef struct Ring { MkHdr hdr; MkObj* obj; unsigned int life; Vec at; int ticks; Cloud cloud; Flame flames[RING]; } Ring;
static float p_ring(void) {
    Ring* r = (Ring*)pdata_of_proc(aproc);
    if (MK_HDR_LIVE(r->obj, r->life) == 0) return -1;
    float slower = powf(0.95f, game_speed);
    for (int i = 0; i < r->cloud.count; i++) { Flame* f = &r->cloud.flame[i]; f->alpha = 255 * (1 - f->age / 61); scale_v3(&f->speed, &f->speed, slower); }
    cloud_tick(&r->cloud);
    if (r->ticks++ < RING / 50) for (int i = 0; i < 50; i++) {
        float a = i * 6.2831853f / 50; Flame* f = flame(&r->cloud, r->at, 0.75f, 60);
        f->speed = (Vec){0.25f * cosf(a), 0, 0.25f * sinf(a)}; f->angle = 0; f->r = f->b = 150;
    }
    return r->cloud.count ? 1 : -1;
}
static void ring(Vec at) {
    Ring* r = 0; at.y += 0.375f;
    if (_create_mkproc_generic_tinystack(0xA040, 0x1F, p_ring, sizeof *r, &r) == 0 || r == 0) return;
    r->obj = plyr_obj; r->life = plyr_obj->hdr.instance; r->at = at; r->ticks = 0;
    flames_start(&r->hdr, &r->cloud, r->flames, RING, FATALITY_SLOT, "DA_SOUL", 0, 0, 1, 1, -1000);
}
static void sh_dropped(int bone, int blood, int sound) {     /* he comes down on the floor */
    Vec at = his_obj->pos.value;
    shake_camera(3, 0.02f); big_pool(at, 0.6f, 6); noise(GUSH);
    plyr_bleed_large_ext(his_pdata, CHEST, his_pdata); plyr_bleed_large_ext(his_pdata, HEAD, his_pdata); plyr_bleed_large_ext(his_pdata, blood, his_pdata);
    shards(his_obj, SKINS, (Shards){bone, 200, 0, {0, 0.02f, 0}, 0.05f, 3});
    souls_out(2, at); noise(sound);
}
static void shang(void) {
    transition_to_anim_script(victim_anim, clip[1], 3, 0.1f); his_obj->flags.launched = 0;
    souls_start();
    ani_to_frame_x(30); beam("DA_BEAM", 0, 3); MslSoundHandle hum = noise(BEAM);
    ani_to_frame_x(205); noise(RIP); ani_to_frame_x(215); sh_dropped(0x11, 0x11, FALLS); ani_to_frame_x(250); plyr_bleed_large_ext(his_pdata, CHEST, his_pdata);
    ani_to_frame_x(340); noise(RIP + 1); ani_to_frame_x(348); sh_dropped(1, 0xF, FALLS); ani_to_frame_x(390); plyr_bleed_large_ext(his_pdata, CHEST, his_pdata);
    ani_to_frame_x(515); noise(RIP + 2); ani_to_frame_x(527); sh_dropped(CHEST, 0x11, FALLS2);
    beam_on = 0; if (hum) snd_stop(hum);
    ani_to_frame_x(644);            /* he jumps on top of him */
    init_air_move(); plyr_obj->ground_colls_y = g_game_info.ground_height + 2 * his_obj->ground_colls[1].radius;
    ani_to_frame_x(700);
    Vec at = his_obj->pos.value;
    plyr_obj->flags.launched = 1; shake_camera(4, 0.05f); big_pool(at, 1.1f, 12); noise(GUSH2); plyr_bleed_large_ext(his_pdata, CHEST, his_pdata); hum = noise(DEVOURS);
    shards(his_obj, CHUNKS, (Shards){3, 200, 1, {0, 0.02f, 0}, 0.05f, 3}); ring(at);
    f_fatality_finished = 1; xfer_player_proc(victim, player_sleep_forever);
    while (plyr_anim_pdata->frame < 1050) { rest(50); souls_out(5, at); }
    if (hum) snd_stop(hum);
    ani_to_frame_x(1140);
    xfer_proc(plyr_anim_proc, p_anim_idle); rest(60); souls_on = 0;
}

/* ---- Jax: two blows and a clap that leaves no head. One animation has both. ---- */

static void jax(void) {
    Vec at, down, way;
    xfer_proc(victim_anim_proc, p_anim_idle); xfer_proc(plyr_anim_proc, p_anim_idle);
    plyr_grab_other_flip_states(2, 0); blend_to_ani(clip[0], 3, 0.2f); his_obj->flags.launched = 0;
    ani_to_frame_x(108); shout(14);
    ani_to_frame_x(111); shake_hit_voice(2, 0.02f, 9, their_shout(10));
    ani_to_frame_x(127); shake_hit_voice(2, 0.02f, 9, their_shout(10)); his_obj->flags.launched = 1; plyr_obj->flags.launched = 0;
    ani_to_frame_x(265); shout(11);
    ani_to_frame_x(323); shake_hit_voice(3, 0.04f, 9, their_shout(10)); noise(PUNCH);
    f_fatality_finished = 1; xfer_player_proc(victim, player_sleep_forever);
    obj_set_bone_collapse_flag(his_obj, HEAD);
    get_bone_world_pos(his_obj, NECK, &at); get_bone_world_pos(his_obj, 0, &down); v3_sub_v3(&way, &at, &down);
    spray(LARGE | BURST, his_obj, NECK, his_pdata); plyr_bleed_large_ext(his_pdata, NECK, his_pdata);
    big_pool((Vec){at.x + way.x, 0, at.z + way.z}, 1, 10);
    piece(HEART, his_obj, NECK, 0.03f); piece(MEAT_MEDIUM, his_obj, NECK, 0.03f); piece(MEAT_LARGE, his_obj, NECK, 0.03f);
    shards(his_obj, SKINS, (Shards){NECK, 200, 1, {0.1f * way.x, 0.025f, 0.1f * way.z}, 0.03f, 1.75f});
    ani_to_frame_x(342); plyr_obj->flags.launched = 1;
    ani_to_frame_x(460); stream(0, his_pdata, his_obj, NECK, (Vec){0, 0.2f, 0}, (Vec){0, 0.5f, 1});
    ani_to_end();
    rest(60);
}

#include "deadly_fatal_cast.h"

void deadly_fatality(MkProc* his_proc, MkProc* his_anim_proc, AnimPdata* his_anim, PlyrInfo* him, void (*between)(void)) {
    static void (*const each[])(void) = {[RAIDEN] = raiden, [SCORPION] = scorpion, [SUBZERO] = subzero, [LIMEI] = limei, [KENSHI] = kenshi, [BORAICHO] = boraicho, [SHANG] = shang, [JAX] = jax,
        [KUNGLAO] = kunglao, [CAGE] = cage, [SONYA] = sonya, [KITANA] = kitana, [FROST] = frost, [NITARA] = nitara, [QUANCHI] = quanchi, [DRAHMIN] = drahmin, [KANO] = kano, [REPTILE] = reptile, [MAVADO] = mavado, [CYRAX] = cyrax, [HSUHAO] = hsuhao};
    int n = fatality_of(plyr_pdata->character_id);
    victim = his_proc; victim_anim_proc = his_anim_proc; victim_anim = his_anim; victim_info = him; reacting = 0; effects = 0; beam_on = 0; hangs_in = 0;
    memset(streams, 0, sizeof streams);
    xfer_player_proc(victim, player_sleep_forever); xfer_proc(victim_anim_proc, p_animate);
    transition_to_anim_script(plyr_anim_pdata, clip[0], 3, 0.1f); xfer_proc(plyr_anim_proc, p_animate);
    plyr_anim_pdata->step = 1; victim_anim->step = 1;
    stand_apart(fatalities[n].apart); between(); stay_inside();        /* the arena has its say in between */
    MkObj* both[2] = {plyr_obj, his_obj};           /* last: taking hold of the victim makes them face each other */
    for (int i = 0; i < 2; i++) {
        MkObjFlags* f = &both[i]->flags;
        f->face_opponent = f->head_tracking = f->tightrope_restricted = f->bit09_4 = f->still_move = 0; f->launched = 1;
    }
    camera_set_attacker(plyr_obj); camera_set_victim(his_obj); run_camera_words(camera, camera_length);
    each[n]();
}

#include "leg_beat.h"
#include "carry.h"
/* What he does when he has won (0) and goes on doing (1), in one of his styles. get_animation would give those of the style he wins in, and a fatality
   with its own camera and timing can only end in the pose it was made with: that of his first style, or of his weapon if the move brings it out */
enum { FIRST_STYLE, WEAPON_STYLE = 2 };
static AnimScript* winning_pose(int style, int loop) {
    for (int i = 0; i < 3; i++) { const GlobalMoveset* m = plyr_pdata->weapon_styles[(style + i) % 3]; if (m && m->definition) return m->animation_data[30 + loop]; }
    return 0;
}
#include "older_fatal.h"
#include "ice_grenade.h"
#include "from_inside.h"
#include "hat_home.h"
#include "fan_cut.h"
#include "home_run.h"
#include "saber.h"
#include "mask_off.h"
#include "onaga_fatal.h"
