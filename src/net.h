#ifndef MKD_NET_H
#define MKD_NET_H
#include <stddef.h>
#include <stdint.h>
/* The line between two players: straight from one computer to the other, encrypted, and closed to anyone without the invite. */
enum { NET_PORT = 26004, NET_PLAIN = 96, NET_WIDE = 288, NET_PEERS = 7, NET_HELLO = 64, NET_CODE = 92, NET_WAYS = 3, NET_FOUND = 8, NET_NAME = 16 };
enum { NET_OFF, NET_HOSTING, NET_JOINING, NET_TOGETHER };

int net_host(const char* name);                     /* waits for one player; 0: no port to be had */
int net_port(void);                                 /* the one the host listens at */
int net_invite(const char address[NET_WAYS][16], char out[NET_CODE]);   /* the code to hand over, with the addresses to try; some may be empty */
int net_needs_tailscale(void);                      /* the host who is asked gave an address there */
int net_join(const char* code);                     /* 0: this is not an invite */
void net_look(void);                                /* asks the local network who is hosting; again and again while the list is shown */
int net_found(int i, char name[NET_NAME]);          /* i below NET_FOUND, the same for as long as that host is there; 0: nobody */
int net_join_found(int i);
int net_host_center(const char* name);              /* the same two for players whom Game Center has connected (center.h) */
int net_join_center(void);
int net_by_center(void);
void net_close(void);
int net_state(void);

/* Before they are together each side has 64 bytes to say. The host is given the other's, and answers. */
void net_greeting(const uint8_t mine[NET_HELLO]);   /* the joining side's */
/* who: the place that player gets, or -1 when there is none. 0: does not stay */
typedef int (*NetAnswer)(const uint8_t theirs[NET_HELLO], uint8_t answer[NET_HELLO], int who);
extern int online_answer(const uint8_t theirs[NET_HELLO], uint8_t answer[NET_HELLO], int who);      /* online.c, for the host */
extern void online_answered(const uint8_t answer[NET_HELLO]);                               /* and for the one who joins */

int net_receive(uint8_t plain[NET_PLAIN]);          /* once per picture until it says 0; also does what the line needs */
void net_send(const uint8_t plain[NET_PLAIN]);
uint64_t net_heard(void);                           /* ms since the other was last heard */
/* The same for the host of a race, who goes on hosting while others are already there. Each has a place from 0 to NET_PEERS - 1; for whoever joins, the host is 0. */
int net_host_many(const char* name, int how_many, NetAnswer answer);
int net_receive_from(uint8_t plain[NET_WIDE], int* size);       /* -> whose it is, from 1 */
void net_send_to(int who, const uint8_t* plain, int size);      /* NET_PLAIN or NET_WIDE, and nothing between */
int net_peer(int who);                              /* is there, and has said something */
uint64_t net_peer_heard(int who);
void net_drop(int who);
void net_random(void* to, size_t n);              /* from the system: nobody can guess it */
uint64_t net_ns(void), net_ms(void);                /* the time, for everything about the line */
int net_own_address(char out[16]);                  /* on the local network */
int net_tailscale_address(char out[16]);            /* if the player has it running */
#endif
