/* The light of a DualSense or DualShock 4: in a fight the colour of the fighter its player has, in Konquest that of the realm, and in
   menus that of the main menu's sky. input.c hands it to the gamepads. Nothing here changes the game, so each computer online has its own. */
#include "game/game_info.h"
#include "game/konquest_pdata.h"
#include "game/settings.h"
#include "runtime/plyr_info.h"
#include "motormenu.h"
#include "online.h"
#include "outfits.h"
#include "scene.h"
#include <string.h>

typedef unsigned char Colour[3];
extern int get_game_state(void);

/* By the fighter's number: what they wear in their first outfit, or the magic they are known for. Strong colours, because a pale one is just white on a gamepad. */
static const Colour fighters[] = {
    [0] = {255, 140, 0},    /* Scorpion */      [1] = {220, 50, 10},    /* Baraka */        [2] = {45, 25, 110},    /* Noob */          [3] = {0, 100, 255},    /* Sub-Zero */
    [4] = {255, 0, 120},    /* Mileena */       [5] = {30, 220, 40},    /* Nightwolf */     [6] = {255, 0, 0},      /* Ermac */         [7] = {255, 220, 170},  /* Ashrah */
    [8] = {150, 0, 255},    /* Sindel */        [9] = {110, 20, 255},   /* Li Mei */        [10] = {255, 80, 0},    /* Bo' Rai Cho */   [11] = {255, 170, 30},  /* Hotaru */
    [12] = {70, 50, 255},   /* Kenshi's mind */ [13] = {110, 120, 150}, /* Smoke */         [14] = {200, 0, 60},    /* Havik */         [15] = {255, 200, 0},   /* Tanya */
    [16] = {255, 60, 0},    /* Liu Kang */      [17] = {110, 120, 150}, /* a ghost */       [18] = {255, 20, 30},   /* Kira */          [19] = {255, 100, 0},   /* Kabal */
    [20] = {255, 180, 60},  /* Kobra */         [21] = {0, 255, 70},    /* Jade */          [22] = {190, 30, 15},   /* Dairou */        [23] = {60, 130, 255},  /* Raiden */
    [24] = {255, 75, 0},    /* Darrius */       [25] = {240, 170, 70},  /* Shujinko */      [26] = {255, 100, 20},  /* young */         [27] = {45, 25, 110},   /* Noob and Smoke */
    [28] = {150, 0, 60},    /* the monster */   [29] = {255, 40, 0},    /* Onaga */         [30] = {255, 80, 20},   /* Goro */          [31] = {200, 0, 15},    /* Shao Kahn */
    [33] = {0, 120, 70},    /* Jax */           [34] = {60, 130, 255},  /* Raiden */        [35] = {0, 255, 60},    /* Quan Chi */      [36] = {0, 170, 170},   /* Kung Lao */
    [37] = {20, 60, 255},   /* Johnny Cage */   [38] = {255, 50, 130},  /* Sonya */         [39] = {170, 0, 10},    /* Nitara */        [40] = {255, 60, 0},    /* Shang Tsung */
    [41] = {40, 190, 255},  /* Frost */         [42] = {0, 50, 255},    /* Kitana */        [43] = {150, 150, 15},  /* Drahmin */       [45] = {255, 0, 0},     /* Kano's eye */
    [46] = {255, 190, 0},   /* Cyrax */         [47] = {80, 255, 0},    /* Reptile */       [48] = {200, 0, 0},     /* Mavado */        [49] = {255, 30, 0},    /* Hsu Hao */
    [50] = {255, 140, 0},   [51] = {0, 100, 255},   [52] = {60, 130, 255},   [53] = {70, 50, 255},   [54] = {110, 20, 255},   [55] = {255, 80, 0},    /* those of both games, as in the other one */
};
static const Colour menu = {0, 170, 110}, dark_raiden = {255, 0, 10};
static const unsigned char drivers[10] = {1, 10, 37, 46, 33, 42, 4, 23, 0, 3};      /* Motor Kombat's (src/motorgame.c) as fighters */

static const unsigned char* of_fighter(int n) {
    static const Colour none;
    return n >= 0 && n < (int)(sizeof fighters / sizeof *fighters) && memcmp(fighters[n], none, 3) ? fighters[n] : 0;
}
/* A fight, also one that Konquest or Chess leads to, as they stay what runs: its own state, a pause, or a finishing move */
static int fights(void) { int s = get_game_state(); return s == 3 || s == 6 || s == 7 || s == 0xF; }
static int choosing(void) { return get_game_state() == 4; }       /* the fighter that is pointed at */
static const unsigned char* of_player(int player) {
    const PlyrInfo* p = g_game_info.pads[player].player;
    if (p == 0) return 0;
    if (outfit_dark_raiden(p->plyr_num)) return dark_raiden;
    int now = p->pdata ? p->pdata->character_id : -1;       /* Noob and Smoke take turns */
    const unsigned char* c = now == 2 || now == 13 ? of_fighter(now) : 0;
    return c ? c : of_fighter(p->player_index);
}

/* For the gamepads of player 0 to 3 here. 0: as if there were no such thing */
int pad_light(int player, unsigned char colour[3]) {
    const unsigned char* c = 0;
    int place = flow_place();
    if (motor_running()) { int d = motor_running() == 2 ? motor_pick(player) : -1; if (d >= 0 && d < 10) c = of_fighter(drivers[d]); }
    else if (place == PLACE_KONQUEST && (game_settings.more & MORE_NO_REALM_LIGHT)) return 0;
    else if (place == PLACE_KONQUEST && !fights()) { if (konquest_pdata) { waypoint_colour(colour); return 1; } }
    else if (place == PLACE_KONQUEST || place == PLACE_FIGHT || fights() || choosing()) c = of_player(online_on() ? online_me() : player & 1);
    memcpy(colour, c ? c : menu, 3);
    return 1;
}
