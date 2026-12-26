/* A race of Motor Kombat that several computers drive together, one of them the host, and the room in which they meet (src/motornet.c). */
#ifndef MKD_MOTORNET_H
#define MKD_MOTORNET_H
#include "motor.h"
/* What a player does in one step, as it travels: the stick from -127 to 127, and the PAD_ buttons. */
typedef struct MotorPress { int8_t steer; uint8_t held; } MotorPress;
enum { PAD_GONE = 128 };        /* in a step's buttons: from here on the computer drives this kart. Only the host says so */
void motor_take(const MotorWorld* w, Race* r, const MotorPress p[MOTOR_KARTS]);     /* everybody's, for the next step */
uint32_t motor_sum(const Race* r);                              /* what a race has come to, but for the cameras */

/* ---- The room. Seat 0 is the host's. ---- */
enum { MEET_ROOM, MEET_PICK, MEET_RACE };
typedef struct MotorSeat { uint8_t there, driver, ready; char name[16]; } MotorSeat;
int motornet_host(const char* name);                /* 0: online_said() tells why not */
int motornet_answer(const uint8_t theirs[64], uint8_t answer[64], int who);      /* for net.h, once online.c has nothing against them */
int motornet_answered(const uint8_t answer[64]);    /* 0: nonsense */
int motornet_on(void), motornet_hosts(void), motornet_me(void), motornet_people(void);
int motornet_place(void);                           /* where this player is to be now: MEET_ROOM while a race goes on without them */
int motornet_busy(void);                            /* the others are in a race that this player came too late for */
const MotorSeat* motornet_seat(int seat);
void motornet_step(void);                           /* once per tick, whatever is on the screen */
void motornet_leave(void);
void motornet_quit(void);                           /* a guest has had enough of this race, and waits for the next */
void motornet_choose(int driver, int ready, int track);     /* on the select screen; the track counts from the host only */
int motornet_track(void);
/* the host's */
void motornet_to(int place);
void motornet_remove(int seat);

/* ---- The race ---- */
typedef struct MotorLineup { int people, me, track, level; uint32_t seed; uint8_t driver[MOTOR_KARTS], seat[MOTOR_KARTS]; } MotorLineup;       /* by karts, the players' first. seat 255: the computer's */
const MotorLineup* motornet_lineup(void);
enum { MOTORNET_COUNTS = 119, MOTORNET_GOES = MOTORNET_COUNTS + 3 * 54 };       /* the ticks in which the 3 comes up and in which they are off (the signs of motorhud.c) */
void motornet_loaded(const MotorWorld* w, const Race* start);       /* all is read, and the karts are on the grid */
void motornet_begin(void);                          /* the host has seen enough of the track; it begins once the others are there too */
int motornet_started(void);
int motornet_show(Race* to);                        /* how it stands, with what is to be heard since the last time. 0: it was ended */
int motornet_won(int kind);                          /* koins that the player here has surely taken in this race */
void motornet_finished(void);                       /* this player has seen the end */
extern MotorPress motor_hands(void);                /* motorgame.c: what the player here does now */
void motornet_report(void);
#endif
