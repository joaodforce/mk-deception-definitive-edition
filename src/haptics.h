#ifndef MKD_HAPTICS_H
#define MKD_HAPTICS_H
/* What a DualSense lets its player feel. felt.c sees what happens in the game, input.c knows whose gamepad it is, haptics.c has the
   patterns and plays them, on Apple's systems through haptics_apple.m. */

/* FELT_RUMBLE: what the original asks for where none of the others says more */
enum { FELT_RUMBLE, FELT_BLOCKED /* his attack was */, FELT_LANDED, FELT_BLOCK, FELT_HIT, FELT_GROUND, FELT_THROWN, FELT_FINISH, FELT_PORTAL, FELT_ARRIVE, FELT_KINDS };
enum { FELT_LIGHT, FELT_MEDIUM, FELT_HEAVY };
typedef struct Felt { int kind, level, sharp /* a blade */, ticks /* how long, for FELT_RUMBLE and FELT_PORTAL */; } Felt;

void input_felt(int player, const Felt* what);      /* input.c: in this tick; the strongest one is played */
void input_portal_goes_on(void);                    /* every tick, or what builds up is stopped */
void input_felt_stop(void);                         /* a pause */

/* A pattern: a tap at once, and a body that swells or dies away between a few points. */
enum { FELT_POINTS = 6 };
typedef struct HapticPattern { float tap, tap_sharp, body_sharp; int points; struct { float at /* seconds */, level; } point[FELT_POINTS]; } HapticPattern;
void haptics_pattern(const Felt* what, HapticPattern* p);
float haptics_level(const HapticPattern* p, float at);

struct SDL_Gamepad;
typedef struct Haptics Haptics;
Haptics* haptics_open(struct SDL_Gamepad* pad);     /* 0: not a DualSense */
void haptics_close(Haptics* h);
int haptics_ready(Haptics* h);                      /* otherwise the ordinary rumble has to do */
void haptics_play(Haptics* h, const Felt* what);
void haptics_stop(Haptics* h, int only_portal);
void haptics_step(Haptics* h);                      /* every tick */

/* haptics_apple.m. held: buttons as bits, in the order of SDL's first four, then the directions and the shoulders */
void* apple_haptics_find(unsigned int held, int alone);     /* 0: not found yet */
void apple_haptics_close(void* a);
int apple_haptics_works(void* a);
void apple_haptics_play(void* a, unsigned int name, const HapticPattern* p, int portal);
void apple_haptics_stop(void* a, int only_portal);
#endif
