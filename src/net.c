/* See net.h. Everything that comes in from the network is read here, and nothing in it is trusted before it was checked:
   - a packet has one of a few fixed sizes, or is dropped;
   - the first one from a player who joins can only be opened with the host's key, which is in the invite. The host's answer is under
     a key that both made for this one match, so what is recorded today cannot be read later either;
   - after that only packets under this match's keys count, each once. Anything else is dropped without an answer.
   A key is new each time someone hosts, so an old invite opens nothing. The cryptography is Monocypher's. */
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#include "host_data.h"
#include <SDL3/SDL.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "monocypher/monocypher.h"
#include "net.h"
#include "stun.h"
#include "tailnet.h"
#include "udp.h"
#include "center.h"

#ifdef _WIN32
#define close closesocket
BOOLEAN NTAPI SystemFunction036(PVOID to, ULONG size);      /* RtlGenRandom */
#endif

enum { ASK = 1, HERE, HELLO, WELCOME, DATA, KNOCK /* says nothing: it opens our own router */, HEAD = 4, KEY = 32, NONCE = 24, MAC = 16, ASK_SIZE = 64, HELLO_SIZE = HEAD + KEY + NONCE + MAC + NET_HELLO, DATA_SIZE = HEAD + 8 + MAC + NET_PLAIN, WIDE_SIZE = HEAD + 8 + MAC + NET_WIDE, MOST = 320, VIA = 6 };
_Static_assert(WIDE_SIZE <= MOST, "room for a wide packet");
typedef struct Way { uint8_t key[KEY]; } Way;
static Socket out = NO_SOCKET;
static int state;
static uint8_t secret[KEY], key[KEY];   /* the host's for as long as it hosts, the other's for one try */
static uint8_t their_key[KEY], greeting[NET_HELLO];     /* their_key: the host's, for the one who joins */
/* The others. A match has one, and so has whoever joins. The host of a race has up to NET_PEERS, who know nothing of each other's addresses or keys. */
enum { FREE, ANSWERED /* a welcome was made for the player with this key */, TOGETHER /* and something came under the match's keys */ };
typedef struct Peer { int is; uint8_t key[KEY], welcome[HELLO_SIZE]; Way sending, receiving; uint64_t sent, newest, seen, heard; struct sockaddr_in at; uint32_t ours; /* which address of ours that player uses */ } Peer;
static Peer peers[NET_PEERS];
static int most = 1;
static NetAnswer answers;
static uint64_t heard, hello_at;
static uint32_t asked_at;               /* which address of ours the packet being read was sent to */
static int by_center, keyless;          /* everything goes through Game Center and nothing through the socket; the host's key is not known yet */
static struct sockaddr_in ways[NET_WAYS];     /* ways: where the host may be, until one of them answers */
static char own_name[NET_NAME];
static struct { struct sockaddr_in at; uint8_t key[KEY]; char name[NET_NAME]; uint64_t when, there; } found[NET_FOUND];     /* there: when it last answered from that address */

/* ---- by a reply code ---- */
enum { KNOCK_FOR = 60000 };
static int by_reply;
static uint8_t stun_id[STUN_SERVERS][STUN_ID];
static struct sockaddr_in outside[STUN_SERVERS];        /* as each server sees us */
static uint64_t outside_since, outside_asked, knock_asked;
static struct { struct sockaddr_in at; uint64_t since; } knock[NET_PEERS];
static uint64_t last_knock;

/* MKD_FAST=4: four times as fast, for tests */
uint64_t net_ns(void) { static int fast; if (fast == 0) fast = getenv("MKD_FAST") ? SDL_clamp(atoi(getenv("MKD_FAST")), 1, 20) : 1; return SDL_GetTicksNS() * fast; }
uint64_t net_ms(void) { return net_ns() / 1000000; }

static void dice(void* to, size_t n) {
#ifdef _WIN32
    int ok = SystemFunction036(to, (ULONG)n);
#else
    int ok = 1; arc4random_buf(to, n);
#endif
    if (!ok) { fprintf(stderr, "no random numbers for a key\n"); abort(); }
}
void net_random(void* to, size_t n) { dice(to, n); }
static void put64(uint8_t* p, uint64_t v) { for (int i = 0; i < 8; i++) p[i] = (uint8_t)(v >> 8 * i); }
static uint64_t get64(const uint8_t* p) { uint64_t v = 0; for (int i = 0; i < 8; i++) v |= (uint64_t)p[i] << 8 * i; return v; }
static void head(uint8_t* p, int kind) { p[0] = 'M'; p[1] = 'K'; p[2] = 'D'; p[3] = (uint8_t)kind; }
/* a name is shown on the screen, so only letters, digits and a few signs get through */
static void plain_name(char to[NET_NAME], const char* from) {
    int n = 0;
    for (int i = 0; i < NET_NAME - 1 && from[i]; i++) { unsigned char c = from[i]; if (c < 128 && (isalnum(c) || c == ' ' || c == '-' || c == '.')) to[n++] = (char)toupper(c); }
    while (n < NET_NAME) to[n++] = 0;
}

/* ---- a made-up line, for tests: MKD_LINE=ms,ms of more or less,percent lost ---- */
typedef struct Late { uint64_t due; uint32_t from; struct sockaddr_in to; int size; uint8_t what[MOST]; } Late;
static Late late[256];
static int late_count, line[3], line_read;
/* What is for an address of Tailscale's goes through the program next to us (tailnet.h), with that address in front, and the same way back. */
static struct sockaddr_in door_here(void) { return (struct sockaddr_in){.sin_family = AF_INET, .sin_port = htons((uint16_t)tailnet_door()), .sin_addr.s_addr = htonl(INADDR_LOOPBACK)}; }
static int made_up_nat(void) { static int port = -1; if (port < 0) port = getenv("MKD_NAT") ? atoi(getenv("MKD_NAT")) : 0; return port; }       /* tools/nat.py, for tests: stands for the router and all that is behind it */
static void really(uint32_t from, const struct sockaddr_in* to, const uint8_t* p, int n) {
    uint8_t via[VIA + MOST];
    if (by_center) { center_send(p, n); return; }
    int nat = made_up_nat(), distant = tailnet_door() && tailnet_is(to->sin_addr.s_addr);
    if (!(nat || distant) || n > MOST) { udp_send(out, from, to, p, n); return; }
    struct sockaddr_in door = door_here();
    if (!distant) door.sin_port = htons((uint16_t)nat);
    memcpy(via, &to->sin_addr, 4); memcpy(via + 4, &to->sin_port, 2); memcpy(via + VIA, p, n);
    udp_send(out, 0, &door, via, VIA + n);
}
static void show_door(void) {       /* the host's: it has to know where we are before the first packet comes in */
    static uint64_t last; static const uint8_t nothing[VIA];
    if (tailnet_door() == 0 || net_ms() - last < 500) return;
    struct sockaddr_in door = door_here();
    last = net_ms(); udp_send(out, 0, &door, nothing, VIA);
}
static void everyone_far(const uint8_t* p, int n) {        /* to all who are on in the player's Tailscale network: the program next to us knows them */
    uint8_t via[VIA + ASK_SIZE] = {255, 255, 255, 255, NET_PORT >> 8, NET_PORT & 255};
    if (tailnet_door() == 0 || n > ASK_SIZE) return;
    struct sockaddr_in door = door_here();
    memcpy(via + VIA, p, n); udp_send(out, 0, &door, via, VIA + n);
}
static void late_ones(void) {
    uint64_t now = net_ns();
    for (int i = 0; i < late_count;) if (late[i].due <= now) { really(late[i].from, &late[i].to, late[i].what, late[i].size); late[i] = late[--late_count]; } else i++;
}
static void put(uint32_t from, const struct sockaddr_in* to, const uint8_t* p, int n) {
    if (!line_read++ && getenv("MKD_LINE")) sscanf(getenv("MKD_LINE"), "%d,%d,%d", &line[0], &line[1], &line[2]);
    if (line[2] && SDL_rand(100) < line[2]) return;
    if ((line[0] || line[1]) && late_count < 256) { Late* l = &late[late_count++]; l->due = net_ns() + (uint64_t)(line[0] * 1000 + (line[1] ? SDL_rand(line[1] * 1000) : 0)) * 1000; l->from = from; l->to = *to; l->size = n; memcpy(l->what, p, n); return; }
    really(from, to, p, n);
}

/* ---- the socket ---- */
static int own_port;
static int new_socket(int first) {      /* 0: any port */
#ifdef _WIN32
    static int started; WSADATA w; if (!started && !(started = WSAStartup(MAKEWORD(2, 2), &w) == 0)) return 0;
#endif
    int yes = 1;
    if ((out = socket(AF_INET, SOCK_DGRAM, 0)) == NO_SOCKET) return 0;
#ifdef _WIN32
    u_long now = 1; ioctlsocket(out, FIONBIO, &now);
    BOOL off = FALSE; DWORD n; WSAIoctl(out, _WSAIOW(IOC_VENDOR, 12), &off, sizeof off, 0, 0, &n, 0, 0);       /* SIO_UDP_CONNRESET: a closed port at the other end is not an error here */
#else
    fcntl(out, F_SETFL, O_NONBLOCK); fcntl(out, F_SETFD, FD_CLOEXEC);
#endif
    udp_prepare(out);
    setsockopt(out, SOL_SOCKET, SO_BROADCAST, (const char*)&yes, sizeof yes);
    struct sockaddr_in a = {.sin_family = AF_INET};
    for (int i = 0; i < 4; i++) { a.sin_port = htons((uint16_t)(first ? first + i : 0)); if (bind(out, (struct sockaddr*)&a, sizeof a) == 0) { own_port = net_port(); return 1; } }
    close(out); out = NO_SOCKET; return 0;
}
static int open_socket(int first) { net_close(); return new_socket(first); }
#ifndef _WIN32
/* An iPhone may take the socket away from an app in the background, as when the player goes to send a code. The match has not begun, so another one on the same port will do. */
static int socket_again(void) {
    static uint64_t last;
    if (state == NET_TOGETHER || (last && net_ms() - last < 1000)) return 0;
    last = net_ms(); close(out);
    return new_socket(own_port) || new_socket(0);
}
#endif
void net_close(void) {
    if (out != NO_SOCKET) close(out);
    if (by_center) center_leave();
    by_center = keyless = 0; out = NO_SOCKET; state = NET_OFF; late_count = 0; most = 1; answers = 0;
    by_reply = 0; memset(knock, 0, sizeof knock); memset(outside, 0, sizeof outside); outside_since = outside_asked = 0;
    crypto_wipe(secret, KEY); crypto_wipe(peers, sizeof peers);
}
int net_state(void) { return state; }
int net_by_center(void) { return by_center; }
uint64_t net_heard(void) { return by_center && center_gone() ? UINT64_MAX : net_ms() - (peers[0].is ? peers[0].heard : heard); }
int net_peer(int i) { return i >= 0 && i < NET_PEERS && peers[i].is == TOGETHER; }
uint64_t net_peer_heard(int i) { return net_peer(i) ? net_ms() - peers[i].heard : UINT64_MAX; }
void net_drop(int i) { if (i >= 0 && i < NET_PEERS) crypto_wipe(&peers[i], sizeof peers[i]); }
int net_own_address(char to[16]) {
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(53)}; socklen_t n = sizeof a;
    inet_pton(AF_INET, "192.0.2.1", &a.sin_addr);       /* nothing is sent: this only asks which way out would be taken */
    Socket s = socket(AF_INET, SOCK_DGRAM, 0);
    int ok = s != NO_SOCKET && connect(s, (struct sockaddr*)&a, sizeof a) == 0 && getsockname(s, (struct sockaddr*)&a, &n) == 0 && inet_ntop(AF_INET, &a.sin_addr, to, 16);
    if (s != NO_SOCKET) close(s);
    return ok;
}

int net_tailscale_address(char to[16]) {      /* 100.64.0.0/10. Mobile networks use the same addresses, so on Apple's systems and Android it has to be a tunnel's */
    int found = 0;
#ifdef _WIN32
    ULONG size = 32768; IP_ADAPTER_INFO* all = malloc(size);
    if (all && GetAdaptersInfo(all, &size) == NO_ERROR)
        for (IP_ADAPTER_INFO* a = all; a && !found; a = a->Next) for (IP_ADDR_STRING* i = &a->IpAddressList; i && !found; i = i->Next)
            if (ntohl(inet_addr(i->IpAddress.String)) >> 22 == (100 << 2 | 1)) found = SDL_strlcpy(to, i->IpAddress.String, 16) > 0;
    free(all);
#else
    struct ifaddrs* all; if (getifaddrs(&all)) return 0;
    for (struct ifaddrs* a = all; a && !found; a = a->ifa_next) if (a->ifa_addr && a->ifa_addr->sa_family == AF_INET && ntohl(((struct sockaddr_in*)a->ifa_addr)->sin_addr.s_addr) >> 22 == (100 << 2 | 1)
#ifdef __APPLE__
        && strncmp(a->ifa_name, "utun", 4) == 0
#elif defined(__ANDROID__)
        && strncmp(a->ifa_name, "tun", 3) == 0
#endif
        ) found = inet_ntop(AF_INET, &((struct sockaddr_in*)a->ifa_addr)->sin_addr, to, 16) != 0;
    freeifaddrs(all);
#endif
    return found;
}
int net_port(void) {
    struct sockaddr_in a; socklen_t n = sizeof a;
    return out != NO_SOCKET && getsockname(out, (struct sockaddr*)&a, &n) == 0 ? ntohs(a.sin_port) : 0;
}

/* ---- the invite: three addresses with their ports, the host's key and a check, as 84 letters and digits ---- */
enum { INVITE_KEY = NET_WAYS * 6, INVITE_CHECK = INVITE_KEY + KEY, INVITE = INVITE_CHECK + 2, INVITE_LETTERS = (INVITE * 8 + 4) / 5,
    WANTS_REPLY = 0x80 };       /* in the four bits that the last letter has left over: the version before did not read them */
_Static_assert(4 + INVITE_LETTERS + 1 <= NET_CODE, "room for an invite");
static const char letters[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";      /* no I, L, O, U */
static void check_of(const uint8_t p[INVITE_CHECK], uint8_t to[2]) { crypto_blake2b(to, 2, p, INVITE_CHECK); }
static void write_letters(const char start[4], const uint8_t* b, int count, char* to) {
    memcpy(to, start, 4);
    for (int i = 0; i < count; i++) { int bit = i * 5, v = 0; for (int k = 0; k < 5; k++) v = v << 1 | (b[(bit + k) / 8] >> (7 - (bit + k) % 8) & 1); to[4 + i] = letters[v]; }
    to[4 + count] = 0;
}
int net_invite(const char address[NET_WAYS][16], char to[NET_CODE]) {
    uint8_t b[INVITE + 1] = {0}; int any = 0; uint16_t port = htons((uint16_t)net_port());
    if (state != NET_HOSTING || port == 0) return 0;
    for (int i = 0; i < NET_WAYS; i++) if (address[i][0] && inet_pton(AF_INET, address[i], b + i * 6) == 1) { memcpy(b + i * 6 + 4, &port, 2); any = 1; }
    if (by_reply) for (int i = 0; i < STUN_SERVERS; i++) if (outside[i].sin_port) { memcpy(b, &outside[i].sin_addr, 4); memcpy(b + 4, &outside[i].sin_port, 2); any = 1; break; }       /* with the port that the router really uses */
    if (!any) return 0;
    if (by_reply) b[INVITE] = WANTS_REPLY;
    memcpy(b + INVITE_KEY, key, KEY); check_of(b, b + INVITE_CHECK);
    write_letters("MKD-", b, INVITE_LETTERS, to);
    return 1;
}
static int read_letters(const char* code, const char start[4], int count, uint8_t* b) {     /* b is empty and has room for them all */
    const char* p = 0;
    for (const char* c = code; *c && p == 0; c++) if (toupper((unsigned char)c[0]) == start[0] && toupper((unsigned char)c[1]) == start[1] && toupper((unsigned char)c[2]) == start[2] && c[3] == '-') p = c + 4;
    if (p == 0) return 0;
    int n = 0;
    for (; *p && n < count; p++) {
        int c = toupper((unsigned char)*p); const char* at;
        if (c == '-' || isspace(c)) continue;
        c = c == 'O' ? '0' : c == 'I' || c == 'L' ? '1' : c;
        if ((at = strchr(letters, c)) == 0) return 0;
        for (int k = 0; k < 5; k++) if ((at - letters) >> (4 - k) & 1) b[(n * 5 + k) / 8] |= 128 >> (n * 5 + k) % 8;
        n++;
    }
    return n == count;
}
static int read_invite(const char* code, uint8_t b[INVITE + 1]) {
    uint8_t check[2];
    memset(b, 0, INVITE + 1);
    if (!read_letters(code, "MKD-", INVITE_LETTERS, b)) return 0;
    check_of(b, check);
    return check[0] == b[INVITE_CHECK] && check[1] == b[INVITE_CHECK + 1];
}

/* ---- the reply: where the guest is as seen from outside, which invite it answers and a check, as 16 letters and digits ---- */
enum { REPLY_FOR = 6, REPLY_CHECK = 8, REPLY = 10, REPLY_LETTERS = REPLY * 8 / 5 };
_Static_assert(4 + REPLY_LETTERS + 1 <= NET_REPLY, "room for a reply");
void net_by_reply(void) { if (state == NET_HOSTING && !by_center && !by_reply) { by_reply = 1; outside_since = net_ms(); outside_asked = 0; } }
int net_wants_reply(void) { return by_reply; }
int net_outside(void) {
    int n = 0;
    for (int i = 0; i < STUN_SERVERS; i++) n += outside[i].sin_port != 0;
    if (n == STUN_SERVERS) return outside[0].sin_port == outside[1].sin_port && outside[0].sin_addr.s_addr == outside[1].sin_addr.s_addr ? 1 : 2;
    return net_ms() - outside_since < 4000 ? 0 : n ? 1 : -1;
}
int net_reply(char to[NET_REPLY]) {
    uint8_t b[REPLY];
    if (!by_reply || state != NET_JOINING || net_outside() <= 0) return 0;
    const struct sockaddr_in* us = &outside[outside[0].sin_port == 0];
    memcpy(b, &us->sin_addr, 4); memcpy(b + 4, &us->sin_port, 2); crypto_blake2b(b + REPLY_FOR, 2, their_key, KEY); crypto_blake2b(b + REPLY_CHECK, 2, b, REPLY_CHECK);
    write_letters("MKR-", b, REPLY_LETTERS, to);
    return 1;
}
int net_take_reply(const char* code) {
    uint8_t b[REPLY] = {0}, sum[2]; int at = 0;
    if (!read_letters(code, "MKR-", REPLY_LETTERS, b)) return 0;
    crypto_blake2b(sum, 2, b, REPLY_CHECK); if (memcmp(sum, b + REPLY_CHECK, 2)) return 0;
    crypto_blake2b(sum, 2, key, KEY); if (state != NET_HOSTING || memcmp(sum, b + REPLY_FOR, 2)) return -1;
    struct sockaddr_in to = {.sin_family = AF_INET}; memcpy(&to.sin_addr, b, 4); memcpy(&to.sin_port, b + 4, 2);
    uint32_t ip = ntohl(to.sin_addr.s_addr);
    if (to.sin_port == 0 || ip >> 24 == 0 || ip >> 24 == 127 || ip >> 28 >= 14) return 0;       /* whoever wrote it: never to everyone at once */
    for (int i = 0; i < NET_PEERS; i++) { if (memcmp(&knock[i].at, &to, sizeof to) == 0) { at = i; break; } if (knock[i].since < knock[at].since) at = i; }
    knock[at].at = to; knock[at].since = knock_asked = net_ms(); last_knock = 0;
    return 1;
}
int net_knocking(void) {
    if (state != NET_HOSTING || knock_asked == 0) return -1;
    for (int i = 0; i < most; i++) if (peers[i].is && peers[i].heard >= knock_asked) return -1;
    return (int)((net_ms() - knock_asked) / 1000);
}
/* The servers are asked from the match's own socket, as each has its own port outside. While the codes travel this is asked again, so that the router keeps the port. */
static void ask_outside(void) {
    struct sockaddr_in to[STUN_SERVERS]; uint8_t p[STUN_ASK]; static uint64_t before;
    uint64_t now = net_ms(), gap = now - before; before = now;
    if (gap > 5000) outside_asked = 0;       /* the app was away: another port, perhaps */
    if (outside_asked && now - outside_asked < (net_outside() > 0 && now - outside_since > 4000 ? 10000 : 700)) return;
    int n = stun_servers(to);
    if (n == 0) return;
    outside_asked = now;
    for (int i = 0; i < n; i++) { dice(stun_id[i], STUN_ID); stun_ask(p, stun_id[i]); really(0, &to[i], p, sizeof p); }
}
void net_away(void) { if (by_reply && out != NO_SOCKET && (state == NET_HOSTING || state == NET_JOINING)) ask_outside(); }
static int told_outside(const uint8_t* p, int size, const struct sockaddr_in* from) {
    struct sockaddr_in to[STUN_SERVERS], us;
    if (!by_reply || size < STUN_ASK || p[0] != 1 || p[1] != 1) return 0;
    for (int i = 0, n = stun_servers(to); i < n; i++) if (to[i].sin_addr.s_addr == from->sin_addr.s_addr && to[i].sin_port == from->sin_port && stun_read(p, size, stun_id[i], &us)) { outside[i] = us; return 1; }
    return 0;
}
static void knocks(void) {
    uint8_t p[ASK_SIZE] = {0};
    if (net_ms() - last_knock < 250) return;
    last_knock = net_ms(); head(p, KNOCK);
    for (int i = 0; i < NET_PEERS; i++) if (knock[i].since && net_ms() - knock[i].since < KNOCK_FOR) put(0, &knock[i].at, p, sizeof p);
}

/* ---- becoming acquainted ---- */
static int common(uint8_t to[KEY], const uint8_t with[KEY]) { static const uint8_t none[KEY]; crypto_x25519(to, secret, with); return crypto_verify32(to, none) != 0; }
static void mix_keys(uint8_t to[KEY], const char* what, const uint8_t* a, const uint8_t* b, const uint8_t host[KEY], const uint8_t guest[KEY], const uint8_t* fresh) {
    crypto_blake2b_ctx c;
    crypto_blake2b_init(&c, KEY); crypto_blake2b_update(&c, (const uint8_t*)what, strlen(what));
    crypto_blake2b_update(&c, a, KEY); if (b) crypto_blake2b_update(&c, b, KEY);
    crypto_blake2b_update(&c, host, KEY); crypto_blake2b_update(&c, guest, KEY); if (fresh) crypto_blake2b_update(&c, fresh, KEY);
    crypto_blake2b_final(&c, to);
}
static void seal(uint8_t* p, int kind, const uint8_t open[KEY], const uint8_t with[KEY], const uint8_t what[NET_HELLO]) {
    head(p, kind); memcpy(p + HEAD, open, KEY); dice(p + HEAD + KEY, NONCE);
    crypto_aead_lock(p + HEAD + KEY + NONCE + MAC, p + HEAD + KEY + NONCE, with, p + HEAD + KEY, p, HEAD + KEY, what, NET_HELLO);
}
static int unseal(const uint8_t* p, const uint8_t with[KEY], uint8_t what[NET_HELLO]) {
    return crypto_aead_unlock(what, p + HEAD + KEY + NONCE, with, p + HEAD + KEY, p, HEAD + KEY, p + HEAD + KEY + NONCE + MAC, NET_HELLO) == 0;
}
static void begin_match(Peer* p, const struct sockaddr_in* at) { p->sent = p->newest = p->seen = 0; p->heard = net_ms(); p->at = *at; p->ours = asked_at; }

int net_host(const char* name) {
    if (!open_socket(NET_PORT)) return 0;
    plain_name(own_name, name); dice(secret, KEY); crypto_x25519_public_key(key, secret);
    state = NET_HOSTING; answers = online_answer; knock_asked = 0;
    return 1;
}
int net_host_many(const char* name, int how_many, NetAnswer answer) { if (!net_host(name)) return 0; most = SDL_clamp(how_many, 1, NET_PEERS); answers = answer; return 1; }
/* Game Center has connected the two already. The one who joins asks for the key as on the local network, and everything after that is the same. */
static const struct sockaddr_in center_way = {.sin_family = AF_INET, .sin_port = 1, .sin_addr.s_addr = 1};     /* stands for the other one, and is never sent to */
int net_host_center(const char* name) {
    net_close();
    plain_name(own_name, name); dice(secret, KEY); crypto_x25519_public_key(key, secret);
    by_center = 1; state = NET_HOSTING; answers = online_answer; heard = net_ms();
    return 1;
}
int net_join_center(void) { net_close(); by_center = keyless = 1; state = NET_JOINING; heard = net_ms(); hello_at = 0; return 1; }
static void ask_for_key(void) { uint8_t p[ASK_SIZE] = {0}; head(p, ASK); put(0, &center_way, p, sizeof p); hello_at = net_ms(); }
static void say_hello(void) {
    uint8_t p[HELLO_SIZE], shared[KEY], k[KEY];
    if (!common(shared, their_key)) return;
    mix_keys(k, "mkd hello 1", shared, 0, their_key, key, 0);
    seal(p, HELLO, key, k, greeting); for (int i = 0; i < NET_WAYS; i++) if (ways[i].sin_port) put(0, &ways[i], p, sizeof p);
    hello_at = net_ms();
}
static int join(const struct sockaddr_in to[NET_WAYS], const uint8_t host[KEY]) {
    if (!open_socket(0)) return 0;
    memcpy(ways, to, sizeof ways);
    memcpy(their_key, host, KEY); dice(secret, KEY); crypto_x25519_public_key(key, secret);
    state = NET_JOINING; heard = net_ms();
    say_hello();
    return 1;
}
int net_needs_tailscale(void) { for (int i = 0; i < NET_WAYS; i++) if (ways[i].sin_port && tailnet_is(ways[i].sin_addr.s_addr)) return 1; return 0; }
void net_greeting(const uint8_t mine[NET_HELLO]) { memcpy(greeting, mine, NET_HELLO); }
int net_join(const char* code) {
    uint8_t b[INVITE + 1]; struct sockaddr_in to[NET_WAYS] = {0};
    if (!read_invite(code, b)) return 0;
    for (int i = 0; i < NET_WAYS; i++) { to[i].sin_family = AF_INET; memcpy(&to[i].sin_addr, b + i * 6, 4); memcpy(&to[i].sin_port, b + i * 6 + 4, 2); }
    if (!join(to, b + INVITE_KEY)) return 0;
    if (b[INVITE] & WANTS_REPLY) { by_reply = 1; outside_since = net_ms(); }
    return 1;
}

/* Where a player with a new key goes: a place that is free, or else one whose player never said anything more. In a match the last one to come counts, until something was said. */
static Peer* place(void) {
    for (int i = 0; i < most; i++) if (peers[i].is == FREE) return &peers[i];
    for (int i = 0; i < most; i++) if (peers[i].is == ANSWERED && (most == 1 || net_ms() - peers[i].heard > 3000)) return &peers[i];
    return 0;
}
static void got_hello(const uint8_t* p, const struct sockaddr_in* from) {
    static uint64_t second; static int count;
    uint8_t es[KEY], ee[KEY], k[KEY], once[KEY], fresh[KEY], theirs[NET_HELLO], answer[NET_HELLO] = {0}, welcome[HELLO_SIZE];
    for (int i = 0; i < most; i++) if (peers[i].is && memcmp(p + HEAD, peers[i].key, KEY) == 0) {      /* the answer got lost */
        if (peers[i].is == ANSWERED) peers[i].at = *from, peers[i].ours = asked_at;
        put(asked_at, from, peers[i].welcome, HELLO_SIZE); return;
    }
    if (state != NET_HOSTING) return;
    if (net_ms() / 1000 != second) second = net_ms() / 1000, count = 0;
    if (++count > 20) return;               /* opening one takes a moment, and strangers may send any number */
    if (!common(es, p + HEAD)) return;
    mix_keys(k, "mkd hello 1", es, 0, key, p + HEAD, 0);
    if (!unseal(p, k, theirs)) return;
    Peer* who = place();
    int stays = answers(theirs, answer, who ? (int)(who - peers) : -1) && who;
    dice(once, KEY); crypto_x25519_public_key(fresh, once); crypto_x25519(ee, once, p + HEAD);
    mix_keys(k, "mkd welcome 1", es, 0, key, p + HEAD, fresh);      /* the one who joins needs only what it has to open this; the match's own keys take both */
    seal(welcome, WELCOME, fresh, k, answer);
    if (stays) {
        mix_keys(who->sending.key, "mkd host 1", es, ee, key, p + HEAD, fresh); mix_keys(who->receiving.key, "mkd guest 1", es, ee, key, p + HEAD, fresh);
        memcpy(who->key, p + HEAD, KEY); memcpy(who->welcome, welcome, HELLO_SIZE); who->is = ANSWERED; begin_match(who, from);
    }
    crypto_wipe(once, KEY); crypto_wipe(ee, KEY); crypto_wipe(es, KEY); crypto_wipe(k, KEY);
    put(asked_at, from, welcome, sizeof welcome);
}
static void got_welcome(const uint8_t* p, const struct sockaddr_in* from) {
    uint8_t es[KEY], ee[KEY], k[KEY], answer[NET_HELLO];
    if (state != NET_JOINING || keyless || !common(es, their_key) || !common(ee, p + HEAD)) return;
    mix_keys(k, "mkd welcome 1", es, 0, their_key, key, p + HEAD);
    if (!unseal(p, k, answer)) return;
    Peer* host = &peers[0];
    mix_keys(host->sending.key, "mkd guest 1", es, ee, their_key, key, p + HEAD); mix_keys(host->receiving.key, "mkd host 1", es, ee, their_key, key, p + HEAD);
    crypto_wipe(secret, KEY); crypto_wipe(ee, KEY); crypto_wipe(es, KEY);
    begin_match(host, from); host->is = TOGETHER; state = NET_TOGETHER;
    online_answered(answer);
}

/* ---- the local network ---- */
static int near_us(uint32_t ip) {        /* only neighbours are told who hosts here, and with which key */
    uint32_t a = ntohl(ip);
    return a >> 24 == 10 || a >> 24 == 127 || a >> 20 == 0xAC1 || a >> 16 == 0xC0A8 || a >> 16 == 0xA9FE;
}
/* The same for the player's Tailscale network: it came through the program next to us, or to our own address there. A stranger on a mobile network can have such an address too. */
static int far_us(uint32_t from) {
    static uint32_t own; static uint64_t looked; char a[16];
    if (!tailnet_is(from)) return 0;
    if (tailnet_door() && asked_at == 0) return 1;
    if (looked == 0 || net_ms() - looked > 5000) { looked = net_ms() + 1; if (!net_tailscale_address(a) || inet_pton(AF_INET, a, &own) != 1) own = 0; }
    return own && asked_at == own;
}
static void ask_each(const uint8_t* p, int n);
static int there(int i) {       /* when is never 0 for one that is: net_ms counts from the start of the program */
    return found[i].when && net_ms() - found[i].when <= 4000; }
void net_look(void) {
    uint8_t p[ASK_SIZE] = {0};
    if (state != NET_OFF) return;
    if (out == NO_SOCKET && !open_socket(NET_PORT) && !open_socket(0)) return;        /* the known port, since a host far away announces itself there */
    head(p, ASK);
    struct sockaddr_in all = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_BROADCAST)};
    for (int i = 0; i < 4 && !getenv("MKD_NO_BROADCAST"); i++) {       /* for tests: as on an iPhone */
        all.sin_port = htons((uint16_t)(NET_PORT + i)); all.sin_addr.s_addr = htonl(INADDR_BROADCAST); really(0, &all, p, sizeof p);
        all.sin_addr.s_addr = htonl(INADDR_LOOPBACK); really(0, &all, p, sizeof p);
#ifndef _WIN32
        struct ifaddrs* list; if (getifaddrs(&list)) continue;       /* each network's own address for everyone: the general one takes only one way out */
        for (struct ifaddrs* a = list; a; a = a->ifa_next) if (a->ifa_addr && a->ifa_addr->sa_family == AF_INET && a->ifa_flags & IFF_BROADCAST && a->ifa_broadaddr) { all.sin_addr = ((struct sockaddr_in*)a->ifa_broadaddr)->sin_addr; really(0, &all, p, sizeof p); }
        freeifaddrs(list);
#endif
    }
    ask_each(p, sizeof p);
    static uint64_t far_at; if (net_ms() - far_at > 2000) { far_at = net_ms(); everyone_far(p, sizeof p); }
    for (int i = 0; i < NET_FOUND; i++) if (there(i) && !getenv("MKD_NO_ASK_AGAIN")) really(0, &found[i].at, p, sizeof p);     /* who has answered is asked alone, or would come and go in the list where only ask_each works */
}
/* Apple lets a program on a TV, an iPhone or an iPad neither send to everyone nor always hear what is sent to everyone, so now and then each neighbour is asked by itself. */
static void ask_each(const uint8_t* p, int n) {
    static uint64_t last; char own[16]; struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(NET_PORT)};
    if ((last && net_ms() - last < 5000) || !net_own_address(own) || inet_pton(AF_INET, own, &a.sin_addr) != 1 || !near_us(a.sin_addr.s_addr)) return;
    uint32_t us = ntohl(a.sin_addr.s_addr);
    last = net_ms();
    for (uint32_t i = 1; i < 255; i++) if ((us & 255) != i) { a.sin_addr.s_addr = htonl((us & ~255u) | i); really(0, &a, p, n); }
}
static void here(uint8_t p[ASK_SIZE]) { memset(p, 0, ASK_SIZE); head(p, HERE); memcpy(p + HEAD, key, KEY); memcpy(p + HEAD + KEY, own_name, NET_NAME); }
static void announce(void) {        /* a phone with Tailscale's app can ask nobody there, as it does not know who there is: so the host speaks first */
    static uint64_t last; uint8_t p[ASK_SIZE];
    if (tailnet_door() == 0 || net_ms() - last < 1500) return;
    last = net_ms(); here(p); everyone_far(p, sizeof p);
}
static void got_ask(const struct sockaddr_in* from) {
    static uint64_t second; static int count;
    uint8_t p[ASK_SIZE];
    if (state != NET_HOSTING || !(by_center || near_us(from->sin_addr.s_addr) || far_us(from->sin_addr.s_addr))) return;
    if (net_ms() / 1000 != second) second = net_ms() / 1000, count = 0;
    if (++count > 50) return;
    here(p); put(asked_at, from, p, sizeof p);
}
static void got_here(const uint8_t* p, const struct sockaddr_in* from) {
    int at = -1;
    char name[NET_NAME + 1] = {0};
    if (by_center) {
        if (!keyless) return;
        memcpy(their_key, p + HEAD, KEY); dice(secret, KEY); crypto_x25519_public_key(key, secret); keyless = 0;
        memset(ways, 0, sizeof ways); ways[0] = center_way; say_hello();
        return;
    }
    if (state != NET_OFF || !(near_us(from->sin_addr.s_addr) || far_us(from->sin_addr.s_addr))) return;
    for (int i = 0; i < NET_FOUND && at < 0; i++) if (found[i].when && memcmp(found[i].key, p + HEAD, KEY) == 0) at = i;       /* the same one by another way */
    for (int i = 0; i < NET_FOUND && at < 0; i++) if (found[i].when == 0 || !there(i)) at = i, found[i].when = 0;
    if (at < 0) return;
    if (found[at].when == 0 || net_ms() - found[at].there > 2000 || (tailnet_is(found[at].at.sin_addr.s_addr) && !tailnet_is(from->sin_addr.s_addr))) found[at].at = *from;       /* another way to it, if the first one no longer works or this one is shorter */
    if (found[at].at.sin_addr.s_addr == from->sin_addr.s_addr && found[at].at.sin_port == from->sin_port) found[at].there = net_ms();
    memcpy(found[at].key, p + HEAD, KEY); memcpy(name, p + HEAD + KEY, NET_NAME); plain_name(found[at].name, name); found[at].when = net_ms();
}
int net_found(int i, char name[NET_NAME]) { if (i < 0 || i >= NET_FOUND || !there(i)) return 0; memcpy(name, found[i].name, NET_NAME); return 1; }
int net_found_far(int i) { return i >= 0 && i < NET_FOUND && there(i) && tailnet_is(found[i].at.sin_addr.s_addr); }
int net_join_found(int i) { struct sockaddr_in to[NET_WAYS] = {0}; if (i < 0 || i >= NET_FOUND || !there(i)) return 0; to[0] = found[i].at; return join(to, found[i].key); }

/* ---- together ---- */
static int known_size(int size) { return size == NET_PLAIN || size == NET_WIDE; }
void net_send_to(int i, const uint8_t* plain, int size) {
    uint8_t p[WIDE_SIZE], nonce[NONCE] = {0};
    if (!net_peer(i) || !known_size(size)) return;
    Peer* to = &peers[i];
    head(p, DATA); put64(p + HEAD, ++to->sent); put64(nonce, to->sent);
    crypto_aead_lock(p + HEAD + 8 + MAC, p + HEAD + 8, to->sending.key, nonce, p, HEAD + 8, plain, (size_t)size);
    put(to->ours, &to->at, p, HEAD + 8 + MAC + size);
}
void net_send(const uint8_t plain[NET_PLAIN]) { if (state == NET_TOGETHER) net_send_to(0, plain, NET_PLAIN); }
/* Nothing in a packet says whose it is: the key does that opens it. The one who was heard last from that address is tried first, as almost always it is his. */
static int opens(Peer* who, const uint8_t* p, int size, const struct sockaddr_in* from, uint8_t* plain) {
    uint64_t n = get64(p + HEAD);
    uint8_t nonce[NONCE] = {0};
    if (who->is == FREE || n == 0) return 0;
    if (n <= who->newest && (who->newest - n >= 64 || who->seen >> (who->newest - n) & 1)) return 0;
    put64(nonce, n);
    if (crypto_aead_unlock(plain, p + HEAD + 8, who->receiving.key, nonce, p, HEAD + 8, p + HEAD + 8 + MAC, (size_t)size)) return 0;
    if (n > who->newest) { who->seen = n - who->newest >= 64 ? 1 : who->seen << (n - who->newest) | 1; who->newest = n; who->at = *from; who->ours = asked_at; } else who->seen |= 1ull << (who->newest - n);
    who->is = TOGETHER; who->heard = net_ms(); if (most == 1) state = NET_TOGETHER;
    return 1;
}
static int got_data(const uint8_t* p, int size, const struct sockaddr_in* from, uint8_t* plain) {     /* -> whose it is, from 1 */
    int first = -1;
    if (state != NET_TOGETHER && state != NET_HOSTING) return 0;
    for (int i = 0; i < most && first < 0; i++) if (peers[i].is && peers[i].at.sin_addr.s_addr == from->sin_addr.s_addr && peers[i].at.sin_port == from->sin_port) first = i;
    if (first >= 0 && opens(&peers[first], p, size, from, plain)) return first + 1;
    for (int i = 0; i < most; i++) if (i != first && opens(&peers[i], p, size, from, plain)) return i + 1;
    return 0;
}
int net_receive(uint8_t plain[NET_PLAIN]) {
    uint8_t p[NET_WIDE]; int size;
    while (net_receive_from(p, &size)) if (size == NET_PLAIN) { memcpy(plain, p, NET_PLAIN); return 1; }
    return 0;
}
int net_receive_from(uint8_t plain[NET_WIDE], int* got) {
    uint8_t all[VIA + MOST];
    struct sockaddr_in from = {0};
    if (out == NO_SOCKET && !by_center) return 0;
    late_ones();
    if (state == NET_HOSTING) { show_door(); announce(); knocks(); }
    if (by_reply && (state == NET_HOSTING || state == NET_JOINING)) ask_outside();
    if (state == NET_JOINING && net_ms() - hello_at > 250) { if (keyless) ask_for_key(); else say_hello(); }
    for (int guard = 0; guard < 500; guard++) {
        uint8_t* p = all;
        int size = by_center ? center_receive(all, sizeof all) : udp_receive(out, all, sizeof all, &from, &asked_at);
        if (by_center) { if (size < 0) return 0; from = center_way; asked_at = 0; }
        if (size < 0) {
#ifdef _WIN32
            if (WSAGetLastError() == WSAEMSGSIZE) continue;
#else
            if (errno == EINTR || errno == ECONNREFUSED) continue;
            if ((errno == ENOTCONN || errno == EBADF) && socket_again()) outside_asked = 0;
#endif
            return 0;
        }
        if (!by_center && size > VIA && tailnet_door() && from.sin_addr.s_addr == htonl(INADDR_LOOPBACK) && ntohs(from.sin_port) == tailnet_door()) {
            memcpy(&from.sin_addr, p, 4); memcpy(&from.sin_port, p + 4, 2); p += VIA; size -= VIA; asked_at = 0;
            if (!tailnet_is(from.sin_addr.s_addr)) continue;
        } else if (!by_center && size > VIA && made_up_nat() && from.sin_addr.s_addr == htonl(INADDR_LOOPBACK) && ntohs(from.sin_port) == made_up_nat()) { memcpy(&from.sin_addr, p, 4); memcpy(&from.sin_port, p + 4, 2); p += VIA; size -= VIA; asked_at = 0; }
        if (!by_center && told_outside(p, size, &from)) continue;
        if (size < HEAD || p[0] != 'M' || p[1] != 'K' || p[2] != 'D') continue;
        if (p[3] == DATA && (size == DATA_SIZE || size == WIDE_SIZE)) { int who = got_data(p, *got = size - (HEAD + 8 + MAC), &from, plain); if (who) return who; }
        else if (p[3] == HELLO && size == HELLO_SIZE) got_hello(p, &from);
        else if (p[3] == WELCOME && size == HELLO_SIZE) got_welcome(p, &from);
        else if (p[3] == KNOCK && size == ASK_SIZE) { if (by_reply && state == NET_JOINING && from.sin_addr.s_addr == ways[0].sin_addr.s_addr) ways[0].sin_port = from.sin_port; }        /* the host's router took another port than the invite says */
        else if (p[3] == ASK && size == ASK_SIZE) got_ask(&from);
        else if (p[3] == HERE && size == ASK_SIZE) got_here(p, &from);
        if (out == NO_SOCKET && !by_center) return 0;
    }
    return 0;
}
