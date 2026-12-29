#ifndef MKD_STUN_H
#define MKD_STUN_H
#include "udp.h"
/* Asks a public server how this home looks from outside (STUN, RFC 5389). */
enum { STUN_SERVERS = 2, STUN_ASK = 20, STUN_ID = 12 };
int stun_servers(struct sockaddr_in to[STUN_SERVERS]);      /* looked up beside the game: how many are known by now */
void stun_ask(uint8_t p[STUN_ASK], const uint8_t id[STUN_ID]);
int stun_read(const uint8_t* p, int n, const uint8_t id[STUN_ID], struct sockaddr_in* outside);       /* 0: not the answer to that */
#endif
