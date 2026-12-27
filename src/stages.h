/* Deadly Alliance's stages (src/stages.c). To the game's own code they are places like its own, numbered after them; 0x23 there is no place at all. */
#ifndef MKD_STAGES_H
#define MKD_STAGES_H
struct RwTexture;
enum { FIRST_STAGE = 0x24, STAGES = 15, TRAINING_ROOM = 0x40 /* only for src/lessons.c, never to choose */ };
int stages_to_choose(void);                     /* 0 without that game's disc, and online: the other player may not have it */
const char* stage_file_name(int place);
const char* stage_name(int place);              /* 0: not one of them */
struct RwTexture* stage_picture(int place);
unsigned int stage_tune(int id);                /* one of the room's nine */
#endif
