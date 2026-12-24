/* marks.c: what Konquest's map shows besides the way: who asked for the marked quest, and the treasure that is found */
#ifndef MARKS_H
#define MARKS_H
struct Waypoint;
/* who asked */
typedef struct Giver { int quest; const char *who, *name; float x, z; } Giver;
const Giver* giver_of(int quest);
int quest_marked(void);         /* its number, or 0 */
void quest_mark(int number);
float quest_width(const char* text);     /* in the letters of the list and of the map */
int quest_region(int number);           /* where on the maps it is: quests.c */
/* treasure, by the number of the map */
int treasure_on(void);
void treasure_count(int region, int* found, int* all);
int treasure_hint(int region, int n, char* text, int room);        /* the n-th of what is not found and is not always there; 0: no more */
/* the map */
void marks_map(int region, int left), marks_map_step(void), marks_map_close(void);
/* the gate between Shujinko's village and the rest of Earthrealm, as places to travel to */
enum { GATE = 100, GATES = 2 };
int gate_on(void), gate_been(int region), gate_before_him(void);       /* the one that leads on from where he stands, or -1 */
const struct Waypoint* gate_place(int i);
const char* gate_words(int i);
void gate_load(void), gate_tick(void);
#endif
