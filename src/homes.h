/* homes.c: what we add to the houses of Konquest */
#ifndef HOMES_H
#define HOMES_H
struct SceneLights;
typedef struct HomeRoom { const char* room; int building, door, count; float at[16][2]; } HomeRoom;       /* at: where the game has put something */
int homes_on(void);
void homes_load(void);          /* with the realm */
void homes_enter(const HomeRoom* room), homes_leave(void);
void homes_light(struct SceneLights* lights);
#endif
