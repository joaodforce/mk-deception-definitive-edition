/* The worm under the Frozen Katakombs. The disc has its head as two stiff parts, the skull and the lower jaw. Here they bend, the jaws open and a body goes with them. */
#ifndef MKD_WORM_H
#define MKD_WORM_H
#include "native.h"
typedef struct WormPose {
    float x, z;             /* where it comes up */
    float top;              /* how high the tip of its closed snout is */
    float open;             /* the jaws: 0 shut, 1 wide */
    float turn;             /* which way the lower jaw is: 0 east, in radians */
    float lean_x, lean_z;   /* how far the head hangs over */
    float back;             /* 1: its jaw stays where it is and the skull bends back further */
    float wave;             /* goes on while it moves */
} WormPose;
void worm_frame(int jaw, const float at[3]);     /* where its frame is now: the game moves it once the stage stands */
void worm_part(NativeMesh* mesh, int jaw, float up);       /* `up`: where its frame had it */
void worm_pose(const WormPose* pose);
void worm_mouth(const WormPose* pose, float at[3]);         /* the middle between its open jaws */
void worm_lip(const WormPose* pose, float along, float at[3]);
#endif
