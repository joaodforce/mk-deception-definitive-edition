/* Small pictures in the air, for what comes from Deadly Alliance: flames_start gives them a place in the data of the process that owns them. */
#ifndef MKD_FLAMES_H
#define MKD_FLAMES_H
typedef struct Flame { Vec at, speed; float size, grow, alpha, fade, angle, age, life; unsigned char r, g, b, falls; } Flame;
typedef struct Cloud { struct MkPfx* pfx; unsigned int life; int count, most; Flame* flame; } Cloud;       /* in the data of the process that owns it */
void flames_start(MkHdr* owner, Cloud* c, Flame* flame, int most, int slot, const char* picture, int wide, int one, int frames, float ticks, float depth);
Flame* flame(Cloud* c, Vec at, float size, float life);
/* A picture's height is as its width, or in `one` above it, shifted by 8. */
void cloud_tick(Cloud* c), cloud_flat(Cloud* c), cloud_again(Cloud* c);
Vec around(Vec at, float by);
#endif
