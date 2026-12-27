#ifndef BONEMAN_H
#define BONEMAN_H
struct MkObj;
enum { ONLY_HEAD, ALL_BUT_HEAD, ALL_OF_HIM };
void head_only(struct MkObj* o, int what);
struct MkObj* boneman_loads(int slot);          /* from Deadly Alliance's Sub-Zero's part of data/fatalities.ssf */
struct MkObj* hood_loads(struct MkObj* body, int slot);
void hood_off(int hand), hood_thrown(Vec way), hood_on_again(struct MkObj* body);
int hood_goes_on(void);
void barrel_taken(struct MkObj* body, int slot, struct MkObj* jug), barrel_on_again(struct MkObj* body);
int barrel_goes_on(void);
void boneman_falls(Vec push);
float boneman_goes_on(Vec* skull);
#endif
