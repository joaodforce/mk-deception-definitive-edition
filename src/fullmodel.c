/* The fighters' own models on the arcade tower (ladder.c), dressed the way create_player does it (plyr.c), in poses made for the small
   models of Konquest. */
#include "fullmodel.h"
#include "outfits.h"
#include "tables.h"
#include "game/anim_tables.h"
#include "game/cloth.h"
#include "game/game_info.h"
#include "game/plyr.h"
#include "game/plyr_globals.h"
#include "game/weapon.h"
#include "math/gxMat.h"
#include "runtime/anim_api.h"
#include "runtime/anim_api_ext.h"
#include "runtime/anim_pdata.h"
#include "runtime/anims.h"
#include "runtime/asset.h"
#include "runtime/mk_cmdscript.h"
#include "runtime/mk_fileinfo.h"
#include "runtime/mk_mem.h"
#include "runtime/mk_obj.h"
#include "runtime/mk_pdata.h"
#include "runtime/mk_proc.h"
#include "runtime/section.h"
#include "runtime/cstring.h"

/* Which bone of a fighter follows each bone of a small model. */
unsigned char full_model_bones[32] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 15, 13, 17, 20, 21, 24, 25,
    255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255
};
struct GroundCollisionEntry full_model_ground_colls[4] = {
    {7, {0.0f, 0.0f, 0.0f}, 0.1f},
    {8, {0.0f, 0.0f, 0.0f}, 0.1f},
    {16, {0.0f, 0.0f, 0.0f}, 0.3f},
    {-1, {0.0f, 0.0f, 0.0f}, 0.0f},
};
extern const char* deadly_worn(const PlyrInfo* who, MkObj* body);
/* What the game knows about the fighter who stands at this place; his files stay in the slots of that place. 0: he is not there */
static FighterRuntimeData* full_model_load(int place, int character, PlyrInfo* wearer) {
    int second = wearer->flags_14_bits.alternate_costume;
    ScriptSlot* script;
    FighterRuntimeData* data;

    load_ssf(second ? global_player_data[character].alternate_model_files : global_player_data[character].model_files);
    script = cmdscript_loadfile_by_name(FULL_MODEL_SCRIPT + place, global_player_data[character].model_script);
    if (script == 0 || script->table_count == 0) return 0;
    data = outfit_data(native_fighter(get_data_table(script, script->table_count)), wearer);
    if (second) {       /* from here on, what is his own is what goes with it */
        data->primary_art_section = data->alternate_art_section;
        data->primary_bone_tags = data->alternate_bone_tags;
        data->primary_script_24 = data->alternate_script_48;
    }
    load_art_section_by_name(FULL_MODEL_SLOT + place, data->primary_art_section);
    if (deadly_worn(wearer, 0) && data->shared_art_section) load_art_section_by_name(WORN_SLOT + place, data->shared_art_section);
    if (!g_game_info.flag_bits.shared_hand_anims_loaded) {
        g_game_info.flag_bits.shared_hand_anims_loaded = 1;
        load_shared_and_hand_anims();
    }
    return data;
}
MkObj* full_model(int place, int character, PlyrInfo* wearer, FighterRuntimeData** data) {
    *data = full_model_load(place, character, wearer);
    return *data ? load_named_model_from_slot(FULL_MODEL_SLOT + place, "COSTUME", 0xC022, 0) : 0;
}

/* Where a piece of cloth hangs before it moves. */
static void hang_from_parent(MkBone* bone) {
    MkBone* parent = bone->transform_parent;
    if (parent == 0 || !bone->flags.cloth_candidate) {
        return;
    }
    hang_from_parent(parent);
    bone->matrix.right = parent->matrix.right;
    bone->matrix.up = parent->matrix.up;
    bone->matrix.at = parent->matrix.at;
    gxMatV3MatAddV3(&bone->matrix.pos_row.value, &bone->translation.value,
        (Mat33*)&parent->matrix, &parent->matrix.pos_row.value);
}

extern AnimPdata* plyr_anim_pdata;
extern WeaponDefinition* gun_place(const char* name);

/* What a fighter from Deadly Alliance has on him besides his clothes: Kung Lao's hat, the gun on Jax's back. */
static void wears(int place, const char* what) {
    WeaponDefinition* where = what ? gun_place(what) : 0;
    MkObj* thing;
    if (where == 0) return;
    thing = load_weapon_from_slot(native_weapon(where), WORN_SLOT + place);
    if (thing == 0) return;
    plyr_aux_weapon_grab(plyr_pdata, thing);
    thing->flags.hidden = 0;
}

/* Hair and clothes move, as the fighter's own script says. */
void full_model_dress(int place, MkObj* object, AnimPdata* animation, FighterRuntimeData* data, PlyrInfo* info) {
    ScriptSlot* script = cmdscript_finish_load(FULL_MODEL_SCRIPT + place);
    CmdScript* previous_script = active_cmdscript;
    PlyrPdata* previous_player = plyr_pdata;
    PlyrPdata* previous_opponent = his_pdata;
    AnimPdata* previous_animation = plyr_anim_pdata;
    MkObj* previous_object = plyr_obj;
    MkObj* previous_other_object = his_obj;
    PlyrPdata* wearer;
    int deadly = outfit_section(FULL_MODEL_SLOT + place) >= 0;     /* clothes from Deadly Alliance: those who come from there wear them in their first outfit too */
    int i;

    /* Cloth can hang from the copy of a joint, made for limbs that come off. The game works out a joint's place
       in the world only when asked, so the joint it copies has to be asked too. */
    for (i = 0; i < object->bone_count; i++) {
        MkBone* bone = object->bones[i];
        if (bone != 0 && bone->flags.cloth_candidate && bone->transform_parent != 0 &&
            bone->transform_parent->clone_source != 0) {
            bone->transform_parent->clone_source->flags.calculation_locked = 1;
        }
    }
    /* cloth starts from where its bones are, so the fighter has to stand in place first */
    update_mkobj(object);
    update_bone_hierarchy(&object->hdr);
    ground_me(object);
    update_mkobj(object);
    update_bone_hierarchy(&object->hdr);
    if (object->flags.pin_animation) {      /* the foot was pinned before it reached the ground */
        Vec foot;
        get_bone_world_pos(object, object->ground_bone, &foot);
        object->ground_restore_pos.y = foot.y;
    }
    for (i = 0; i < object->bone_count; i++) {
        if (object->bones[i] != 0) {
            hang_from_parent(object->bones[i]);
        }
    }
    start_cloth_bones(object);
    if (data->primary_script_24 == 0 && !deadly) {
        return;
    }
    wearer = get_mem(sizeof *wearer);
    memset(wearer, 0, sizeof *wearer);
    wearer->cmo = script;
    wearer->runtime_data = data;
    wearer->tracked_obj.obj = object;
    wearer->tracked_obj.instance = object->hdr.instance;
    plyr_pdata = wearer;
    his_pdata = 0;
    plyr_obj = object;
    plyr_anim_pdata = animation;
    his_obj = 0;
    active_cmdscript = &global_script_interpreter;
    if (deadly) {       /* the script then only learns whose clothes they are not */
        wearer->plyr_info = info;
        info->pdata = wearer;
        info->mirror_a = object;
    }
    if (data->primary_script_24 != 0) {
        cmdscript_setup_execution(script, data->primary_script_24);
        cmdscript_execute(script);
    }
    outfit_dress();
    if (deadly) wears(place, deadly_worn(info, object));
    info->pdata = 0;
    active_cmdscript = previous_script;
    plyr_pdata = previous_player;
    his_pdata = previous_opponent;
    plyr_obj = previous_object;
    plyr_anim_pdata = previous_animation;
    his_obj = previous_other_object;
    free_mem(wearer);
}

/* The next opponent on the tower is already the one of the fight, whose own script would give it to him only there. */
void full_model_opponent(PlyrInfo* info) {
    PlyrPdata* player = plyr_pdata;
    MkObj* object = plyr_obj;
    const char* what = deadly_worn(info, info->mirror_a);
    WeaponDefinition* where;
    plyr_pdata = info->pdata; plyr_obj = info->mirror_a;
    where = what ? gun_place(what) : 0;
    if (where && MK_HDR_LIVE(plyr_pdata->aux_weapon_latch.obj, plyr_pdata->aux_weapon_latch.instance) == 0) load_aux_weapon(where);
    plyr_pdata = player; plyr_obj = object;
}

void full_model_hands(MkObj* object, int hand) {
    int side;
    for (side = 0; side < 2; side++) {
        AnimPdata* animation = 0;
        if (create_mkproc_hand_anim(0x5002, p_anim_idle, &animation) == 0) {
            return;
        }
        animation->obj = object;
        animation->obj_instance = object->hdr.instance;
        set_anim_script_frame(animation, shared_ani[SHARED_ANI_HAND_ANIMS + hand], side ? 0x88 : 0x80, 0.0f);
    }
}
