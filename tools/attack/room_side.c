/* src/motornet.c as one of the eight programs in room.c: ME is its number. The network, the clock and the race itself are room.c's. */
#define JOIN2(a, b) a##b
#define JOIN(a, b) JOIN2(a, b)
#define N(x) JOIN(JOIN(p, ME), x)
#define motornet_host N(h1)
#define motornet_answer N(h2)
#define motornet_answered N(h3)
#define motornet_on N(h4)
#define motornet_hosts N(h5)
#define motornet_me N(h6)
#define motornet_people N(h7)
#define motornet_place N(h8)
#define motornet_busy N(h9)
#define motornet_seat N(h10)
#define motornet_step N(h11)
#define motornet_leave N(h12)
#define motornet_quit N(h13)
#define motornet_choose N(h14)
#define motornet_track N(h15)
#define motornet_to N(h16)
#define motornet_remove N(h17)
#define motornet_lineup N(h18)
#define motornet_loaded N(h19)
#define motornet_begin N(h20)
#define motornet_started N(h21)
#define motornet_show N(h22)
#define motornet_finished N(h23)
#define motornet_report N(h24)
#define motornet_won N(h27)
#define motor_take N(h25)
#define motor_sum N(h26)
#include "meet.h"
#include "../../src/online.h"
/* the network, which has to know whose it is */
extern int test_host_many(int me, int many); extern int test_receive_from(int me, uint8_t* p, int* size); extern void test_send_to(int me, int who, const uint8_t* p, int size);
extern int test_peer(int me, int who); extern uint64_t test_heard(int me, int who); extern void test_drop(int me, int who), test_close(int me); extern MotorPress test_hands(int me);
#define net_host_many(name, many, answer) ((void)(name), (void)(answer), test_host_many(ME, many))
#define net_receive_from(p, size) test_receive_from(ME, p, size)
#define net_send_to(who, p, size) test_send_to(ME, who, p, size)
#define net_peer(who) test_peer(ME, who)
#define net_peer_heard(who) test_heard(ME, who)
#define net_heard() test_heard(ME, 0)
#define net_drop(who) test_drop(ME, who)
#define net_close() test_close(ME)
#define motor_hands() test_hands(ME)
#include "../../src/motornet.c"
static int round_now(void) { return m.round; }
static int certain(void) { return t.on ? (int)sure.tick : -1; }
static uint32_t sum_at(int tick) { return sums[tick / CHECK_EVERY]; }
static void check(void) {
    int bad = m.place < 0 || m.place > MEET_RACE || m.track < 0 || m.track >= TRACKS || heard_count < 0 || heard_count > 512 || news_count > 64;
    if (t.on) { for (int k = 0; k < MOTOR_KARTS; k++) bad |= t.known[k] < 0 || t.known[k] > LONGEST; bad |= t.now < 0 || t.now > LONGEST || (int)sure.tick > t.now || (!t.ended && t.now - (int)sure.tick > FURTHEST + 1); }
    for (int k = 0; k < MOTOR_KARTS; k++) bad |= m.up.driver[k] >= DRIVERS || (m.up.seat[k] >= SEATS && m.up.seat[k] != NOBODY);
    if (m.up.me >= MOTOR_KARTS || m.up.people > MOTOR_KARTS || m.up.level > 4 || m.up.track >= TRACKS) bad = 1;
    if (bad) { printf("program %d is in a state that cannot be: now %d, certain %d\n", ME, t.now, (int)sure.tick); exit(1); }
}
Program JOIN(program, ME) = { motornet_host, motornet_answer, motornet_answered, motornet_on, motornet_place, motornet_people, motornet_show, motornet_started, motornet_step, motornet_leave, motornet_quit, motornet_choose, motornet_to, motornet_remove, motornet_loaded, motornet_begin, motornet_finished,
    motornet_lineup, round_now, certain, sum_at, check };
