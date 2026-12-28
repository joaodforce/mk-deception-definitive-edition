#ifndef MKD_INPUT_H
#define MKD_INPUT_H
/* input.c: the keyboard, the gamepads, the Apple TV's remote and touch, and which player each belongs to. */
#include "buttons.h"

/* What a player can do in play. Each has a button of the original controller (scene.h); the names say what that is in a fight. */
enum { DO_ATTACK_1, DO_ATTACK_2, DO_ATTACK_3, DO_ATTACK_4, DO_BLOCK, DO_STYLE, DO_THROW, DO_ITEM, PAD_DOES, DO_UP = PAD_DOES, DO_DOWN, DO_LEFT, DO_RIGHT,
       DO_LOOK_UP, DO_LOOK_DOWN, DO_LOOK_LEFT, DO_LOOK_RIGHT, KEY_DOES };
/* Two sets of buttons on the controls page: of the gamepad used there last (its own, if it says which one it is), and of the keyboard. */
enum { SET_PAD, SET_KEYS, SETS };
enum { HEARD_NOTHING = -1, HEARD_CANCEL = -2 };

void input_page(int player);                        /* the page is opened by him */
int input_own(void);                                /* its gamepad is told from all others, so what is chosen is for it alone */
int input_bound(int set, int what);                 /* a CONTROL_ or a scancode */
void input_bind(int set, int what, int control);    /* what had this button before gets the other one */
void input_reset(int set);
int input_usual(int set);                           /* nothing was changed */
int input_gone(void);                               /* somebody's gamepad went away, and no other has taken its place */
int input_seats(void);                              /* how many could play here at once, with the keyboard */
int input_vibration(void);
void input_set_vibration(int on);

void input_leave(int player);                       /* he goes, and his device belongs to nobody */
int input_second(void);                             /* some device is the second player's */
enum { JOIN_PAD = 1, JOIN_KEYS = 2 };
int input_joins(void);                              /* the devices that belong to nobody: a gamepad joins with Start, the keyboard with Enter */
int input_mouse_may(int player);                    /* the mouse goes with the keyboard: it only does what its player may */
int input_remote_may(int player);
int input_has_light(void);                          /* the page's gamepad has one of any colour */
int input_has_haptics(void);                        /* it is a DualSense, and can be told more than to rumble */
int input_haptics(void);
void input_set_haptics(int on);
int input_light(void);
void input_set_light(int on);

int input_look(int player);                         /* LOOK_ of what this player used last */
const char* input_pad_name(void);                   /* 0: there is none */
const char* input_key_name(int scancode);           /* as button_picture() wants it */
const unsigned char* input_picture(int set, int control);
const unsigned char* input_sign(int player, unsigned int bit, int playing);     /* what this player presses for one of the PAD_ buttons, in play or in a menu; 0: keep the game's own picture */

void input_listen(int set);                         /* the next button of that set is only told here */
int input_heard(void);
void input_used(int look);                          /* by touch and the remote */
void input_rumble(int player, int strength, int ticks);
#endif
