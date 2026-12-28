/* Fighters from Deadly Alliance. */
#ifndef MKD_DEADLY_H
#define MKD_DEADLY_H
struct PlyrPdata;
int deadly_style(const struct PlyrPdata* pdata);
int deadly_one_armed(const struct PlyrPdata* pdata);       /* Drahmin: his club is on one arm, so he never stands the other way round */
struct AnimScript; int deadly_same_hand(struct AnimScript* animation, int how);       /* how an attack begins; 8: as its mirror image */
int deadly_disarmed(const struct PlyrPdata* pdata);        /* the weapon is in the opponent */
void deadly_scan(int button);
int deadly_own_button(int way);      /* what the special button does in every style of his, or 0 */
void deadly_call(int number);
int deadly_instead(int number);                         /* those that Deception has too, for who is in both games */
enum { OWN_REACTIONS = 315 };
struct ReactionXferAddress;
int deadly_holds(int reaction);
void deadly_tumble(void);                                /* who falls on his front after a third blow stays as high as the fall itself says */
int deadly_hit(int reaction);                            /* what this blow of his does to the other */
const struct ReactionXferAddress* deadly_reactions(const struct ReactionXferAddress* own);
int their_shout(int group);       /* a group of Deadly Alliance's shouts, as Deception numbers it */
int deadly_voice(const struct PlyrPdata* who, int asked, unsigned int* handle);       /* 0: he is not one of them */
int deadly_here(void);                                  /* whether tools/deadly_fighters.py has made them */
enum { DECEPTIONS = 27, DEADLY_FIGHTERS = 15 };          /* places on the character select: those of its own table, then theirs */
/* Who is in both games is there twice, as in Mortal Kombat Trilogy: Deception's own, and as he is in Deadly Alliance, a fighter of his own with these numbers. SELECT turns the portrait. */
enum { DA_SCORPION = 50, DA_SUBZERO, DA_RAIDEN, DA_KENSHI, DA_LIMEI, DA_BORAICHO, DEADLY_BOTH = 6 };
int deadly_usual(int fighter);                          /* Deception's number for one of those; for anybody else the same */
int deadly_ready(int which);                            /* the number of the nth of them as a fighter; -1: not in the game yet */
void deadly_place(int place, int* column, int* row);    /* where a place is on the board */
int native_step(int place, int way);                     /* pselect.c: the same, also without them */
int deadly_step(int place, int way);                    /* the place beside it: 0 left, 1 right, 2 up, 3 down */
void deadly_says(int which);                            /* the announcer, by the number of a sound in Deadly Alliance */
int deadly_wins(const struct PlyrPdata* who, int at_once);    /* the announcer says who won; 0: he is not one of them */
float deadly_named_after(int fighter);                 /* ticks from the start of his own fatality until the winner is named */
float deadly_shown_on(int fighter);                    /* and how much longer than others he is then shown, until it gets dark */
int deadly_lender(int fighter, int* lender, int* which, float* later);      /* whose his second fatality is; 0: nobody's */
float deadly_victory(void);                             /* the winner's pose */
void deadly_caught(void);                               /* the running fighter has caught a hit */
/* on the character select */
enum { DEADLY_NAME = 0x20000 };                         /* in place of a sound's number there: deadly_says */
struct RwTexture; struct RwTexture* deadly_to_come(int slot, int which);
struct RwTexture* deadly_picture(int slot, const char* name);     /* one of theirs as the select screen shows it; 0: not theirs */
enum { SLID_FACE = 0, SLID_LARGE = SLID_FACE + DEADLY_BOTH, SLID_CHESS = SLID_LARGE + 2 };        /* where a picture is that slides in when a portrait turns */
struct RwTexture* deadly_slid(int which, struct RwTexture* t);
void deadly_slide(int which, int back), deadly_slides_forget(void);
int deadly_slides_step(void);
struct RwTexture *deadly_standing(int slot, const char* name), *deadly_portrait(int fighter);        /* the same for Chess Kombat; the second may change the current file */
/* the fatalities of the fighters who are in both games: src/deadly_fatal.c */
enum { THIRD_FATALITY = 4, DEADLY_2ND = 5, FATALITY_SLOT = 0x7E00, LENT_ART };    /* what g_game_info.field_200 is during one; where src/sections.c has its files */
struct AnimScript; struct MkProc; struct AnimPdata; struct PlyrInfo;
int fatality_load(int which, struct AnimScript** clips, int most, const unsigned int** camera);
int deadly_fatality_inputs(int fighter, int* directions, float* to);        /* -1: none; else the button, and the furthest it works from */
int deadly_fatality_load(void);
struct AnimScript* deadly_fatality_clip(int fighter);
void deadly_fatality(struct MkProc* his_proc, struct MkProc* his_anim_proc, struct AnimPdata* his_anim, struct PlyrInfo* him, void (*between)(void));
float start_3rd_fatality(void), do_my_3rd_fatality(void);
/* Quan Chi's second is the one he had in Mortal Kombat 4, made of what this disc has: Havik tears off a leg, and Shao Kahn's hammer comes down */
int leg_beat_load(struct AnimScript** clip);
void older_fatality(struct MkProc* his_proc, struct MkProc* his_anim_proc, struct AnimPdata* his_anim, struct PlyrInfo* him, struct AnimScript* overhead);     /* one from Mortal Kombat 4 */
void ice_grenade_loads(void);
void ice_grenade(struct MkProc* his_proc, struct MkProc* his_anim_proc, struct AnimPdata* his_anim, struct PlyrInfo* him);      /* the second half of Frost's second one */
void from_inside(struct MkProc* his_proc, struct MkProc* his_anim_proc, struct AnimPdata* his_anim, struct PlyrInfo* him);      /* and of Shang Tsung's */
int older_there(void);          /* the player's disc of that game was read; Quan Chi's does not need it */
/* the other fighters of Deadly Alliance have one that a fighter of Deception lends them: src/lent_fatal.c */
enum { DEADLY_MORE = 3 };       /* how many a fighter can have besides those of the games */
int deadly_more_inputs(int fighter, int which, int* directions, float* to);             /* as deadly_fatality_inputs; Quan Chi's too */
enum { LENT_SCRIPT = 46, LENT_EFFECTS };          /* scripts' slots, after those of the full models in src/fullmodel.h */
struct ScriptSlot* fatality_scripts_of(struct PlyrPdata* player);
struct ScriptSlot* lent_fatality(int fighter, const char** animations, unsigned int* his, unsigned int* victims);      /* 0: nobody lends him any */
void lent_fatality_starts(void);
void cyrax_leaves_bomb(void);
struct AnimScript* clip_load(const void* files, const char* section, int which);        /* one of a section's, in FATALITY_SLOT */
struct AnimScript* clip_from(int slot, const void* files, const char* section, int which);       /* the same in another slot */
struct AnimScript* clip_of(int slot, int which);
struct AnimScript* clip_beside(int which);        /* another of that section */
extern int deadly_which;
float start_deadly_2nd(void), start_deadly_3rd(void), start_deadly_4th(void), do_my_deadly_2nd(void), do_my_deadly_3rd(void), do_my_deadly_4th(void);
void run_camera_words(const unsigned int* words, int count);
#endif
