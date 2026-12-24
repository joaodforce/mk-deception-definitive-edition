/* Fighters from Deadly Alliance (tools/deadly_fighters.py). Their attacks are scripts and need nothing here; this is what that game
   did in its own code: which buttons lead to the special moves, and the moves that are more than an animation. */
#include "tables.h"
#include "deadly.h"
#include "game/game_info.h"
#include "game/moves.h"
#include "platform/io.h"
#include "runtime/plyr_pdata.h"

enum { JAX = 33, SHANG_TSUNG = 40, NONE = 0xFFFFFFFF, TOWARDS = 0x80000001, AWAY, UP, DOWN, OWN_SCRIPT = 0x03000000 };

/* Their styles have the numbers from 0x100, so Deception's fighters never come here. */
int deadly_style(const PlyrPdata* pdata) {
    const GlobalMoveset* style = pdata ? pdata->fighter_definition : 0;
    return style && style->fighter_id >= 0x100 && style->fighter_id < 0x200;
}

/* The game's own lists: a state that must not be blocked, the longest pause and the kind of action, the action, the directions. The
   scripts' functions follow those that Deception has for the same fighter. */
static unsigned int jax_1[] = {0, OWN_SCRIPT | 30, 7, DOWN, TOWARDS, NONE}, jax_3[] = {0, OWN_SCRIPT | 30, 6, TOWARDS, TOWARDS, DOWN, NONE},
    shang_1[] = {0, OWN_SCRIPT | 25, 9, AWAY, TOWARDS, 0, OWN_SCRIPT | 25, 8, TOWARDS, AWAY, 0, OWN_SCRIPT | 25, 6, DOWN, AWAY, NONE},
    shang_3[] = {0x1220, OWN_SCRIPT | 25, 4, DOWN, AWAY, NONE};

void deadly_scan(int button) {
    if (!deadly_style(plyr_pdata)) return;
    unsigned int* list = 0;
    if (plyr_pdata->character_id == JAX) list = button == 1 ? jax_1 : button == 3 ? jax_3 : 0;
    if (plyr_pdata->character_id == SHANG_TSUNG) list = button == 1 ? shang_1 : button == 3 ? shang_3 : 0;
    if (list) scan_switch_sequences(list);
}
