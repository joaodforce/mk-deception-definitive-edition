/* A fighter's own model in the place of a small one of Konquest. The small one stays: the game animates it, asks it for its
   bones and bumps into it, and only the picture shows the other (native_replaced). Every tick the fighter takes over the
   turns of the small one's joints, so whatever the game does with that shows on both. */
#include "fullmodel.h"
#include "outfits.h"
#include "standins.h"
#include "game/game_info.h"
#include "game/konquest.h"
#include "game/konquest_pdata.h"
#include "game/konquest_npc.h"
#include "runtime/image.h"
#include "game/konquest_save.h"
#include "game/plyr_globals.h"
#include "game/settings.h"
#include "game/specular.h"
#include "game/weapon.h"
#include "math/gxMat.h"
#include "runtime/anim_pdata.h"
#include "runtime/limb.h"
#include "runtime/mk_obj.h"
#include "runtime/mk_pdata.h"
#include "runtime/mk_proc.h"
#include "runtime/outlive.h"
#include "runtime/plyr_info.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { PID = 0x5EE1, HERO_BONES = 16 };
#define CARRIED 0.8f
extern MkFlippedBoneMap flipped_human_bones;
#include "runtime/anim_api_ext.h"
extern int mode_of_play;

typedef struct Standin { MkHdr hdr; MkObj *small, *full; unsigned int small_life, full_life; int dressed, age; } Standin;
static Standin* hero;
static unsigned int hero_life;
static Standin* standin(void) { return hero && hero->hdr.instance == hero_life && hero_life ? hero : 0; }

/* Which fighter looks like Shujinko does at this age (0 to 4), in which outfit. The disc has him as a boy and as an old man. */
static int fighter_of_age(int age) { return age == 0 ? 26 : age == 4 ? 25 : -1; }
/* The fighters are taller than Konquest's people and doors allow for: as tall as the small one of the same age. */
static float height_of_age(int age) { return age == 0 ? 0.915f : 0.94f; }
/* For tests: 0, 1, or 2 for on and off in turn. */
static int said_so(const char* what) { extern int exec_tick_ctr; int v = atoi(getenv(what)); return v == 2 ? exec_tick_ctr / 200 & 1 : v; }
static int wanted(void) { return getenv("MKD_HERO") ? said_so("MKD_HERO") : !(game_settings.extras & EXTRA_SMALL_HERO); }
int native_detailed_people(void) { return getenv("MKD_PEOPLE_DETAIL") ? said_so("MKD_PEOPLE_DETAIL") : !(game_settings.extras & EXTRA_PLAIN_PEOPLE); }
int native_people_look(void) { return getenv("MKD_LOOK_AT") ? said_so("MKD_LOOK_AT") : !(game_settings.extras & EXTRA_PLAIN_PEOPLE); }
int native_warm_lamps(void) { return getenv("MKD_LANTERNS") ? said_so("MKD_LANTERNS") : !(game_settings.extras & EXTRA_DARK_LAMPS); }
int native_lit_windows(void) { return getenv("MKD_WINDOWS") ? said_so("MKD_WINDOWS") : !(game_settings.more & MORE_DARK_WINDOWS); }
int native_full_air(void) { return getenv("MKD_AIR") ? said_so("MKD_AIR") : !(game_settings.more & MORE_EMPTY_AIR); }
int native_soft_shadows(void) { return getenv("MKD_SHADOWS") ? said_so("MKD_SHADOWS") : !(game_settings.more & MORE_HARD_SHADOWS); }
int native_tall_grass(void) { return getenv("MKD_GRASS") ? said_so("MKD_GRASS") : !(game_settings.more & MORE_SHORT_GRASS); }
int native_waypoint_light(void) { return getenv("MKD_WAYLIGHT") ? said_so("MKD_WAYLIGHT") : !(game_settings.more & MORE_DARK_WAYPOINTS); }
int native_glowing_chests(void) { return getenv("MKD_CHESTS") ? said_so("MKD_CHESTS") : !(game_settings.more & MORE_DARK_CHESTS); }
int native_wet_ground(void) { return getenv("MKD_WET_GROUND") ? said_so("MKD_WET_GROUND") : !(game_settings.more & MORE_DRY_GROUND); }
int native_smoke(void) { return getenv("MKD_SMOKE") ? said_so("MKD_SMOKE") : !(game_settings.more & MORE_NO_SMOKE); }
int native_lava_glow(void) { return getenv("MKD_LAVA") ? said_so("MKD_LAVA") : !(game_settings.more & MORE_DULL_LAVA); }
int native_birds(void) { return getenv("MKD_BIRDS") ? said_so("MKD_BIRDS") : !(game_settings.more & MORE_NO_BIRDS); }
int native_steps(void) { return getenv("MKD_STEPS") ? said_so("MKD_STEPS") : !(game_settings.more & MORE_NO_STEPS); }
int native_soft_picture(void) { return getenv("MKD_SOFT") ? said_so("MKD_SOFT") : (game_settings.extras & EXTRA_SOFT_PICTURE) != 0; }

int native_replaced(const MkObj* small) {
    Standin* s = standin();
    return s && s->dressed && s->small == small && s->small->hdr.instance == s->small_life && s->full->hdr.instance == s->full_life;
}
MkObj* native_standin(const MkObj* small) { return native_replaced(small) ? hero->full : 0; }

static void copy_pose(const MkObj* small, MkObj* full) {
    float by = 1 / full->scale.x;
    for (int i = 0; i < HERO_BONES && i < (int)small->bone_count; i++) {
        const MkBone* from = small->bones[i];
        MkBone* to = full->bones[full_model_bones[i]];
        if (!from || !to) continue;
        to->rotation = from->rotation;
        if (i == 0) PSVECScale(&from->translation.value, &to->translation.value, by);
    }
    full->ang = small->ang; full->pos = small->pos; full->ground_colls_y = small->ground_colls_y;
}
static float lowest(const MkObj* o, const int* bones, int n) {
    float y = 1e9f;
    for (int i = 0; i < n; i++) if (o->bones[bones[i]]) {
        Vec at;
        get_bone_world_pos((MkObj*)o, bones[i], &at);
        y = fminf(y, at.y);
    }
    return y;
}
/* Nobody runs like this in a fight: most of the way his clothes simply come along, and only the rest blows them back. */
static void carry_cloth(MkObj* full, const Vec* from) {
    Vec way = {(full->pos.value.x - from->x) * CARRIED, full->pos.value.y - from->y, (full->pos.value.z - from->z) * CARRIED};
    if (!full->cloth_bones || way.x * way.x + way.z * way.z > 1) return;       /* put somewhere else: cloth.c hangs them anew */
    for (unsigned i = 0; i < full->cloth_bone_count; i++) {
        Vec* at = &full->cloth_bones[i].bone->matrix.pos_vec;
        PSVECAdd(at, &way, at);
    }
}
/* As p_head_tracking in konquest.c turns the small one's, only a tick later. */
static void turn_head(MkObj* full) {
    extern float konquest_head_turn;
    MkBone* head = full->bones[full_model_bones[10]];
    float a = konquest_head_turn / 2;
    if (!head || !head->transform_parent || a == 0) return;
    const Quat* p = &head->transform_parent->rotation_90;
    Quat back = {-p->x, -p->y, -p->z, p->w}, turn = {0, sinf(a), 0, cosf(a)}, there;
    gxQuatMul(&there, &turn, &head->rotation_90);
    gxQuatMul(&head->rotation, &back, &there);
}
static void follow(Standin* s) {
    static const int feet[] = {7, 8};
    MkObj *small = s->small, *full = s->full;
    Vec before = full->pos.value;
    copy_pose(small, full);
    update_mkobj(as_mkhdr(&full->hdr));
    update_bone_hierarchy(&full->hdr);
    float up = lowest(small, feet, 2) - lowest(full, feet, 2);
    static int said; if (getenv("MKD_HERO_SAY") && said++ < 3) printf("standin: feet %.3f apart\n", up);
    full->pos.value.y += up;
    turn_head(full);
    if (s->dressed) carry_cloth(full, &before);
    update_mkobj(as_mkhdr(&full->hdr));
    update_bone_hierarchy(&full->hdr);
}

#include "runtime/anim_transition.h"
#include "runtime/mk_fileinfo.h"
#include "runtime/section.h"
float p_animate(void);
/* His face moves too. The disc has poses of it for a blink and for the sounds of speech, which only his training used. In
   Konquest the small one speaks by ten pictures of a mouth; the pose that looks like the picture he shows now is put on here. */
enum { FACE_SLOT = 0x7E0070, REST = 0, BLINK = 1, POSES = 40 };
static const signed char pose_of_picture[] = {6, 10, 9, 16, 11, 12, 15, 17, 18, 19};    /* closed, ah, ee, eh, oo, oo, f, s, m, ee */
static AnimScript* moves[PLYR_ANI_COUNT + POSES]; static AnimPdata* face; static MkProc* face_proc; static unsigned int face_life;
static int posed, blinks_in, blinking;
static unsigned int chance = 1;     /* not the game's own: what it draws next must not depend on a face */
static AnimPdata* his_face(void) { return MK_LIVE(face_proc, face_life) ? face : 0; }

static void give_face(MkObj* full, struct FighterRuntimeData* data, PlyrInfo* wearer) {
    int other = wearer->flags_14_bits.alternate_costume;
    load_ssf(other ? global_player_data[wearer->player_index].alternate_model_files : global_player_data[wearer->player_index].model_files);     /* sections are looked for in the file read last */
    MkFileInfo* f = find_section_by_name(other ? data->alternate_animation_section : data->animation_section);
    face = 0; face_proc = 0; face_life = 0;
    unload_section_slot(FACE_SLOT); memset(moves, 0, sizeof moves);
    if (f) add_anim_section_async(FACE_SLOT, f, moves, 0, 0);
    if (!moves[PLYR_ANI_COUNT + REST]) return;
    face_proc = create_mkproc_face_anim(0x5002, p_animate, &face);
    if (!face_proc) return;
    face_life = face_proc->instance;
    face->obj = full; face->obj_instance = full->hdr.instance;
    set_anim_script(face, moves[PLYR_ANI_COUNT + REST], 3); face->step = 1; face->transition_step = 0.2f; face->hand_transition = 1;
    posed = REST; blinks_in = 120; blinking = 0;
}
static void lose_face(void) {
    if (his_face()) face_proc->vtbl->destroy(face_proc);
    if (face) unload_section_slot(FACE_SLOT);
    face = 0; face_proc = 0; face_life = 0;
}
static int shown_picture(void) {
    struct KonquestNpc* npc = MK_HDR_LIVE(konquest_pdata->hero_grounding, konquest_pdata->grounding_instance);
    AniTextureControl* a = npc && npc->animation ? MK_LIVE(npc->animation->texture_latch.atc, npc->animation->texture_latch.instance) : 0;
    return a ? a->frame : 0;
}
static void move_face(void) {
    AnimPdata* f = his_face();
    if (!f) return;
    int picture = shown_picture(), want = picture > 0 && picture < (int)sizeof pose_of_picture ? pose_of_picture[picture] : REST;
    if (getenv("MKD_LIPS")) { extern int exec_tick_ctr; want = atoi(getenv("MKD_LIPS")); if (want < 0) want = pose_of_picture[exec_tick_ctr / -want % 10]; }     /* for tests */
    if (blinking > 0) blinking--;
    else if (--blinks_in <= 0) { chance = chance * 1103515245 + 12345; blinks_in = 130 + (chance >> 16) % 220; blinking = 7; }
    if (blinking && want == REST) want = BLINK;         /* the eyes and the mouth are one pose, so he blinks between his words */
    if (want == posed || !moves[PLYR_ANI_COUNT + want]) return;
    transition_to_anim_script(f, moves[PLYR_ANI_COUNT + want], 3, want == BLINK || posed == BLINK ? 0.34f : 0.2f);
    posed = want;
    if (getenv("MKD_LIPS_SAY")) printf("face: picture %d, pose %d\n", picture, want);
}

static void take_off(Standin* s) {
    MkObj* full = MK_HDR_LIVE(s->full, s->full_life);
    lose_face();
    if (full) full->hdr.typed_vtbl->destroy(&full->hdr);
    s->full = 0; s->full_life = 0; s->dressed = 0;
}
static void put_on(Standin* s) {
    int who = fighter_of_age(s->age), place = KONQUEST_HERO_PLACE;
    PlyrInfo* wearer = outfit_on_tower(place);
    struct FighterRuntimeData* data = 0;
    if (who < 0) return;
    memset(wearer, 0, sizeof *wearer);
    wearer->player_index = who;
    MkObj* full = full_model(place, who, wearer, &data, STANDIN);
    if (!full) return;
    s->full = full; s->full_life = full->hdr.instance;
    full->light_flags = s->small->light_flags;
    obj_create_sobjs(full);
    specskin_initialize_clump(full->clumps[0]);
    build_bones_tbl(full, data->primary_bone_tags);
    limb_sever_hide_z_meat_chunks_all(full);
    full->flipped_bone_map = &flipped_human_bones;
    full->flags.bit09_6 = 1;
    full->flags.airborne = full->flags.angular_velocity_enabled = 1;        /* he stands and turns where he is told */
    full->scale.x = full->scale.y = full->scale.z = height_of_age(s->age); full->flags.scale_active = 1;
    sobj_set_priority(obj_first_sobj(full), 0x11);        /* as on the tower, ladder.c */
    unhide_obj(full);
    insert_fgnd_mkobj(full);
    if (getenv("MKD_HERO_SAY")) for (int i = 0; i < HERO_BONES; i++) {
        MkBone *a = s->small->bones[i], *b = full->bones[full_model_bones[i]];
        if (a && b) printf("bone %d: %.3f %.3f %.3f, %.3f %.3f %.3f\n", i, a->translation.value.x, a->translation.value.y, a->translation.value.z, b->translation.value.x, b->translation.value.y, b->translation.value.z);
    }
    full_model_hands(full, HAND_FIST);
    follow(s);
    full_model_dress(place, full, 0, data, wearer);
    for (unsigned i = 0; full->cloth_bones && i < full->cloth_bone_count; i++) {       /* he sits down, which no fighter does: the robe lies on the ground then */
        ClothBone* c = &full->cloth_bones[i];
        if (!c->flags_30_bits.use_ground_y) { c->flags_30_bits.use_ground_y = 1; c->ground_y = 0.03f; }
    }
    give_face(full, data, wearer);
    s->dressed = 1;
}

static float p_standin(void) {
    Standin* s = (Standin*)apdata;
    MkObj* small = MK_HDR_LIVE(s->small, s->small_life);
    if (small == 0) { take_off(s); return -1; }
    if (!wanted() && s->full) take_off(s);
    if (wanted() && !MK_HDR_LIVE(s->full, s->full_life)) { take_off(s); put_on(s); }
    if (s->full) { s->full->flags.hidden = small->flags.hidden; move_face(); follow(s); }
    return 1;
}

/* Shujinko was made anew: at the start, after a fight, when he has aged. */
void native_hero_made(MkObj* small, int age) {
    Standin* s = 0;
    if (mode_of_play != 7) return;
    if (standin()) take_off(hero);
    destroy_mkprocs_pid(PID);
    if (_create_mkproc_generic_bigstack(PID, 0x14, p_standin, sizeof *s, (void**)&s) == 0) return;      /* after the joints (0x13), before the cloth (0x16) */
    if (getenv("MKD_HERO_SAY")) printf("hero made: age %d\n", age);
    hero = s; hero_life = s->hdr.instance;
    s->small = small; s->small_life = small->hdr.instance; s->age = age; s->full = 0; s->full_life = 0; s->dressed = 0;
    if (wanted()) put_on(s);
}
