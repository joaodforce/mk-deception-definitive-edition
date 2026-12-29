#ifndef MKD_NOTICE_H
#define MKD_NOTICE_H
typedef struct Notice { const char *title, *text; int bad, fresh; float part; /* 0 to 1 of a line that fills, or below 0 */ } Notice;
int lobby_notice(Notice* n);        /* lobby.c: what its page has to tell now; 0: nothing */
unsigned int notice_before_leaving(unsigned int pressed, int user);
void notice_draw(void);
#endif
