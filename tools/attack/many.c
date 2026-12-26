/* The host of a race and nine who want to join, of whom seven may, under the same attack as in attack.c: nobody may get what was meant
   for another, count as another, or come in twice, and whoever is let go must stay away while the rest goes on. */
#include <SDL3/SDL.h>
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../src/net.h"
enum { HOST = 9, SIDES };
#define SIDE(x) int x##net_host_many(const char*, int, NetAnswer), x##net_invite(const char (*)[16], char*), x##net_join(const char*), x##net_state(void), x##net_receive_from(uint8_t*, int*), x##net_peer(int); void x##net_send_to(int, const uint8_t*, int), x##net_close(void), x##net_greeting(const uint8_t*), x##net_drop(int); uint64_t x##net_peer_heard(int);
SIDE(host_)
#define EACH(X) X(g0_, 0) X(g1_, 1) X(g2_, 2) X(g3_, 3) X(g4_, 4) X(g5_, 5) X(g6_, 6) X(g7_, 7) X(g8_, 8)
typedef struct Guest { int (*join)(const char*), (*state)(void), (*receive)(uint8_t*, int*); void (*send)(int, const uint8_t*, int), (*close)(void), (*greet)(const uint8_t*); } Guest;
#define X(x, i) SIDE(x)
EACH(X)
#undef X
#define X(x, i) {x##net_join, x##net_state, x##net_receive_from, x##net_send_to, x##net_close, x##net_greeting},
static const Guest guests[HOST] = { EACH(X) };
#undef X
typedef struct Packet { int n, from; uint8_t p[400]; } Packet;
static Packet queue[SIDES][512], seen[512];
static int count[SIDES], seen_count, attack, refused[HOST], place_of[HOST], who_at[NET_PEERS];
static uint32_t r(uint32_t n) { return (uint32_t)SDL_rand((int)n); }
static void die(const char* why) { puts(why); exit(1); }
static void push(int to, const Packet* p) { if (count[to] < 512) queue[to][count[to]++] = *p; }
static void stranger(void) {
    Packet p = {0};
    int kind = (int)r(5), to = r(2) ? HOST : (int)r(SIDES);
    if (kind < 4 && seen_count) {
        p = seen[r((uint32_t)SDL_min(seen_count, 512))];
        if (kind == 1) for (int i = (int)r(4) + 1; i--;) p.p[r((uint32_t)p.n)] ^= (uint8_t)(1 << r(8));
        if (kind == 2) p.n = (int)r(400);
        if (kind == 3) p.p[3] = (uint8_t)r(8);
    } else { p.n = (int)r(400); for (int i = 0; i < p.n; i++) p.p[i] = (uint8_t)r(256); if (p.n > 3) { memcpy(p.p, "MKD", 3); p.p[3] = (uint8_t)(1 + r(6)); } }
    p.from = (int)r(SIDES + 3);         /* under anybody's address */
    push(to, &p);
}
ssize_t test_send(int me, const struct sockaddr* where, const void* what, size_t n) {
    Packet p = {(int)n, me}; memcpy(p.p, what, n);
    int to = me == HOST ? ntohs(((const struct sockaddr_in*)where)->sin_port) - 30000 : HOST;
    if (n > sizeof p.p) die("too big");
    seen[seen_count++ % 512] = p; if (to >= 0 && to < SIDES) push(to, &p);
    for (int i = 0; i < attack; i++) stranger();
    return (ssize_t)n;
}
ssize_t test_receive(int me, void* to, size_t n, struct sockaddr* from) {
    if (count[me] == 0) { errno = EAGAIN; return -1; }
    int i = attack ? (int)r((uint32_t)SDL_min(count[me], 4)) : 0;
    Packet p = queue[me][i];
    memmove(&queue[me][i], &queue[me][i + 1], sizeof p * (size_t)(--count[me] - i));
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons((uint16_t)(p.from == HOST ? 26004 : 30000 + p.from)), .sin_addr.s_addr = htonl(0x7F000001)};
    memcpy(from, &a, sizeof a);
    size_t size = SDL_min((size_t)p.n, n); memcpy(to, p.p, size);
    return (ssize_t)size;
}
static int answer(const uint8_t t[NET_HELLO], uint8_t a[NET_HELLO], int who) {
    for (int i = 1; i < NET_HELLO; i++) if (t[i] != (uint8_t)(i * 3)) die("a hello that nobody said");
    if (t[0] >= HOST) die("a guest that does not exist");
    memset(a, 77, NET_HELLO); a[0] = who >= 0; a[1] = t[0];
    if (who >= 0) who_at[who] = t[0], place_of[t[0]] = who;
    return who >= 0;
}
int host_online_answer(const uint8_t* t, uint8_t* a, int who) { die("the answer of a match"); return 0; }
void host_online_answered(const uint8_t* a) { die("the host was answered"); }
#define X(x, i) int x##online_answer(const uint8_t* t, uint8_t* a, int who) { die("a guest was asked"); return 0; } void x##online_answered(const uint8_t* a) { if (a[1] != i || a[2] != 77) die("an answer that nobody gave"); refused[i] = !a[0]; }
EACH(X)
#undef X
enum { MANY = 20000 };
static uint8_t had[2][HOST][MANY]; static int got[2][HOST];
static void fill(uint8_t* p, int size, int to_host, int guest, unsigned n) { memcpy(p, &n, 4); p[4] = (uint8_t)to_host; p[5] = (uint8_t)guest; for (int i = 6; i < size; i++) p[i] = (uint8_t)(n * 7 + (unsigned)(i + guest * 31)); }
static void check(const uint8_t* p, int size, int to_host, int guest) {
    uint8_t want[NET_WIDE]; unsigned n; memcpy(&n, p, 4);
    fill(want, size, to_host, guest, n);
    if (memcmp(p, want, (size_t)size)) die("a packet from or for someone else");
    if (n >= MANY || had[to_host][guest][n]++) die("a packet came twice");
    got[to_host][guest]++;
}
static void race(int hard) {
    char code[NET_CODE], ways[3][16] = {"127.0.0.1"}; uint8_t p[NET_WIDE]; int size, dropped = -1, joined = 0, turned_away = 0; unsigned sent = 0;
    memset(had, 0, sizeof had); memset(got, 0, sizeof got); memset(count, 0, sizeof count); memset(refused, 0, sizeof refused); memset(place_of, -1, sizeof place_of);
    attack = 0;
    if (!host_net_host_many("HOST", 7, answer) || !host_net_invite(ways, code)) die("no host");
    for (int g = 0; g < HOST; g++) { uint8_t hello[NET_HELLO]; for (int i = 0; i < NET_HELLO; i++) hello[i] = (uint8_t)(i * 3); hello[0] = (uint8_t)g; guests[g].greet(hello); if (!guests[g].join(code)) die("the invite does not work"); }
    attack = hard;
    for (int turn = 0; turn < 1500; turn++) {
        uint8_t out[NET_WIDE];
        if (turn % 25 == 0) SDL_Delay(1);
        if (turn == 900) { dropped = who_at[3]; host_net_drop(3); }
        sent++;
        for (int i = 0; i < NET_PEERS; i++) if (host_net_peer(i)) { fill(out, NET_WIDE, 0, who_at[i], sent); host_net_send_to(i, out, NET_WIDE); }
        for (int g = 0; g < HOST; g++) if (guests[g].state() == NET_TOGETHER) { if (refused[g]) { guests[g].close(); turned_away++; continue; } fill(out, NET_PLAIN, 1, g, sent); guests[g].send(0, out, NET_PLAIN); }
        for (int who; (who = host_net_receive_from(p, &size));) { if (who > NET_PEERS || size != NET_PLAIN) die("an odd packet"); if (who_at[who - 1] == dropped) die("someone who was let go"); check(p, size, 1, who_at[who - 1]); }
        for (int g = 0; g < HOST; g++) while (guests[g].receive(p, &size)) { if (size != NET_WIDE) die("an odd packet"); check(p, size, 0, g); }
    }
    for (int g = 0; g < HOST; g++) if (place_of[g] >= 0) { joined++; if (got[0][g] < 300 || got[1][g] < 300) { printf("guest %d did not get on: %d %d\n", g, got[0][g], got[1][g]); exit(1); } }
    if (joined != 7 || turned_away < 1) { printf("%d joined, %d turned away\n", joined, turned_away); exit(1); }
    host_net_close(); for (int g = 0; g < HOST; g++) guests[g].close();
}
int main(int argc, char** argv) {
    int seconds = argc > 1 ? atoi(argv[1]) : 20, n = 0; Uint64 end = SDL_GetTicks() + (Uint64)seconds * 1000;
    SDL_srand(argc > 2 ? (Uint64)atoi(argv[2]) : 1);
    race(0);
    while (SDL_GetTicks() < end) { race(1 + (int)r(3)); n++; }
    printf("%d races of eight under attack, %d packets\n", n, seen_count);
}
