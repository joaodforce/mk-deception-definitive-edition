/* Deadly Alliance's arcade ladder: src/deadly_ladder.c. The game's own code for the tower (game/src/game/ladder.c) counts the fights for both. */
#ifndef MKD_LADDERS_H
#define MKD_LADDERS_H
enum { DEADLY_FIGHTS = 11, DEADLY_LISTS = 10, TOWER_FIGHTS = 8 };
enum { LADDER_BEGINS, LADDER_CHAMPION };        /* sounds, as in tools/deadly_ladder.py */
enum { PS2_HIGHER = 27 };                        /* the PS2 has the small letters on the globe's screen so much higher than the GameCube */
struct LadderEntry;
int deadly_ladder_there(void);                  /* 0: a disc is missing, or its files are from an older setup */
int deadly_ladder(void);                        /* it is the one that is played */
void deadly_ladder_begin(void), deadly_ladder_leave(void);
struct LadderEntry* deadly_ladder_list(int which);
int deadly_ladder_koins(int position);
float deadly_ladder_screen(int position, int opponent);
void ladder_sound(int which);

/* Its loading pictures: src/deadly_loading.c. As the table in game/src/game/game.c: a section and its one or two pictures; 0: not this ladder, or not there. */
struct LoadingScreenEntry; struct MkFileEntry;
struct LoadingScreenEntry* deadly_loading_table(void);
const struct MkFileEntry* deadly_loading_files(void);

#endif
