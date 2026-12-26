/* What the players feel when their gamepad can do more than rumble (haptics.c). The game calls in here at the moments themselves: hits, blocks,
   falls, and in Konquest punches and portals. Nothing here changes the game, and what a match online plays again is not felt again. Whoever
   has another gamepad feels what the original has for them, which is less: there only the one who is hit feels anything. */
#include "game/game_info.h"
#include "game/plyr.h"
#include "game/plyr_globals.h"
#include "game/settings.h"
#include "runtime/mk_pdata.h"
#include "runtime/mk_proc.h"
#include "runtime/plyr_info.h"
#include "felt.h"
#include "haptics.h"
#include "online.h"
#include "scene.h"
#include <stdio.h>
#include <stdlib.h>

extern int get_game_state(void), mode_of_play;
extern int exec_tick_ctr;
enum { FINISHING = 15 /* the state of the game */, IN_HIS_HANDS = 0xC603 /* of a fighter who is thrown */ };

static int side(void) { return aproc && aproc->pid == 0x1001 ? 0 : aproc && aproc->pid == 0x1002 ? 1 : -1; }
static void tell(int player, int kind, int level, int sharp, int ticks) {
    Felt f = {kind, level, sharp, ticks};
    if (flow_together()) { if (player != online_me() || online_replays()) return; player = 0; }
    input_felt(player, &f);
}
static void felt(int player, int kind, int level, int sharp, int ticks) {
    if (player >= 0 && (player ? &g_game_info.plyr1 : &g_game_info.plyr0)->player_state == 2) tell(player, kind, level, sharp, ticks);        /* the others are the computer's */
}
static int says(void) { static int on = -1; if (on < 0) on = getenv("MKD_FELT") != 0; return on; }      /* for tests */

/* A hit waits for the end of its tick. How hard it was is told by the life it took, in the same tick or the one before. */
static struct { int hit, level, sharp; } hits[2];
static float life[2], sum[2], took[2];

/* These three run in the process of the one who is hit. strength is the number by which the game shakes its camera, and the gamepad in the original. */
static void hit(int me, int level, int sharp) {
    if (me < 0 || (hits[me].hit && hits[me].level >= level)) return;
    hits[me].hit = 1; hits[me].level = level; hits[me].sharp = sharp;
}
void felt_hit(int type, int group, int strength, int flags, int weapon) {
    static const signed char levels[7] = {FELT_LIGHT, FELT_MEDIUM, FELT_HEAVY, FELT_HEAVY, FELT_MEDIUM, FELT_LIGHT, FELT_LIGHT};
    int me = side(), level = flags & 8 ? FELT_HEAVY : flags & 4 ? FELT_LIGHT : strength >= 0 && strength < 7 ? levels[strength] : FELT_LIGHT;
    if (says()) printf("tick %d: player %d hit type %d group %d strength %d flags %x weapon %d state %x/%x game %d\n", exec_tick_ctr, me + 1, type, group, strength, flags, weapon, plyr_pdata->state, his_pdata->state, get_game_state());
    if (type == 4) felt(me, FELT_GROUND, level, 0, 0); else hit(me, level, weapon);
}
void felt_block(int reaction, int strength) {
    int me = side(), level = strength == 2 || strength == 3 ? FELT_HEAVY : strength == 1 || strength == 4 || reaction == 11 ? FELT_MEDIUM : FELT_LIGHT;
    if (says()) printf("tick %d: player %d blocks reaction %d strength %d\n", exec_tick_ctr, me + 1, reaction, strength);
    felt(me, FELT_BLOCK, level, 0, 0);
    if (me >= 0) felt(!me, FELT_BLOCKED, level, 0, 0);
}
void felt_shake(int ticks, int sound) {      /* the sound tells a fall from a blow */
    int me = side(), level = ticks >= 3 ? FELT_HEAVY : ticks ? FELT_MEDIUM : FELT_LIGHT;
    if (says()) printf("tick %d: player %d shake_hit_voice %d sound %d\n", exec_tick_ctr, me + 1, ticks, sound);
    if (sound == 9 || sound == -1) { felt(me, FELT_GROUND, level, 0, 0); return; }
    hit(me, level, 0);
}
void felt_land(float ticks) {
    if (says()) printf("tick %d: player %d lands %.0f\n", exec_tick_ctr, side() + 1, ticks);
    if (ticks > 0) felt(side(), ticks >= 3 ? FELT_THROWN : FELT_GROUND, FELT_MEDIUM, 0, 0);
}
/* What a finishing move does to the loser, both feel: it is cut off, burst or bleeds. */
void felt_wound(int level) {
    static int last, how;
    if (get_game_state() != FINISHING) return;
    if (says()) printf("tick %d: wound %d by %x\n", exec_tick_ctr, level, aproc ? aproc->pid : 0);
    if (exec_tick_ctr >= last && exec_tick_ctr - last < 12 && level <= how) return;      /* blood comes in one burst after the other */
    last = exec_tick_ctr; how = level;
    felt(0, FELT_FINISH, level, 0, 0); felt(1, FELT_FINISH, level, 0, 0);
}
void felt_camera(int count) {
    int me = side();
    if (says()) printf("tick %d: camera %d by %x, states %x/%x game %d\n", exec_tick_ctr, count, aproc ? aproc->pid : 0, plyr_pdata ? plyr_pdata->state : 0, his_pdata ? his_pdata->state : 0, get_game_state());
    if (me < 0 || count < 2) return;            /* 1 is a heavy step */
    if (get_game_state() == FINISHING) felt_wound(count > 2 ? FELT_HEAVY : FELT_MEDIUM);
    else if (his_pdata && his_pdata->state == IN_HIS_HANDS) { felt(!me, FELT_THROWN, count > 2 ? FELT_MEDIUM : FELT_LIGHT, 0, 0); felt(me, FELT_LANDED, count > 2 ? FELT_HEAVY : FELT_MEDIUM, 0, 0); }
}

/* ---- Konquest's world, where the original has no rumble at all ---- */

static MkProc* swells; static unsigned int instance;        /* the process that takes him through a portal */
static int wanted(void) { return !(game_settings.more & MORE_NO_WORLD_HAPTICS); }
void felt_punch(int taken) { if (says()) printf("tick %d: punch %d\n", exec_tick_ctr, taken); if (wanted()) tell(0, taken ? FELT_HIT : FELT_LANDED, taken ? FELT_HEAVY : FELT_MEDIUM, 0, 0); }
void felt_portal(int ticks) {
    if (says()) printf("tick %d: portal for %d\n", exec_tick_ctr, ticks);
    if (!wanted()) return;
    swells = aproc; instance = aproc->instance;
    tell(0, FELT_PORTAL, 0, 0, ticks);
}
void felt_portal_done(int level) {
    if (says()) printf("tick %d: portal done %d\n", exec_tick_ctr, level);
    swells = 0;
    if (wanted()) tell(0, FELT_ARRIVE, level, 0, 0);
}
void felt_tick(void) {
    for (int i = 0; i < 2; i++) {
        PlyrInfo* p = i ? &g_game_info.plyr1 : &g_game_info.plyr0;
        float combo = p->pdata ? p->pdata->combo_damage : 0, before = took[i];
        took[i] = life[i] - p->life; life[i] = p->life;
        if (took[i] <= 0 && combo != sum[i]) took[i] = combo > sum[i] ? combo - sum[i] : combo;        /* in practice nobody loses life */
        sum[i] = combo;
        if (!hits[i].hit) continue;
        float lost = took[i] > before ? took[i] : before;
        if (p->life <= 0) hits[i].level = FELT_HEAVY;         /* the last one */
        else if (lost > 0.02f && hits[i].level < FELT_HEAVY) hits[i].level = lost < 0.06f ? FELT_LIGHT : lost < 0.1f ? FELT_MEDIUM : FELT_HEAVY;
        if (says()) printf("tick %d: player %d hit level %d life %.3f\n", exec_tick_ctr, i + 1, hits[i].level, lost);
        hits[i].hit = 0;
        felt(i, FELT_HIT, hits[i].level, hits[i].sharp, 0);
        felt(!i, FELT_LANDED, hits[i].level, hits[i].sharp, 0);
    }
    if (swells && swells->instance == instance) input_portal_goes_on(); else swells = 0;
}
