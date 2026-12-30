#ifndef MKD_ONLINE_H
#define MKD_ONLINE_H
/* Two players' games as one, over net.h. */
enum { ONLINE_PLACE = 0xF000 };        /* all four directions at once: the rest of the buttons is a place on the chess board that was clicked */
enum { ONLINE_KEYS = 16, ONLINE_FOUND = 8 };
enum { ONLINE_VERSUS, ONLINE_PUZZLE, ONLINE_CHESS, ONLINE_MODES, ONLINE_RACE = ONLINE_MODES /* Motor Kombat, for more than two: src/motornet.c */ };
int online_host(int mode, const char* name);            /* 0: not possible, online_said() tells why */
int online_join(const char* invite, const char* name);  /* an invite, or 0 for the first one found on the local network, once there is one */
void online_leave(void);
int online_on(void);            /* 1 while the two play; then every tick is made by online_step */
const char* online_name(int player);     /* 0 or 1: the profile's name, or PLAYER 1 or 2 without one */
int online_replays(void);       /* these ticks were played before, with a wrong guess */
int online_me(void);            /* which of the two is at this computer: 0 or 1 */
int online_busy(void);          /* also while one waits for the other */
void online_point(int place);   /* sends one with the next buttons */
int online_pointed(int pad);    /* the one in this tick's buttons, or -1 */
void online_wait(void);         /* once per picture while online_busy and not online_on */
int online_step(unsigned int buttons);      /* with what the player here holds; 0: no tick now, the other one is behind */
void online_look(void);         /* once per tick while a list of who hosts on the local network is shown */
int online_found(int i, char name[16]);     /* i below ONLINE_FOUND; 0: nobody */
int online_found_far(int i);     /* on the Tailscale network */
int online_join_found(int i, const char* name);
int online_join_copied(const char* name);   /* with the invite that was copied last, in any program */
enum { REACH_ASKING, REACH_ALL, REACH_BY_HAND, REACH_NEAR, REACH_TAILNET };
int online_host_center(int mode, const char* name);     /* with the one whom Game Center has connected */
int online_join_center(const char* name);
int online_by_center(void);
int online_reach(void);         /* who can come in while hosting: not known yet; everybody with the invite; only after the player opened the port on the router; only this network; the players on the Tailscale network */
int online_invite(char code[92]);       /* NET_CODE */
void online_end(void);          /* before the program ends */
int online_copy_invite(void);   /* for the other to be sent; 0: not possible here */
int online_copy_text(const char* text);     /* 0: the system did not take it */
int online_trying(void);        /* seconds since it began to look for the host; -1: it does not */
/* TRY WITHOUT ROUTER: the other's game answers the invite with a reply code, which the host pastes (net.h) */
int online_can_reply(void);     /* the host's router did not open the way, and this has not been chosen yet */
void online_by_reply(void);
int online_wants_reply(void);   /* the one who hosts chose it, here or there */
int online_outside(void);       /* as net_outside */
int online_copy_reply(int again);           /* the guest's: 0 none yet, 1 copied, 2 copied and another one than before, 3 the same as before; again: copies that too */
const char* online_paste_reply(void);       /* the host's; 0, or what is wrong with it */
int online_knocking(void);      /* as net_knocking */
int online_waits_for_answer(void);  /* joining, not hosting */
void online_quiet(void);        /* forget why the last match ended */
const char* online_said(void);  /* why the last match ended or did not begin; 0: nothing to say */
int online_ended(void);          /* what online_said tells is about 1: a match that had begun, 2: a room for a race */
void online_ended_room(void);
unsigned long long online_since(void);      /* milliseconds of this match */
void online_report(void);
int online_again(const char* file);      /* for tests: plays a match from src/diary.c */
void online_say(const char* what);   /* motornet.c's part of online_said */
void online_opened(void);       /* it hosts now: others are to get in */

/* main.c: one tick with both players' buttons */
extern void online_tick(const unsigned int buttons[2]);

/* flow.c: the game's side */
typedef struct OnlineRules { unsigned char rounds, puzzle_rounds, seconds, damage, blood, traps, extras, dark; } OnlineRules;
void flow_rules(OnlineRules* r);                /* as set here */
int flow_rules_good(const OnlineRules* r);      /* could these have been set in the menu? */
void flow_keys(unsigned char keys[ONLINE_KEYS]);                /* which button does what for the player here: 1 to 16 each, 0 for none */
void flow_online(int mode, const OnlineRules* r, unsigned int seed, const unsigned char keys[2][ONLINE_KEYS]);
void flow_online_over(void);
int flow_online_left(void);     /* a player chose to leave for the main menu, or the like: 1 or 2, or 3 if nobody did */
void flow_leaves(int player);   /* 0 or 1 is about to */
int flow_moving(void);          /* the next tick begins with another screen */
int flow_can_guess(void);       /* going back is cheap here and changes nothing outside the game: a fight, not a menu */
/* lobby.c: the page behind MK ONLINE */
void lobby_step(void);          /* between ticks while the page is shown */
int lobby_left(void);
void save_shut(int on);         /* savefile.c: nothing is read or written meanwhile */
#endif
