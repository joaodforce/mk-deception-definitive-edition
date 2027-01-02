/* The second fatalities of Deadly Alliance's fighters. That game gave each of them one; these are lent by fighters of Deception, whose
   scripts and animations are on the same disc. The lender's script goes into a slot of its own and runs as if it were the fighter's. */
#include "deadly.h"
#include "bosses.h"
#include "datafile.h"
#include "tables.h"
#include "game/fatality.h"
#include "game/anim_tables.h"
#include "game/bgnd.h"
#include "game/game_info.h"
#include "game/pfxscript.h"
#include "game/plyr.h"
#include "game/plyr_globals.h"
#include "game/projectile.h"
#include "runtime/sound.h"
#include "runtime/cam.h"
#include "math/gxMat.h"
#include "math/mk_math.h"
#include "runtime/anim_pdata.h"
#include "runtime/asset.h"
#include "runtime/mk_cmdscript.h"
#include "runtime/mk_fileinfo.h"
#include "runtime/mk_obj.h"
#include "runtime/mk_obj_bone.h"
#include "runtime/mk_pdata.h"
#include "runtime/mk_proc.h"
#include "runtime/plyr_anim_pdata.h"
#include "runtime/plyr_pdata.h"
#include "runtime/section.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

enum { F = 1, B, U, D };
enum { FIRST_ONE, SECOND_ONE, OLD = -1 };
#include "deadly_own.h"
#include "runtime/bone_matcher.h"
enum { SCORPION, SUBZERO = 3, MILEENA, NIGHTWOLF = 5, LIMEI = 9, BORAICHO, KENSHI = 12, LIU_KANG = 16, KIRA = 18, KABAL, KOBRA, RAIDEN = 23, DARRIUS, SHUJINKO, SHAO_KAHN = 31 };
/* OLD is one that he had in Mortal Kombat 4 (src/older_fatal.h), and `more` that it needs the player's disc of that game. What goes with a lent move besides its script and its animations comes from the lender's files when `more` is set: things and effects. */
static const struct { int fighter, lender, which, more, button, directions[4]; } seconds[] = {
    {ONAGA_PLAYED, OLD, 0, 0, 0, {F, D, D}}, {ONAGA_PLAYED, OLD, 1, 0, 1, {D, F, F}}, {ONAGA_PLAYED, OLD, 2, 0, 2, {F, D, F}},        /* src/onaga_fatal.h */
    {QUAN_CHI, OLD, 0, 0, 3, {F, D, F}}, {CAGE, OLD, 0, 1, 2, {F, D, D}}, {REPTILE, OLD, 0, 1, 0, {D, F, F}},
    {JAX, DARRIUS, FIRST_ONE, 0, 3, {B, D, B}}, {KANO, KIRA, FIRST_ONE, 0, 2, {F, D, B}},
    {SHANG_TSUNG, LIU_KANG, SECOND_ONE, 1, 3, {D, F, D}}, {KUNG_LAO, NIGHTWOLF, SECOND_ONE, 1, 2, {B, D, F}},
    {SONYA, LIMEI, SECOND_ONE, 1, 3, {D, D, F}}, {NITARA, KABAL, SECOND_ONE, 1, 2, {D, F, F}},
    {FROST, SUBZERO, FIRST_ONE, 1, 1, {D, B, B}}, {KITANA, MILEENA, SECOND_ONE, 1, 2, {F, F, B}},
    {DRAHMIN, SHAO_KAHN, FIRST_ONE, 1, 0, {D, D, F}}, {CYRAX, SHUJINKO, SECOND_ONE, 1, 0, {D, F, D}},
    {MAVADO, KABAL, FIRST_ONE, 1, 3, {B, F, B}}, {HSU_HAO, KOBRA, SECOND_ONE, 1, 1, {F, D, F}},
    {DA_SCORPION, OLD, 0, 0, 2, {D, F, F}}, {DA_SUBZERO, SCORPION, FIRST_ONE, 1, 3, {D, F, D}}, {DA_RAIDEN, RAIDEN, SECOND_ONE, 1, 3, {D, B, F}},
    {DA_KENSHI, KENSHI, SECOND_ONE, 1, 1, {D, D, F}}, {DA_LIMEI, LIMEI, FIRST_ONE, 1, 1, {B, D, F}}, {DA_BORAICHO, BORAICHO, FIRST_ONE, 1, 2, {D, F, D}},
    /* Who is in both games has the same ones in both versions, those of Deception with the buttons they have there */
    {SCORPION, OLD, 0, 0, 2, {D, F, F}}, {SUBZERO, SCORPION, FIRST_ONE, 1, 3, {D, F, D}},
    {DA_SCORPION, SCORPION, FIRST_ONE, 1, 0, {F, D, F, F}}, {DA_SCORPION, SCORPION, SECOND_ONE, 1, 0, {F, B, F, B}},
    {DA_SUBZERO, SUBZERO, FIRST_ONE, 1, 1, {F, B, D, F}}, {DA_SUBZERO, SUBZERO, SECOND_ONE, 1, 0, {B, D, F, D}},
    {DA_RAIDEN, RAIDEN, FIRST_ONE, 1, 0, {B, D, F, D}}, {DA_KENSHI, KENSHI, FIRST_ONE, 1, 1, {U, F, B, F}},
    {DA_LIMEI, LIMEI, SECOND_ONE, 1, 3, {U, B, F, F}}, {DA_BORAICHO, BORAICHO, SECOND_ONE, 1, 2, {U, B, F}}};
/* a fighter's rows, from 0 to DEADLY_MORE - 1 */
static int row_of(int fighter, int n) { for (int i = 0; i < (int)(sizeof seconds / sizeof *seconds); i++) if (seconds[i].fighter == fighter && n-- == 0) return i; return -1; }
int deadly_which;         /* the one that is on */

int deadly_more_inputs(int fighter, int which, int* directions, float* to) {
    int n = row_of(fighter, which), own[12]; float unused;
    if (n >= 0 && fighter == SCORPION && deadly_fatality_inputs(fighter, own, &unused) < 0) return -1;        /* the skull and the skeleton are Deadly Alliance's */
    if (n < 0 || (seconds[n].lender == OLD && seconds[n].more && !older_there())) return -1;
    memcpy(directions, seconds[n].directions, sizeof seconds[n].directions); directions[4] = 0; *to = 4;
    return seconds[n].button;
}

int deadly_lender(int fighter, int* lender, int* which, float* later) {
    int n = row_of(fighter, deadly_which);
    if (n < 0 || seconds[n].lender < 0 || fighter == FROST) return 0;       /* hers ends another way, and says when */
    *lender = seconds[n].lender; *which = seconds[n].which; *later = fighter == KANO ? -40 : 0;      /* he walks faster than Kira */
    return 1;
}

ScriptSlot* lent_fatality(int fighter, const char** animations, unsigned int* his, unsigned int* victims) {
    int n = row_of(fighter, deadly_which);
    if (n < 0 || seconds[n].lender < 0) return 0;
    int lender = seconds[n].lender, which = seconds[n].which, more = seconds[n].more;
    const char* other = getenv("MKD_LEND");      /* a test tries another one: a fighter's number, and 0 or 1 */
    if (other && sscanf(other, "%d,%d", &lender, &which) == 2) more = 1;
    const MkFileEntry* was = get_current_ssf_file();
    load_ssf(global_player_data[lender].model_files);
    ScriptSlot* script = cmdscript_loadfile_by_name(LENT_SCRIPT, global_player_data[lender].model_script);
    FighterRuntimeData* r = script && script->table_count ? native_fighter(get_data_table(script, script->table_count)) : 0;
    if (r && more) {
        LoadBgndCtx with = {LENT_ART, plyr_obj, plyr_pdata->plyr_info};
        load_art_section_by_name(LENT_ART, r->primary_art_section);
        if (r->shared_art_section) add_art_section_by_name_async(LENT_ART, r->shared_art_section);
        for (char** e = (char**)r->effect_banks; e && *e; e++) load_effect_bank_with_context(*e, &with);
    } else unload_section_slot(LENT_ART);
    if (was) load_ssf(was);
    if (r == 0) return 0;
    const FatalityDefinition* d = r->fatality_definition;
    *animations = which ? d->secondary_section : d->primary_section;
    *his = which ? d->secondary_script : d->primary_script;
    *victims = which ? d->secondary_victim_script : d->primary_victim_script;
    return script;
}

/* ---- Kano goes to his victim as Sub-Zero does, not as Kira ----
   Everything else stays hers: when she has thrown both knives, his body takes Sub-Zero's walk from his second fatality until he is there.
   Two of Sub-Zero's steps cover half of the way. The foot he stands on is what carries him, so that neither slides. */
enum { FIRST = 628, LOOP = 636, LAST = 704, ROUND = 66, MOVED = 64 };            /* frames of Sub-Zero's; ROUND after LOOP he stands as in LOOP */
enum { HERS = 511, TAKES = 300, GOES = 318, THERE = 503 };                      /* how many Kira's animation has, and those between which he walks */
enum { OUT = 377, ROARS = 192, RISES = 690, STANDS = 814, EVERY = 2 };           /* hers after it, and from where on he does what ends his own fatality, frames RISES to STANDS */
typedef struct Step { Quat turn[MOVED]; Vec feet[2], off; float high; } Step;         /* the feet are seen from the hips, and first comes the one that stands in LOOP */
static Step steps[LAST - FIRST + 1];
typedef struct Walk { MkHdr hdr; AnimPdata *anim, *his; AnimScript* clip; int ready, bones; float heading; Vec hips, feet[2]; } Walk;

static float smooth(float x) { x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
static Quat halfway(Quat a, Quat b, float k) {
    float r = 1 - k, s = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0 ? -k : k;
    Quat q = {a.x * r + b.x * s, a.y * r + b.y * s, a.z * r + b.z * s, a.w * r + b.w * s};
    float l = 1 / sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w + 1e-12f);
    return (Quat){q.x * l, q.y * l, q.z * l, q.w * l};
}
static Vec mix(Vec a, Vec b, float k) { return (Vec){a.x + (b.x - a.x) * k, a.y + (b.y - a.y) * k, a.z + (b.z - a.z) * k}; }
static Vec about_y(Vec v, float angle) { float c = cosf(angle), s = sinf(angle); return (Vec){v.x * c + v.z * s, v.y, v.z * c - v.x * s}; }
static Vec from_hips(MkObj* o, int bone) { Vec h, v; get_bone_world_pos(o, 0, &h); get_bone_world_pos(o, bone, &v); return (Vec){v.x - h.x, v.y - h.y, v.z - h.z}; }

/* His body takes poses of another animation, all within a tick, and is put back. How far that one goes on between two frames */
static Vec learn(Walk* w, MkObj* o, AnimScript* clip, int first, int last, int every, int from, int to) {
    AnimPdata* a = w->anim; const AnimPdata was = *a; const MkObj stood = *o;
    const int stands = get_bid_with_flip(o, 7), other = get_bid_with_flip(o, 8);
    Vec way = {0};
    w->bones = o->bone_count < MOVED ? o->bone_count : MOVED;
    for (int f = first; ; f += every) {
        const int back = f > last;
        for (int i = 0; i < (int)o->bone_count; i++) if (o->bones[i]) o->bones[i]->update_tick = 0;       /* or a tick's poses are mixed */
        set_anim_script_frame(a, back ? was.script : clip, was.flags, back ? was.frame : f);
        if (back) break;
        update_mkobj(o); update_bone_hierarchy(&o->hdr);
        Step* s = &steps[(f - first) / every];
        for (int i = 0; i < w->bones; i++) if (o->bones[i]) s->turn[i] = *(Quat*)&o->bones[i]->rotation;
        s->feet[0] = from_hips(o, stands); s->feet[1] = from_hips(o, other); s->high = a->anim_offset.y; s->off = (Vec){a->anim_offset.x, 0, a->anim_offset.z};
        if (f == from) way = (Vec){way.x - a->anim_offset.x, 0, way.z - a->anim_offset.z};
        if (f == to) way = (Vec){way.x + a->anim_offset.x, 0, way.z + a->anim_offset.z};
    }
    AnimPdata now = *a; *a = was; a->track_data = now.track_data; a->track_capacity = now.track_capacity; a->tag_frame = now.tag_frame;
    *o = stood; update_mkobj(o); update_bone_hierarchy(&o->hdr);
    return way;
}
static void learn_walk(Walk* w, MkObj* o) {
    Vec way = learn(w, o, w->clip, FIRST, LAST, 1, LOOP, LOOP + ROUND);
    w->heading = -atan2f(way.x, way.z);         /* he goes a little to one side there */
    for (int f = 0; f <= LAST - FIRST; f++) for (int i = 0; i < 2; i++) steps[f].feet[i] = about_y(steps[f].feet[i], w->heading);
    w->ready = 1;
}
static void pose_as(Walk* w, MkObj* o, Step* s, float in, Vec to) {
    Quat turn = {0, sinf(w->heading / 2), 0, cosf(w->heading / 2)}, root;
    gxQuatMul(&root, &turn, &s->turn[0]); s->turn[0] = root;
    for (int i = 0; i < w->bones; i++) if (o->bones[i] && !o->bones[i]->flags.cloth_candidate) { Quat* q = (Quat*)&o->bones[i]->rotation; *q = halfway(*q, s->turn[i], in); }
    to = about_y((Vec){in * to.x, 0, in * to.z}, -o->ang.y);
    to.y = in * (s->high + g_game_info.ground_height - o->pos.value.y);
    o->bones[0]->translation.value = to;
    update_bone_hierarchy(&o->hdr);
}
static void step_at(const Walk* w, float at, int last, Step* to) {         /* the frames that were learnt, from 0 */
    int i = (int)at; float k = at - i;
    if (i >= last) { i = last - 1; k = 1; }
    const Step *a = &steps[i], *b = a + 1;
    for (int n = 0; n < w->bones; n++) to->turn[n] = halfway(a->turn[n], b->turn[n], k);
    for (int n = 0; n < 2; n++) to->feet[n] = mix(a->feet[n], b->feet[n], k);
    to->high = a->high + (b->high - a->high) * k; to->off = mix(a->off, b->off, k);
}
/* Kira strokes her hair at the end; he stands as after his own. */
static float roar(Walk* w, MkObj* o) {
    enum { DONE = (STANDS - RISES) / EVERY };
    AnimPdata* a = w->anim;
    if (a->frame < ROARS) return 1;
    if (w->ready != 3) {
        AnimScript* own = deadly_fatality_clip(KANO);
        if (own == 0 || own->frame_count <= STANDS) return -1;
        learn(w, o, own, RISES, STANDS, EVERY, 0, 0); w->ready = 3; w->hips.y = 0;
    }
    Step s; MkObj* camera = MK_HDR_LIVE(camera_item.obj, camera_item.instance);
    if (camera == 0) return 1;
    step_at(w, fminf(DONE, (a->frame - ROARS) / EVERY), DONE, &s);
    w->heading = norm_angle(atan2f(camera->pos.value.x - o->pos.value.x, camera->pos.value.z - o->pos.value.z) - o->ang.y - quat_extract_ang_y(&s.turn[0]));      /* to who looks on */
    pose_as(w, o, &s, smooth((a->frame - ROARS) / 24), (Vec){0});
    return 1;
}
static float p_walk(void) {
    enum { GATHERS = 20 };
    Walk* w = (Walk*)pdata_of_proc(aproc); AnimPdata* a = w->anim;
    MkObj* o = MK_HDR_LIVE(a->obj, a->obj_instance);
    if (o == 0) return -1;
    if (a->script == 0 || a->script->frame_count != HERS || a->frame < TAKES) {
        if (a->script && a->script->frame_count == OUT && w->ready) return roar(w, o);
        return 1;
    }
    const float haste = 1 + 0.3f * smooth((a->frame - GOES) / 20) * (1 - smooth((a->frame - THERE + 12) / 14));     /* Kira takes her time */
    a->step = w->his->step = haste; camera_set_speed_scalar(haste);
    if (!w->ready) learn_walk(w, o);
    const float t = a->frame - GOES;
    if (t <= 0) return 1;
    const float went = 2.0f * (ROUND - 1) / (THERE - GOES - GATHERS / 2) * (t < GATHERS ? t * t / (2 * GATHERS) : t - GATHERS / 2);
    const int second = went >= ROUND; float p = second ? went - ROUND : went;
    Step s;
    step_at(w, LOOP - FIRST + p, LAST - FIRST, &s);
    if (!second && p > ROUND - 8) {             /* into the second round */
        Step next; float k = smooth((p - ROUND + 8) / 8);
        step_at(w, LOOP - FIRST + p - ROUND, LAST - FIRST, &next);
        for (int i = 0; i < w->bones; i++) s.turn[i] = halfway(s.turn[i], next.turn[i], k);
        for (int i = 0; i < 2; i++) s.feet[i] = mix(s.feet[i], next.feet[i], k);
        s.high += (next.high - s.high) * k;
    }
    Vec hips, foot;
    get_bone_world_pos(o, 0, &hips); foot = from_hips(o, get_bid_with_flip(o, 7));
    if (w->ready == 1) {        /* the foot in front stays where it is */
        w->hips = (Vec){hips.x + foot.x - s.feet[0].x, 0, hips.z + foot.z - s.feet[0].z}; w->ready = 2;
    } else {
        const float on = p < 28 ? 1 : p < 36 ? 1 - smooth((p - 28) / 8) : p < 62 ? 0 : smooth((p - 62) / 4);
        for (int i = 0; i < 2; i++) { const float share = 1.045f * (i ? 1 - on : on); w->hips.x += share * (w->feet[i].x - s.feet[i].x); w->hips.z += share * (w->feet[i].z - s.feet[i].z); }
    }
    w->feet[0] = s.feet[0]; w->feet[1] = s.feet[1];
    const float in = smooth(t / 24) * (1 - smooth((a->frame - THERE + 14) / 20));
    pose_as(w, o, &s, in, (Vec){w->hips.x - hips.x, 0, w->hips.z - hips.z});
    return 1;
}
/* Frost goes her own way when he is frozen (src/ice_grenade.h). */
enum { ALL_ICE = 207 };
typedef struct Turn { MkHdr hdr; AnimPdata* anim; MkProc* she; unsigned int life; } Turn;
static float p_frozen(void) {
    extern float start_ice_grenade(void); Turn* t = (Turn*)pdata_of_proc(aproc); MkProc* she = MK_LIVE(t->she, t->life);
    if (she == 0) return -1;
    if (t->anim->frame < ALL_ICE) return 1;
    xfer_player_proc(she, start_ice_grenade); return -1;
}
/* Who ends in his own winning pose instead of standing about like the lender: from which frame of the lender's last animation on, and how that pose is turned */
static const struct { int fighter; const char* clip; float from, turned; } endings[] = {{KANO, "FT_Kira_1_out", 142, 1.4f}};
typedef struct Ending { MkHdr hdr; AnimPdata* anim; MkProc* he; unsigned int life; int which; } Ending;
static float turned_by;
void lent_ending(void) { extern void lent_wins(float); lent_wins(turned_by); }
static float p_ending(void) {
    extern float start_lent_ending(void); Ending* e = (Ending*)pdata_of_proc(aproc); MkProc* he = MK_LIVE(e->he, e->life);
    if (he == 0) return -1;
    if (e->anim->script == 0 || strncmp(e->anim->script->name, endings[e->which].clip, strlen(endings[e->which].clip)) || e->anim->frame < endings[e->which].from) return 1;
    turned_by = endings[e->which].turned; xfer_player_proc(he, start_lent_ending); return -1;
}
/* ---- Shang Tsung goes into his victim as Liu Kang does, and what comes then is his own (src/from_inside.h) ----
   Liu Kang loses one limb after the other as he turns into the spirit. Shang Tsung comes back, so his are drawn in instead and nothing is
   cut off. And where Liu Kang cries he says what he says in Konquest when he has seen Shujinko fight: of that realm's voices only his two
   lines are read. */
enum { HE_LAUGHS = 511, RISEN = 325, GONE = 101 };
static int is_shang(void) { return plyr_pdata && plyr_pdata->character_id == SHANG_TSUNG; }
static void* his_lines(void) { extern void* sound_some_of(const char*, const int*, int); static const int lines[] = {HE_LAUGHS}; return sound_some_of("konq_er2_map_vo", lines, 1); }
static unsigned int says(int line, int from, int lasts, float volume) {
    extern void sound_part(int, int, int, int), sound_of_setting(int, float); extern unsigned int mslBankPlayVolPanPitch(void*, int, int, int, float, float, float, unsigned int);
    void* lines = his_lines(); if (lines == 0) return 0;
    sound_part(from, 15, lasts, 60); sound_of_setting(4, volume);
    unsigned int h = mslBankPlayVolPanPitch(lines, line, -1, 1, volume * game_settings.volume[4], 0, 1, 1);
    sound_part(0, 0, 0, 0); return h;
}
void shang_laughs(void) { says(HE_LAUGHS, 0, 480, 1); }
int lent_cry(const char* bank, int sound, unsigned int* handle) {
    extern int f_fatality_was_done;
    if (f_fatality_was_done && plyr_pdata && plyr_pdata->character_id == KUNG_LAO && !strcmp(bank, "c_nightwolf") && sound == 20) { random_voice(11); *handle = 0; return 1; }      /* Nightwolf's cry as he holds up the head */
    if (f_fatality_was_done && plyr_pdata && plyr_pdata->character_id == DRAHMIN && !strcmp(bank, "c_shao_kahn") && (sound == 51 || sound == 52 || sound == 55)) { random_voice(11); *handle = 0; return 1; }      /* and Shao Kahn's, before he strikes and at the end */
    if (f_fatality_was_done && plyr_pdata && plyr_pdata->character_id == DRAHMIN && !strcmp(bank, "fightfx1") && sound == 126) { *handle = 0; return 1; }      /* the hammer that comes to Shao Kahn */
    if (!is_shang() || !f_fatality_was_done || strcmp(bank, "c_liukang") || sound < 38 || sound > 40) return 0;
    *handle = 0; return 1;        /* silence: Liu Kang's cry is not his, and none of his own lines fitted here (João) */
}
typedef struct Spirit { MkHdr hdr; MkObj* o; unsigned int life; AnimPdata *anim, *his; MkProc* he; unsigned int he_life; } Spirit;
static Spirit* spirit; static unsigned int spirit_life;
int lent_body(const MkObj* o) { Spirit* s = MK_HDR_LIVE(spirit, spirit_life); return s && s->o == o; }
void lent_body_returns(MkObj* o) { for (unsigned int i = 0; i < o->bone_count; i++) if (o->bones[i] && o->bones[i]->flags.scale_controlled && o->bones[i]->scale.x < 0.99f) { o->bones[i]->flags.scale_controlled = 0; o->bones[i]->scale = (Vec){1, 1, 1}; } }
/* "Phew", says Bo' Rai Cho after his second one, and Deception's face for it is one long gape. His Deadly Alliance head has a far wider one, which looked as if he shouted.
   So there his mouth goes with how loud the line is: from its loudness, one figure for every three ticks. */
enum { LIP_JAW = 48, LIPS = 5, LINE_FROM = 202 };
static const char loud[] = "3567788987777768876635742453222101356533656665443200";
typedef struct Lips { MkHdr hdr; AnimPdata* anim; MkObj* o; unsigned int life; int shut; float open; Quat turn[LIPS]; Vec at[LIPS]; } Lips;
static float p_lips(void) {
    Lips* l = (Lips*)pdata_of_proc(aproc); MkObj* o = MK_HDR_LIVE(l->o, l->life); extern int f_fatality_was_done; float want = 1; if (o == 0 || !f_fatality_was_done || (int)o->bone_count < LIP_JAW + LIPS) return -1;
    if (!l->shut) { l->shut = 1; for (int i = 0; i < LIPS; i++) { const MkBone* b = o->bones[LIP_JAW + i]; if (b) { l->turn[i] = *(const Quat*)&b->rotation; l->at[i] = b->translation.value; } } }
    if (l->anim->script == 0 || strncmp(l->anim->script->name, "FT_Boraicho_2_out", 17)) return 1;
    const float at = (l->anim->frame - LINE_FROM) / (0.8f * 3); const int n = (int)at, last = (int)sizeof loud - 2;
    if (at < 0) want = 0; else if (n < last) want = 0.085f * (loud[n] - '0' + (loud[n + 1] - loud[n]) * (at - n)); else want = fminf(1, (at - last) / 10);
    l->open += (want - l->open) * 0.6f;
    for (int i = 0; i < LIPS; i++) { MkBone* b = o->bones[LIP_JAW + i]; if (b) { Quat* q = (Quat*)&b->rotation; *q = halfway(l->turn[i], *q, l->open); b->translation.value = mix(l->at[i], b->translation.value, l->open); } }
    update_bone_hierarchy(&o->hdr); return 1;
}
/* Bo' Rai Cho takes the barrel of his Deadly Alliance clothes for the gourd */
typedef struct Keg { MkHdr hdr; int ticks; } Keg;
static float p_keg(void) { Keg* k = (Keg*)pdata_of_proc(aproc); extern int barrel_goes_on(void); return k->ticks++ > 60 * 30 || !barrel_goes_on() ? -1 : 1; }
void lent_barrel(MkObj* jug) {
    extern void barrel_taken(MkObj*, int, MkObj*); Keg* k = 0; barrel_taken(plyr_obj, plyr_pdata->plyr_num == 0 ? 0x3000A : 0x4000A, jug);
    if (_create_mkproc_generic_tinystack(0xA07E, 0x27, p_keg, sizeof *k, &k) && k) k->ticks = 0;
}
static float p_spirit(void) {
    static const struct { float at; unsigned char bones[5]; } goes[] = {{77, {7, 8}}, {85, {4, 5}}, {93, {24, 25, 20, 21}}};
    extern void hide_obj(void*); extern float start_from_inside(void); Spirit* s = (Spirit*)pdata_of_proc(aproc); MkObj* o = MK_HDR_LIVE(s->o, s->life); MkProc* he = MK_LIVE(s->he, s->he_life);
    if (o == 0 || he == 0) return -1;
    if (s->anim->frame > GONE && !o->flags.hidden) hide_obj(o);        /* the fire hides that */
    for (int i = 0; i < 3 && !o->flags.hidden; i++) if (s->anim->frame > goes[i].at) for (int k = 0; k < 5 && goes[i].bones[k]; k++) {
        MkBone* b = o->bones[goes[i].bones[k]]; const float left = 0.02f + 0.98f * (1 - smooth((s->anim->frame - goes[i].at) / 9)); if (b) { b->flags.scale_controlled = 1; b->scale = (Vec){left, left, left}; }
    }
    if (s->his->script == 0 || s->his->frame < RISEN || !o->flags.hidden) return 1;
    xfer_player_proc(he, start_from_inside); return -1;
}
/* ---- Kung Lao does with his hat what Nightwolf does with an axe ----
   He takes it from where he wears it as in his own fatality, and with that arm drawn back he goes into Nightwolf's leap. The brim is what cuts. */
enum { TAKEN = 67, LEAPS = 154, HOME = 598 };     /* a frame of his own, and those of Nightwolf's from where on the script looks from behind the victim, and where the hat leaves his hand (src/hat_home.h) */
Vec lent_camera_off;
typedef struct Brim { MkHdr hdr; AnimPdata *anim, *his; Walk w; MkObj* o; unsigned int life; int on_head, held; float clock; Vec from; } Brim;
static PlyrPdata* plyr_pdata_of(MkObj* o) { return o == 0 ? 0 : o == g_game_info.plyr0.pdata->tracked_obj.obj ? g_game_info.plyr0.pdata : g_game_info.plyr1.pdata; }
static float p_brim(void) {
    extern void hat_to(PlyrPdata*, MkObj*, const char*), hair(MkObj*, int), hat_glides(MkObj*, float); 
    Brim* b = (Brim*)pdata_of_proc(aproc); MkObj* o = MK_HDR_LIVE(b->o, b->life); PlyrPdata* me = plyr_pdata_of(o); AnimPdata* a = b->anim;
    if (o == 0 || me == 0 || a->script == 0 || strncmp(a->script->name, "FT_NightWolf_1.", 15) || a->frame <= 0) return b->clock > 0 ? -1 : 1;
    MkObj *blade = me->mirror_slots ? MK_HDR_LIVE(me->mirror_slots->weapon[0].primary.obj, me->mirror_slots->weapon[0].primary.instance) : 0, *hat = MK_HDR_LIVE(me->aux_weapon_latch.obj, me->aux_weapon_latch.instance);
    if (blade) blade->flags.hidden = 1;
    if (b->clock == 0) {
        AnimScript* own = deadly_fatality_clip(KUNG_LAO); if (own == 0) return -1;
        learn(&b->w, o, own, 0, TAKEN, 1, 0, 0); get_bone_world_pos(o, 0, &b->from);
    }
    b->clock += game_speed;
    /* Nightwolf stands there with his axe up for two seconds */
    const float haste = a->frame >= 44 && a->frame < LEAPS - 4 ? 2 : 1;      /* whole frames, or the camera is seen halfway through its cut */ a->step = b->his->step = haste; camera_set_speed_scalar(haste);
    const float f = fminf(TAKEN - 0.01f, b->clock < 57 ? b->clock : 57 + 10 * (1 - powf(2.7182818f, -(b->clock - 57) / 10)));
    if (!b->held && hat && a->frame < LEAPS && f >= (b->on_head ? 30 : 38)) { hat_to(me, hat, "hat_hand_desc"); hat_glides(hat, b->on_head ? 3 : 10); hair(o, 0); b->held = 1; }
    const float in = smooth(b->clock / 8) * (a->frame < LEAPS ? 1 : 1 - smooth((a->frame - LEAPS) / 24));
    if (in > 0) {
        Step s; Vec hips; get_bone_world_pos(o, 0, &hips); step_at(&b->w, f, TAKEN, &s);
        Vec off = about_y((Vec){s.off.x - steps[0].off.x, 0, s.off.z - steps[0].off.z}, o->ang.y);
        b->w.heading = 0; pose_as(&b->w, o, &s, in, (Vec){b->from.x + off.x - hips.x, 0, b->from.z + off.z - hips.z});
    }
    /* the script's camera goes up to an axe over his head; it stays further off and more to that side, so that all of the hat is in the picture */
    MkObj* c = MK_HDR_LIVE(camera_item.obj, camera_item.instance); const float off = a->frame < LEAPS ? smooth((b->clock - 10) / 34) : 0;
    lent_camera_off = (Vec){0};
    if (c && off > 0) {
        Vec chest, hand; get_bone_world_pos(o, 9, &chest); get_bone_world_pos(o, get_bid_with_flip(o, 0x19), &hand);
        Vec to = {chest.x - c->pos.value.x, 0, chest.z - c->pos.value.z}; const float far = sqrtf(to.x * to.x + to.z * to.z); to.x /= far; to.z /= far;
        Vec side = {to.z, 0, -to.x}; if (side.x * (hand.x - chest.x) + side.z * (hand.z - chest.z) < 0) side = (Vec){-side.x, 0, -side.z};
        const float back = -0.6f * off, over = 0.38f * off; lent_camera_off = (Vec){to.x * back + side.x * over, -0.08f * off, to.z * back + side.z * over};
    }
    if (a->frame >= HOME && hat) {
        extern void hat_vanishes(MkObj*), hat_appears(PlyrPdata*, MkObj*, MkObj*);
        if (b->held == 1) { hat_vanishes(hat); b->held = 2; }
        if (a->frame >= HOME + 14) { hat_appears(me, o, hat); return -1; }
    }
    return 1;
}
/* ---- Kitana's fans are Mileena's sais ----
   A folded fan lies in its model as a sai does, so Mileena's hold, throw and kick fit as they are. Thrown up, a fan opens; the kick folds it to a blade.
   Mileena's palms are open under the sais; Kitana's hands are fists around the handles until she throws. */
enum { RIBS = 4, OPENS = 9, FOLDS = 3, LEFT = 10 };           /* ticks; and it opens when it has left her hand so long ago */
#define TIPPED -1.08f         /* not quite flat, with its bright side to the camera */
#define FACES 1.1f          /* how far it is turned to the first camera */
#define HANDLE 0.1f          /* how far along the fan her fist is */
typedef struct Fans { MkHdr hdr; AnimScript* fist; MkObj* o; unsigned int life; PlyrPdata* me; float open[2], flown[2]; Vec middle[2]; MkObj* his; unsigned int his_life; PlyrPdata* his_pdata; Vec from; float cuts; } Fans;
/* In the air it whirls about its middle like a thrown disc, where a sai turns over. Its face is to the camera before her, then to the one at her side, and there the
   foot meets it with its ribs towards the victim. */
enum { TURNS = 5, CAUGHT = 8 };          /* ticks until it does so */
static const float in_air[2] = {95, 89}, cut[2] = {66, 32};         /* ticks until it is kicked, and until the camera changes, which hides the turn */
static void whirl(Fans* g, int n, MkObj* fan) {
    const Vec middle = {0, 0, 0.2f}; Vec m; Quat* q = (Quat*)&fan->bones[0]->rotation;
    if (g->middle[n].y == 0) { update_bone_hierarchy(&fan->hdr); get_bone_offset_world_pos(fan, 0, (Vec*)&middle, &m); g->middle[n] = (Vec){m.x - fan->pos.value.x, m.y - fan->pos.value.y + 1e-6f, m.z - fan->pos.value.z}; }
    const float t = g->flown[n], a = 3.14159265f * TURNS * (t / in_air[n] - 1), b = t < cut[n] ? (g->o->flags.bit0A_6 ? -0.5f : 0.5f) * FACES : 0;
    const Quat to = {cosf(b) * sinf(a), sinf(b) * cosf(a), -sinf(b) * sinf(a), cosf(b) * cosf(a)};
    *q = halfway(*q, to, smooth(t / CAUGHT)); update_bone_hierarchy(&fan->hdr); get_bone_offset_world_pos(fan, 0, (Vec*)&middle, &m);
    const Vec off = {m.x - fan->pos.value.x, m.y - fan->pos.value.y, m.z - fan->pos.value.z};
    fan->pos.value.x += g->middle[n].x - off.x; fan->pos.value.y += g->middle[n].y - off.y; fan->pos.value.z += g->middle[n].z - off.z; g->middle[n] = off;
    update_obj_pos(fan); update_bone_hierarchy(&fan->hdr);
}
/* The first kick sends a blade, the second the open fan: it tips over from the wheel it was, goes flat through the neck and on. The script lets it fly to the
   chest, so that is held back. */
enum { TO_NECK = 13, TIPS = 7, FLIES_ON = 80, NECK_BONE = 0xD };          /* ticks */
static int beheaded;
static int fans_fly; static unsigned int scream;
/* (Cyrax, a machine, has no death cry in the game: another of his) he screams when the first fan hits him, until the second one cuts that off with his head: 1 when the script's own cry (the group) is not to be heard */
int he_is_silent(int group) {
    extern int f_fatality_was_done;
    if (!f_fatality_was_done) return 0;
    if (fans_fly && !beheaded && group == 20) { swap_active_plyr_proc(); scream = plyr_pdata->character_id == CYRAX ? plyr_snd_req(20) : random_voice(14); swap_active_plyr_proc(); return scream != 0; }
    return beheaded || (fans_fly && group == 14);
}
static void let_go_by_script(MkObj* fan) {
    extern MkPtr* active_proc_list;
    for (MkPtr* l = active_proc_list; l; l = l->next) { MkProc* p = MKPROC_FROM_HDR(l->hdr); if (l->instance == p->instance && p->pid == 0x500F && ((BoneMatcherState*)pdata_of_proc(p))->child_obj == fan) ((BoneMatcherState*)pdata_of_proc(p))->flags.inactive = 1; }
}
static void through_neck(Fans* g, MkObj* fan) {
    extern void fan_beheads(PlyrInfo*); const Vec middle = {0, 0, 0.2f}; Vec m, neck, way; Quat* q = (Quat*)&fan->bones[0]->rotation; MkObj* he = MK_HDR_LIVE(g->his, g->his_life);
    if (he == 0) return;
    if (g->cuts == 0) { g->from = (Vec){fan->pos.value.x + g->middle[1].x, fan->pos.value.y + g->middle[1].y, fan->pos.value.z + g->middle[1].z}; random_hit(14); }
    let_go_by_script(fan); fan->pos_vel.x = fan->pos_vel.y = fan->pos_vel.z = 0; const float was = g->cuts, t = g->cuts += game_speed;
    if (was < TO_NECK) get_bone_world_pos(he, NECK_BONE, &neck); else neck = g->from;
    xz_unit_vector(&way, &g->o->pos.value, &he->pos.value);
    if (was < TO_NECK) m = mix(g->from, neck, fminf(1, t / TO_NECK)); else m = (Vec){g->from.x + way.x * 0.17f * (t - TO_NECK), g->from.y + 0.012f * (t - TO_NECK), g->from.z + way.z * 0.17f * (t - TO_NECK)};
    if (was < TO_NECK && t >= TO_NECK) {
        MkObj *me = plyr_obj, *him = his_obj; PlyrPdata *mine = plyr_pdata, *their = his_pdata; plyr_obj = g->o; plyr_pdata = g->me; his_obj = he; his_pdata = g->his_pdata;
        beheaded = 1; if (scream) snd_stop(scream); scream = 0;
        g->from = neck; fan_beheads(g->his_pdata->plyr_info);
        plyr_obj = me; plyr_pdata = mine; his_obj = him; his_pdata = their;
    }
    if (t > FLIES_ON) { fan->flags.hidden = 1; return; }
    const float a = 0.2f * t, b = 0.5f * TIPPED * smooth(t / TIPS) * (g->o->flags.bit0A_6 ? -1 : 1); *q = (Quat){cosf(b) * sinf(a), sinf(b) * sinf(a), sinf(b) * cosf(a), cosf(b) * cosf(a)};
    fan->ang = (Vec){0, g->o->ang.y, 0}; update_mkobj(fan); update_bone_hierarchy(&fan->hdr); Vec now; get_bone_offset_world_pos(fan, 0, (Vec*)&middle, &now);
    fan->pos.value.x += m.x - now.x; fan->pos.value.y += m.y - now.y; fan->pos.value.z += m.z - now.z; update_obj_pos(fan); update_bone_hierarchy(&fan->hdr);
}
static AnimScript* hand_pose(const char* name) { for (int i = SHARED_ANI_HAND_ANIMS; i < SHARED_ANI_HAND_ANIMS + 64 && i < SHARED_ANI_COUNT; i++) if (shared_ani[i] && !strcmp(shared_ani[i]->name, name)) return shared_ani[i]; return 0; }
static AnimPdata* fingers(const PlyrPdata* p, int n) { const MkProcLatch* l = n ? &p->left_hand_anim : &p->right_hand_anim; MkProc* h = MK_LIVE(l->proc, l->instance); return h ? (AnimPdata*)pdata_of_proc(h) : 0; }
static float p_fans(void) {
    Fans* g = (Fans*)pdata_of_proc(aproc);
    if (MK_HDR_LIVE(g->o, g->life) == 0 || g->me->mirror_slots == 0) return -1;
    for (int n = 0; n < 2; n++) {
        PlyrWeaponMirrorSlot* s = &g->me->mirror_slots->weapon[n]; MkObj* fan = MK_HDR_LIVE(s->primary.obj, s->primary.instance); BoneMatcherState* hand = MK_HDR_LIVE(s->secondary.matcher, s->secondary.instance);
        if (fan == 0 || hand == 0 || fan->flags.hidden) continue;
        if (!hand->flags.inactive) {
            AnimPdata* h = fingers(g->me, n); if (h && g->fist) h->hand_anim_script = h->next_hand_script = g->fist;
            hand->child_offset = (Vec){0, 0, HANDLE};
        }
        const int up = hand->flags.inactive && fan->flags.moving; float was = g->flown[n];
        if (up) { g->flown[n] += game_speed; if (was <= LEFT && g->flown[n] > LEFT) random_hit(14); }
        if (up) whirl(g, n, fan);
        const int cuts = n == 1 && hand->flags.inactive && !up && g->flown[n] > CAUGHT; if (cuts) through_neck(g, fan);
        g->open[n] += (up || cuts) && g->flown[n] > LEFT ? game_speed / OPENS : -game_speed / FOLDS; g->open[n] = g->open[n] < 0 ? 0 : g->open[n] > 1 ? 1 : g->open[n];
        const float half = 0.3926991f * (1 - smooth(g->open[n]));         /* each rib is 45 degrees from the next, half of that in a quaternion */
        for (int k = 1; k <= RIBS && k < (int)fan->bone_count; k++) if (fan->bones[k]) *(Quat*)&fan->bones[k]->rotation = (Quat){sinf(k <= 2 ? half : -half), 0, 0, cosf(half)};
    }
    return 1;
}
void lent_fatality_starts(void) {
    if (plyr_pdata->character_id == DA_BORAICHO) { Lips* l = 0; if (_create_mkproc_generic_tinystack(0xA07F, 0xE, p_lips, sizeof *l, &l) && l) { l->anim = plyr_anim_pdata; l->o = plyr_obj; l->life = plyr_obj->hdr.instance; l->shut = 0; l->open = 0; } }
    beheaded = fans_fly = 0; scream = 0;
    if (plyr_pdata->character_id == KITANA) { Fans* g = 0; if (_create_mkproc_generic_tinystack(0xA049, 0xC, p_fans, sizeof *g, &g) && g) { g->o = plyr_obj; g->life = plyr_obj->hdr.instance; g->me = plyr_pdata; fans_fly = 1; g->fist = hand_pose("fist.mka"); g->his = his_obj; g->his_life = his_obj->hdr.instance; g->his_pdata = his_pdata; g->cuts = 0;  for (int n = 0; n < 2; n++) { g->open[n] = g->flown[n] = 0; g->middle[n] = (Vec){0}; } } }
    if (plyr_pdata->character_id == KUNG_LAO) {
        extern const char* hat_place(const PlyrPdata*); Brim* b = 0; MkProc* p = MK_LIVE(his_pdata->anim_proc, his_pdata->anim_proc_instance);
        if (p && _create_mkproc_generic_tinystack(0xA047, 0xC, p_brim, sizeof *b, &b) && b) {
            b->anim = b->w.anim = plyr_anim_pdata; b->his = (AnimPdata*)pdata_of_proc(p); b->o = plyr_obj; b->life = plyr_obj->hdr.instance; b->clock = 0; b->held = 0; b->on_head = !strcmp(hat_place(plyr_pdata), "hat_head_desc");
        }
    }
    if (is_shang()) {
        MkProc* p = MK_LIVE(his_pdata->anim_proc, his_pdata->anim_proc_instance); his_lines(); spirit = 0;
        if (p && _create_mkproc_generic_tinystack(0xA046, 0xC, p_spirit, sizeof *spirit, &spirit) && spirit) {
            spirit_life = spirit->hdr.instance; spirit->o = plyr_obj; spirit->life = plyr_obj->hdr.instance; spirit->anim = plyr_anim_pdata; spirit->his = (AnimPdata*)pdata_of_proc(p); spirit->he = aproc; spirit->he_life = aproc->instance;
        }
    }
    for (int i = 0; i < (int)(sizeof endings / sizeof *endings); i++) if (endings[i].fighter == (int)plyr_pdata->character_id) {
        Ending* e = 0; if (_create_mkproc_generic_tinystack(0xA044, 0xC, p_ending, sizeof *e, &e) && e) { e->anim = plyr_anim_pdata; e->he = aproc; e->life = aproc->instance; e->which = i; }
    }
    if (plyr_pdata->character_id == FROST) { ice_grenade_loads(); Turn* t = 0; if (_create_mkproc_generic_tinystack(0xA043, 0xC, p_frozen, sizeof *t, &t) && t) { t->anim = plyr_anim_pdata; t->she = aproc; t->life = aproc->instance; } }
    if (plyr_pdata->character_id == DRAHMIN) { extern void home_run_starts(void); home_run_starts(); }
    if (plyr_pdata->character_id == CYRAX) { extern void saber_starts(void); saber_starts(); }
    if (plyr_pdata->character_id != KANO) return;
    extern const MkFileEntry fatalityanims_file_table[];
    AnimScript* clip = clip_load(fatalityanims_file_table, "fat_anims_subzero2.sec", 1); Walk* w = 0;
    MkProc* p = MK_LIVE(his_pdata->anim_proc, his_pdata->anim_proc_instance);
    if (clip == 0 || p == 0) return;
    if (_create_mkproc_generic_tinystack(0xA042, 0xC, p_walk, sizeof *w, &w) && w) { w->clip = clip; w->anim = plyr_anim_pdata; w->his = (AnimPdata*)pdata_of_proc(p); }
}
/* A finishing move from another fighter asks for that one's own sounds, and only those of the two who fight are loaded.
   They are small, and stay once they were asked for. */
void* deadly_borrows_sounds(const char* bank) {
    extern int f_fatality_was_done; extern void mslBankLoadAsync(void*, unsigned, const char*, void*);
    static struct { char name[32]; void* bank; } borrowed[16];
    if (bank == 0 || strncmp(bank, "c_", 2) || !f_fatality_was_done || !g_game_info.plyr0.pdata || !g_game_info.plyr1.pdata || !(g_game_info.field_200 == DEADLY_2ND || deadly_style(g_game_info.plyr0.pdata) || deadly_style(g_game_info.plyr1.pdata))) return 0;      /* any part of the scene may ask */
    for (int i = 0; i < 16; i++) {
        if (borrowed[i].name[0] == 0) {
            struct { void (*callback)(void*); int status; void* result; } r = {0};
            snprintf(borrowed[i].name, sizeof borrowed[i].name, "%s", bank);
            mslBankLoadAsync(0, 0, bank, &r); borrowed[i].bank = r.status ? 0 : r.result;
        }
        if (strncmp(borrowed[i].name, bank, sizeof borrowed[i].name - 1) == 0) return borrowed[i].bank;
    }
    return 0;
}
