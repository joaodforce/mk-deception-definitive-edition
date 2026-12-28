/* homes.c: what we add to the houses of Konquest */
#ifndef HOMES_H
#define HOMES_H
struct SceneLights;
struct Vec;
typedef struct HomeRoom { const char* room; int building, door, count; float at[16][2]; } HomeRoom;       /* at: where the game has put something */
int homes_on(void);
void homes_load(void);          /* with the realm */
void homes_enter(const HomeRoom* room), homes_leave(void);
void homes_light(struct SceneLights* lights);
void homes_board(int n, const struct Vec* at, float way, float wide);      /* a sign's board on a wall; n -1: none */
/* trader.c: the koin trader, who lives in one of them */
struct KonquestNpcData;
int trader_on(void), trader_lives(int building), trader_place(int region, float* x, float* z);
void trader_load(void), trader_tick(void), trader_leave(void);
void homes_outside(unsigned char colour[4]);       /* how bright the view through the door is at this hour */
void dojo_outside(unsigned char colour[4]);       /* the same for the windows of the hall where the dojo's fight is */
float dojo_hour(void);
/* challenge.c: a dojo and Test Your Might behind doors */
int challenges_on(void), challenge_sign(int region, int n, float* x, float* z, int* colour) /* 0: there are no more; colour -1: not here */;
float challenge_way(int n);       /* where its sign looks */
const float* challenge_wall(int n);     /* and hangs */
const char* challenge_name(int n);
void challenge_load(void), challenge_tick(void), challenge_step(unsigned int held[2]), challenge_draw(void);
int dojo_fight(void);       /* 1: the fight that is on belongs to the dojo and must leave no mark on the story */
int challenge_press(void), challenge_up(void), dojo_level(int usual), dojo_koins(int usual);
const char* dojo_words(int id, const char* usual);
int trader_press(void), trader_up(void);
void trader_step(unsigned int held[2]), trader_draw(void), trader_light(struct SceneLights* lights);
#endif
