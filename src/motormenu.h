/* The screen where one picks the track and the driver for Motor Kombat (src/motormenu.cpp). */
#ifndef MKD_MOTORMENU_H
#define MKD_MOTORMENU_H
#include "platform/main_jump.h"
float p_motor_select(void);
void motor_online_buttons(unsigned int held[4]);     /* where a race online is being put together, before the game sees them */
/* The track that is marked, seen as it is while one chooses. motor_tracks_between: between two ticks, when no process runs. */
void motor_tracks_between(void), motor_tracks_forget(void);
int motor_tracks_up(void), motor_tracks_hides(void);      /* the page with the tracks covers the screen; what stands behind the menus is not to be drawn */
unsigned int motor_tracks_click(float x, float y);         /* in the menus' own 640 by 480 */
/* In src/motorgame.c: reads the track that motor_track() says, without karts and sounds; then a tick of the camera's flight over it, again and again. -> how much is seen of it, 0 to 1 */
int motor_preview_load(void); float motor_preview_step(void);
/* In src/motorgame.c. The track, in the original's order: the ice, the volcano, the jungle, the desert, the town. Less than 0 only asks. */
int motor_track(int which);
void motor_picks(int seat, int which);       /* who drives for each of four players; -1: nobody plays there */
int motor_pick(int seat);
#endif
