/* stagepick.c: both players pick the stage of an online fight, and whether it has death traps */
#ifndef STAGEPICK_H
#define STAGEPICK_H
#include "scene.h"
enum { SECRET_PRINT = 16, SECRET = 11, SECRET_WORD = 0x800 /* among the places of online_pointed: 11 bits of a secret or its fingerprint */ };
void stage_pick_fresh(void);            /* a new connection: nobody has lost yet */
void stage_pick_over(int winner);       /* 1 or 2 has won a match */
int stage_pick(void), stage_pick_up(void);
void stage_pick_step(unsigned int held[2]), stage_pick_draw(void);
int stage_pick_point(const Pointer* p);
/* online.c */
void online_secret(void), online_secret_open(void);     /* sends the fingerprint of a new one, and then the secret itself */
int online_secret_fits(int player, const unsigned char print[SECRET_PRINT], const unsigned char secret[SECRET]);
unsigned int online_secret_sum(const unsigned char one[SECRET], const unsigned char two[SECRET]);
#endif
