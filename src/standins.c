/* A fighter's own model in the place of a small one of Konquest. The small one stays: the game animates it, asks it for its
   bones and bumps into it, and only the picture shows the other (native_replaced). Every tick the fighter takes over the
   turns of the small one's joints, so whatever the game does with that shows on both. */
#include "fullmodel.h"
#include "deadly.h"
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
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { PID = 0x5EE1, HERO_BONES = 16 };
#define CARRIED 0.8f
#define LOWER 0.5f
enum { BARAKA = 1, GHOST = 17, REPTILE = 47 };
extern MkFlippedBoneMap flipped_human_bones;
#include "runtime/anim_api_ext.h"
extern int mode_of_play;

enum { OTHERS = 4, STANDINS = 1 + OTHERS, POSES = 40 };           /* Shujinko, and the nearest fighters among the people of the realm */
typedef struct Standin {
    MkObj *small, *full; unsigned int small_life, full_life;
    int dressed, who, look, place; float tall;
    float base[6][7], wrote[6][7], said[6][6], mouth; int speaks, in_jaw;      /* lips, see speak */
    AnimPdata* face; MkProc* face_proc; unsigned int face_life; int posed, blinks_in, blinking, has_face;
} Standin;
static Standin standins[STANDINS];
static AnimScript* moves[STANDINS][PLYR_ANI_COUNT + POSES];
static Standin* const hero = standins;
static MkObj* small_of(const Standin* s) { return MK_HDR_LIVE(s->small, s->small_life); }
static MkObj* full_of(const Standin* s) { return MK_HDR_LIVE(s->full, s->full_life); }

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
int native_full_fighters(void) { return getenv("MKD_FIGHTERS") ? said_so("MKD_FIGHTERS") : !(game_settings.more & MORE_SMALL_FIGHTERS); }
int native_steps(void) { return getenv("MKD_STEPS") ? said_so("MKD_STEPS") : !(game_settings.more & MORE_NO_STEPS); }
int native_soft_picture(void) { return getenv("MKD_SOFT") ? said_so("MKD_SOFT") : (game_settings.extras & EXTRA_SOFT_PICTURE) != 0; }

int native_replaced(const MkObj* small) {
    return native_standin(small) != 0;
}
MkObj* native_standin(const MkObj* small) {
    for (int i = 0; small && i < STANDINS; i++) if (standins[i].dressed && standins[i].small == small && small_of(&standins[i])) return full_of(&standins[i]);
    return 0;
}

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
/* As p_head_tracking in konquest.c turns the small one's, only a tick later; the others' as people.c does. */
static void turn_head(Standin* s) {
    extern float konquest_head_turn;
    MkBone* head = s->full->bones[full_model_bones[10]];
    float side = 0, up = 0, way = 0;
    if (s == hero) side = konquest_head_turn; else if (native_people_look()) native_look_of(s->small, &side, &up, &way);
    if (!head || !head->transform_parent || (side == 0 && up == 0)) return;
    const Quat* p = &head->transform_parent->rotation_90;
    Quat back = {-p->x, -p->y, -p->z, p->w}, turn = {0, sinf(side / 2), 0, cosf(side / 2)}, there;
    if (up != 0) { float l = -sinf(up / 2), h = way; Quat nod = {cosf(h) * l, 0, -sinf(h) * l, cosf(up / 2)}, both; gxQuatMul(&both, &turn, &nod); turn = both; }
    gxQuatMul(&there, &turn, &head->rotation_90);
    gxQuatMul(&head->rotation, &back, &there);
}
/* From the hips to the head and to the feet: the same pose on both, so this says how tall one is beside the other. */
static float length(const MkObj* o, int hips, int head, int left, int right) {
    int to[] = {head, left, right}; Vec at, from; float l = 0;
    get_bone_world_pos((MkObj*)o, hips, &from);
    for (int i = 0; i < 3; i++) { get_bone_world_pos((MkObj*)o, to[i], &at); l += sqrtf((at.x - from.x) * (at.x - from.x) + (at.y - from.y) * (at.y - from.y) + (at.z - from.z) * (at.z - from.z)) * (i ? 1 : 2); }
    return l;
}
static void follow(Standin* s) {
    static const int feet[] = {7, 8};
    MkObj *small = s->small, *full = s->full;
    Vec before = full->pos.value;
    copy_pose(small, full);
    MkBone* head = full->bones[full_model_bones[10]];
    if (s->who == REPTILE && head) {        /* the lizard's head is made looking up, the masked man's straight on */
        float down = LOWER;
        Quat nod = {sinf(down / 2), 0, 0, cosf(down / 2)}, was = head->rotation;
        gxQuatMul(&head->rotation, &was, &nod);
    }
    update_mkobj(as_mkhdr(&full->hdr));
    update_bone_hierarchy(&full->hdr);
    float up = lowest(small, feet, 2) - lowest(full, feet, 2);
    full->pos.value.y += up;
    turn_head(s);
    if (s->dressed) carry_cloth(full, &before);
    update_mkobj(as_mkhdr(&full->hdr));
    update_bone_hierarchy(&full->hdr);
}

#include "runtime/anim_transition.h"
#include "runtime/mk_fileinfo.h"
#include "runtime/section.h"
float p_animate(void);
/* The face moves too. The disc has poses of it for a blink and for the sounds of speech, which only Shujinko's training used. In
   Konquest the small one speaks by ten pictures of a mouth; the pose that looks like the picture he shows now is put on here. */
enum { FACE_SLOT = 0x7E0070, REST = 0, BLINK = 1 };
static const signed char pose_of_picture[] = {6, 10, 9, 16, 11, 12, 15, 17, 18, 19};    /* closed, ah, ee, eh, oo, oo, f, s, m, ee */
static unsigned int chance = 1;     /* not the game's own: what it draws next must not depend on a face */
static AnimPdata* his_face(Standin* s) { return MK_LIVE(s->face_proc, s->face_life) ? s->face : 0; }

static void give_face(Standin* s, struct FighterRuntimeData* data, PlyrInfo* wearer) {
    int other = wearer->flags_14_bits.alternate_costume, slot = FACE_SLOT + (int)(s - standins);
    AnimScript** m = moves[s - standins];
    load_ssf(other ? global_player_data[wearer->player_index].alternate_model_files : global_player_data[wearer->player_index].model_files);     /* sections are looked for in the file read last */
    MkFileInfo* f = find_section_by_name(other ? data->alternate_animation_section : data->animation_section);
    s->face = 0; s->face_proc = 0; s->face_life = 0;
    unload_section_slot(slot); memset(m, 0, sizeof moves[0]);
    if (f) add_anim_section_async(slot, f, m, 0, 0);
    s->has_face = f != 0;
    if (getenv("MKD_HERO_SAY")) { printf("face of %s %d in %s:", global_player_data[s->who].name, s->look, other ? data->alternate_animation_section : data->animation_section); for (int i = 0; i < POSES; i++) if (m[PLYR_ANI_COUNT + i]) printf(" %d", i); printf("\n"); }
    if (!m[PLYR_ANI_COUNT + REST]) return;
    s->face_proc = create_mkproc_face_anim(0x5002, p_animate, &s->face);
    if (!s->face_proc) return;
    s->face_life = s->face_proc->instance;
    s->face->obj = s->full; s->face->obj_instance = s->full->hdr.instance;
    set_anim_script(s->face, m[PLYR_ANI_COUNT + REST], 3); s->face->step = 1; s->face->transition_step = 0.2f; s->face->hand_transition = 1;
    s->posed = REST; s->blinks_in = 120; s->blinking = 0;
}
static void lose_face(Standin* s) {
    if (his_face(s)) s->face_proc->vtbl->destroy(s->face_proc);
    if (s->has_face) unload_section_slot(FACE_SLOT + (int)(s - standins));
    s->face = 0; s->face_proc = 0; s->face_life = 0; s->has_face = 0;
}
/* Lips. The poses of speech are only in Shujinko's own file (and Bo' Rai Cho's), but nearly every fighter has the same bones in the
   same places of the face: jaw, corners of the mouth, upper and lower lip, lids. So how far a pose moves each of his is read once, and
   put on the others' own faces, as wide as their mouths are. */
enum { JAW = 48, LIDS = 5, FACE_BONES = 6, LEARN_SLOT = FACE_SLOT + STANDINS, TEACHER = 25 };
static float spoken[POSES][FACE_BONES][6], teacher_mouth; static int learnt;       /* 1 yes, -1 there is nothing to learn from */
static void bone_says(const MkBone* b, float v[7]) {
    float g = b->rotation.w < 0 ? -1 : 1;
    v[0] = b->translation.value.x; v[1] = b->translation.value.y; v[2] = b->translation.value.z; v[3] = b->rotation.x * g; v[4] = b->rotation.y * g; v[5] = b->rotation.z * g; v[6] = b->rotation.w * g;
}
extern MkFileInfo sec_shujinko_anims;
static void learn(MkObj* on) {      /* he lends his bones for it, and gets them back as they were */
    static AnimScript* poses[PLYR_ANI_COUNT + POSES];
    float rest[FACE_BONES][7], now[7];
    AnimPdata* f = 0; MkProc* p;
    for (int i = 0; i < FACE_BONES; i++) if (JAW + i >= (int)on->bone_count || !on->bones[JAW + i]) return;
    learnt = -1;
    load_ssf(global_player_data[TEACHER].model_files);
    MkFileInfo* info = find_section_by_name(sec_shujinko_anims.name);
    if (!info) return;
    memset(poses, 0, sizeof poses);
    add_anim_section_async(LEARN_SLOT, info, poses, 0, 0);
    if (poses[PLYR_ANI_COUNT + REST] && (p = create_mkproc_face_anim(0x5002, p_animate, &f)) != 0) {
        struct { Quat turn; Vec at; } kept[256];
        int n = on->bone_count < 256 ? on->bone_count : 256;
        for (int i = 0; i < n; i++) if (on->bones[i]) { kept[i].turn = on->bones[i]->rotation; kept[i].at = on->bones[i]->translation.value; }
        f->obj = on; f->obj_instance = on->hdr.instance;
        for (int k = 0; k < POSES; k++) if (poses[PLYR_ANI_COUNT + k]) {
            set_anim_script(f, poses[PLYR_ANI_COUNT + k], 3);
            for (int i = 0; i < n; i++) if (on->bones[i]) on->bones[i]->field_60 = on->bones[i]->field_64 = 0;       /* or it is averaged with every pose before it in this tick */
            f->frame = f->high_frame; pose_anim(f, 1);         /* it takes a few frames to get there */
            for (int i = 0; i < FACE_BONES; i++) {
                bone_says(on->bones[JAW + i], k == REST ? rest[i] : now);
                if (k == REST) continue;
                Quat to = {now[3], now[4], now[5], now[6]}, back = {-rest[i][3], -rest[i][4], -rest[i][5], rest[i][6]}, d;        /* d after rest makes now */
                gxQuatMul(&d, &to, &back);
                float g = d.w < 0 ? -1 : 1;
                for (int c = 0; c < 3; c++) spoken[k][i][c] = now[c] - rest[i][c];
                spoken[k][i][3] = d.x * g; spoken[k][i][4] = d.y * g; spoken[k][i][5] = d.z * g;
            }
        }
        teacher_mouth = rest[2][0] - rest[1][0];
        for (int i = 0; i < n; i++) if (on->bones[i]) { on->bones[i]->rotation = kept[i].turn; on->bones[i]->translation.value = kept[i].at; on->bones[i]->field_60 = on->bones[i]->field_64 = 0; }
        p->vtbl->destroy(p);
        learnt = teacher_mouth > 0.02f ? 1 : -1;
        if (getenv("MKD_LIPS_SAY")) for (int k = 0; k < POSES; k++) for (int i = 0; i < FACE_BONES; i++) { float* v = spoken[k][i]; printf("spoken %d %d: %.3f %.3f %.3f  %.3f %.3f %.3f\n", k, JAW + i, v[0], v[1], v[2], v[3], v[4], v[5]); }
    }
    unload_section_slot(LEARN_SLOT);
}
/* Whether he has a face that can speak, and how it lies. */
static void find_mouth(Standin* s) {
    MkBone** b = &s->full->bones[JAW];
    s->speaks = 0;
    if ((int)s->full->bone_count < JAW + FACE_BONES) return;
    if (b[0] && b[0]->tag == 1 && !b[1] && !b[2] && !b[3] && !b[4]) {        /* a skull, or a mask: only the jaw */
        s->mouth = teacher_mouth; s->in_jaw = s->speaks = 1;
        bone_says(b[0], s->base[0]); memset(s->wrote[0], 0, sizeof s->wrote[0]);
        return;
    }
    if (!b[1] || !b[2] || !b[3] || !b[4]) return;
    s->mouth = b[2]->translation.value.x - b[1]->translation.value.x;
    s->in_jaw = b[0] && b[1]->transform_parent == b[0];
    if (s->mouth < 0.02f || s->mouth > 0.2f || fabsf(b[3]->translation.value.x) > 0.02f || b[3]->translation.value.z < 0.05f) return;
    s->speaks = 1;
    for (int i = 0; i < FACE_BONES; i++) if (b[i]) { bone_says(b[i], s->base[i]); memset(s->wrote[i], 0, sizeof s->wrote[i]); }
}
/* The others' sounds, in metres on Shujinko's face. His own poses fit him alone: on others the jaw of an "ah" was a shout with hanging corners,
   and the twisted corners of an "oo" let the teeth through the cheeks. Here the jaw does less, the lips more. */
static void shape(int pose, int bone, float open, float to[6]) {
    static const struct { float jaw, wide, corners, forward, upper, lower, curl; } sounds[] = {        /* up is more, but for curl: in is more */
        [9]  = {0.035f, 0.005f, 0.004f, 0, 0.002f, -0.004f, 0},           /* ee */
        [10] = {0.070f, -0.002f, 0.008f, 0, 0.001f, -0.004f, 0},          /* ah */
        [11] = {0.035f, -0.008f, 0.002f, 0.010f, -0.008f, 0.003f, 0.15f}, /* oo */
        [12] = {0.025f, -0.008f, 0, 0.010f, -0.012f, 0.006f, 0.15f},
        [15] = {0.020f, 0.002f, 0.001f, 0, 0.003f, 0.006f, 0},            /* f: the lower lip at the teeth */
        [16] = {0.050f, 0.002f, 0.006f, 0, 0.001f, -0.004f, 0},           /* eh */
        [17] = {0.020f, 0.002f, 0.002f, 0, 0.002f, -0.006f, 0},           /* s */
        [18] = {0, 0, -0.001f, 0, -0.002f, 0.003f, 0},                    /* m */
        [19] = {0.035f, 0.005f, 0.004f, 0, 0.002f, -0.004f, 0}};
    memset(to, 0, 6 * sizeof *to);
    if (pose >= (int)(sizeof sounds / sizeof *sounds)) return;
    switch (bone) {
        case 0: to[3] = sounds[pose].jaw * open; break;
        case 1: case 2: to[0] = bone == 1 ? -sounds[pose].wide : sounds[pose].wide; to[1] = sounds[pose].corners * open; to[2] = sounds[pose].forward; break;
        case 3: to[1] = sounds[pose].upper; to[2] = sounds[pose].forward; to[3] = -sounds[pose].curl; break;
        case 4: to[1] = sounds[pose].lower; to[2] = sounds[pose].forward; to[3] = sounds[pose].curl; break;
    }
}
/* How far a mouth opens for the same turn of the jaw differs from face to face: thin lips show it at once, Ashrah's full ones hide it. */
static float opens(const Standin* s) {
    static const char* const wide[] = {"KIRA", "DARRIUS", "DAIROU", "QUAN", "KANO", "NIGHTWOLF", "BARAKA"};
    const char* name = global_player_data[s->who].name;
    for (unsigned i = 0; i < sizeof wide / sizeof *wide; i++) if (strstr(name, wide[i])) return 1;
    return strstr(name, "ASHRAH") ? 1.8f : 1.35f;
}
static void speak(Standin* s, int pose, int blink) {
    if (s->speaks < 0 && ++s->speaks == 0) find_mouth(s);
    if (s->speaks < 1 || learnt != 1) return;
    float by = s->mouth / teacher_mouth, open = opens(s);
    for (int i = 0; i < FACE_BONES; i++) {
        MkBone* b = s->full->bones[JAW + i];
        float to[6] = {0}, now[7];
        if (!b) continue;
        if (pose > 0 && i != LIDS) {
            shape(pose, i, open, to);
            if (!s->in_jaw && (i == 1 || i == 2 || i == 4)) {       /* no jaw to carry them: they go where it would have taken them */
                float j[6]; const float* at = s->base[i]; shape(pose, 0, open, j);
                float y = at[1] / by, z = at[2] / by, a = 2 * j[3];      /* it only ever nods */
                to[1] += y * (cosf(a) - 1) - z * sinf(a); to[2] += z * (cosf(a) - 1) + y * sinf(a);
            }
        }
        if (blink && i == LIDS) memcpy(to, spoken[BLINK][i], sizeof to);
        for (int c = 0; c < 6; c++) s->said[i][c] += (to[c] * (c < 3 ? by : 1) - s->said[i][c]) * 0.5f;
        bone_says(b, now);
        if (memcmp(now, s->wrote[i], sizeof now)) memcpy(s->base[i], now, sizeof now);          /* his own face moved it since */
        const float *o = s->base[i], *d = s->said[i];
        Quat own = {o[3], o[4], o[5], o[6]}, more = {d[3], d[4], d[5], sqrtf(fmaxf(0, 1 - d[3] * d[3] - d[4] * d[4] - d[5] * d[5]))};
        gxQuatMul(&b->rotation, &more, &own);
        b->translation.value.x = o[0] + d[0]; b->translation.value.y = o[1] + d[1]; b->translation.value.z = o[2] + d[2];
        bone_says(b, s->wrote[i]);
    }
}
static KonquestNpc* person_of(const MkObj* small) {
    for (MkPtr* p = konquest_pdata->npc_list; p; p = p->next) if (p->instance == p->hdr->instance) {
        KonquestNpc* n = (KonquestNpc*)p->hdr;
        if (n->model_visible && n->animation && n->animation->object == small) return n;
    }
    return 0;
}
static int shown_picture(Standin* s) {
    KonquestNpc* npc = s == hero ? MK_HDR_LIVE(konquest_pdata->hero_grounding, konquest_pdata->grounding_instance) : person_of(s->small);
    AniTextureControl* a = npc && npc->animation ? MK_LIVE(npc->animation->texture_latch.atc, npc->animation->texture_latch.instance) : 0;
    return a ? a->frame : 0;
}
static void move_face(Standin* s) {
    AnimPdata* f = his_face(s);
    AnimScript** m = moves[s - standins];
    int own = s == hero;                    /* Shujinko has all of them */
    if (!f && own) return;
    int picture = shown_picture(s), want = picture > 0 && picture < (int)sizeof pose_of_picture ? pose_of_picture[picture] : REST;
    if (getenv("MKD_LIPS")) { extern int exec_tick_ctr; want = atoi(getenv("MKD_LIPS")); if (want < 0) want = pose_of_picture[exec_tick_ctr / -want % 10]; }     /* for tests */
    if (s->blinking > 0) s->blinking--;
    else if (--s->blinks_in <= 0) { chance = chance * 1103515245 + 12345; s->blinks_in = 130 + (chance >> 16) % 220; s->blinking = 7; }
    if (s->blinking && want == REST) want = BLINK;         /* the eyes and the mouth are one pose, so he blinks between his words */
    if (!own) {
        int lids = f && m[PLYR_ANI_COUNT + BLINK];
        speak(s, want == BLINK ? REST : want, want == BLINK && !lids);
        if (!f) return;
        if (want != BLINK) want = REST;
    }
    if (want == s->posed || !m[PLYR_ANI_COUNT + want]) return;
    transition_to_anim_script(f, m[PLYR_ANI_COUNT + want], 3, want == BLINK || s->posed == BLINK ? 0.34f : 0.2f);
    s->posed = want;
    if (getenv("MKD_LIPS_SAY")) printf("face: picture %d, pose %d\n", picture, want);
}

static void take_off(Standin* s) {
    MkObj* full = full_of(s);
    lose_face(s);
    if (full) full->hdr.typed_vtbl->destroy(&full->hdr);
    s->full = 0; s->full_life = 0; s->dressed = 0;
}
/* Liu Kang's ghost is far thinner in fights, where he only comes for a moment, than the small one who stands here to be found and talked to. */
typedef struct Thicker { float by; int count; const RwRaster* done[32]; } Thicker;
static RpAtomic* thicker(RpAtomic* a, void* with) {       /* how thin he is is in his pictures, which are read anew each time he is put on */
    Thicker* k = with;
    RpMaterialList* l = &a->geometry->matList;
    for (int i = 0; i < l->numMaterials; i++) {
        const RwRaster* r = l->materials[i]->texture ? l->materials[i]->texture->raster : 0;
        int n = 0;
        while (n < k->count && k->done[n] != r) n++;
        if (!r || !r->unk04 || n < k->count || n == 32) continue;
        k->done[k->count++] = r;
        unsigned char* p = (unsigned char*)r->unk04; int least = 255, most = 0;
        for (int d = r->unk0C * r->unk10; d > 0; d--, p += 4) {
            float v = p[3] * k->by;
            if (p[3] < least) least = p[3];
            if (p[3] > most) most = p[3];
            p[3] = v > 255 ? 255 : (unsigned char)v;
        }
        if (getenv("MKD_HERO_SAY")) printf("ghost: %s %d by %d, alpha %d to %d\n", l->materials[i]->texture->name, r->unk0C, r->unk10, least, most);
    }
    return a;
}
static int put_on(Standin* s) {
    PlyrInfo* wearer = outfit_on_tower(s->place);
    struct FighterRuntimeData* data = 0;
    void* was = get_current_ssf_file();
    if (s->who < 0) return 0;
    memset(wearer, 0, sizeof *wearer);
    wearer->player_index = s->who; outfit_put_on(wearer, s->look);
    MkObj* full = full_model(s->place, s->who, wearer, &data, STANDIN);
    if (!full) { load_ssf(was); return 0; }
    s->full = full; s->full_life = full->hdr.instance;
    full->light_flags = s->small->light_flags;
    obj_create_sobjs(full);
    specskin_initialize_clump(full->clumps[0]);
    build_bones_tbl(full, data->primary_bone_tags);
    limb_sever_hide_z_meat_chunks_all(full);
    full->flipped_bone_map = &flipped_human_bones;
    full->flags.bit09_6 = 1;
    full->flags.airborne = full->flags.angular_velocity_enabled = 1;        /* he stands and turns where he is told */
    full->scale.x = full->scale.y = full->scale.z = s->tall ? s->tall : 1; full->flags.scale_active = 1;
    sobj_set_priority(obj_first_sobj(full), 0x11);        /* as on the tower, ladder.c */
    unhide_obj(full);
    insert_fgnd_mkobj(full);
    full_model_hands(full, HAND_FIST);
    if (s->tall == 0) {
        follow(s);
        const unsigned char* b = full_model_bones;      /* by the shoulders and the feet: the joint of the head sits lower in a full head */
        float by = (length(s->small, 0, 9, 7, 8) + length(s->small, 0, 11, 7, 8)) / (length(full, b[0], b[9], b[7], b[8]) + length(full, b[0], b[11], b[7], b[8]));
        if (getenv("MKD_HERO_SAY")) printf("standin: %s %d, %.3f as tall\n", global_player_data[s->who].name, s->look, by);
        full->scale.x = full->scale.y = full->scale.z = s->tall = by > 0.75f && by < 1.25f ? by : 1;
    }
    follow(s);
    full_model_dress(s->place, full, 0, data, wearer);
    if (s->who == BARAKA) for (int i = 58; i < 60; i++) if (i < (int)full->bone_count && full->bones[i]) { full->bones[i]->flags.scale_controlled = 1; full->bones[i]->scale.x = full->bones[i]->scale.y = full->bones[i]->scale.z = 1; }      /* his blades are out here, always */
    if (s->who == GHOST) { Thicker by = {getenv("MKD_GHOST") ? atof(getenv("MKD_GHOST")) : 2}; for (int i = 0; i < full->clump_count; i++) RpClumpForAllAtomics(full->clumps[i], thicker, &by); }
    for (unsigned i = 0; full->cloth_bones && i < full->cloth_bone_count; i++) {       /* he sits down, which no fighter does: the robe lies on the ground then */
        ClothBone* c = &full->cloth_bones[i];
        if (!c->flags_30_bits.use_ground_y) { c->flags_30_bits.use_ground_y = 1; c->ground_y = 0.03f; }
    }
    if (s != hero && !learnt) learn(full);
    give_face(s, data, wearer);
    s->speaks = -3;            /* once his own face lies as it should */
    load_ssf(was);
    s->dressed = 1;
    return 1;
}

/* ---- the fighters among the people ---- */

/* Always Deception's own where a fighter is in both games. Look: 1 is the second outfit. */
static const struct { const char* small; short who, look; } fighters[] = {
    {"KON_ASHRAH", 7, 0}, {"KON_BARAKA", 1, 0}, {"KON_BORAICHO", 10, 0}, {"KON_CAGE", 37, 0}, {"KON_CYRAX", 46, 0}, {"KON_DAIROU", 22, 0}, {"KON_DARRIUS", 24, 0}, {"KON_DRAHMIN", 43, 0},
    {"KON_ERMAC", 6, 0}, {"KON_FROST", 41, 0}, {"KON_GORO", 30, 0}, {"KON_HAVIK", 14, 0}, {"KON_HOTARU", 11, 0}, {"KON_HSU", 49, 0}, {"KON_JADE", 21, 0}, {"KON_JAX", 33, 0}, {"KON_KABAL", 19, 0},
    {"KON_KANG", 17, 0}, {"KON_KANG_LVNG", 16, 1}, {"KON_KANO", 45, 0}, {"KON_KENSHI", 12, 0}, {"KON_KIRA", 18, 0}, {"KON_KITANA", 42, 0}, {"KON_KOBRA", 20, 0}, {"KON_KUNGLAO", 36, 0}, {"KON_LIMEI", 9, 0},
    {"KON_MAVADO", 48, 0}, {"KON_MILEENA", 4, 0}, {"KON_NIGHTWOLF", 5, 0}, {"KON_NITARA", 39, 0}, {"KON_NOOB", 2, 1}, {"KON_QUANCHI", 35, 0}, {"KON_RAIDENMK5", 23, LOOK_DEADLY_1}, {"KON_RAIDENMK6", 23, 0},
    {"KON_REPTILE", 47, 0}, {"KON_SCORPION", 0, 0}, {"KON_SHANGMK5", 40, 0}, {"KON_SHAOK", 31, 0}, {"KON_SINDEL", 8, 0}, {"KON_SMOKE", 13, 1}, {"KON_SONYA", 38, 0}, {"KON_SUBZERO", 3, 0}, {"KON_TANYA", 15, 0}};
static int fighter_for(const KonquestNpc* n) {
    const char* small = AT(n->data->model_name);
    for (int i = 0; small && i < (int)(sizeof fighters / sizeof *fighters); i++) if (!strcasecmp(small, fighters[i].small)) return fighters[i].who >= 33 && !deadly_here() ? -1 : i;
    return -1;
}
static int others_wanted(void) { return native_full_fighters(); }
/* Each takes some 80 MB; the Apple TV and phones have less to spare. */
#if (defined(__APPLE__) && (TARGET_OS_TV || TARGET_OS_IOS)) || defined(__ANDROID__)
enum { AT_ONCE = 2 };
#else
enum { AT_ONCE = OTHERS };
#endif
static void others(void) {
    static int wait;
    float far = 0; Standin* spare = 0;
    for (Standin* s = standins + 1; s < standins + 1 + AT_ONCE; s++) {
        KonquestNpc* n = s->full && small_of(s) && full_of(s) && others_wanted() ? person_of(s->small) : 0;
        if (s->full && !n) take_off(s);
        if (!s->full) { spare = s; far = 1e9f; }
        else if (n->camera_distance_squared > far) { far = n->camera_distance_squared; spare = s; }
    }
    if (wait > 0) wait--;
    if (wait || !others_wanted()) return;
    KonquestNpc* next = 0; float near = 1600;
    for (MkPtr* p = konquest_pdata->npc_list; p; p = p->next) if (p->instance == p->hdr->instance) {
        KonquestNpc* n = (KonquestNpc*)p->hdr;
        if (!n->model_visible || !n->animation || !n->animation->object || n->camera_distance_squared >= near || native_standin(n->animation->object) || fighter_for(n) < 0 || n->animation->object->bone_count != 16) continue;
        if (!(length(n->animation->object, 0, 10, 7, 8) > 0.5f)) continue;          /* he has no pose yet */
        int here = 0; for (int i = 1; i < STANDINS; i++) here |= standins[i].full && standins[i].small == n->animation->object;
        if (!here) { next = n; near = n->camera_distance_squared; }
    }
    if (!next || !spare || near * 1.3f > far) return;
    int f = fighter_for(next); extern unsigned long long SDL_GetTicksNS(void); unsigned long long t = SDL_GetTicksNS();
    take_off(spare); memset(spare, 0, sizeof *spare);
    spare->place = KONQUEST_HERO_PLACE + (int)(spare - standins); spare->small = next->animation->object; spare->small_life = spare->small->hdr.instance;
    spare->who = fighters[f].who; spare->look = getenv("MKD_FIGHTER_LOOK") ? atoi(getenv("MKD_FIGHTER_LOOK")) : fighters[f].look;
    if (!put_on(spare)) take_off(spare);
    wait = 15;
    if (getenv("MKD_HERO_SAY")) printf("standin: %s for %s, %.1f m, %.1f ms, %s\n", global_player_data[spare->who].name, next->name, sqrtf(near), (SDL_GetTicksNS() - t) / 1e6, spare->dressed ? "dressed" : "FAILED");
}

static float p_standin(void) {
    if (!small_of(hero)) { for (int i = 0; i < STANDINS; i++) take_off(&standins[i]); return -1; }
    if (!wanted() && hero->full) take_off(hero);
    if (wanted() && !full_of(hero)) { take_off(hero); put_on(hero); }
    others();
    for (Standin* s = standins; s < standins + STANDINS; s++) if (s->full && full_of(s) && small_of(s)) {
        s->full->flags.hidden = s->small->flags.hidden;
        if (s != hero) { KonquestNpc* n = person_of(s->small); s->dressed = n && n->animation->alpha >= 255; if (!s->dressed) s->full->flags.hidden = 1; }      /* the small one fades in and out */
        move_face(s); follow(s);
    }
    return 1;
}

/* Shujinko was made anew: at the start, after a fight, when he has aged. */
void native_hero_made(MkObj* small, int age) {
    MkHdr* none = 0;
    if (mode_of_play != 7) return;
    for (int i = 0; i < STANDINS; i++) take_off(&standins[i]);
    destroy_mkprocs_pid(PID);
    memset(standins, 0, sizeof standins);
    if (_create_mkproc_generic_bigstack(PID, 0x14, p_standin, sizeof *none, (void**)&none) == 0) return;      /* after the joints (0x13), before the cloth (0x16) */
    if (getenv("MKD_HERO_SAY")) printf("hero made: age %d\n", age);
    hero->small = small; hero->small_life = small->hdr.instance; hero->place = KONQUEST_HERO_PLACE; hero->who = fighter_of_age(age); hero->tall = height_of_age(age);
    if (wanted()) put_on(hero);
}

/* Whom a Konquest script wants to be fought. The PS2's list of fighters goes straight on with Deadly Alliance's after Onaga; the GameCube's,
   which is ours, has Goro, Shao Kahn and "random" in between. For the old fighters both discs have unfinished versions, which our own take
   the place of. Raiden as he was before is this game's Raiden in his old clothes. */
int native_konquest_opponent(int who, int* flags) {
    enum { FIRST_OLD = 30, BETWEEN = 3, JAX = 33, OLD_RAIDEN = 34, RAIDEN = 23 };
#ifdef MKD_PS2
    if (who >= FIRST_OLD) who += BETWEEN;
#endif
    if (who < JAX || !deadly_here()) return who;
    PlyrInfo p = {0};
    if (who == OLD_RAIDEN) {
        if (!outfit_open(RAIDEN, LOOK_DEADLY_1)) return who;
        who = RAIDEN; outfit_put_on(&p, LOOK_DEADLY_1);
    }
    *flags = p.field_14;
    return who;
}
