/* The sound player: what the game's sound.c asks of Midway's sound library, played from the PS2 disc's own banks. */
#ifndef MKD_MSL_H
#define MKD_MSL_H
enum { SOUND_RATE = 48000 };                        /* the PS2's */
void sound_mix(float* stereo, int frames);          /* the next frames; time passes only here */
void sound_forget(void);                            /* a rematch: everything that plays stops */
void sound_remember(int which);                     /* for going back to now: what plays */
void sound_recall(int which);                       /* what began since then stops; music and other sounds without an end go on, or start again if they stopped */
int sound_playing(void);
void* sound_bank_made(const char* name, short** samples, const int* counts, const int* rates, int count);      /* a bank of sounds that were worked out and not read; the samples are copied */
/* for online play: what the game learns about its sounds goes by ticks */
void sound_by_ticks(int on);
void sound_ticked(void);                            /* after each tick */
void sound_back(void);                              /* after rewind_back() */
void sound_settled(void);                           /* once the ticks since were played again */
/* a video's own sound: pairs of samples handed over ahead of time */
void sound_film_start(float volume);
void sound_film(const short* pairs, int count);
int sound_film_waiting(void);                       /* pairs not yet played */
int sound_film_heard(void);                         /* pairs played */
#endif
