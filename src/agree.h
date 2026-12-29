#ifndef MKD_AGREE_H
#define MKD_AGREE_H
void agree(unsigned int out[3]);        /* the fighters, the dice, the camera */
/* The same in numbers one can read, for src/diary.c */
typedef struct Told {
    int tick, mode, floor, dice; unsigned int hands;     /* dice: how far into the table; hands: the whole table as one number */
    struct { int index, wins, state, life, at[3], turn, frame, step; } who[2];       /* from life on the bits of a float */
    int eye[3];
} Told;
void agree_tell(Told* t);
#endif
