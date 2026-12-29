/* net.c for one of the two players in attack.c: SIDE is host_ or guest_. Its packets go through attack.c instead of the network. */
#define JOIN2(a, b) a##b
#define JOIN(a, b) JOIN2(a, b)
#define N(x) JOIN(SIDE, x)
#define net_host N(net_host)
#define net_port N(net_port)
#define net_invite N(net_invite)
#define net_join N(net_join)
#define net_look N(net_look)
#define net_found N(net_found)
#define net_join_found N(net_join_found)
#define net_close N(net_close)
#define net_state N(net_state)
#define net_greeting N(net_greeting)
#define net_receive N(net_receive)
#define net_send N(net_send)
#define net_heard N(net_heard)
#define net_host_many N(net_host_many)
#define net_receive_from N(net_receive_from)
#define net_send_to N(net_send_to)
#define net_peer N(net_peer)
#define net_peer_heard N(net_peer_heard)
#define net_drop N(net_drop)
#define net_ns N(net_ns)
#define net_random N(net_random)
#define net_needs_tailscale N(net_needs_tailscale)
#define net_ms N(net_ms)
#define net_by_reply N(net_by_reply)
#define net_wants_reply N(net_wants_reply)
#define net_outside N(net_outside)
#define net_reply N(net_reply)
#define net_take_reply N(net_take_reply)
#define net_knocking N(net_knocking)
#define net_away N(net_away)
#define net_found_far N(net_found_far)
#define net_own_address N(net_own_address)
#define net_tailscale_address N(net_tailscale_address)
#define online_answer N(online_answer)
#define online_answered N(online_answered)
#include <sys/types.h>
#include <sys/socket.h>
extern ssize_t test_send(int host, const struct sockaddr* to, const void* p, size_t n);
extern ssize_t test_receive(int host, void* p, size_t n, struct sockaddr* from);
#include "../../src/udp.h"
#define udp_prepare(s) (void)(s)
#define udp_send(s, from, to, p, n) test_send(IS_HOST, (const struct sockaddr*)(to), p, n)
#define udp_receive(s, p, n, from, at) (int)test_receive(IS_HOST, p, n, (struct sockaddr*)(from))
#include "../../src/tailnet.h"
#define tailnet_door() 0
#include "../../src/center.h"
#define center_send(p, n) (void)0
#define center_receive(p, n) (-1)
#define center_gone() 1
#define center_leave() (void)0
#define net_host_center N(net_host_center)
#define net_join_center N(net_join_center)
#define net_by_center N(net_by_center)
#define tailnet_is(a) (SDL_Swap32BE(a) >> 22 == (100 << 2 | 1))
#include "../../src/net.c"
