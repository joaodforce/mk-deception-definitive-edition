/* Deadly Alliance's Krypt: src/deadly_krypt.c is the room, and Deception's Kontent (game/src/game/krypt.c) shows what was bought. */
#ifndef MKD_DEADLY_KRYPT_H
#define MKD_DEADLY_KRYPT_H
enum { DEADLY_KOFFINS = 26 * 26, DEADLY_PICTURES = 557, DEADLY_KOFFIN_BYTES = (DEADLY_KOFFINS + 7) / 8 };
struct CoffinEntry;
struct PlayerProfile;
int deadly_krypt_there(void);                           /* 0: that game's disc is missing, or its files are from an older setup */
const struct CoffinEntry* deadly_koffin(int which);     /* as on the disc; the kinds in kontent_type are that game's */
int deadly_koffin_kind(int which);                      /* the page of Deception's Kontent that it goes on, or -1: nothing to look at there */
int deadly_koffin_open(const struct PlayerProfile* of, int which);
const char* deadly_koffin_film(int which);              /* its file, or 0 */
unsigned int deadly_koffin_picture(int slot, int which);        /* puts the large one there: the id of its left half; the right one is 1 more */
void deadly_koffin_thumbs(int slot);                    /* adds the small ones there */
unsigned int deadly_koffin_thumb(int which);
float p_deadly_krypt(void);
#endif
