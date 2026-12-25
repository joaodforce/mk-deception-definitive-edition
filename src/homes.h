/* homes.c: what we add to the houses of Konquest */
#ifndef HOMES_H
#define HOMES_H
struct SceneLights;
typedef struct HomeRoom { const char* room; int building, door, count; float at[16][2]; } HomeRoom;       /* at: where the game has put something */
int homes_on(void);
void homes_load(void);          /* with the realm */
void homes_enter(const HomeRoom* room), homes_leave(void);
void homes_light(struct SceneLights* lights);
/* trader.c: the koin trader, who lives in one of them */
struct KonquestNpcData;
int trader_on(void), trader_lives(int building), trader_place(int region, float* x, float* z);
void trader_load(void), trader_tick(void), trader_leave(void);
int trader_press(void), trader_up(void);
void trader_step(unsigned int held[2]), trader_draw(void), trader_light(struct SceneLights* lights);
#endif
