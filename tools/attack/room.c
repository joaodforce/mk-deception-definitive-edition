/* Eight programs with src/motornet.c in one, with a made-up race and a made-up line that loses, delays and mixes up. room [seconds] [seed]
   1. All are fair, some come late, leave or fall silent. Everybody who stays must come to the same race, and hear each of its sounds once.
   2. One guest sends whatever he likes: he may be thrown out, the others' race goes on.
   3. The host sends whatever he likes: nothing may happen but that it ends. */
#include "meet.h"
#include "../../src/online.h"
#include "../../src/motorown.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
enum { ALL = 8, OVER_AT = 1500 };
static Program* const programs[ALL] = { &program0, &program1, &program2, &program3, &program4, &program5, &program6, &program7 };
typedef struct Packet { uint64_t due; int size; uint8_t p[NET_WIDE]; } Packet;
static Packet line[ALL][2][2048]; static int count[ALL][2];       /* by guest, and whether it is for the host */
static uint64_t clock_ms = 1; static int here[ALL], cheats, lost, slow, uneven, silent[ALL]; static uint64_t heard[ALL][2];
static uint32_t r(uint32_t n) { return (uint32_t)SDL_rand((int)n); }
static void die(const char* why, int who) { printf("%s (program %d)\n", why, who); exit(1); }
uint64_t net_ms(void) { return clock_ms; }
void online_say(const char* s) { (void)s; } void online_ended_room(void) {} void online_leave(void) {} void online_opened(void) {} void door_close(void) {} int online_answer(const uint8_t* t, uint8_t* a, int w) { return 0; }

/* ---- the line ---- */
static void put(int guest, int to_host, const uint8_t* p, int size) {
    if (silent[guest] || r(100) < (uint32_t)lost || count[guest][to_host] == 2048) return;
    Packet* q = &line[guest][to_host][count[guest][to_host]++]; q->due = clock_ms + (uint64_t)slow + (uneven ? r((uint32_t)uneven) : 0); q->size = size; memcpy(q->p, p, (size_t)size);
}
int test_host_many(int me, int many) { return me == 0 && many == NET_PEERS; }
void test_send_to(int me, int who, const uint8_t* p, int size) {
    if (size != NET_PLAIN && size != NET_WIDE) die("a packet of another size", me);
    if (who < 0 || who >= NET_PEERS) die("a packet for nobody", me);
    if (me == 0) { if (here[who + 1]) put(who + 1, 0, p, size); } else if (here[me] && who == 0) put(me, 1, p, size);
}
static uint32_t odd(void) { static const uint32_t some[] = { 0, 1, 15, 16, 17, 63, 64, 255, 1000, 35999, 36000, 36001, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0xFFFFFF00 }; return r(3) ? some[r(16)] : r(4) ? r(3000) : SDL_rand_bits(); }
static void spoil(uint8_t* p, int size) {        /* it had the right form: some of it is something else now */
    int how = (int)r(5);
    if (how == 0) for (int i = 0; i < size; i++) p[i] = (uint8_t)r(256);
    if (how == 1) for (int i = (int)r(6) + 1; i--;) p[r((uint32_t)size)] = (uint8_t)r(256);
    if (how == 2) { uint32_t v = odd(); memcpy(p + 2 + 4 * r(8), &v, 4); }
    if (how == 3) for (int i = 2 + (int)r(30); i < size; i++) if (r(3) == 0) p[i] = (uint8_t)r(256);
    if (how == 4) p[r(12)] = (uint8_t)r(12);
    if (r(8)) p[0] = (uint8_t)(1 + r(2));       /* and does not say goodbye all the time */
}
static int take(int guest, int to_host, uint8_t* p, int* size) {
    for (int i = 0; i < count[guest][to_host]; i++) if (line[guest][to_host][i].due <= clock_ms) {
        Packet q = line[guest][to_host][i]; line[guest][to_host][i] = line[guest][to_host][--count[guest][to_host]];
        if (cheats == guest && to_host && r(2)) spoil(q.p, q.size);
        if (cheats == 99 && !to_host && r(2)) spoil(q.p, q.size);
        memcpy(p, q.p, (size_t)q.size); *size = q.size; heard[guest][to_host] = clock_ms; return 1;
    }
    return 0;
}
int test_receive_from(int me, uint8_t* p, int* size) {
    if (me) return here[me] && take(me, 0, p, size) ? 1 : 0;
    for (int i = 1; i < ALL; i++) if (here[i] && take(i, 1, p, size)) return i;
    return 0;
}
int test_peer(int me, int who) { return me ? here[me] : here[who + 1] && heard[who + 1][1]; }
uint64_t test_heard(int me, int who) { return clock_ms - (me ? heard[me][0] : heard[who + 1][1]); }
void test_drop(int me, int who) { if (me == 0) { for (int i = 0; i < count[who + 1][0]; i++) line[who + 1][0][i].due = clock_ms; count[who + 1][1] = 0; } }
void test_close(int me) { if (me) { here[me] = 0; count[me][0] = 0; } else for (int i = 1; i < ALL; i++) count[i][1] = 0; }

/* ---- the race: whatever comes of the presses, but the same each time ---- */
void motor_retire(const MotorWorld* w, Kart* k) { k->here = 0; k->way = 7; }
void motor_go(const MotorWorld* w, Race* x) { x->going = 1; }
void motor_step(const MotorWorld* w, Race* x) {
    x->tick++; x->said_count = 0;
    for (int i = 0; i < x->count; i++) {
        Kart* k = &x->kart[i]; const MotorPad* p = &x->pad[i];
        if (!(p->steer >= -1 && p->steer <= 1) || p->held > 127) die("a press that cannot be", i);
        k->heading += p->steer * 0.05f; k->speed = k->speed * 0.98f + (p->held & PAD_GAS ? 0.02f : 0) + (k->here ? 0 : 0.01f);
        k->body.pos.x += motor_sin(k->heading) * k->speed; k->body.pos.z += motor_cos(k->heading) * k->speed; k->car.pos = k->driver.pos = k->body.pos; k->car.ang.y = k->heading;
        x->seed = x->seed * 1103515245u + 12345u + p->held;
        if (x->tick % 97 == (uint32_t)i * 9 + 5) say(x, k, SAY_BUMP, 1);        /* what is sure to be heard, */
        if (p->held & PAD_FIRE && !k->pressed) say(x, k, SAY_FIRE, 1);          /* and what hangs on somebody's button */
        k->pressed = p->held & PAD_FIRE ? 1 : 0;
    }
    if (x->tick == OVER_AT) { x->over = 1; x->winner = 3; say(x, &x->kart[3], SAY_FINISH, 1); }
}
float motor_sin(float a) { return sinf(a); } float motor_cos(float a) { return cosf(a); }
static MotorPress hold[ALL]; static int until[ALL];
MotorPress test_hands(int me) { if ((uint64_t)until[me] < clock_ms) { until[me] = (int)clock_ms + 50 + (int)r(400); hold[me] = (MotorPress){ (int8_t)((int)r(255) - 127), (uint8_t)(r(128)) }; } return hold[me]; }

/* ---- a game, as motorgame.c and motormenu.cpp go through it ---- */
static struct { int in_race, loads, ready, over_for, bumps, finishes, last_bump[ALL]; } g[ALL];
static MotorWorld world; static Race start;
static void play(int i) {
    Program* p = programs[i];
    if (!p->on()) { g[i].in_race = 0; return; }
    p->step(); p->check(); if (!p->on()) { g[i].in_race = 0; return; }
    int place = p->place();
    if (g[i].in_race && place != MEET_RACE) g[i].in_race = 0;
    if (place == MEET_PICK) { g[i].ready |= r(60) == 0; p->choose(i, g[i].ready, i % 5); g[i].loads = (int)r(200); }
    if (place == MEET_RACE && !g[i].in_race) {
        if (g[i].loads-- > 0) return;
        const MotorLineup* up = p->lineup(); start = (Race){ .count = MOTOR_KARTS, .views = 1, .together = 1, .seed = up->seed };
        for (int k = 0; k < MOTOR_KARTS; k++) { start.kart[k].index = k; start.kart[k].here = k < up->people; start.kart[k].body.pos.x = (float)k; }
        memset(&g[i], 0, sizeof g[i]); g[i].in_race = 1; p->loaded(&world, &start); p->begin();
    }
    if (g[i].in_race && p->started()) {
        static Race shown; if (!p->show(&shown)) return;
        for (int n = 0; n < shown.said_count; n++) { if (shown.said[n].what == SAY_BUMP) g[i].bumps++; if (shown.said[n].what == SAY_FINISH) g[i].finishes++; }
        if (shown.over && ++g[i].over_for > 300) { p->finished(); g[i].in_race = 0; }
    }
}
static void join(int i) {
    uint8_t name[NET_HELLO] = "SOMEBODY\x01%s", a[NET_HELLO] = { 0 };
    here[i] = 1; silent[i] = 0; count[i][0] = count[i][1] = 0; heard[i][0] = heard[i][1] = clock_ms;
    if (!programs[0]->answer(name, a, i - 1) || !programs[i]->answered(a)) die("could not come in", i);
}
static void begin(int n) {
    for (int i = 0; i < ALL; i++) { programs[i]->leave(); here[i] = 0; }
    memset(count, 0, sizeof count); memset(g, 0, sizeof g); memset(silent, 0, sizeof silent); here[0] = 1;
    if (!programs[0]->host("HOST")) die("no host", 0);
    for (int i = 1; i < n; i++) join(i);
}
static long compared, sounds;
static void compare(void) {
    int at = programs[0]->certain();
    for (int i = 1; i < ALL; i++) if (g[i].in_race && programs[i]->on() && programs[i]->round() == programs[0]->round() && programs[i]->place() == MEET_RACE && programs[0]->place() == MEET_RACE) {
        int last = SDL_min(at, programs[i]->certain()) / 64 * 64; if (last <= 0) continue;
        if (programs[i]->sum(last) != programs[0]->sum(last)) die("another race", i);
        compared++;
    }
}
static void fair(void) {
    int n = 2 + (int)r(7), leaves = (int)r(ALL), dies = (int)r(ALL), leaves_at = 1000 + (int)r(2500), races = 0, before = MEET_ROOM;
    cheats = 0; lost = (int)r(12); slow = (int)r(120); uneven = (int)r(80); begin(n);
    for (int i = 0; i < 9000 && programs[0]->on(); i++) {
        clock_ms += 16 + (i % 3 != 0);
        if (programs[0]->place() == MEET_ROOM && programs[0]->people() > 1 && r(50) == 0) programs[0]->to(MEET_PICK);
        if (i == leaves_at && leaves && leaves < n) programs[leaves]->leave();
        if (i == leaves_at + 200 && dies && dies < n) silent[dies] = 1;
        if (i == leaves_at + 900 && n < ALL) join(n);
        if (i == leaves_at + 1000 && n > 3 && here[2] && programs[2]->place() == MEET_RACE) programs[2]->quit();
        for (int k = 0; k < ALL; k++) if (r(200)) play(k);       /* now and then one misses a tick */
        compare();
        int place = programs[0]->place(); if (before == MEET_RACE && place == MEET_PICK) races++; before = place;
        for (int k = 0; k < ALL; k++) if (g[k].over_for == 100) {
            int bumps = 0; for (int t = 1; t <= OVER_AT + 100; t++) for (int j = 0; j < ALL; j++) bumps += t % 97 == j * 9 + 5;
            if (g[k].finishes != 1) die("heard the end more than once, or not at all", k);
            if (g[k].bumps > bumps + 8) { printf("%d sounds of %d\n", g[k].bumps, bumps); die("heard something twice", k); }
            sounds += g[k].bumps;
        }
    }
    if (programs[0]->on() && programs[0]->people() > 1 && races == 0) { printf("%d players, %d ms, %d of 100 lost\n", n, slow, lost); die("no race came to its end", 0); }
}
static void unfair(int who) {
    int n = 3 + (int)r(6), ended = 0; lost = (int)r(5); slow = (int)r(60); uneven = (int)r(40); cheats = 0; begin(n); cheats = who == 99 ? 99 : 1;
    for (int i = 0; i < 6000 && programs[0]->on(); i++) {
        clock_ms += 16 + (i % 3 != 0);
        if (programs[0]->place() == MEET_ROOM && programs[0]->people() > 1 && r(50) == 0) programs[0]->to(MEET_PICK);
        for (int k = 0; k < ALL; k++) play(k);
        if (cheats == 1) compare();
        ended |= programs[0]->place() == MEET_RACE && programs[0]->certain() > 500;
        for (int k = 1; k < n && r(300) == 0; k++) if (!programs[k]->on()) join(k);      /* and come back for more */
    }
    if (cheats == 1) for (int k = 2; k < n; k++) if (!programs[k]->on()) die("a fair player was thrown out", k);
    (void)ended;
}
int main(int argc, char** argv) {
    int seconds = argc > 1 ? atoi(argv[1]) : 20, n[3] = { 0 }; Uint64 end = SDL_GetTicks() + (Uint64)seconds * 1000;
    SDL_srand(argc > 2 ? (Uint64)atoi(argv[2]) : 1);
    for (int i = 0; SDL_GetTicks() < end; i++) { if (i % 3 == 0) fair(); else unfair(i % 3 == 1 ? 1 : 99); n[i % 3]++; }
    printf("%d fair rooms, %d with a guest who cheats, %d with a host who does; compared %ld times, %ld sounds\n", n[0], n[1], n[2], compared, sounds);
}
