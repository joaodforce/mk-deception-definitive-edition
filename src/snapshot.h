#ifndef MKD_SNAPSHOT_H
#define MKD_SNAPSHOT_H
#include <stddef.h>
/* Both only while no process of the game is running. */
enum { SNAPSHOT_MATCH, SNAPSHOT_CLEAN, SNAPSHOT_PRACTICE, SNAPSHOT_FINISH, SNAPSHOT_TRACK, SNAPSHOTS };     /* the start of this match, before any menu or arena, the start of a practice fight, where fatality training begins, and the page with Motor Kombat's tracks before any of them is read */
void snapshot_take(int which);
int snapshot_restore(int which);
void snapshot_drop(int which);
int snapshot_touched(const void* from, size_t size);     /* did the last restore change any of the game's memory here, or near it? */
#endif
