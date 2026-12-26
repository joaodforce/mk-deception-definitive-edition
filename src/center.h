#ifndef MKD_CENTER_H
#define MKD_CENTER_H
#include <stddef.h>
/* Apple's Game Center: one player invites a friend, the friend accepts, and Apple connects the two. It then carries net.c's packets,
   encrypted as ever. Only in builds made with MKD_GAMECENTER=1, because the app must be signed for it and registered with Apple. */
enum { CENTER_NONE /* not in this build */, CENTER_OFF /* never asked for here */, CENTER_STARTING, CENTER_ASKING /* Apple wants the player to sign in */, CENTER_ON, CENTER_FAILED };
enum { CENTER_NOTHING, CENTER_HOST, CENTER_GUEST, CENTER_MOST = 256 };
void center_start(int asked);       /* asked: the player chose it; else only if it worked here before */
int center_state(void);
const char* center_why(void);       /* what Apple said when it failed */
int center_invite(void);            /* shows Apple's list of friends; 0: not possible now */
int center_invited(void);           /* the player has accepted an invitation, and center_accept was not called yet */
void center_accept(void);           /* connects to the one who sent it */
int center_connecting(void);        /* since center_accept, or the friend's yes, until center_found */
int center_found(void);             /* CENTER_HOST for the one who invited, CENTER_GUEST for the friend: the two are connected. Says it once */
void center_send(const void* p, int n);
int center_receive(void* p, int room);      /* -1: nothing more */
int center_gone(void);              /* the other one is no longer connected, and all that came has been read */
void center_leave(void);
#ifdef MKD_GAMECENTER
void apple_center_start(int asked), apple_center_accept(void), apple_center_send(const void* p, int n), apple_center_leave(void);
int apple_center_state(void), apple_center_invite(void), apple_center_invited(void), apple_center_connecting(void), apple_center_found(void), apple_center_receive(void* p, int room), apple_center_gone(void);
const char* apple_center_why(void);
#endif
#endif
