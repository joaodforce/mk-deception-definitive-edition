#ifndef MKD_FULLMODEL_H
#define MKD_FULLMODEL_H
/* A fighter's own model on the arcade tower, where the original shows a small one. Each of its places, 0 to 8, has a slot for the files and
   one for the script, and a wearer (outfit_on_tower) who says which fighter and which outfit. */
#include "runtime/mk_obj.h"
struct PlyrInfo; struct AnimPdata; struct FighterRuntimeData;
enum { FULL_MODEL_SLOT = 0x7E0000, FULL_MODEL_SCRIPT = 20, ONAGA_ANIMATIONS = 9, FULL_MODEL_PLACES = 9, WORN_SLOT = 0x7E0050, HAND_RELAXED_OPEN = 7, HAND_FIST = 16 };
extern unsigned char full_model_bones[32];              /* which bone of a fighter follows each bone of a small model */
extern struct GroundCollisionEntry full_model_ground_colls[4];
struct MkObj* full_model(int place, int character, struct PlyrInfo* wearer, struct FighterRuntimeData** data);
void full_model_dress(int place, struct MkObj* object, struct AnimPdata* animation, struct FighterRuntimeData* data, struct PlyrInfo* info);      /* once he stands in his place and pose */
void full_model_opponent(struct PlyrInfo* info);
void full_model_hands(struct MkObj* object, int hand);
#endif
