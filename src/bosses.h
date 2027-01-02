/* The rules for bosses who can be played: Deception's Onaga and Deadly Alliance's Moloch. */
#ifndef MKD_BOSSES_H
#define MKD_BOSSES_H
enum { ONAGA_PLAYED = 29, MOLOCH_PLAYED = 56 };        /* their numbers in global_player_data */
int boss_played(int fighter);           /* whether the rules below are for this one */
int never_finished(int fighter);        /* nobody does a finishing move to him */
int boss_finishes(int fighter);         /* he has a finishing move of his own: src/onaga_fatal.h */
int only_fights(int fighter);           /* he is not there to be chosen in Chess Kombat, online or in fatality training, not even by chance */
int not_chosen_now(int fighter);        /* only_fights, and one of these is what is played now */
int not_by_chance(int fighter);         /* the game itself never picks him for a fight, only a player does, also with the random place */
enum { ONAGA_NAME = 0x40000 };          /* in place of a sound's number on the character select */
void onaga_name_said(void);
struct PlyrPdata;
int boss_stays_up(struct PlyrPdata* who, int script);         /* whether what an arena is about to do to him does not happen */
struct RwTexture; struct RwTexture* boss_bar_face(int fighter, struct RwTexture* own);       /* under the life bar: the disc has none of Moloch. src/deadlypage.c */
#endif
