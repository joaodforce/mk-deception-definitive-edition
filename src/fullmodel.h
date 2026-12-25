#ifndef MKD_FULLMODEL_H
#define MKD_FULLMODEL_H
/* A fighter's own model where the original shows a small one. Each place has a slot for the files and one for the script, and a wearer
   (outfit_on_tower) who says which fighter and which outfit. The arcade tower has places 0 to 8, the chess board 10 to 19. */
#include "runtime/mk_obj.h"
struct PlyrInfo; struct AnimPdata; struct FighterRuntimeData;
#define IS_FULL_MODEL(object) ((object)->oid == 0xC022 || (object)->oid == 0xA00A || (object)->oid == STANDIN)      /* on the tower, on the chess board, in Konquest: no player's fighter */
enum { STANDIN = 0xA0FC };             /* a fighter's model in a small one's place in Konquest, standins.c */
enum { WORN_ON_BOARD = 0xA0FB };       /* the oid of what a chess piece has on him */
enum { FULL_MODEL_SLOT = 0x7E0000, FULL_MODEL_SCRIPT = 20, ONAGA_ANIMATIONS = 9, CHESS_PLACES = 10, GORO_ANIMATIONS = 20 /* no place */, KONQUEST_HERO_PLACE = 21, FULL_MODEL_PLACES = 22, WORN_SLOT = 0x7E0050, HAND_RELAXED_OPEN = 7, HAND_FIST = 16 };
extern unsigned char full_model_bones[32];              /* which bone of a fighter follows each bone of a small model */
extern struct GroundCollisionEntry full_model_ground_colls[4];
struct FighterRuntimeData* full_model_load(int place, int character, struct PlyrInfo* wearer);
struct MkObj* full_model_make(int place, int pid);
struct MkObj* full_model(int place, int character, struct PlyrInfo* wearer, struct FighterRuntimeData** data, int pid);
void full_model_dress(int place, struct MkObj* object, struct AnimPdata* animation, struct FighterRuntimeData* data, struct PlyrInfo* info);      /* once he stands in his place and pose */
void full_model_opponent(struct PlyrInfo* info);
void full_model_hands(struct MkObj* object, int hand);
#endif
