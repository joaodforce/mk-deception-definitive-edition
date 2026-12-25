#ifndef MKD_STANDINS_H
#define MKD_STANDINS_H
struct MkObj;
void native_hero_made(struct MkObj* small, int age);
int native_replaced(const struct MkObj* small);                 /* the picture shows somebody else for it */
struct MkObj* native_standin(const struct MkObj* small);        /* who, or 0 */
int native_detailed_people(void);                              /* Konquest's people get rounder shapes, smooth.c */
int native_full_fighters(void);                               /* fighters among them show their own models */
void native_look_of(const struct MkObj* o, float* side, float* up, float* way);       /* how far somebody turns to him now */
int native_people_look(void);                                   /* and look at Shujinko, people.c */
void native_look_at_hero(struct MkObj* o, float (*bones)[4][4], int head);
#endif
