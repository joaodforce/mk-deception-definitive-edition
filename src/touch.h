#ifndef MKD_TOUCH_H
#define MKD_TOUCH_H
/* Playing on the screen of a phone or tablet: a stick, buttons and the pause sign in fights and Konquest, taps in the menus. */
#include <SDL3/SDL.h>
#include "scene.h"
typedef struct TouchSign { float x, y, w, h; float part[4]; float strength; } TouchSign;      /* in points; its place in the picture of all signs, 0 to 1; 0 to 1 */
#ifdef MKD_PHONE
float touch_upright(SDL_Window* w);                 /* the shape of the picture at the top of a phone held upright; 0: it lies down */
void portrait_begin(void);                          /* before there is a window */
int portrait_mode(void); void portrait_choose(int on);
int hud_lifted(void);                               /* nothing but the fight's own bars and names are on the picture */
float touch_window(SDL_Window* w, float* across, float* down);      /* its size in points, and how many dots of the screen one has; 0 if there is none */
void touch_event(const SDL_Event* e, SDL_Window* w);
void touch_back(void);                              /* Android has a button or a stroke of its own for that */
void touch_step(int gamepad);                       /* once a tick, before the next three. With a gamepad there are no buttons, but the menus can still be tapped */
unsigned int touch_buttons(void);                   /* player 1's, PAD_ bits */
void tilt_pretend(const char* list, int tick);
int tilt_there(void), tilt_down(float down[3]);      /* tilt_apple.m and tilt_android.c: where down is, as a length of 1; 0 when that is not known yet */
void tilt_wanted(int on);
int touch_sticks(float left[2], float right[2]);    /* 0: they are not used */
int touch_menu(Pointer* mouse, float at[2]);        /* what the fingers do in the menus, like a mouse; at is in the window, 0 to 1. 0: nothing */
void touch_pretend(const char* list, int tick);      /* for tests */
int touch_shown(void);                              /* the buttons are there */
int touch_signs(TouchSign* to, int most);
/* touchart.c: all signs in one picture, dots for each point; the caller frees it */
enum { SIGN_STICK, SIGN_KNOB, SIGN_1, SIGN_2, SIGN_3, SIGN_4, SIGN_BLOCK, SIGN_STYLE, SIGN_THROW, SIGN_PICK_UP, SIGN_PAUSE, SIGN_BACK, SIGN_RUN, SIGN_INTERACT, SIGN_PUNCH, SIGN_ITEMS, SIGN_SKIP, SIGN_TURN_LEFT, SIGN_TURN_RIGHT, SIGN_SUPER,
       SIGN_SELECT, SIGN_OUTFIT, SIGN_VERSION, SIGN_STEER, SIGN_FIRE, SIGN_SLIDE, SIGN_BRAKE, SIGN_BUMP_LEFT, SIGN_BUMP_RIGHT, SIGN_LOOK, SIGN_GAS, SIGN_DPAD, SIGNS };
#define DPAD_ARM 50.0f       /* how wide its arms are */
unsigned char* touch_picture(float dots, int* w, int* h);
void touch_part(int sign, int pressed, float part[4]);
#else
static inline int touch_shown(void) { return 0; }
static inline float touch_upright(SDL_Window* w) { return 0; }
static inline void portrait_begin(void) {}
static inline int portrait_mode(void) { return 0; }
static inline void portrait_choose(int on) {}
static inline int hud_lifted(void) { return 1; }
#endif
#endif
