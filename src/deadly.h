/* Fighters from Deadly Alliance. */
#ifndef MKD_DEADLY_H
#define MKD_DEADLY_H
struct PlyrPdata;
int deadly_style(const struct PlyrPdata* pdata);
int deadly_disarmed(const struct PlyrPdata* pdata);        /* the weapon is in the opponent */
void deadly_scan(int button);
void deadly_call(int number);
enum { OWN_REACTIONS = 315 };
struct ReactionXferAddress;
const struct ReactionXferAddress* deadly_reactions(const struct ReactionXferAddress* own);
int deadly_voice(const struct PlyrPdata* who, int asked, unsigned int* handle);       /* 0: he is not one of them */
int deadly_here(void);                                  /* whether tools/deadly_fighters.py has made them */
extern const signed char deadly_fighters[2];
void deadly_says(int which);                            /* 0 and 1: the announcer has their names; 2: a hit is caught */
int deadly_wins(const struct PlyrPdata* who);            /* the announcer says who won; 0: he is not one of them */
float deadly_victory(void);                             /* the winner's pose */
void deadly_caught(void);                               /* the running fighter has caught a hit */
/* on the character select */
enum { DEADLY_NAME = 0x20000 };                         /* in place of a sound's number there: deadly_says */
enum { DEADLY_TO_COME = 13 };        /* fighters who are on the board of the character select but not in the game */
struct RwTexture; struct RwTexture* deadly_to_come(int slot, int which);
struct RwTexture* deadly_picture(int slot, const char* name);     /* one of theirs as the select screen shows it; 0: not theirs */
/* the fatalities of the fighters who are in both games: src/deadly_fatal.c */
enum { THIRD_FATALITY = 4, FATALITY_SLOT = 0x7E00 };    /* what g_game_info.field_200 is during one; where src/sections.c has its files */
struct AnimScript; struct MkProc; struct AnimPdata; struct PlyrInfo;
int fatality_load(int which, struct AnimScript** clips, int most, const unsigned int** camera);
int deadly_fatality_inputs(int fighter, int* directions, float* to);        /* -1: none; else the button, and the furthest it works from */
int deadly_fatality_load(void);
void deadly_fatality(struct MkProc* his_proc, struct MkProc* his_anim_proc, struct AnimPdata* his_anim, struct PlyrInfo* him, void (*between)(void));
float start_3rd_fatality(void), do_my_3rd_fatality(void);
void run_camera_words(const unsigned int* words, int count);
#endif
