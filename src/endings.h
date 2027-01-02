/* Endings that Deception's own list (ending_data_table in game/src/game/ending.c) does not have: src/endings.c. An ending belongs to the fighter, whichever ladder led to it. */
#ifndef MKD_ENDINGS_H
#define MKD_ENDINGS_H
#include "runtime/mk_fileinfo.h"
enum { ENDING_SLEEP = 1, ENDING_IMAGE, ENDING_TEXT };           /* tools/deadly_ladder.py */
typedef struct EndingStep { unsigned int what, a, ticks; } EndingStep;      /* a: ticks; 1 the first picture, 2 the second, 3 none; where the text begins */
typedef struct NativeEnding {
    int fighter;
    const MkFileEntry* file; MkFileInfo* art;                   /* the pictures: two halves of the first, two of the second */
    const char *picture[4], *thumbnail, *bank;                  /* a sound bank whose first sound is the speech; Onaga has none */
    int left, up, second_up;                                    /* where the pictures stand on a screen of 640, from the bottom */
    const EndingStep* steps; int count; const char* texts;
} NativeEnding;
const NativeEnding* native_ending(int fighter);                 /* 0: he has none here */
unsigned int native_ending_begins(const NativeEnding* e);       /* the speech, and the process with the steps */
void native_ending_thumbs(int slot);                            /* the small pictures for Kontent, beside those of the game */
int deadly_champion_picture(int fighter, const char** left, const char** right);       /* after Deadly Alliance's ladder; 0: the tower's */
#endif
