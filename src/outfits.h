#ifndef MKD_OUTFITS_H
#define MKD_OUTFITS_H
/* A fighter's outfits: Deception's two, Deadly Alliance's two, for Scorpion the Monster and for Liu Kang his ghost. */
#ifdef __cplusplus
extern "C" {
#endif
struct PlyrInfo; struct FighterRuntimeData; struct RpClump;
enum { LOOK_FIRST, LOOK_SECOND, LOOK_DEADLY_1, LOOK_DEADLY_2, LOOK_MONSTER, LOOK_GHOST, LOOKS };
enum { OUTFIT_NUMBERS = 0x7D00, DEADLY_OUTFITS = 42, BOSS_OUTFITS = DEADLY_OUTFITS + 2 };                        /* the sections of data/outfits.ssf are numbered from here */
enum { IN_METRES = 0x04000000 };       /* on a material: its step in depth is Deadly Alliance's */
int outfit_look(const struct PlyrInfo* p);
void outfit_put_on(struct PlyrInfo* p, int look);
int outfit_open(int fighter, int look);                 /* whether it is there and not locked */
const char* outfit_name(int fighter, int look);
int outfit_usual(int player, int fighter);              /* the look that this player last fought in as this one */
void outfit_used(int player, int fighter, int look);
struct FighterRuntimeData* outfit_data(struct FighterRuntimeData* data, const struct PlyrInfo* p);
struct PlyrInfo* outfit_on_tower(int place);            /* who stands there on the arcade tower or the chess board (fullmodel.h) */
int outfit_section(int slot);                           /* what goes in this slot over the fighter's own file: of data/outfits.ssf, from 2 * DEADLY_OUTFITS on of data/freak.ssf, two further on of data/liukang_ghost.ssf, then the bosses' of data/outfits.ssf, or -1 */
void outfit_wounds(struct RpClump* clump, struct RpClump* own, int lent);
int outfit_has_wounds(struct RpClump* clump);
int outfit_other_cloth(void);
int outfit_dark_raiden(int player);
int outfit_ghost(int player);                          /* his fireballs are other ones, see projectile.c */
int outfit_lightning_slot(int whose);
struct MkObj; int outfit_from_deadly(const struct MkObj* body);      /* whether this is a player in clothes from Deadly Alliance */
void outfit_dress(void);
void outfit_faces(struct PlyrPdata* p);
struct RwTexture; struct RwTexture* outfit_picture(int fighter, int look);       /* for the character select, as large as the disc's own */
void outfit_load_pictures(int slot);
void outfits_draw(void);
int outfits_under(float x, float y);                    /* a click here changes the outfit */
unsigned int outfits_switches(unsigned int pressed, int user);
int outfits_turn_under(float x, float y);               /* a click here turns the portrait: the fighter as in the other game */
extern int outfits_by_touch;                            /* touch.c has buttons for them, so the lines name none */
int outfits_choices(int user);                          /* pointer_on_portraits' bits from 2 on */
unsigned int outfits_one_button(int user);              /* the Apple TV's remote has one button for all of that: it goes through the outfits, then turns the portrait. 0: not here */
struct MkObj* outfit_lightning_on(const struct MkObj* skin);
int outfit_skull_jaw(const struct MkObj* skin, float* open);      /* the skull under Deadly Alliance's Scorpion's hood: how far its jaw is open, as an angle */
#ifdef __cplusplus
}
#endif
#endif
