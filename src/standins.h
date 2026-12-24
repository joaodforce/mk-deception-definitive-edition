#ifndef MKD_STANDINS_H
#define MKD_STANDINS_H
struct MkObj;
void native_hero_made(struct MkObj* small, int age);
int native_replaced(const struct MkObj* small);                 /* the picture shows somebody else for it */
struct MkObj* native_standin(const struct MkObj* small);        /* who, or 0 */
#endif
