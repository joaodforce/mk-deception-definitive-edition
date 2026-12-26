/* Which Game Center there is, and the one for tests: MKD_CENTER=host or guest, two programs on this computer that have already found each other. */
#include "host_data.h"
#include <SDL3/SDL.h>
#include <string.h>
#include "center.h"
#include "udp.h"
#ifndef _WIN32
#include <fcntl.h>
#include <unistd.h>
#endif

enum { TEST_PORT = 26204 };
static int test_side(void) { const char* t = SDL_getenv("MKD_CENTER"); return t == 0 ? 0 : !strcmp(t, "host") ? CENTER_HOST : !strcmp(t, "guest") ? CENTER_GUEST : 0; }

#ifndef _WIN32
static int line = -1, started, accepted, invites;
static struct sockaddr_in end_of(int side) { return (struct sockaddr_in){.sin_family = AF_INET, .sin_port = htons((uint16_t)(TEST_PORT + side)), .sin_addr.s_addr = htonl(INADDR_LOOPBACK)}; }
static void test_open(void) {
    struct sockaddr_in a = end_of(test_side());
    if (line >= 0) return;
    line = socket(AF_INET, SOCK_DGRAM, 0);
    fcntl(line, F_SETFL, O_NONBLOCK);
    if (bind(line, (struct sockaddr*)&a, sizeof a)) { close(line); line = -1; }
}
#define TEST(what, otherwise) if (test_side()) { what; } otherwise
#else
#define TEST(what, otherwise) otherwise
#endif
#ifdef MKD_GAMECENTER
static int real(void) { return SDL_getenv("MKD_SAVES") == 0 || SDL_getenv("MKD_CENTER_TEST"); }       /* saves in a folder of their own are a test's, which leaves the player's account alone */
#define APPLE(what, none) if (real()) { what; } none
#else
#define APPLE(what, none) none
#endif

void center_start(int asked) { TEST((void)asked; started = 1; return, ) APPLE(apple_center_start(asked), ) }
int center_state(void) { TEST(return started ? CENTER_ON : CENTER_OFF, ) APPLE(return apple_center_state(), return CENTER_NONE;) }
const char* center_why(void) { APPLE(return apple_center_why(), return 0;) }
int center_invite(void) { TEST(test_open(); invites = 1; return line >= 0, ) APPLE(return apple_center_invite(), return 0;) }
int center_invited(void) { TEST(return test_side() == CENTER_GUEST && !accepted, ) APPLE(return apple_center_invited(), return 0;) }
void center_accept(void) { TEST(test_open(); accepted = invites = 1; return, ) APPLE(apple_center_accept(), ) }
int center_connecting(void) { TEST(return 0, ) APPLE(return apple_center_connecting(), return 0;) }
int center_found(void) { TEST(if (!invites) return 0; invites = 0; return test_side(), ) APPLE(return apple_center_found(), return 0;) }
void center_send(const void* p, int n) { TEST(struct sockaddr_in to = end_of(3 - test_side()); sendto(line, p, (size_t)n, 0, (struct sockaddr*)&to, sizeof to); return, ) APPLE(apple_center_send(p, n), ) }
int center_receive(void* p, int room) { TEST(return (int)recv(line, p, (size_t)room, 0), ) APPLE(return apple_center_receive(p, room), return -1;) }
int center_gone(void) { TEST(return line < 0, ) APPLE(return apple_center_gone(), return 1;) }
void center_leave(void) { TEST(if (line >= 0) close(line); line = -1; return, ) APPLE(apple_center_leave(), ) }
