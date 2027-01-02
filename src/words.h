#ifndef MKD_WORDS_H
#define MKD_WORDS_H
/* The game in other languages. The numbers are the disc's own, as get_string() and the script banks count them. */
enum { ENGLISH, SPANISH, GERMAN, FRENCH, ITALIAN, PORTUGUESE = 6, LANGUAGES };
#ifdef __cplusplus
extern "C" {
#endif
int words_there(int language);                                /* whether data/words.bin has it */
const char* words_in(int language, const char* english);      /* the same pointer if there is no translation. What it gives stays where it is */
int words_known(const char* text);                            /* this came from words_in */
int game_language(void);                                      /* the player's choice, ENGLISH if its texts are missing; src/words_game.c */
#define SAY(english) words_in(game_language(), english)      /* for texts that get names put in; those drawn as they are need no help */
#ifdef __cplusplus
}
#endif
#endif
