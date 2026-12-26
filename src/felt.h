/* felt.c: called by the game where the players should feel something */
void felt_hit(int type, int group, int strength, int flags, int weapon);
void felt_block(int reaction, int strength);
void felt_shake(int ticks, int sound);
void felt_land(float ticks);
void felt_camera(int count);
void felt_wound(int level);
void felt_punch(int taken);             /* in Konquest's open world */
void felt_portal(int ticks);            /* builds up while the process that calls this lives */
void felt_portal_done(int level);       /* through; or arrived */
void felt_tick(void);
