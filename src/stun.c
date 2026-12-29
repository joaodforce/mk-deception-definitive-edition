/* See stun.h. MKD_STUN=address:port,address:port has other servers asked, for tests. */
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netdb.h>
#endif
#include "host_data.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "stun.h"

static const uint8_t cookie[4] = {0x21, 0x12, 0xA4, 0x42};
void stun_ask(uint8_t p[STUN_ASK], const uint8_t id[STUN_ID]) { memset(p, 0, STUN_ASK); p[1] = 1; memcpy(p + 4, cookie, 4); memcpy(p + 8, id, STUN_ID); }
int stun_read(const uint8_t* a, int n, const uint8_t id[STUN_ID], struct sockaddr_in* outside) {
    if (n < STUN_ASK || a[0] != 1 || a[1] != 1 || memcmp(a + 4, cookie, 4) || memcmp(a + 8, id, STUN_ID)) return 0;
    for (int at = STUN_ASK; at + 12 <= n; at += 4 + (((a[at + 2] << 8 | a[at + 3]) + 3) & ~3))
        if (a[at] == 0 && a[at + 1] == 0x20 && a[at + 3] == 8 && a[at + 5] == 1) {      /* XOR-MAPPED-ADDRESS, IPv4 */
            uint8_t port[2] = {a[at + 6] ^ cookie[0], a[at + 7] ^ cookie[1]}, ip[4];
            for (int i = 0; i < 4; i++) ip[i] = a[at + 8 + i] ^ cookie[i];
            memset(outside, 0, sizeof *outside); outside->sin_family = AF_INET; memcpy(&outside->sin_port, port, 2); memcpy(&outside->sin_addr, ip, 4);
            return outside->sin_port != 0;
        }
    return 0;
}

static struct sockaddr_in server[STUN_SERVERS];
static SDL_AtomicInt known, looking;
static int SDLCALL look(void* unused) {
    static const char* const names[STUN_SERVERS][2] = {{"stun.l.google.com", "19302"}, {"stun.cloudflare.com", "3478"}};      /* two owners, so that both seeing the same port means something */
    int n = 0;
    for (int i = 0; i < STUN_SERVERS; i++) {
        struct addrinfo hints = {.ai_family = AF_INET, .ai_socktype = SOCK_DGRAM}, *all = 0;
        if (getaddrinfo(names[i][0], names[i][1], &hints, &all)) continue;
        if (all && all->ai_addrlen == sizeof server[0]) memcpy(&server[n++], all->ai_addr, sizeof server[0]);
        freeaddrinfo(all);
    }
    SDL_SetAtomicInt(&known, n); SDL_SetAtomicInt(&looking, 0);
    return 0;
}
int stun_servers(struct sockaddr_in to[STUN_SERVERS]) {
    const char *test = getenv("MKD_STUN"), *router = getenv("MKD_ROUTER"); static Uint64 tried;
    int n = SDL_GetAtomicInt(&known);
    if (test && n == 0) {
        unsigned a, b, c, d, port; const char* p = test;
        while (p && n < STUN_SERVERS && sscanf(p, "%u.%u.%u.%u:%u", &a, &b, &c, &d, &port) == 5) {
            server[n++] = (struct sockaddr_in){.sin_family = AF_INET, .sin_port = htons((uint16_t)port), .sin_addr.s_addr = htonl(a << 24 | b << 16 | c << 8 | d)};
            if ((p = strchr(p, ','))) p++;
        }
        SDL_SetAtomicInt(&known, n);
    }
    if (n == 0 && !test && !(router && !strcmp(router, "none")) && (tried == 0 || SDL_GetTicks() - tried > 3000) && SDL_CompareAndSwapAtomicInt(&looking, 0, 1)) {
        tried = SDL_GetTicks() + 1;
        SDL_Thread* t = SDL_CreateThread(look, "stun", 0);
        if (t) SDL_DetachThread(t); else SDL_SetAtomicInt(&looking, 0);
    }
    memcpy(to, server, (size_t)n * sizeof *to);
    return n;
}
