/* Deadly Alliance's stages (src/stages.c). To the game's own code they are places like its own, numbered after them; 0x23 there is no place at all. */
#ifndef MKD_STAGES_H
#define MKD_STAGES_H
struct RwTexture;
enum { FIRST_STAGE = 0x24, STAGES = 15,
       KATAKOMBS = FIRST_STAGE + STAGES };       /* the one Deception's makers left unfinished on their own disc */
int stages_to_choose(void);                     /* 0 without that game's disc, and online: the other player may not have it */
const char* stage_file_name(int place);
const char* stage_name(int place);              /* 0: not one of them */
int katakombs_here(void);
void katakombs_begin(void* ice, void* cave), katakombs_ends(void), katakombs_level(int level);      /* src/katakombs.c */
struct RwTexture* stage_picture(int place);
#endif
