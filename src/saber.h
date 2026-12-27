#include "blade_sounds.h"
/* Cyrax's second (src/lent_fatal.c) is what Shujinko does in his second with two swords, done with two Pulse Blades. They go through whatever they meet: the first cut takes the head, the next
   both arms, the one after it both legs; he stands there a moment longer, and then what is left drops. Shujinko goes on cutting, and kicks the chest away; here there is nobody left for that, so from the
   third cut Cyrax goes on as a kata of Deadly Alliance ends, and what the script does meanwhile is left out. */
enum { ANI_TO = 128, ANI_TO_END = 155, HIS_VOICE = 1431, HITS = 174, ONE_SOUND = 161, SWORDS_STAY = 1443, LIGHT_AT = 40, HEAD_GOES = 153, ARMS_GO = 190, LEGS_GO = 211, TURNS_OUT = 238, STANDS_AT = 372, GOES_ON = 396, KATA_FROM = 2846, WIDE_FROM = 342 };
#define STANDS_FOR 42.0f        /* ticks from the last cut until he falls apart */
static struct { int on, cuts, mute, fell, swings, lit, kind, blow, drawn, flesh; MslSoundHandle hum, cut, thump; float hush; int wide, swept; float clock, parts, since, shown; Vec eye; AnimPdata *anim, *his; AnimScript* kata; } saber_;
extern const MkFileEntry mkda_cyrax_file_table[];
/* the blades' own voice (src/blade_sounds.c) instead of steel */
static MslSoundHandle blade_noise(int id, float volume) { sound_of_setting(3, volume); return mslBankPlayVolPanPitch(blade_sounds(saber_.kind), id, -1, 1, volume * game_settings.volume[3], 0, 1, 1); }
/* before each cut the hum holds its breath, and comes back after it */
static void blade_hushes(void) {
    static const short at[] = {HEAD_GOES, ARMS_GO, LEGS_GO}; extern void mslSoundSetVol(MslSoundHandle, float); const float f = plyr_anim_pdata->frame; if (!saber_.blow || !saber_.hum) return;
    const int soon = saber_.cuts < 3 && f > at[saber_.cuts] - 9; if (soon && saber_.drawn == saber_.cuts) { saber_.drawn++; blade_noise(BLADES_DRAW, 0.35f); }
    const float to = soon ? 0.12f : saber_.fell ? 0.6f : 1; saber_.hush += (to - saber_.hush) * fminf(1, (to < saber_.hush ? 0.30f : 0.05f) * game_speed);
    mslSoundSetVol(saber_.hum, 0.22f * game_settings.volume[3] * saber_.hush);
}
/* and after the blow, when it no longer covers them, the game's own sounds of a body that comes apart */
static void flesh_sounds(void) {
    static const float at[] = {6, 8, 20}; extern void mslSoundSetVol(MslSoundHandle, float); if (saber_.blow != 2 || saber_.cuts == 0) return;
    const float left = 1 - 0.80f * smooth((saber_.since - 3) / 4) + 0.35f * smooth((saber_.since - 26) / 16);        /* the blades step back for them, and burn on after */
    if (saber_.since < 60) { mslSoundSetVol(saber_.cut, 0.8f * game_settings.volume[3] * left); mslSoundSetVol(saber_.thump, 0.85f * game_settings.volume[3] * fminf(left, 0.45f + 0.55f * (saber_.since < 5))); }
    if (saber_.flesh / 3 < saber_.cuts - 1) saber_.flesh = 3 * (saber_.cuts - 1);
    while (saber_.flesh < 3 * saber_.cuts && saber_.since >= at[saber_.flesh % 3]) { const int k = saber_.flesh++ % 3; if (k == 0) snd_req(SOUND_RIP + (saber_.cuts == 2)); else random_hit(k == 1 ? 5 : 12); }
}
typedef struct Drop { MkHdr hdr; MkObj* o; unsigned int life; Vec at, axis; Quat turn; float ticks, fell, speed, hips; int down; } Drop;
/* What is left of him: it falls, and tips over away from the cut */
static float p_drop(void) {
    extern void update_mkobj(void*); Drop* d = (Drop*)pdata_of_proc(aproc); MkObj* o = MK_HDR_LIVE(d->o, d->life); if (o == 0) return -1;
    const float floor = d->hips - 0.14f; d->ticks += game_speed; d->speed += 0.0036f * game_speed; d->fell += d->speed * game_speed;
    if (d->fell >= floor) { d->fell = floor; if (d->down == 0) { random_hit(12); shake_camera(2, 0.012f); big_pool(joint(o, HIPS), 0.4f, 6); } if (d->down++ < 2) d->speed *= -0.22f; else d->speed = 0; }
    const float k = smooth(d->ticks / 30) * 0.4f + 0.6f * fminf(1, d->ticks * d->ticks / 900); const Quat stands = about((Vec){0, 1, 0}, o->ang.y);
    o->flags.airborne = 1; o->pos_vel = (Vec){0};
    *bone_turn(o, 0) = even(after(undo(stands), after(about(d->axis, 1.5f * k), after(stands, d->turn)))); update_mkobj(o); settle(o);
    o->pos.value = plus(o->pos.value, plus(plus(d->at, (Vec){0, -d->fell, 0}, 1), joint(o, HIPS), -1), 1); update_mkobj(o); settle(o);         /* by the hips, wherever his animation has them */
    return 1;
}
static void drops_dead(Vec way) {
    Drop* d = 0; idle(his_pdata->anim_proc); his_obj->flags_word_08 &= ~(3U << 8);        /* as the script does: or he would be stood on the ground, with what he has left */
    if (!_create_mkproc_generic_nostack(0x6018, 0xC, p_drop, sizeof *d, &d) || d == 0) return;
    d->o = his_obj; d->life = his_obj->hdr.instance; d->at = joint(his_obj, HIPS); d->axis = cross((Vec){0, 1, 0}, way); d->turn = *bone_turn(his_obj, 0); d->ticks = d->fell = d->speed = 0; d->down = 0;
    d->hips = joint(his_obj, HIPS).y - g_game_info.ground_height;
}
/* `limb`: 0 the head, 3 and 6 the arms, 9 and 12 the legs, each with all that hangs on it */
static void comes_off(int limb, Vec speed, Vec turn, float gravity) {
    extern struct NcsLimbUpdatePdata* limb_sever_find_existing_update_proc(PlyrInfo*, int, int); extern void obj_set_ang_vel(MkObj*, Vec*);
    extern MkObj* limb_sever_set_motion(MkObj*, int, Vec*, float, struct NcsLimbUpdatePdata*, int, float, int, float, int, int);
    struct NcsLimbUpdatePdata* all = limb_sever_find_existing_update_proc(victim_info, limb, 0x6020); const float by = saber_.parts; if (all == 0) return;
    speed = plus((Vec){0}, speed, by); turn = plus((Vec){0}, turn, by); gravity *= by * by;
    MkObj* o = limb_sever_set_motion(his_obj, limb, &speed, gravity, all, 1, limb > 6 ? 0.09f : 0.04f, limb > 6 ? 1 : 2, 0.25f, 0xD2, 1); limb_sever_show_z_meat_chunks(his_obj, limb, 0); if (o) obj_set_ang_vel(o, &turn);
}
static void saber_cuts(int which) {
    Vec way; xz_unit_vector(&way, &plyr_obj->pos.value, &his_obj->pos.value); const Vec side = {way.z, 0, -way.x}; victim_info = his_pdata->plyr_info;
    #define SPEED(a, up, s) plus(plus((Vec){0, up, 0}, way, a), side, s)
    if (which == 0) {
        memset(streams, 0, sizeof streams); comes_off(0, SPEED(0.010f, 0.072f, 0.020f), (Vec){-0.07f, 0.10f, 0.04f}, -0.0034f);
        spray(LARGE | BURST_FAST, his_obj, NECK, his_pdata); stream(0, his_pdata, his_obj, NECK, none, (Vec){0, 0.6f, 0});
    } else if (which == 1) {
        for (int i = 0; i < 2; i++) { const int bone = i ? 15 : 17, limb = i ? 6 : 3; const float out = dot(plus(joint(his_obj, bone), joint(his_obj, CHEST), -1), side) > 0 ? 1 : -1;
            comes_off(limb, SPEED(0.004f, 0.02f, 0.014f * out), (Vec){0.02f, 0.01f, -0.05f * out}, -0.0032f); spray(SPRAY | BURST_FAST, his_obj, bone, his_pdata); }
    } else if (which == 2) {         /* it went through both legs, but he does not know that yet */
        for (int i = 1; i < 3; i++) spray(SPRAY | BURST_FAST, his_obj, i, his_pdata);
        stream(1, his_pdata, his_obj, NECK, none, (Vec){0.1f, 0.45f, 0});
    } else {
        for (int i = 0; i < 2; i++) { const int bone = i ? 1 : 2, limb = i ? 12 : 9; const float out = dot(plus(joint(his_obj, bone), joint(his_obj, HIPS), -1), side) > 0 ? 1 : -1;
            comes_off(limb, SPEED(i ? 0.004f : 0.001f, 0, 0.005f * out), (Vec){i ? 0.036f : 0.031f, 0, 0}, -0.0010f); spray(SPRAY | BURST_FAST, his_obj, bone, his_pdata); }
        stream_stops(1); blade_noise(BLADES_DIE, 0.6f); drops_dead(way); return;
    }
    #undef SPEED
    saber_.cut = blade_noise(BLADE_CUT + which, saber_.blow == 2 ? 0.8f : saber_.blow ? 1.1f : 0.8f);
    if (saber_.blow) saber_.thump = blade_noise(BLADE_BLOW + which, saber_.blow == 2 ? 0.85f : 1.1f);
    shake_camera(2, saber_.blow ? 0.03f : 0.02f);
}
/* Shujinko has walked on 1.24 m by then, and a little to the side. The camera would look for him there */
static void camera_comes_back(void) {
    const float y = plyr_obj->ang.y, ahead = 1.24f * 0.82f, aside = plyr_obj->flags.bit0A_6 ? 0.23f : -0.23f; RwMatrix* m = &camera_info.pdata->mat_parent;
    m->pos.x -= sinf(y) * ahead + cosf(y) * aside; m->pos.z -= cosf(y) * ahead - sinf(y) * aside;
}
/* and it goes where he steps, a little behind him */
static void camera_goes_along(void) {
    const Vec is = joint(plyr_obj, HIPS), by = plus((Vec){0}, plus(is, saber_.eye, -1), 0.06f * game_speed); RwMatrix* m = &camera_info.pdata->mat_parent;
    saber_.eye = plus(saber_.eye, by, 1); m->pos.x += by.x; m->pos.z += by.z;
}
/* From the low cut he goes on as the kata with two broadswords ends, which Deadly Alliance shows: up out of the same low stand, both blades round, the feet together, and still */
static void kata_starts(void) {
    const int there = saber_.kata != 0; AnimScript* clip = there ? saber_.kata : plyr_anim_pdata->script;        /* without it (tools/deadly_kata.py) he stands as Shujinko does */
    goes_into(clip, there ? KATA_FROM : STANDS_AT, there ? 18 : 26, plyr_obj->ang.y, 0, 0); saber_.since = 1000; saber_.clock = WIDE_FROM;
}
/* As a blade goes through him, time nearly stands still, for all that moves: the two of them, the camera and what has come off */
static void saber_slows(void) {
    extern void camera_set_speed_scalar(float); static const short at[] = {HEAD_GOES, ARMS_GO, LEGS_GO}; const float f = plyr_anim_pdata->frame; float slow = 1;
    saber_.since += game_speed; if (saber_.cuts > 0 && saber_.since < 80) slow = saber_.cuts < 3 ? 0.14f + 0.86f * smooth((saber_.since - 14) / 22) : 0.07f + 0.93f * smooth((saber_.since - STANDS_FOR - 10) / 26);        /* the last time he waits, low, until it is over */
    if (saber_.cuts < 3 && f > at[saber_.cuts] - 4) slow = fminf(slow, 1 - 0.75f * smooth((f - at[saber_.cuts] + 4) / 4));
    const float parts = saber_.fell ? 1 : slow, by = parts / saber_.parts; saber_.parts = parts; plyr_anim_pdata->step = slow; saber_.his->step = saber_.cuts < 3 ? slow : 0.22f * slow; camera_set_speed_scalar(slow);
    if (by != 1) for (int i = 0; i < 15; i++) {
        MkObj* o = MK_HDR_LIVE(his_pdata->severed_limbs[i].obj, his_pdata->severed_limbs[i].instance); if (o == 0) continue;
        o->pos_vel = plus((Vec){0}, o->pos_vel, by); o->ang_vel = plus((Vec){0}, o->ang_vel, by); o->gravity *= by * by;
    }
}
/* the script goes on, without what is left out of it */
int saber(float to);
int saber_leaves_out(unsigned int function, const void* args) {
    if (!saber_.on) return 0;
    if (function == HITS && saber_.mute == 0) {         /* 18 is a sword in the air, 13 and 5 are what it does to him */
        const int which = *(const int*)args; if (which == 18) blade_noise(BLADE_SWING + saber_.swings++ % 3, saber_.blow ? 0.45f : 0.6f);
        if (which == 18 || which == 13 || which == 5) return 1;
    }
    if (saber_.mute == 3 && saber_.kata && function == SWORDS_STAY) { weapon_bm_ignore(1, 1); }        /* Shujinko's script says it of one: once it ends, a sword would turn to how a hand holds it in a fight */
    if (saber_.mute == 3 && saber_.kata && function == ANI_TO_END) { saber(604); return 1; }       /* as long as Shujinko goes on, but he keeps still */
    if (saber_.mute == 3 && (function == HITS || function == ONE_SOUND)) return 1;
    if (function == HIS_VOICE && saber_.clock >= HEAD_GOES - 1) return 1;         /* he has no head to cry with */
    return saber_.mute && saber_.mute < 3 && function != ANI_TO && function != ANI_TO_END && function > 30;
}
/* instead of ani_to_frame_x in this one */
int saber(float to) {
    extern int f_fatality_was_done; extern void camera_set_speed_scalar(float); static const short at[] = {HEAD_GOES, ARMS_GO, LEGS_GO}; AnimPdata* a = plyr_anim_pdata;
    if (!saber_.on || a != saber_.anim || !f_fatality_was_done) return 0;
    if (saber_.mute == 0) saber_.clock = a->frame;
    if (saber_.mute && to >= GOES_ON) saber_.mute = 3;
    while (saber_.clock + 0.01f < to) {
        if (saber_.cuts < 3 && a->frame >= at[saber_.cuts]) { saber_cuts(saber_.cuts++); saber_.since = 0; if (saber_.cuts == 3) saber_.mute = 1, carry_starts(); }
        if (saber_.mute == 1 && saber_.fell && saber_.since > STANDS_FOR + 14) { saber_.mute = 2; kata_starts(); }
        if (!saber_.fell && saber_.cuts == 3 && saber_.since >= STANDS_FOR) saber_.fell = 1, saber_slows(), saber_cuts(3);
        if (!saber_.lit && a->frame >= LIGHT_AT) { saber_.lit = 1; blade_noise(BLADES_LIGHT, 0.6f); saber_.hum = blade_noise(BLADES_HUM, saber_.kind ? 0.32f : 0.22f); saber_.hush = 1; }
        blade_hushes(); flesh_sounds(); if (saber_.mute < 2) saber_slows(); else {
            static const short swings[] = {KATA_FROM + 14, KATA_FROM + 36, KATA_FROM + 84}; if (saber_.kata && saber_.swept < 3 && a->frame >= swings[saber_.swept]) { blade_noise(BLADE_SWING + saber_.swept, saber_.swept < 2 ? 0.6f : 0.4f); saber_.swept++; }
            if (saber_.shown == 0) camera_set_speed_scalar(1);
            const float still = 1 - 0.998f * smooth((saber_.shown - 180) / 38);        /* he stops in the salute: the kata's last picture is its first again */
            a->step = saber_.kata ? still : 1; saber_.shown += game_speed; if (saber_.wide) camera_set_speed_scalar(0.42f * still);
            if (!saber_.wide && saber_.shown > 8) { AnimPdata* c = MK_HDR_LIVE(camera_info.pdata->anim_pdata, camera_info.pdata->anim_instance); saber_.wide = 1; if (c) c->frame = saber_.clock; camera_comes_back(); }
            if (saber_.wide) camera_goes_along(); else saber_.eye = joint(plyr_obj, HIPS);
        }
        ani_1_frame(); saber_.clock = saber_.mute < 2 ? a->frame : saber_.clock + game_speed; rest(1);
    }
    return 1;
}
/* which of the sounds: MKD_BLADES 0 to 2, or `all` by turns, for comparing: the window then says which */
static int blow_kind(void) {
    const char* e = getenv("MKD_BLADES"); if (e == 0) return 1; if (*e != 'a') return atoi(e) % 3;
    extern void window_says(const char*); static const char* const says[] = {"Blades A: the first version", "Blades B: with impact", "Blades C: with impact and flesh"}; const int k = blades_by_turns(); window_says(says[k]); return k;
}
void saber_starts(void) {
    memset(&saber_, 0, sizeof saber_); saber_.anim = plyr_anim_pdata; saber_.his = pdata_of_proc(his_pdata->anim_proc); saber_.on = 1; saber_.parts = 1; saber_.blow = blow_kind(); blade_sounds(saber_.kind = BLADES_FIRST);
    saber_.kata = clip_load(mkda_cyrax_file_table, "da_kata_anims.sec", 0);
}
/* in the other hand one like his own */
WeaponDefinition* second_saber(PlyrPdata* who, WeaponDefinition* lent) {
    WeaponDefinition* own = who->weapon_styles[2] && who->weapon_styles[2]->definition ? who->weapon_styles[2]->definition->primary_weapon : 0;
    if (who->character_id != 46 || own == 0) return lent;
    static WeaponDefinition left; left = *own; left.attachment_bone = lent->attachment_bone;
    left.attachment_position.x = -own->attachment_position.x; left.attachment_rotation.y = -own->attachment_rotation.y; left.attachment_rotation.z = -own->attachment_rotation.z;
    return &left;
}
