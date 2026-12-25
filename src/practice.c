/* Select in practice: the match is again as it was when the fighters could first move. The arena, weapons and blood go back too,
   because the whole state is put back, as for a rematch (snapshot.c). */
#include "runtime/outlive.h"
#include "game/controller.h"
#include "game/game_info.h"
#include "game/mcardmsg.h"
#include "game/settings.h"
#include "runtime/mtRand2.h"
#include "scene.h"
#include "msl.h"
#include "snapshot.h"
#include <stdio.h>
#include <stdlib.h>

extern int display_off;
extern void sound_setting(int which, float volume);

static int ready;       /* the beginning is remembered. Every other screen starts from a clean state, with 0 here */
static OUTLIVES unsigned int before;

int practice_can_reset(void) { return ready && flow_practice() && !fight_paused() && !is_controller_removed() && !ck_mcard_msg(); }

/* Between ticks, when no process is running. */
void practice_step(unsigned int held[2]) {
    unsigned int now = (held[0] | held[1]) & PAD_SELECT, pressed = now & ~before;
    before = now;
    if (!flow_practice()) return;
    held[0] &= ~PAD_SELECT; held[1] &= ~PAD_SELECT;       /* the game itself does not know this button */
    if (!ready) {
        if (!g_game_info.flag_bits.lens_flare_enabled || g_game_info.flag_bits.controllers_disabled || display_off || fight_paused()) return;       /* the first: the round runs */
        ready = 1;
        renderer_unlink();
        snapshot_take(SNAPSHOT_PRACTICE);
        sound_remember();
        return;
    }
    if (!pressed || !practice_can_reset()) return;
    int seconds = g_game_info.elapsed_seconds, all_seconds = g_game_info.play_seconds;
    unsigned int seed = genlrand();
    if (!snapshot_restore(SNAPSHOT_PRACTICE)) return;
    g_game_info.elapsed_seconds = seconds; g_game_info.play_seconds = all_seconds;
    sgenrand(seed); reload_rnd_tbl();
    fight_new_screen();         /* what is held now was not pressed for the new match */
    renderer_put_back();
    sound_recall();
    for (int i = 0; i < 5; i++) sound_setting(i, game_settings.volume[i]);       /* they may have been changed since */
    if (getenv("MKD_INPUT")) fprintf(stderr, "practice starts again\n");
}
