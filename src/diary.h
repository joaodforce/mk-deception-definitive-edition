#ifndef MKD_DIARY_H
#define MKD_DIARY_H
#include <stdint.h>
/* What an online match was played with. If the two games come to differ, each writes its own down next to the saves (profiles.mkd.mismatch.txt):
   first all that is needed to play the match once more, then where everything was in the last ticks. The two files side by side show the first
   difference. Nobody's name or address is in them. */
typedef struct Diary { int version, mode, me, older; unsigned int seed; uint8_t rules[8], keys[2][16]; } Diary;
void diary_start(const Diary* d);
void diary_tick(int tick, const unsigned int buttons[2], unsigned int sum);       /* after each; one that is played again takes the place of the first */
void diary_differs(int now, int known, int found, unsigned int mine, unsigned int theirs, int backs);
/* For tests: MKD_REPLAY=file plays such a match again, alone. MKD_REPLAY_BACK=n goes back n ticks, over wrong buttons, whenever it can. */
int diary_read(const char* file, Diary* d);
int diary_buttons(int tick, unsigned int buttons[2]);      /* 0: the end */
void diary_say(int tick, unsigned int sum);     /* prints how it stands after this tick */
#endif
