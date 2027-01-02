/* Deadly Alliance's outfits for the six fighters who are in both games and for those who are only in that one, and Scorpion's Monster skin and Liu Kang's ghost, which are on Deception's own disc.
   tools/deadly_outfits.py brings the outfits into data/outfits.ssf. One is loaded over the fighter's first outfit, so whatever it lacks, such as the weapons, is still his own;
   how its loose cloth hangs, and the lightning, fire and mist about three of them, are done here as Deadly Alliance does them. */
#include "game/plyr.h"
#include "game/fx.h"
#include "game/game_info.h"
#include "game/weapon_types.h"
#include "runtime/plyr_pdata.h"
#include "runtime/plyr_info.h"
#include "runtime/mk_fileinfo.h"
#include "runtime/mk_particle.h"
#include "libmkparticle/texture_anim.h"
#include "runtime/mk_proc.h"
#include "runtime/mk_pdata.h"
#include "runtime/section.h"
#include "runtime/asset.h"
#include "runtime/image.h"
#include "platform/main.h"
#include "game/cloth.h"
#include "runtime/anim_api_ext.h"
#include "game/settings.h"
#include "rw/rphanim.h"
#include "rw/rpskin.h"
#include "rw/rwengine.h"
#include "assets.h"
#include "files.h"
#include "notice.h"
#include "outfits.h"
#include "deadly.h"
#include "fullmodel.h"
#include "savefile.h"
void SDL_free(void* what);
#include "input.h"
#include "scene.h"
#include "runtime/outlive.h"
#include "game/pselect.h"
#include "game/menu.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern PlyrPdata* plyr_pdata;
extern MkObj* plyr_obj;
extern struct MkFlippedBoneMap flipped_human_bones;
extern int limb_meat_chunk_list[];
extern void hide_material(RpMaterial* material);
void close_cuts(RpGeometry* g, struct NativeMesh* m, const RpHAnimHierarchy* bones, const int* wounds);      /* cut_ends.c */
extern void mks_cloth_bones_init_by_tbl(struct ClothInitEntry* table, int count), mks_mat_id_set_zbias(int id, float bias), mks_cb1_eq_cloth_bone(int id), mks_cb2_eq_cloth_bone(int id),
    mks_insert_cloth_force_bones(float length, float stiffness), mks_cb1_set_ground_y(float y), mks_cb1_add_coll_pt(float x, float y, float z), mks_cb1_set_coll_offset(float x, float y, float z),
    mks_set_cb1_target_bone_cb2(void), mks_cc1_eq_insert_cloth_coll(int bone, float radius), mks_ccp1_eq_insert_cloth_coll_plane(int bone, float distance, float x, float y, float z),
    mks_cc1_insert_cb1(void), mks_cc1_expand_cyl(float top, float bottom), mks_ccp1_insert_cb1(void), mks_cc1_set_coll_fnc_eq_cloth_coll_point_cyl_inside(void),
    mks_cc1_set_coll_fnc_eq_cloth_coll_point_cyl_abs(void);

/* ---- how the cloth hangs: what start_rayden_bones and its like set up in Deadly Alliance ---- */

/* DEPTH: a material, and how much nearer to the eye it counts. The next are about one piece of cloth: the FLOOR under it, a further POINT of it and the OFFSET at which it touches things, the piece it hangs
   TOWARDS, and how far it stays from another (BETWEEN: length, strength). Then what it cannot go through: a PLANE at a bone (direction, distance), or a cylinder round one
   (radius, how much longer above and below), which two kinds of measure differently and one keeps it WITHIN, or a plane that SPANs hips and knees; and which pieces that is for, as HANGS. */
enum { DEPTH = 1, FLOOR, POINT, OFFSET, TOWARDS, BETWEEN, PLANE, ROUND, ROUND_ABS, WITHIN, SPAN, HANGS };
typedef struct Step { unsigned char what, a, b; float v[4]; } Step;

static const Step raiden_1[] = {
    {DEPTH, 1, 0, {0.05f}}, {DEPTH, 2, 0, {-0.06f}}, {DEPTH, 3, 0, {-0.1f}}, {DEPTH, 4, 0, {-0.1f}}, {POINT, 16, 0, {0.04f, 0, 0}}, {POINT, 16, 0, {-0.04f, 0, 0}}, {OFFSET, 16, 0, {0, 0.01f, 0.04f}},
    {POINT, 17, 0, {0.04f, 0, 0}}, {POINT, 17, 0, {-0.04f, 0, 0}}, {OFFSET, 17, 0, {0, 0.01f, 0.04f}}, {POINT, 18, 0, {0.04f, 0, 0}}, {POINT, 18, 0, {-0.04f, 0, 0}}, {OFFSET, 18, 0, {0, 0.01f, 0.04f}},
    {OFFSET, 12, 0, {-0.03f, 0, -0.06f}}, {FLOOR, 13, 0, {0.1f}}, {OFFSET, 13, 0, {-0.03f, 0, -0.06f}}, {FLOOR, 14, 0, {0.1f}}, {OFFSET, 14, 0, {-0.03f, 0, -0.06f}}, {FLOOR, 15, 0, {0.1f}}, {OFFSET, 7, 0, {0, 0, -0.06f}},
    {FLOOR, 8, 0, {0.1f}}, {OFFSET, 8, 0, {0, 0, -0.06f}}, {FLOOR, 9, 0, {0.1f}}, {OFFSET, 9, 0, {0, 0, -0.06f}}, {FLOOR, 10, 0, {0.1f}}, {OFFSET, 2, 0, {0.03f, 0, -0.06f}}, {FLOOR, 3, 0, {0.1f}},
    {OFFSET, 3, 0, {0.03f, 0, -0.06f}}, {FLOOR, 4, 0, {0.1f}}, {OFFSET, 4, 0, {0.03f, 0, -0.06f}}, {FLOOR, 5, 0, {0.1f}}, {PLANE, 0, 0, {0, 0.0995f, -0.995f, 0.1493f}}, {HANGS, 2}, {HANGS, 3}, {HANGS, 4}, {HANGS, 12},
    {HANGS, 13}, {HANGS, 14}, {PLANE, 0, 0, {0, 0.0995f, -0.995f, 0.209f}}, {HANGS, 7}, {HANGS, 8}, {HANGS, 9}, {PLANE, 0, 0, {0, -0.7682f, 0.6402f, 0.1152f}}, {HANGS, 16}, {HANGS, 17}, {HANGS, 18},
    {PLANE, 4, 0, {-0.9578f, 0, 0.2873f, 0.0958f}}, {HANGS, 16}, {HANGS, 17}, {HANGS, 18}, {PLANE, 5, 0, {0.9578f, 0, 0.2873f, 0.0958f}}, {HANGS, 16}, {HANGS, 17}, {HANGS, 18}, {ROUND, 4, 0, {0.16f, 0, 0}},
    {HANGS, 17}, {HANGS, 18}, {ROUND, 5, 0, {0.16f, 0, 0}}, {HANGS, 17}, {HANGS, 18}, {0}};
static const Step raiden_2[] = {
    {DEPTH, 3, 0, {-0.06f}}, {DEPTH, 4, 0, {-0.06f}}, {DEPTH, 5, 0, {0.18f}}, {PLANE, 4, 0, {0, 0, 1, 0.12f}}, {HANGS, 11}, {PLANE, 4, 0, {0, 0, -1, 0.12f}}, {HANGS, 13}, {PLANE, 5, 0, {0, 0, 1, 0.12f}}, {HANGS, 17},
    {PLANE, 5, 0, {0, 0, -1, 0.12f}}, {HANGS, 15}, {PLANE, 4, 0, {0, 0, 1, 0.2f}}, {HANGS, 12}, {PLANE, 4, 0, {0, 0, -1, 0.2f}}, {HANGS, 14}, {PLANE, 5, 0, {0, 0, 1, 0.2f}}, {HANGS, 18},
    {PLANE, 5, 0, {0, 0, -1, 0.2f}}, {HANGS, 16}, {PLANE, 0, 0, {0, 0.545f, 0.8384f, 0.218f}}, {HANGS, 21}, {HANGS, 22}, {HANGS, 23}, {HANGS, 24}, {HANGS, 25}, {HANGS, 26}, {0}};
static const Step scorpion[] = {
    {DEPTH, 1, 0, {-0.15f}}, {DEPTH, 2, 0, {-0.15f}}, {FLOOR, 1, 0, {0.05f}}, {FLOOR, 2, 0, {0.05f}}, {POINT, 2, 0, {0.08f, 0, 0}}, {POINT, 2, 0, {-0.08f, 0, 0}}, {OFFSET, 2, 0, {0, 0, 0.1f}}, {FLOOR, 3, 0, {0.05f}},
    {POINT, 3, 0, {0.12f, 0, 0}}, {POINT, 3, 0, {-0.12f, 0, 0}}, {OFFSET, 3, 0, {0, 0, 0.1f}}, {ROUND, 1, 0, {0.1f, 0, 0}}, {HANGS, 2}, {HANGS, 3}, {ROUND, 2, 0, {0.1f, 0, 0}}, {HANGS, 2}, {HANGS, 3},
    {ROUND, 4, 0, {0.1f, 0, 0}}, {HANGS, 2}, {HANGS, 3}, {ROUND, 5, 0, {0.1f, 0, 0}}, {HANGS, 2}, {HANGS, 3}, {0}};
static const Step subzero[] = {
    {DEPTH, 1, 0, {-0.05f}}, {DEPTH, 2, 0, {0.05f}}, {TOWARDS, 6, 7}, {TOWARDS, 1, 2}, {TOWARDS, 2, 3}, {TOWARDS, 3, 4}, {TOWARDS, 4, 5}, {TOWARDS, 5, 10}, {TOWARDS, 7, 8}, {TOWARDS, 8, 9}, {TOWARDS, 9, 10},
    {TOWARDS, 10, 5}, {BETWEEN, 3, 8, {0.18f, 0.15f}}, {BETWEEN, 4, 9, {0.18f, 0.15f}}, {BETWEEN, 5, 10, {0.18f, 0.15f}}, {PLANE, 1, 0, {-0.8944f, 0, 0.4472f, 0.0894f}}, {HANGS, 7}, {HANGS, 8}, {HANGS, 9},
    {HANGS, 10}, {PLANE, 1, 0, {-0.9806f, 0, 0.1961f, 0.1667f}}, {HANGS, 2}, {HANGS, 3}, {HANGS, 4}, {HANGS, 5}, {PLANE, 2, 0, {0.8944f, 0, 0.4472f, 0.0894f}}, {HANGS, 2}, {HANGS, 3}, {HANGS, 4}, {HANGS, 5},
    {PLANE, 2, 0, {0.9806f, 0, 0.1961f, 0.1667f}}, {HANGS, 7}, {HANGS, 8}, {HANGS, 9}, {HANGS, 10}, {PLANE, 0, 0, {0, -0.0499f, 0.9988f, 0.1199f}}, {HANGS, 1}, {HANGS, 2}, {HANGS, 3}, {HANGS, 6}, {HANGS, 7},
    {HANGS, 8}, {0}};
static const Step limei_1[] = {
    {DEPTH, 1, 0, {-0.07f}}, {DEPTH, 2, 0, {0.02f}}, {DEPTH, 3, 0, {-0.04f}}, {DEPTH, 4, 0, {0.02f}}, {DEPTH, 5, 0, {0.04f}}, {FLOOR, 1, 0, {0.13f}}, {FLOOR, 4, 0, {0.13f}}, {FLOOR, 7, 0, {0.13f}}, {FLOOR, 8, 0, {0.13f}},
    {FLOOR, 9, 0, {0.13f}}, {FLOOR, 5, 0, {0.13f}}, {FLOOR, 6, 0, {0.13f}}, {FLOOR, 2, 0, {0.13f}}, {FLOOR, 3, 0, {0.13f}}, {FLOOR, 11, 0, {0.05f}}, {FLOOR, 12, 0, {0.05f}}, {FLOOR, 13, 0, {0.05f}}, {FLOOR, 14, 0, {0.05f}},
    {FLOOR, 15, 0, {0.05f}}, {PLANE, 9, 0, {0.7809f, 0, -0.6247f, -0.0078f}}, {HANGS, 11}, {HANGS, 12}, {HANGS, 13}, {HANGS, 14}, {HANGS, 15}, {PLANE, 9, 0, {-0.7809f, 0, -0.6247f, -0.0078f}}, {HANGS, 11},
    {HANGS, 12}, {HANGS, 13}, {HANGS, 14}, {HANGS, 15}, {PLANE, 9, 0, {0, 0.2425f, -0.9701f, 0.1261f}}, {HANGS, 11}, {HANGS, 12}, {PLANE, 9, 0, {0, 0.0499f, -0.9988f, 0.0799f}}, {HANGS, 13}, {HANGS, 14},
    {HANGS, 15}, {0}};
static const Step limei_2[] = {
    {DEPTH, 1, 0, {0.03f}}, {DEPTH, 2, 0, {-0.07f}}, {DEPTH, 3, 0, {-0.04f}}, {DEPTH, 4, 0, {0.01f}}, {DEPTH, 5, 0, {0.04f}}, {OFFSET, 21, 0, {-0.05f, 0, -0.035f}}, {OFFSET, 22, 0, {-0.05f, 0, -0.035f}},
    {OFFSET, 23, 0, {-0.05f, 0, -0.035f}}, {OFFSET, 24, 0, {-0.05f, 0, -0.035f}}, {OFFSET, 15, 0, {0.05f, 0, -0.035f}}, {OFFSET, 16, 0, {0.05f, 0, -0.035f}}, {OFFSET, 17, 0, {0.05f, 0, -0.035f}},
    {OFFSET, 18, 0, {0.05f, 0, -0.035f}}, {OFFSET, 30, 0, {0, 0, -0.02f}}, {OFFSET, 28, 0, {0, 0, -0.02f}}, {OFFSET, 29, 0, {0, 0, -0.02f}}, {OFFSET, 9, 0, {0, 0, 0.02f}}, {OFFSET, 10, 0, {0, 0, 0.02f}},
    {OFFSET, 11, 0, {0, 0, 0.02f}}, {OFFSET, 12, 0, {0, 0, 0.02f}}, {OFFSET, 13, 0, {0, 0, 0.02f}}, {FLOOR, 1, 0, {0.05f}}, {FLOOR, 2, 0, {0.05f}}, {FLOOR, 3, 0, {0.05f}}, {FLOOR, 4, 0, {0.05f}}, {FLOOR, 5, 0, {0.05f}},
    {PLANE, 9, 0, {0.7809f, 0, -0.6247f, -0.0078f}}, {HANGS, 1}, {HANGS, 2}, {HANGS, 3}, {HANGS, 4}, {HANGS, 5}, {PLANE, 9, 0, {-0.7809f, 0, -0.6247f, -0.0078f}}, {HANGS, 1}, {HANGS, 2}, {HANGS, 3}, {HANGS, 4},
    {HANGS, 5}, {PLANE, 9, 0, {0, 0.2425f, -0.9701f, 0.1261f}}, {HANGS, 1}, {HANGS, 2}, {PLANE, 9, 0, {0, 0.0499f, -0.9988f, 0.0799f}}, {HANGS, 3}, {HANGS, 4}, {HANGS, 5}, {ROUND, 4, 0, {0.11f, 0, 0}},
    {HANGS, 15}, {HANGS, 16}, {HANGS, 17}, {HANGS, 18}, {ROUND, 5, 0, {0.11f, 0, 0}}, {HANGS, 21}, {HANGS, 22}, {HANGS, 23}, {HANGS, 24}, {ROUND, 3, 0, {0.1f, 1, 1}}, {HANGS, 9}, {HANGS, 10}, {HANGS, 11},
    {HANGS, 12}, {HANGS, 13}, {ROUND, 3, 0, {0.06f, 1, 1}}, {HANGS, 28}, {HANGS, 29}, {HANGS, 30}, {0}};
static const Step kenshi_1[] = {
    {DEPTH, 1, 0, {-0.05f}}, {DEPTH, 2, 0, {0.05f}}, {FLOOR, 1, 0, {0.03f}}, {OFFSET, 1, 0, {0, 0, -0.02f}}, {FLOOR, 7, 0, {0.03f}}, {OFFSET, 7, 0, {0, 0, -0.02f}}, {FLOOR, 8, 0, {0.03f}}, {OFFSET, 8, 0, {0, 0, -0.02f}},
    {FLOOR, 9, 0, {0.03f}}, {OFFSET, 9, 0, {0, 0, -0.02f}}, {FLOOR, 10, 0, {0.03f}}, {POINT, 10, 0, {-0.03f, 0, 0}}, {POINT, 10, 0, {0.03f, 0, 0}}, {OFFSET, 10, 0, {0, 0, -0.02f}}, {FLOOR, 11, 0, {0.03f}},
    {POINT, 11, 0, {-0.03f, 0, 0}}, {POINT, 11, 0, {0.03f, 0, 0}}, {OFFSET, 11, 0, {0, 0, -0.02f}}, {FLOOR, 2, 0, {0.03f}}, {OFFSET, 2, 0, {0, 0, -0.02f}}, {FLOOR, 3, 0, {0.03f}}, {OFFSET, 3, 0, {0, 0, -0.02f}},
    {FLOOR, 4, 0, {0.03f}}, {POINT, 4, 0, {-0.03f, 0, 0}}, {POINT, 4, 0, {0.03f, 0, 0}}, {OFFSET, 4, 0, {0, 0, -0.02f}}, {FLOOR, 5, 0, {0.03f}}, {POINT, 5, 0, {-0.03f, 0, 0}}, {POINT, 5, 0, {0.03f, 0, 0}},
    {OFFSET, 5, 0, {0, 0, -0.02f}}, {FLOOR, 6, 0, {0.03f}}, {POINT, 6, 0, {-0.03f, 0, 0}}, {POINT, 6, 0, {0.03f, 0, 0}}, {OFFSET, 6, 0, {0, 0, -0.02f}}, {PLANE, 9, 0, {0, 0, -1, 0.05f}}, {HANGS, 4}, {HANGS, 5},
    {HANGS, 6}, {HANGS, 10}, {HANGS, 11}, {PLANE, 9, 0, {0, 0.7433f, -0.669f, 0.1598f}}, {HANGS, 2}, {HANGS, 3}, {HANGS, 8}, {HANGS, 9}, {ROUND, 9, 0, {0.16f, 1, 1}}, {HANGS, 4}, {HANGS, 10}, {HANGS, 6},
    {ROUND, 9, 0, {0.18f, 1, 1}}, {HANGS, 5}, {HANGS, 11}, {0}};
static const Step kenshi_2[] = {
    {DEPTH, 1, 0, {-0.05f}}, {DEPTH, 2, 0, {-0.05f}}, {DEPTH, 3, 0, {-0.05f}}, {DEPTH, 4, 0, {-0.05f}}, {DEPTH, 5, 0, {-0.05f}}, {FLOOR, 23, 0, {0.05f}}, {FLOOR, 27, 0, {0.05f}}, {FLOOR, 17, 0, {0.08f}},
    {FLOOR, 24, 0, {0.05f}}, {FLOOR, 25, 0, {0.05f}}, {FLOOR, 26, 0, {0.05f}}, {OFFSET, 26, 0, {0, 0, 0.02f}}, {FLOOR, 19, 0, {0.05f}}, {FLOOR, 20, 0, {0.05f}}, {FLOOR, 21, 0, {0.05f}}, {OFFSET, 21, 0, {0, 0, 0.02f}},
    {FLOOR, 22, 0, {0.05f}}, {OFFSET, 22, 0, {0, 0, 0.02f}}, {FLOOR, 9, 0, {0.05f}}, {FLOOR, 10, 0, {0.05f}}, {OFFSET, 10, 0, {0, -0.02f, 0}}, {FLOOR, 11, 0, {0.05f}}, {OFFSET, 11, 0, {0, -0.02f, 0}},
    {FLOOR, 12, 0, {0.05f}}, {OFFSET, 12, 0, {0, -0.02f, 0}}, {FLOOR, 13, 0, {0.05f}}, {FLOOR, 14, 0, {0.05f}}, {OFFSET, 14, 0, {0, -0.02f, 0}}, {FLOOR, 15, 0, {0.05f}}, {OFFSET, 15, 0, {0, -0.02f, 0}},
    {FLOOR, 1, 0, {0.05f}}, {FLOOR, 8, 0, {0.05f}}, {OFFSET, 8, 0, {0, 0.02f, -0.02f}}, {FLOOR, 5, 0, {0.05f}}, {OFFSET, 5, 0, {0, 0, -0.02f}}, {FLOOR, 6, 0, {0.05f}}, {OFFSET, 6, 0, {0, 0, -0.02f}}, {FLOOR, 2, 0, {0.05f}},
    {OFFSET, 2, 0, {0, 0, 0.02f}}, {FLOOR, 3, 0, {0.05f}}, {OFFSET, 3, 0, {0, 0, 0.02f}}, {PLANE, 9, 0, {-0.9759f, -0.1952f, 0.0976f, 0.1561f}}, {HANGS, 2}, {HANGS, 3}, {HANGS, 5}, {HANGS, 6},
    {ROUND, 19, 0, {0.11f, 0.5f, 0.5f}}, {HANGS, 2}, {HANGS, 3}, {HANGS, 5}, {HANGS, 6}, {ROUND, 17, 0, {0.12f, 0, 0}}, {HANGS, 8}, {ROUND, 18, 0, {0.1f, 1.5f, 1.5f}}, {HANGS, 10}, {HANGS, 11}, {HANGS, 12},
    {HANGS, 14}, {HANGS, 15}, {PLANE, 0, 0, {0, 0.1772f, 0.9842f, 0.1181f}}, {HANGS, 19}, {HANGS, 20}, {HANGS, 24}, {HANGS, 25}, {ROUND, 5, 0, {0.13f, 0, 0}}, {HANGS, 20}, {HANGS, 21}, {HANGS, 22}, {HANGS, 25},
    {HANGS, 26}, {ROUND, 4, 0, {0.13f, 0, 0}}, {HANGS, 20}, {HANGS, 21}, {HANGS, 22}, {HANGS, 25}, {HANGS, 26}, {PLANE, 2, 0, {-1, 0, 0, 0.16f}}, {HANGS, 17}, {BETWEEN, 12, 15, {0.02f, 1}},
    {PLANE, 0, 0, {0, -0.6247f, -0.7809f, 0.1171f}}, {HANGS, 28}, {HANGS, 29}, {HANGS, 30}, {0}};
static const Step boraicho_1[] = {
    {DEPTH, 1, 0, {0.05f}}, {DEPTH, 2, 0, {-0.09f}}, {DEPTH, 3, 0, {0.05f}}, {DEPTH, 4, 0, {-0.15f}}, {DEPTH, 7, 0, {-0.1f}}, {POINT, 20, 0, {-0.04f, 0, -0.01f}}, {OFFSET, 20, 0, {0.005f, 0.012f, 0.035f}},
    {OFFSET, 18, 0, {-0.015f, 0.012f, 0.025f}}, {POINT, 16, 0, {0.04f, 0, 0.02f}}, {OFFSET, 16, 0, {-0.03f, 0.012f, 0.005f}}, {OFFSET, 14, 0, {-0.01f, 0.012f, -0.02f}}, {OFFSET, 12, 0, {0.01f, 0.012f, -0.02f}},
    {POINT, 10, 0, {-0.04f, 0, 0.02f}}, {OFFSET, 10, 0, {0.03f, 0.012f, 0.005f}}, {OFFSET, 8, 0, {0.015f, 0.012f, 0.025f}}, {POINT, 6, 0, {0.04f, 0, -0.01f}}, {OFFSET, 6, 0, {0.005f, 0.012f, 0.035f}},
    {OFFSET, 33, 0, {0, 0, -0.03f}}, {OFFSET, 34, 0, {0, 0, -0.03f}}, {OFFSET, 35, 0, {0, 0, -0.03f}}, {WITHIN, 7, 0, {0.09f, 0, -0.19f}}, {HANGS, 1}, {WITHIN, 8, 0, {0.09f, 0, -0.19f}}, {HANGS, 3},
    {WITHIN, 7, 0, {0.11f, 0, -0.31f}}, {HANGS, 2}, {WITHIN, 8, 0, {0.11f, 0, -0.31f}}, {HANGS, 4}, {BETWEEN, 6, 8, {0.1f, 0.08f}}, {BETWEEN, 8, 10, {0.1f, 0.08f}}, {BETWEEN, 10, 12, {0.2f, 0.03f}},
    {BETWEEN, 20, 18, {0.1f, 0.08f}}, {BETWEEN, 18, 16, {0.1f, 0.08f}}, {BETWEEN, 16, 14, {0.2f, 0.03f}}, {BETWEEN, 12, 14, {0, 0.03f}}, {ROUND_ABS, 16, 0, {0.15f, 0.2f, 0.2f}}, {HANGS, 33}, {HANGS, 34}, {HANGS, 35},
    {ROUND_ABS, 9, 0, {0.22f, -0.1f, -0.1f}}, {HANGS, 34}, {HANGS, 35}, {ROUND_ABS, 3, 0, {0.2f, 1, 1}}, {HANGS, 6}, {HANGS, 8}, {HANGS, 10}, {HANGS, 12}, {HANGS, 14}, {HANGS, 16}, {HANGS, 18}, {HANGS, 20},
    {ROUND_ABS, 4, 0, {0.18f, 1, -0.13f}}, {HANGS, 6}, {HANGS, 8}, {HANGS, 10}, {HANGS, 12}, {ROUND_ABS, 5, 0, {0.18f, 1, -0.13f}}, {HANGS, 20}, {HANGS, 18}, {HANGS, 16}, {HANGS, 14}, {0}};
static const Step boraicho_2[] = {
    {DEPTH, 1, 0, {-0.09f}}, {DEPTH, 3, 0, {-0.15f}}, {OFFSET, 5, 0, {-0.02f, 0, 0.03f}}, {OFFSET, 6, 0, {-0.02f, 0, 0.03f}}, {OFFSET, 2, 0, {0.02f, 0, 0.03f}}, {OFFSET, 3, 0, {0.02f, 0, 0}},
    {OFFSET, 9, 0, {0, 0, -0.03f}}, {OFFSET, 10, 0, {0, 0, -0.03f}}, {OFFSET, 11, 0, {0, 0, -0.03f}}, {ROUND_ABS, 16, 0, {0.15f, 0.2f, 0.2f}}, {HANGS, 9}, {HANGS, 10}, {HANGS, 11},
    {ROUND_ABS, 9, 0, {0.22f, -0.1f, -0.1f}}, {HANGS, 10}, {HANGS, 11}, {ROUND_ABS, 3, 0, {0.27f, 0.3f, 0.3f}}, {HANGS, 5}, {HANGS, 6}, {ROUND, 5, 0, {0.27f, 1, -0.22f}}, {HANGS, 5}, {HANGS, 6}, {0}};
static const Step shang_1[] = {
    {DEPTH, 1, 0, {-0.01f}}, {DEPTH, 2, 0, {-0.12f}}, {DEPTH, 3, 0, {0.01f}}, {DEPTH, 4, 0, {-0.1f}}, {DEPTH, 5, 0, {-0.02f}}, {DEPTH, 6, 0, {0.02f}}, {DEPTH, 7, 0, {-0.08f}}, {POINT, 33, 0, {0, -0.02f, 0}},
    {OFFSET, 33, 0, {0.08f, 0.05f, -0.15f}}, {OFFSET, 34, 0, {0.1f, 0.12f, -0.14f}}, {POINT, 35, 0, {0.02f, -0.01f, 0.04f}}, {OFFSET, 35, 0, {-0.1f, 0, -0.03f}}, {POINT, 30, 0, {0, 0.03f, 0.03f}},
    {OFFSET, 30, 0, {0.08f, 0, -0.1f}}, {OFFSET, 31, 0, {0.04f, 0, 0.1f}}, {OFFSET, 27, 0, {0, 0, -0.04f}}, {OFFSET, 28, 0, {0, 0, -0.04f}}, {POINT, 23, 0, {0, 0.03f, 0.03f}}, {OFFSET, 23, 0, {-0.08f, 0, -0.1f}},
    {OFFSET, 24, 0, {-0.04f, 0, -0.1f}}, {POINT, 19, 0, {0, -0.03f, 0}}, {OFFSET, 19, 0, {-0.08f, 0.05f, -0.15f}}, {OFFSET, 20, 0, {-0.1f, 0.12f, -0.14f}}, {POINT, 21, 0, {-0.02f, -0.01f, 0.04f}},
    {OFFSET, 21, 0, {0.1f, 0, -0.03f}}, {POINT, 14, 0, {0, 0, -0.03f}}, {OFFSET, 14, 0, {0, 0, 0.03f}}, {POINT, 15, 0, {-0.07f, 0, -0.02f}}, {POINT, 15, 0, {0.07f, 0, -0.02f}}, {OFFSET, 15, 0, {0, 0, 0.03f}},
    {OFFSET, 9, 0, {0, 0, 0.04f}}, {POINT, 10, 0, {0.02f, 0.03f, 0}}, {OFFSET, 10, 0, {-0.02f, 0, 0.01f}}, {POINT, 11, 0, {0.02f, 0.06f, 0}}, {OFFSET, 11, 0, {-0.02f, 0, 0.01f}}, {POINT, 12, 0, {0.02f, 0.06f, 0}},
    {OFFSET, 12, 0, {-0.02f, 0, 0.01f}}, {OFFSET, 3, 0, {0, 0, 0.04f}}, {POINT, 4, 0, {-0.02f, 0.03f, 0}}, {OFFSET, 4, 0, {0.02f, 0, 0.01f}}, {POINT, 5, 0, {-0.02f, 0.06f, 0}}, {OFFSET, 5, 0, {0.02f, 0, 0.01f}},
    {POINT, 6, 0, {-0.02f, 0.06f, 0}}, {OFFSET, 6, 0, {0.02f, 0, 0.01f}}, {ROUND, 9, 0, {0.25f, 0.1f, 0.4f}}, {HANGS, 4}, {HANGS, 5}, {HANGS, 10}, {HANGS, 11}, {ROUND, 1, 0, {0.18f, 0, 0}}, {HANGS, 9}, {HANGS, 3},
    {HANGS, 10}, {HANGS, 4}, {ROUND, 2, 0, {0.18f, 0, 0}}, {HANGS, 9}, {HANGS, 3}, {HANGS, 10}, {HANGS, 4}, {ROUND, 4, 0, {0.13f, 0.05f, 0.1f}}, {HANGS, 14}, {HANGS, 15}, {HANGS, 10}, {HANGS, 4}, {HANGS, 11},
    {HANGS, 5}, {HANGS, 12}, {HANGS, 6}, {HANGS, 33}, {HANGS, 34}, {ROUND, 5, 0, {0.13f, 0.05f, 0.1f}}, {HANGS, 14}, {HANGS, 15}, {HANGS, 10}, {HANGS, 4}, {HANGS, 11}, {HANGS, 5}, {HANGS, 12}, {HANGS, 6},
    {HANGS, 19}, {HANGS, 20}, {ROUND, 7, 0, {0.08f, 0, 0}}, {HANGS, 35}, {ROUND, 8, 0, {0.08f, 0, 0}}, {HANGS, 21}, {0}};
static const Step shang_2[] = {
    {FLOOR, 2, 0, {0.06f}}, {POINT, 2, 0, {0.05f, 0, -0.01f}}, {POINT, 2, 0, {-0.05f, 0, -0.01f}}, {OFFSET, 2, 0, {0, 0, -0.02f}}, {FLOOR, 3, 0, {0.06f}}, {POINT, 3, 0, {0.05f, 0, -0.01f}},
    {POINT, 3, 0, {-0.05f, 0, -0.01f}}, {OFFSET, 3, 0, {0, 0, -0.02f}}, {FLOOR, 4, 0, {0.06f}}, {POINT, 4, 0, {0.05f, 0, -0.01f}}, {POINT, 4, 0, {-0.05f, 0, -0.01f}}, {OFFSET, 4, 0, {0, 0, -0.02f}},
    {FLOOR, 5, 0, {0.06f}}, {POINT, 5, 0, {0.05f, 0, -0.01f}}, {POINT, 5, 0, {-0.05f, 0, -0.01f}}, {OFFSET, 5, 0, {0, 0, -0.02f}}, {FLOOR, 6, 0, {0.06f}}, {POINT, 6, 0, {0.05f, 0, -0.01f}},
    {POINT, 6, 0, {-0.05f, 0, -0.01f}}, {OFFSET, 6, 0, {0, 0, -0.02f}}, {FLOOR, 7, 0, {0.06f}}, {POINT, 7, 0, {0.05f, 0, -0.01f}}, {POINT, 7, 0, {-0.05f, 0, -0.01f}}, {OFFSET, 7, 0, {0, 0, -0.02f}},
    {FLOOR, 8, 0, {0.06f}}, {POINT, 8, 0, {0.05f, 0, -0.01f}}, {POINT, 8, 0, {-0.05f, 0, -0.01f}}, {OFFSET, 8, 0, {0, 0, -0.02f}}, {FLOOR, 9, 0, {0.06f}}, {POINT, 9, 0, {0.05f, 0, -0.01f}},
    {POINT, 9, 0, {-0.05f, 0, -0.01f}}, {OFFSET, 9, 0, {0, 0, -0.02f}}, {ROUND, 9, 0, {0.14f, 0, 0.45f}}, {HANGS, 2}, {HANGS, 3}, {HANGS, 4}, {HANGS, 5}, {HANGS, 6}, {HANGS, 7}, {HANGS, 8}, {HANGS, 9}, {0}};
static const Step jax_1[] = {{0}};
static const Step jax_2[] = {
    {TOWARDS, 7, 8}, {TOWARDS, 11, 12}, {TOWARDS, 12, 13}, {TOWARDS, 13, 14}, {TOWARDS, 14, 10}, {TOWARDS, 8, 9}, {TOWARDS, 9, 10}, {TOWARDS, 10, 14}, {BETWEEN, 10, 14, {0.062f, 1}},
    {PLANE, 9, 0, {0, 0.7433f, -0.669f, 0.1739f}}, {HANGS, 2}, {HANGS, 3}, {HANGS, 5}, {HANGS, 6}, {PLANE, 9, 0, {0, 0, 1, 0.18f}}, {HANGS, 8}, {HANGS, 9}, {HANGS, 12}, {HANGS, 13},
    {PLANE, 9, 0, {0, 0, 1, 0.21f}}, {HANGS, 10}, {HANGS, 14}, {PLANE, 9, 0, {0, 1, 0, -0.13f}}, {HANGS, 10}, {HANGS, 14}, {0}};
static const Step plain[] = {{0}};
static const Step sonya_1[] = {
    {0}};
static const Step sonya_2[] = {
    {0}};
static const Step kitana_1[] = {
    {ROUND, 16, 0, 0.11f, 0, 0}, {HANGS, 11}, {ROUND, 16, 0, 0.15f, 0, 0}, {HANGS, 12}, {HANGS, 13}, {PLANE, 9, 0, 0, 0.6247f, -0.7809f, 0.1218f}, {HANGS, 1}, {PLANE, 9, 0, 0, 0.6247f, -0.7809f, 0.0968f},
    {HANGS, 2}, {PLANE, 9, 0, 0, 0, -1, 0.06f}, {HANGS, 3}, {PLANE, 3, 0, 0, 0, -1, 0.11f}, {HANGS, 4}, {PLANE, 0, 0, 0, 0, -1, 0.12f}, {HANGS, 5}, {HANGS, 6}, {HANGS, 7}, {HANGS, 8}, {HANGS, 9}, {0}};
static const Step kitana_2[] = {
    {ROUND, 16, 0, 0.11f, 0, 0}, {HANGS, 11}, {ROUND, 16, 0, 0.15f, 0, 0}, {HANGS, 12}, {HANGS, 13}, {PLANE, 9, 0, 0, 0.6247f, -0.7809f, 0.1218f}, {HANGS, 1}, {PLANE, 9, 0, 0, 0.6247f, -0.7809f, 0.0968f},
    {HANGS, 2}, {PLANE, 9, 0, 0, 0, -1, 0.06f}, {HANGS, 3}, {PLANE, 3, 0, 0, 0, -1, 0.11f}, {HANGS, 4}, {PLANE, 0, 0, 0, 0, -1, 0.12f}, {HANGS, 5}, {HANGS, 6}, {HANGS, 7}, {HANGS, 8}, {HANGS, 9}, {0}};
static const Step cage_1[] = {
    {FLOOR, 1, 0, 0.03f}, {FLOOR, 5, 0, 0.03f}, {FLOOR, 6, 0, 0.03f}, {OFFSET, 6, 0, -0.01f, 0, 0.005f}, {FLOOR, 7, 0, 0.03f}, {OFFSET, 7, 0, -0.01f, 0, 0.005f}, {FLOOR, 8, 0, 0.03f},
    {OFFSET, 8, 0, -0.01f, 0, 0.005f}, {FLOOR, 2, 0, 0.03f}, {OFFSET, 2, 0, -0.01f, 0, 0.01f}, {FLOOR, 3, 0, 0.03f}, {OFFSET, 3, 0, -0.01f, 0, 0.01f}, {FLOOR, 4, 0, 0.03f}, {OFFSET, 4, 0, -0.01f, 0, 0.01f},
    {ROUND, 4, 0, 0.105f, 0, 0}, {HANGS, 2}, {HANGS, 6}, {HANGS, 7}, {ROUND, 4, 0, 0.11f, 0, 0}, {HANGS, 3}, {HANGS, 8}, {ROUND, 4, 0, 0.12f, 0, 0}, {HANGS, 4}, {PLANE, 0, 0, 0.7619f, -0.6476f, 0, 0.1402f},
    {HANGS, 2}, {HANGS, 3}, {HANGS, 4}, {HANGS, 6}, {HANGS, 7}, {HANGS, 8}, {0}};
static const Step quanchi_1[] = {
    {DEPTH, 1, 0, -0.12f}, {DEPTH, 2, 0, 0.12f}, {OFFSET, 2, 0, 0.03f, 0, 0.04f}, {OFFSET, 3, 0, 0.025f, 0, 0.045f}, {OFFSET, 4, 0, 0.02f, 0, 0.005f}, {OFFSET, 5, 0, 0.02f, 0, 0.005f},
    {OFFSET, 7, 0, -0.03f, 0, 0.04f}, {OFFSET, 8, 0, -0.025f, 0, 0.045f}, {OFFSET, 9, 0, -0.02f, 0, 0.005f}, {OFFSET, 10, 0, -0.02f, 0, 0.005f}, {POINT, 16, 0, -0.08f, 0, 0.06f},
    {OFFSET, 16, 0, 0.015f, 0, -0.05f}, {OFFSET, 17, 0, 0.015f, 0, -0.05f}, {POINT, 18, 0, 0, 0.05f, 0}, {OFFSET, 18, 0, 0.015f, 0, -0.05f}, {POINT, 12, 0, 0.08f, 0, 0.06f},
    {OFFSET, 12, 0, -0.015f, 0, -0.05f}, {POINT, 13, 0, 0, 0.05f, 0}, {OFFSET, 13, 0, -0.015f, 0, -0.05f}, {OFFSET, 14, 0, -0.015f, 0, -0.05f}, {BETWEEN, 8, 3, 0.2f, 0.01f}, {BETWEEN, 9, 4, 0.2f, 0.01f},
    {BETWEEN, 10, 5, 0.2f, 0.01f}, {ROUND, 1, 0, 0.12f, 0, 0}, {HANGS, 7}, {ROUND, 4, 0, 0.12f, 0, 0}, {HANGS, 7}, {HANGS, 8}, {HANGS, 9}, {HANGS, 10}, {HANGS, 12}, {HANGS, 13}, {HANGS, 14},
    {ROUND, 2, 0, 0.12f, 0, 0}, {HANGS, 2}, {ROUND, 5, 0, 0.12f, 0, 0}, {HANGS, 2}, {HANGS, 3}, {HANGS, 4}, {HANGS, 5}, {HANGS, 16}, {HANGS, 17}, {HANGS, 18}, {PLANE, 1, 0, -0.8944f, 0, 0.4472f, 0.0894f},
    {HANGS, 7}, {HANGS, 8}, {HANGS, 9}, {HANGS, 10}, {PLANE, 1, 0, -0.9806f, 0, 0.1961f, 0.1667f}, {HANGS, 2}, {HANGS, 3}, {HANGS, 4}, {HANGS, 5}, {PLANE, 2, 0, 0.8944f, 0, 0.4472f, 0.0894f}, {HANGS, 2},
    {HANGS, 3}, {HANGS, 4}, {HANGS, 5}, {PLANE, 2, 0, 0.9806f, 0, 0.1961f, 0.1667f}, {HANGS, 7}, {HANGS, 8}, {HANGS, 9}, {HANGS, 10}, {PLANE, 0, 0, 0, -0.0499f, 0.9988f, 0.1398f}, {HANGS, 7}, {HANGS, 8},
    {HANGS, 9}, {HANGS, 2}, {HANGS, 3}, {HANGS, 4}, {0}};
static const Step kano_1[] = {
    {DEPTH, 1, 0, -0.05f}, {DEPTH, 2, 0, 0.02f}, {DEPTH, 3, 0, -0.08f}, {OFFSET, 6, 0, 0.04f, -0.01f, 0}, {OFFSET, 15, 0, -0.04f, -0.01f, 0}, {OFFSET, 10, 0, 0, -0.01f, -0.03f},
    {OFFSET, 1, 0, 0.03f, -0.01f, 0.02f}, {OFFSET, 19, 0, -0.03f, -0.01f, 0.02f}, {OFFSET, 20, 0, -0.03f, -0.01f, 0.02f}, {OFFSET, 21, 0, -0.03f, -0.01f, 0.02f}, {OFFSET, 22, 0, -0.03f, -0.02f, 0.01f},
    {OFFSET, 23, 0, -0.03f, -0.02f, 0.01f}, {OFFSET, 2, 0, 0.03f, -0.01f, 0.02f}, {OFFSET, 3, 0, 0.03f, -0.01f, 0.02f}, {OFFSET, 4, 0, 0.03f, -0.02f, 0.01f}, {OFFSET, 5, 0, 0.03f, -0.02f, 0.01f},
    {OFFSET, 11, 0, 0, -0.01f, -0.03f}, {OFFSET, 12, 0, 0, -0.01f, -0.03f}, {OFFSET, 13, 0, 0, -0.01f, -0.03f}, {OFFSET, 14, 0, 0, -0.01f, -0.03f}, {OFFSET, 16, 0, -0.04f, -0.01f, 0},
    {OFFSET, 17, 0, -0.04f, -0.01f, 0}, {OFFSET, 18, 0, -0.04f, -0.02f, 0}, {OFFSET, 7, 0, 0.04f, -0.01f, 0}, {OFFSET, 8, 0, 0.04f, -0.01f, 0}, {OFFSET, 9, 0, 0.04f, -0.02f, 0}, {PLANE, 9, 0, 0, 0, 1, 0.1f},
    {HANGS, 25}, {PLANE, 9, 0, 0, -0.1483f, 0.9889f, 0.1681f}, {HANGS, 26}, {HANGS, 27}, {PLANE, 5, 0, -0.9806f, 0, -0.1961f, 0.0981f}, {HANGS, 18}, {HANGS, 23}, {PLANE, 4, 0, 0.9806f, 0, -0.1961f, 0.0981f},
    {HANGS, 9}, {HANGS, 5}, {PLANE, 6, 0, 0, 0, -1, 0.12f}, {HANGS, 11}, {HANGS, 12}, {PLANE, 3, 0, 0, 0, -1, 0.12f}, {HANGS, 13}, {HANGS, 14}, {ROUND, 3, 0, 0.15f, 1, 1}, {HANGS, 13}, {HANGS, 14},
    {ROUND, 3, 0, 0.2f, 1, 1}, {HANGS, 4}, {HANGS, 5}, {HANGS, 22}, {HANGS, 23}, {ROUND, 3, 0, 0.21f, 1, 1}, {HANGS, 8}, {HANGS, 9}, {HANGS, 17}, {HANGS, 18}, {ROUND, 4, 0, 0.12f, 0, 0}, {HANGS, 4},
    {HANGS, 5}, {ROUND, 5, 0, 0.12f, 0, 0}, {HANGS, 22}, {HANGS, 23}, {BETWEEN, 4, 8, 0.11f, 0.2f}, {BETWEEN, 22, 17, 0.11f, 0.2f}, {BETWEEN, 17, 13, 0.12f, 0.2f}, {BETWEEN, 8, 13, 0.12f, 0.2f},
    {BETWEEN, 5, 9, 0.12f, 0.2f}, {BETWEEN, 23, 18, 0.12f, 0.2f}, {BETWEEN, 18, 14, 0.13f, 0.2f}, {BETWEEN, 9, 14, 0.13f, 0.2f}, {0}};
static const Step kano_2[] = {
    {DEPTH, 4, 0, -0.1f}, {DEPTH, 5, 0, -0.1f}, {DEPTH, 6, 0, -0.1f}, {DEPTH, 7, 0, -0.1f}, {PLANE, 6, 0, 0, 0, 1, 0}, {HANGS, 2}, {PLANE, 6, 0, 0, 0, -1, -0.03f}, {HANGS, 2}, {PLANE, 3, 0, 0, 0, 1, 0},
    {HANGS, 3}, {HANGS, 4}, {HANGS, 5}, {PLANE, 3, 0, 0, 0, -1, -0.03f}, {HANGS, 3}, {HANGS, 4}, {HANGS, 5}, {PLANE, 6, 0, -1, 0, 0, -0.11f}, {HANGS, 2}, {PLANE, 3, 0, -1, 0, 0, 0}, {HANGS, 3},
    {PLANE, 3, 0, -1, 0, 0, 0.11f}, {HANGS, 4}, {PLANE, 3, 0, -1, 0, 0, 0.22f}, {HANGS, 5}, {0}};
static const Step cyrax_1[] = {
    {OFFSET, 22, 0, 0, 0, -0.02f}, {OFFSET, 23, 0, 0, 0, -0.02f}, {OFFSET, 24, 0, 0, 0, -0.02f}, {OFFSET, 16, 0, 0, 0, -0.02f}, {OFFSET, 17, 0, 0, 0, -0.02f}, {OFFSET, 18, 0, 0, 0, -0.02f},
    {OFFSET, 10, 0, 0, 0, -0.02f}, {OFFSET, 11, 0, 0, 0, -0.02f}, {OFFSET, 12, 0, 0, 0, -0.02f}, {OFFSET, 4, 0, 0, 0, -0.02f}, {OFFSET, 5, 0, 0, 0, -0.02f}, {OFFSET, 6, 0, 0, 0, -0.02f},
    {PLANE, 9, 0, 0, 0.0995f, -0.995f, 0.199f}, {HANGS, 4}, {HANGS, 5}, {HANGS, 6}, {HANGS, 10}, {HANGS, 11}, {HANGS, 12}, {HANGS, 16}, {HANGS, 17}, {HANGS, 18}, {HANGS, 22}, {HANGS, 23}, {HANGS, 24},
    {ROUND, 9, 0, 0.2f, 0.2f, 0}, {HANGS, 5}, {HANGS, 6}, {HANGS, 11}, {HANGS, 12}, {HANGS, 17}, {HANGS, 18}, {HANGS, 23}, {HANGS, 24}, {ROUND, 18, 0, 0.14f, -0.1f, 0}, {HANGS, 5}, {HANGS, 6}, {HANGS, 11},
    {HANGS, 12}, {HANGS, 17}, {HANGS, 18}, {HANGS, 23}, {HANGS, 24}, {ROUND, 19, 0, 0.14f, -0.1f, 0}, {HANGS, 5}, {HANGS, 6}, {HANGS, 11}, {HANGS, 12}, {HANGS, 17}, {HANGS, 18}, {HANGS, 23}, {HANGS, 24},
    {0}};
static const Step cyrax_2[] = {
    {DEPTH, 1, 0, 0.05f}, {DEPTH, 2, 0, -0.08f}, {OFFSET, 6, 0, -0.04f, 0, 0.01f}, {OFFSET, 7, 0, -0.04f, 0, 0.01f}, {OFFSET, 8, 0, -0.04f, 0, 0.01f}, {OFFSET, 2, 0, 0.04f, 0, 0.01f},
    {OFFSET, 3, 0, 0.04f, 0, 0.01f}, {OFFSET, 4, 0, 0.04f, 0, 0.01f}, {ROUND, 4, 0, 0.12f, 0, 0}, {HANGS, 6}, {HANGS, 7}, {HANGS, 8}, {ROUND, 5, 0, 0.12f, 0, 0}, {HANGS, 2}, {HANGS, 3}, {HANGS, 4}, {0}};
static const Step frost_1[] = {
    {DEPTH, 1, 0, 0.1f}, {DEPTH, 2, 0, -0.1f}, {DEPTH, 4, 0, -0.1f}, {OFFSET, 12, 0, -0.04f, 0, 0.01f}, {OFFSET, 13, 0, -0.04f, 0, 0.02f}, {OFFSET, 14, 0, -0.04f, 0, 0.02f},
    {OFFSET, 15, 0, -0.04f, 0, 0.02f}, {OFFSET, 7, 0, 0.04f, 0, 0.01f}, {OFFSET, 8, 0, 0.04f, 0, 0.02f}, {OFFSET, 9, 0, 0.04f, 0, 0.02f}, {OFFSET, 10, 0, 0.04f, 0, 0.02f},
    {OFFSET, 2, 0, -0.04f, 0.02f, 0.02f}, {OFFSET, 3, 0, -0.04f, 0.02f, 0.02f}, {OFFSET, 4, 0, -0.04f, 0.02f, 0.02f}, {OFFSET, 5, 0, -0.04f, 0.02f, 0.02f}, {ROUND, 2, 0, 0.11f, 0, 0}, {HANGS, 7},
    {ROUND, 1, 0, 0.11f, 0, 0}, {HANGS, 12}, {ROUND, 5, 0, 0.12f, 0, 0}, {HANGS, 2}, {HANGS, 3}, {HANGS, 4}, {HANGS, 5}, {HANGS, 7}, {HANGS, 8}, {HANGS, 9}, {HANGS, 10}, {ROUND, 4, 0, 0.11f, 0, 0},
    {HANGS, 12}, {HANGS, 13}, {HANGS, 14}, {HANGS, 15}, {0}};
static const Step frost_2[] = {
    {DEPTH, 1, 0, 0.05f}, {DEPTH, 2, 0, -0.1f}, {DEPTH, 3, 0, 0.05f}, {DEPTH, 4, 0, -0.1f}, {PLANE, 0, 0, 0, 0, -1, 0.12f}, {ROUND, 1, 0, 0.11f, 0.2f, 0.1f}, {ROUND, 2, 0, 0.11f, 0.2f, 0.1f},
    {ROUND, 4, 0, 0.13f, 0, -0.02f}, {ROUND, 5, 0, 0.13f, 0, -0.02f}, {ROUND, 7, 0, 0.11f, 0, 0}, {ROUND, 8, 0, 0.11f, 0, 0}, {0}};
static const Step reptile_1[] = {
    {DEPTH, 1, 0, -0.08f}, {DEPTH, 2, 0, -0.08f}, {POINT, 14, 0, -0.06f, 0, 0}, {POINT, 14, 0, 0.06f, 0, 0}, {OFFSET, 14, 0, 0, 0, 0.04f}, {POINT, 15, 0, -0.04f, 0, 0}, {POINT, 15, 0, 0.04f, 0, 0},
    {OFFSET, 15, 0, 0, 0, 0.04f}, {FLOOR, 3, 0, 0.1f}, {FLOOR, 4, 0, 0.08f}, {FLOOR, 5, 0, 0.065f}, {FLOOR, 6, 0, 0.05f}, {FLOOR, 7, 0, 0.04f}, {FLOOR, 8, 0, 0.037f}, {FLOOR, 9, 0, 0.033f},
    {FLOOR, 10, 0, 0.03f}, {FLOOR, 11, 0, 0.023f}, {FLOOR, 12, 0, 0.02f}, {ROUND, 4, 0, 0.12f, 0, 0}, {HANGS, 14}, {HANGS, 15}, {ROUND, 5, 0, 0.12f, 0, 0}, {HANGS, 14}, {HANGS, 15}, {0}};
static const Step reptile_2[] = {
    {DEPTH, 1, 0, -0.09f}, {DEPTH, 2, 0, -0.1f}, {POINT, 14, 0, -0.06f, 0, 0}, {POINT, 14, 0, 0.06f, 0, 0}, {OFFSET, 14, 0, 0, 0, 0.04f}, {POINT, 15, 0, -0.05f, 0, 0}, {POINT, 15, 0, 0.05f, 0, 0},
    {OFFSET, 15, 0, 0, 0, 0.04f}, {FLOOR, 3, 0, 0.1f}, {FLOOR, 4, 0, 0.08f}, {FLOOR, 5, 0, 0.065f}, {FLOOR, 6, 0, 0.05f}, {FLOOR, 7, 0, 0.04f}, {FLOOR, 8, 0, 0.037f}, {FLOOR, 9, 0, 0.033f},
    {FLOOR, 10, 0, 0.03f}, {FLOOR, 11, 0, 0.023f}, {FLOOR, 12, 0, 0.02f}, {ROUND, 4, 0, 0.12f, 0, 0}, {HANGS, 14}, {HANGS, 15}, {ROUND, 5, 0, 0.12f, 0, 0}, {HANGS, 14}, {HANGS, 15}, {0}};
static const Step nitara_1[] = {
    {OFFSET, 20, 0, 0, 0, -0.02f}, {OFFSET, 16, 0, 0, 0, -0.02f}, {OFFSET, 17, 0, 0, 0, -0.02f}, {OFFSET, 18, 0, 0, 0, -0.02f}, {OFFSET, 12, 0, 0, 0, -0.02f}, {OFFSET, 13, 0, 0, 0, -0.02f},
    {OFFSET, 14, 0, 0, 0, -0.02f}, {PLANE, 9, 0, 0, 0.9285f, 0.3714f, 0.0817f}, {HANGS, 22}, {HANGS, 23}, {HANGS, 24}, {HANGS, 25}, {HANGS, 26}, {PLANE, 0, 0, 0, -0.6247f, -0.7809f, 0.1406f}, {HANGS, 12},
    {HANGS, 13}, {HANGS, 14}, {HANGS, 16}, {HANGS, 17}, {HANGS, 18}, {HANGS, 20}, {ROUND, 7, 0, 0.12f, 0, 0}, {HANGS, 12}, {HANGS, 13}, {HANGS, 14}, {HANGS, 20}, {ROUND, 8, 0, 0.12f, 0, 0}, {HANGS, 16},
    {HANGS, 17}, {HANGS, 18}, {HANGS, 20}, {0}};
static const Step nitara_2[] = {
    {PLANE, 9, 0, 0, 0.9285f, 0.3714f, 0.0817f}, {HANGS, 22}, {HANGS, 23}, {HANGS, 24}, {HANGS, 25}, {HANGS, 26}, {0}};
static const Step kunglao_1[] = {
    {DEPTH, 1, 0, 0.06f}, {DEPTH, 2, 0, -0.06f}, {DEPTH, 3, 0, -0.06f}, {DEPTH, 4, 0, -0.06f}, {DEPTH, 5, 0, -0.06f}, {OFFSET, 1, 0, -0.01f, 0, 0.02f}, {OFFSET, 5, 0, 0.01f, 0, 0.02f},
    {OFFSET, 22, 0, 0, 0, 0.03f}, {OFFSET, 23, 0, 0, 0, 0.03f}, {OFFSET, 24, 0, 0, 0, 0.03f}, {OFFSET, 14, 0, 0, 0, -0.03f}, {OFFSET, 15, 0, 0, 0, -0.03f}, {OFFSET, 16, 0, 0, 0, -0.03f},
    {OFFSET, 10, 0, 0, 0, -0.03f}, {OFFSET, 11, 0, 0, 0, -0.03f}, {OFFSET, 12, 0, 0, 0, -0.03f}, {OFFSET, 6, 0, 0.01f, 0, 0.02f}, {OFFSET, 7, 0, 0.01f, 0, 0.02f}, {OFFSET, 8, 0, 0.01f, 0, 0.02f},
    {OFFSET, 2, 0, -0.01f, 0, 0.02f}, {OFFSET, 3, 0, -0.01f, 0, 0.02f}, {OFFSET, 4, 0, -0.01f, 0, 0.02f}, {BETWEEN, 2, 22, 0.15f, 0.15f}, {BETWEEN, 6, 22, 0.15f, 0.15f}, {BETWEEN, 3, 23, 0.15f, 0.15f},
    {BETWEEN, 7, 23, 0.15f, 0.15f}, {BETWEEN, 4, 24, 0.15f, 0.15f}, {BETWEEN, 8, 24, 0.15f, 0.15f}, {ROUND, 5, 0, 0.13f, 1, 1}, {HANGS, 6}, {HANGS, 7}, {HANGS, 2}, {HANGS, 3}, {HANGS, 22}, {HANGS, 23},
    {HANGS, 14}, {HANGS, 15}, {HANGS, 16}, {ROUND, 4, 0, 0.13f, 1, 1}, {HANGS, 6}, {HANGS, 7}, {HANGS, 2}, {HANGS, 3}, {HANGS, 22}, {HANGS, 23}, {HANGS, 10}, {HANGS, 11}, {HANGS, 12},
    {PLANE, 16, 0, 0, 0.1961f, -0.9806f, 0.1177f}, {HANGS, 18}, {HANGS, 19}, {HANGS, 20}, {PLANE, 0, 0, 0, 0.0995f, 0.995f, 0.1194f}, {HANGS, 4}, {HANGS, 8}, {HANGS, 24},
    {PLANE, 1, 0, -0.545f, 0, 0.8384f, 0.1593f}, {HANGS, 1}, {HANGS, 2}, {HANGS, 3}, {HANGS, 5}, {HANGS, 6}, {HANGS, 7}, {HANGS, 22}, {HANGS, 22}, {HANGS, 23}, {PLANE, 2, 0, 0.545f, 0, 0.8384f, 0.1593f},
    {HANGS, 1}, {HANGS, 2}, {HANGS, 3}, {HANGS, 5}, {HANGS, 6}, {HANGS, 7}, {HANGS, 22}, {HANGS, 22}, {HANGS, 23}, {0}};
static const Step kunglao_2[] = {
    {DEPTH, 1, 0, -0.09f}, {DEPTH, 2, 0, -0.09f}, {DEPTH, 3, 0, -0.13f}, {OFFSET, 23, 0, 0, 0, 0.08f}, {OFFSET, 14, 0, -0.08f, 0.02f, -0.02f}, {OFFSET, 15, 0, -0.08f, 0.03f, -0.02f},
    {OFFSET, 16, 0, -0.08f, 0.04f, -0.02f}, {OFFSET, 10, 0, -0.08f, 0.02f, 0.02f}, {OFFSET, 11, 0, -0.08f, 0.03f, 0.02f}, {OFFSET, 12, 0, -0.08f, 0.04f, 0.02f}, {OFFSET, 6, 0, 0.08f, 0.02f, -0.02f},
    {OFFSET, 7, 0, 0.08f, 0.03f, -0.02f}, {OFFSET, 8, 0, 0.08f, 0.04f, -0.02f}, {OFFSET, 2, 0, 0.08f, 0.02f, 0.02f}, {OFFSET, 3, 0, 0.08f, 0.03f, 0.02f}, {OFFSET, 4, 0, 0.08f, 0.04f, 0.02f},
    {POINT, 24, 0, 0.04f, 0, 0}, {POINT, 24, 0, -0.04f, 0, 0}, {OFFSET, 24, 0, 0, 0, 0.08f}, {OFFSET, 25, 0, 0.04f, 0, 0.08f}, {OFFSET, 26, 0, -0.04f, 0, 0.08f}, {BETWEEN, 4, 8, 0.088f, 0.3f},
    {BETWEEN, 12, 16, 0.088f, 0.3f}, {ROUND, 2, 0, 0.14f, -0, 0}, {HANGS, 23}, {HANGS, 24}, {HANGS, 25}, {HANGS, 26}, {ROUND, 1, 0, 0.14f, -0, 0}, {HANGS, 23}, {HANGS, 24}, {HANGS, 25}, {HANGS, 26},
    {ROUND, 5, 0, 0.14f, -0, 0}, {HANGS, 24}, {HANGS, 25}, {HANGS, 26}, {HANGS, 10}, {HANGS, 11}, {HANGS, 12}, {HANGS, 14}, {HANGS, 15}, {HANGS, 16}, {ROUND, 4, 0, 0.14f, -0, 0}, {HANGS, 24}, {HANGS, 25},
    {HANGS, 26}, {HANGS, 2}, {HANGS, 3}, {HANGS, 4}, {HANGS, 6}, {HANGS, 7}, {HANGS, 8}, {0}};
static const Step mavado_1[] = {
    {DEPTH, 1, 0, 0.05f}, {DEPTH, 2, 0, 0.05f}, {DEPTH, 3, 0, -0.05f}, {DEPTH, 4, 0, -0.05f}, {OFFSET, 28, 0, 0.02f, 0, -0.01f}, {OFFSET, 29, 0, 0.02f, 0, -0.01f}, {OFFSET, 30, 0, 0.02f, 0, -0.01f},
    {OFFSET, 31, 0, 0.02f, 0, -0.01f}, {OFFSET, 32, 0, 0.02f, 0, -0.01f}, {OFFSET, 16, 0, -0.02f, 0, -0.01f}, {OFFSET, 17, 0, -0.02f, 0, -0.01f}, {OFFSET, 18, 0, -0.02f, 0, -0.01f},
    {OFFSET, 19, 0, -0.02f, 0, -0.01f}, {OFFSET, 20, 0, -0.02f, 0, -0.01f}, {OFFSET, 22, 0, 0, 0, -0.04f}, {OFFSET, 23, 0, 0, 0, -0.04f}, {OFFSET, 24, 0, 0, 0, -0.04f}, {OFFSET, 25, 0, -0.01f, 0, -0.04f},
    {OFFSET, 26, 0, 0.01f, 0, -0.04f}, {OFFSET, 9, 0, -0.01f, 0, 0.01f}, {OFFSET, 10, 0, -0.01f, 0, 0.01f}, {OFFSET, 11, 0, -0.03f, 0, 0.02f}, {OFFSET, 12, 0, -0.03f, 0, 0.03f},
    {OFFSET, 13, 0, -0.02f, 0, -0.02f}, {OFFSET, 14, 0, -0.01f, 0, -0.03f}, {OFFSET, 2, 0, 0.01f, 0, 0.01f}, {OFFSET, 3, 0, 0.01f, 0, 0.01f}, {OFFSET, 4, 0, 0.03f, 0, 0.02f}, {OFFSET, 5, 0, 0.03f, 0, 0.03f},
    {OFFSET, 6, 0, 0.02f, 0, -0.02f}, {OFFSET, 7, 0, 0.01f, 0, -0.03f}, {PLANE, 0, 0, 0, 0, -1, -0.2f}, {HANGS, 3}, {HANGS, 4}, {HANGS, 5}, {HANGS, 6}, {HANGS, 10}, {HANGS, 11}, {HANGS, 12}, {HANGS, 13},
    {PLANE, 0, 0, 0, 0, -1, -0.05f}, {HANGS, 29}, {HANGS, 30}, {HANGS, 31}, {HANGS, 32}, {HANGS, 17}, {HANGS, 18}, {HANGS, 19}, {HANGS, 20}, {ROUND_ABS, 9, 0, 0.22f, 0.5f, 0.5f}, {HANGS, 2}, {HANGS, 9},
    {ROUND_ABS, 3, 0, 0.21f, 0.5f, 0.5f}, {HANGS, 3}, {HANGS, 10}, {PLANE, 6, 0, 1, 0, 0, 0.06f}, {HANGS, 2}, {PLANE, 1, 0, 0.9806f, 0, 0.1961f, 0.0784f}, {HANGS, 3}, {PLANE, 1, 0, 1, 0, 0, 0.1f},
    {HANGS, 4}, {PLANE, 1, 0, 0.995f, 0, -0.0995f, 0.1095f}, {HANGS, 5}, {PLANE, 1, 0, 0.9806f, 0, -0.1961f, 0.0883f}, {HANGS, 6}, {HANGS, 7}, {ROUND_ABS, 7, 0, 0.09f, 0, 0}, {HANGS, 7}, {HANGS, 31},
    {HANGS, 32}, {PLANE, 6, 0, -1, 0, 0, 0.06f}, {HANGS, 9}, {PLANE, 2, 0, -0.9806f, 0, 0.1961f, 0.0784f}, {HANGS, 10}, {PLANE, 2, 0, -1, 0, 0, 0.1f}, {HANGS, 11},
    {PLANE, 2, 0, -0.995f, 0, -0.0995f, 0.1095f}, {HANGS, 12}, {PLANE, 2, 0, -0.9806f, 0, -0.1961f, 0.0883f}, {HANGS, 13}, {HANGS, 14}, {ROUND_ABS, 8, 0, 0.09f, 0, 0}, {HANGS, 14}, {HANGS, 19}, {HANGS, 20},
    {ROUND_ABS, 3, 0, 0.21f, 0.5f, 0.5f}, {HANGS, 28}, {HANGS, 29}, {HANGS, 16}, {HANGS, 17}, {PLANE, 3, 0, 0.669f, 0, -0.7433f, 0.1204f}, {HANGS, 28}, {HANGS, 30},
    {PLANE, 3, 0, 0.669f, 0, -0.7433f, 0.1472f}, {HANGS, 29}, {PLANE, 1, 0, 0.669f, 0, -0.7433f, 0.0803f}, {HANGS, 30}, {HANGS, 31}, {PLANE, 3, 0, -0.669f, 0, -0.7433f, 0.1204f}, {HANGS, 16}, {HANGS, 18},
    {PLANE, 3, 0, -0.669f, 0, -0.7433f, 0.1472f}, {HANGS, 17}, {PLANE, 2, 0, -0.669f, 0, -0.7433f, 0.0803f}, {HANGS, 18}, {HANGS, 19}, {PLANE, 3, 0, 0, 0, -1, 0.13f}, {HANGS, 22}, {HANGS, 23},
    {PLANE, 0, 0, 0, 0, -1, 0.09f}, {HANGS, 24}, {HANGS, 25}, {HANGS, 26}, {PLANE, 4, 0, 0, 0, -1, 0.06f}, {HANGS, 24}, {HANGS, 25}, {HANGS, 26}, {PLANE, 5, 0, 0, 0, -1, 0.06f}, {HANGS, 24}, {HANGS, 25},
    {HANGS, 26}, {BETWEEN, 6, 31, 0.22f, 0.12f}, {BETWEEN, 31, 24, 0.2f, 0.12f}, {BETWEEN, 13, 20, 0.22f, 0.12f}, {BETWEEN, 19, 24, 0.2f, 0.12f}, {BETWEEN, 7, 32, 0.24f, 0.18f},
    {BETWEEN, 32, 26, 0.18f, 0.18f}, {BETWEEN, 14, 20, 0.24f, 0.18f}, {BETWEEN, 20, 25, 0.18f, 0.18f}, {0}};
static const Step drahmin_1[] = {
    {FLOOR, 5, 0, 0.03f}, {FLOOR, 6, 0, 0.03f}, {FLOOR, 7, 0, 0.03f}, {FLOOR, 8, 0, 0.03f}, {FLOOR, 9, 0, 0.03f}, {FLOOR, 1, 0, 0.03f}, {FLOOR, 2, 0, 0.03f}, {FLOOR, 3, 0, 0.03f}, {FLOOR, 4, 0, 0.03f},
    {FLOOR, 10, 0, 0.03f}, {FLOOR, 11, 0, 0.03f}, {FLOOR, 12, 0, 0.03f}, {FLOOR, 13, 0, 0.03f}, {FLOOR, 14, 0, 0.03f}, {0}};
static const Step drahmin_2[] = {
    {DEPTH, 1, 0, 0.05f}, {DEPTH, 2, 0, -0.08f}, {FLOOR, 6, 0, 0.05f}, {OFFSET, 6, 0, -0.01f, 0, 0.01f}, {FLOOR, 1, 0, 0.05f}, {OFFSET, 1, 0, 0.01f, 0, 0.01f}, {FLOOR, 2, 0, 0.05f},
    {OFFSET, 2, 0, 0.01f, 0, 0.01f}, {FLOOR, 3, 0, 0.05f}, {OFFSET, 3, 0, 0.01f, 0, 0.01f}, {FLOOR, 4, 0, 0.05f}, {OFFSET, 4, 0, 0.01f, 0, 0.01f}, {FLOOR, 5, 0, 0.05f}, {OFFSET, 5, 0, 0.01f, 0, 0.01f},
    {FLOOR, 7, 0, 0.05f}, {OFFSET, 7, 0, -0.01f, 0, 0.01f}, {FLOOR, 8, 0, 0.05f}, {OFFSET, 8, 0, -0.01f, 0, 0.01f}, {FLOOR, 9, 0, 0.05f}, {OFFSET, 9, 0, -0.01f, 0, 0.01f}, {FLOOR, 10, 0, 0.05f},
    {OFFSET, 10, 0, -0.01f, 0, 0.01f}, {FLOOR, 11, 0, 0.05f}, {FLOOR, 12, 0, 0.05f}, {OFFSET, 12, 0, 0.01f, 0, 0.01f}, {FLOOR, 13, 0, 0.05f}, {OFFSET, 13, 0, 0.01f, 0, 0.01f}, {FLOOR, 14, 0, 0.05f},
    {OFFSET, 14, 0, 0.01f, 0, 0.01f}, {FLOOR, 15, 0, 0.05f}, {OFFSET, 15, 0, 0.01f, 0, 0.01f}, {FLOOR, 16, 0, 0.05f}, {OFFSET, 16, 0, 0.01f, 0, 0.01f}, {PLANE, 9, 0, 0, 0, 1, -0.02f}, {HANGS, 14},
    {HANGS, 15}, {HANGS, 16}, {ROUND, 6, 0, 0.23f, 1, 1}, {HANGS, 12}, {HANGS, 13}, {HANGS, 14}, {ROUND, 3, 0, 0.21f, 1, 1}, {HANGS, 15}, {HANGS, 16}, {ROUND, 4, 0, 0.12f, 0, 0}, {HANGS, 6}, {HANGS, 7},
    {HANGS, 8}, {HANGS, 9}, {HANGS, 10}, {ROUND, 5, 0, 0.12f, 0, 0}, {HANGS, 1}, {HANGS, 2}, {HANGS, 3}, {HANGS, 4}, {HANGS, 5}, {PLANE, 1, 0, -0.8944f, 0, 0.4472f, 0.0805f}, {HANGS, 7}, {HANGS, 8},
    {HANGS, 9}, {HANGS, 10}, {PLANE, 1, 0, -0.9806f, 0, 0.1961f, 0.1667f}, {HANGS, 2}, {HANGS, 3}, {HANGS, 4}, {HANGS, 5}, {PLANE, 2, 0, 0.8944f, 0, 0.4472f, 0.0805f}, {HANGS, 2}, {HANGS, 3}, {HANGS, 4},
    {HANGS, 5}, {PLANE, 2, 0, 0.9806f, 0, 0.1961f, 0.1667f}, {HANGS, 7}, {HANGS, 8}, {HANGS, 9}, {HANGS, 10}, {PLANE, 0, 0, 0, -0.1483f, 0.9889f, 0.1088f}, {HANGS, 1}, {HANGS, 2}, {HANGS, 3}, {HANGS, 6},
    {HANGS, 7}, {HANGS, 8}, {0}};

/* ---- which there are ---- */

enum { RAIDEN = 23, SCORPION = 0, SUBZERO = 3, LIMEI = 9, KENSHI = 12, BORAICHO = 10, JAX = 33, QUAN_CHI = 35, KUNG_LAO, CAGE, SONYA, NITARA, SHANG, FROST, KITANA, DRAHMIN, KANO = 45, CYRAX, REPTILE, MAVADO, HSU_HAO, LIU_KANG = 16, MONSTER = DEADLY_OUTFITS, GHOST, MOLOCHS = BOSS_OUTFITS, OUTFITS };
/* face: which of the ten bones of the face it has */
/* The Monster is Deception's own, from freak.ssf and the start of freak.mko: a fighter by himself there, who fights just as Scorpion does. */
static const Step monster[] = {
    {DEPTH, 141, 0, {-0.05f}}, {SPAN, 0, 0, {0.09f, 0.09f, 0.11f, 0.11f}}, {HANGS, 1}, {POINT, 2, 0, {0.1f, 0, 0}}, {POINT, 2, 0, {-0.1f, 0, 0}}, {OFFSET, 2, 0, {0, 0, 0.2f}},
    {POINT, 3, 0, {0.12f, 0, 0}}, {POINT, 3, 0, {-0.12f, 0, 0}}, {OFFSET, 3, 0, {0, 0, 0.2f}}, {ROUND, 1, 0, {0.1f, 0.2f, 0.2f}}, {HANGS, 2}, {HANGS, 3}, {ROUND, 2, 0, {0.1f, 0.2f, 0.2f}}, {HANGS, 2}, {HANGS, 3},
    {ROUND, 4, 0, {0.1f, 0, 0}}, {HANGS, 3}, {ROUND, 5, 0, {0.1f, 0, 0}}, {HANGS, 3}, {0}};
static ClothInitEntry monster_cloth[3] = {{1, 0.7f, 0.03f, 0.3f, 0, 0.3f}, {2, 0.56f, 0.045f, 0.6f, 0.01f, 0.3f}, {3, 0.56f, 0.045f, 0.6f, 0.02f, 0.3f}};

/* The ghost of Liu Kang is a fighter by himself too, from liukang_ghost.ssf, made on the living one's bones. So he goes over the living one's outfit, the second, and has its face and its movements;
   only the hair hangs by numbers of its own, from liukang_ghost.mko. */
static const Step ghost[] = {{0}};
static ClothInitEntry ghost_cloth[5] = {{1, 0.48f, 0.05f, 0.5f}, {2, 0.48f, 0.05f, 0.5f}, {3, 0.48f, 0.05f, 0.5f}, {4, 0.48f, 0.05f, 0.5f}, {5, 0.48f, 0.05f, 0.5f}};

static const Step moloch_1[] = {
    {FLOOR, 1, 0, -0.05f}, {FLOOR, 2, 0, -0.05f}, {FLOOR, 3, 0, -0.05f}, {FLOOR, 4, 0, -0.05f}, {FLOOR, 5, 0, -0.05f}, {TOWARDS, 6, 7}, {FLOOR, 7, 0, 0.03f}, {TOWARDS, 7, 8}, {FLOOR, 8, 0, 0.03f},
    {TOWARDS, 8, 9}, {FLOOR, 9, 0, 0.03f}, {TOWARDS, 9, 10}, {FLOOR, 10, 0, 0.03f}, {TOWARDS, 11, 12}, {FLOOR, 12, 0, 0.03f}, {TOWARDS, 12, 13}, {FLOOR, 13, 0, 0.03f}, {TOWARDS, 13, 14},
    {FLOOR, 14, 0, 0.03f}, {TOWARDS, 14, 18}, {TOWARDS, 15, 16}, {FLOOR, 16, 0, 0.03f}, {TOWARDS, 16, 17}, {FLOOR, 17, 0, 0.03f}, {TOWARDS, 17, 18}, {FLOOR, 18, 0, 0.03f}, {TOWARDS, 18, 14},
    {BETWEEN, 14, 18, 0.03f, 1}, {BETWEEN, 13, 17, 0.15f, 0.1f}, {BETWEEN, 12, 16, 0.35f, 0.1f}, {ROUND, 4, 0, 0.21f, 0, 0}, {HANGS, 7}, {HANGS, 8}, {HANGS, 9}, {HANGS, 10}, {ROUND, 7, 0, 0.18f, 0, 0},
    {HANGS, 8}, {HANGS, 9}, {HANGS, 10}, {0}};

static const struct { int fighter, face; const Step* steps; const char* picture; } deadly[OUTFITS] = {
    {RAIDEN, 0x3FF, raiden_1, "RAIDEN_1"}, {RAIDEN, 0x3FF, raiden_2, "RAIDEN_2"}, {SCORPION, 0x3E1, scorpion, "SCORPION_1"}, {SCORPION, 0xC1, scorpion, "SCORPION_2"},
    {SUBZERO, 0x3FF, subzero, "SUBZERO_1"}, {SUBZERO, 0x3E0, subzero, "SUBZERO_2"}, {LIMEI, 0xFF, limei_1, "LIMEI_1"}, {LIMEI, 0xFF, limei_2, "LIMEI_2"},
    {KENSHI, 0x7F, kenshi_1, "KENSHI_1"}, {KENSHI, 0x3FF, kenshi_2, "KENSHI_2"}, {BORAICHO, 0xFF, boraicho_1, "BORAICHO_1"}, {BORAICHO, 0xFF, boraicho_2, "BORAICHO_2"},
    {JAX, 0x3FF, jax_1, "JAX_1"}, {JAX, 0x3FF, jax_2, "JAX_2"}, {SHANG, 0xFF, shang_1, "SHANG_1"}, {SHANG, 0xFF, shang_2, "SHANG_2"},
    {SONYA, 0x3FF, sonya_1, "SONYA_1"}, {SONYA, 0x3FF, sonya_2, "SONYA_2"}, {KITANA, 0x3FF, kitana_1, "KITANA_1"}, {KITANA, 0x3FF, kitana_2, "KITANA_2"}, {CAGE, 0x3FF, cage_1, "CAGE_1"},
    {CAGE, 0x3FF, plain, "CAGE_2"}, {QUAN_CHI, 0x3FF, quanchi_1, "QUANCHI_1"}, {QUAN_CHI, 0x3FF, plain, "QUANCHI_2"}, {KANO, 0x7F, kano_1, "KANO_1"}, {KANO, 0x7F, kano_2, "KANO_2"},
    {CYRAX, 0x0, cyrax_1, "CYRAX_1"}, {CYRAX, 0xFF, cyrax_2, "CYRAX_2"}, {HSU_HAO, 0xFF, plain, "HSUHAO_1"}, {HSU_HAO, 0xFF, plain, "HSUHAO_2"}, {FROST, 0xE1, frost_1, "FROST_1"},
    {FROST, 0xFF, frost_2, "FROST_2"}, {REPTILE, 0x3FF, reptile_1, "REPTILE_1"}, {REPTILE, 0x3FF, reptile_2, "REPTILE_2"}, {NITARA, 0x3FF, nitara_1, "NITARA_1"}, {NITARA, 0xFF, nitara_2, "NITARA_2"},
    {KUNG_LAO, 0x3FF, kunglao_1, "KUNGLAO_1"}, {KUNG_LAO, 0x3FF, kunglao_2, "KUNGLAO_2"}, {MAVADO, 0xFF, mavado_1, "MAVADO_1"}, {MAVADO, 0xFF, plain, "MAVADO_2"}, {DRAHMIN, 0x0, drahmin_1, "DRAHMIN_1"},
    {DRAHMIN, 0x0, drahmin_2, "DRAHMIN_2"},
    {SCORPION, 0, monster, "MONSTER"}, {LIU_KANG, 0x3FF, ghost, "GHOST"}, {MOLOCH, 0, moloch_1, "MOLOCH"}};

static int there(int which) {      /* the files; Deadly Alliance's are made from its disc, which not everyone has */
    static int found[3];                /* 1: yes, 2: no */
    static const char* const files[3] = {"outfits.ssf", "freak.ssf", "liukang_ghost.ssf"};
    if (found[which] == 0) found[which] = disc_file(files[which]) ? 1 : 2;
    return found[which] == 1;
}
static int deadly_fighter(int fighter) { return fighter >= JAX; }
static int number(int fighter, int look) {      /* in the list above, or -1 */
    if (look == LOOK_MONSTER) return fighter == SCORPION && there(1) ? MONSTER : -1;
    if (look == LOOK_GHOST) return fighter == LIU_KANG && there(2) ? GHOST : -1;
    if (fighter == MOLOCH) return look != LOOK_DEADLY_2 && there(0) ? MOLOCHS : -1;      /* he has one, whatever anybody asks for */
    if (look == LOOK_FIRST && deadly_fighter(fighter)) look = LOOK_DEADLY_1;     /* whoever is only in that game has no others */
    if (look != LOOK_DEADLY_1 && look != LOOK_DEADLY_2 || !there(0)) return -1;
    for (int i = 0; i < MONSTER; i += 2) if (deadly[i].fighter == deadly_usual(fighter)) return i + look - LOOK_DEADLY_1;
    return -1;
}
static int number_of(const PlyrInfo* p) { return number(p->player_index, outfit_look(p)); }
/* In his own two outfits of this game Raiden is dark: his lightning is red. */
int outfit_dark_raiden(int player) { const PlyrInfo* p = &g_game_info.players[player]; return p->player_index == RAIDEN && outfit_look(p) <= LOOK_SECOND; }
int outfit_ghost(int player) { return number_of(&g_game_info.players[player]) == GHOST; }
enum { TOWER_SLOT = FULL_MODEL_SLOT, ON_TOWER = FULL_MODEL_PLACES };
static PlyrInfo on_tower[ON_TOWER];
PlyrInfo* outfit_on_tower(int place) { return &on_tower[place]; }
static int tower_place(const PlyrInfo* p) { return p >= on_tower && p < on_tower + ON_TOWER ? (int)(p - on_tower) : -1; }
static int slot_of(const PlyrInfo* p) { return tower_place(p) >= 0 ? TOWER_SLOT + tower_place(p) : p->plyr_num == 0 ? 0x3000A : 0x4000A; }
static PlyrInfo* who(int slot) { return slot >= TOWER_SLOT && slot < TOWER_SLOT + ON_TOWER ? &on_tower[slot - TOWER_SLOT] : slot == 0x3000A ? &g_game_info.plyr0 : slot == 0x4000A ? &g_game_info.plyr1 : 0; }

int outfit_look(const PlyrInfo* p) { return p->flags_14_bits.outfit ? LOOK_DEADLY_1 - 1 + p->flags_14_bits.outfit : p->flags_14_bits.alternate_costume; }
void outfit_put_on(PlyrInfo* p, int look) {
    p->flags_14_bits.alternate_costume = look == LOOK_SECOND || look == LOOK_GHOST;
    p->flags_14_bits.outfit = look >= LOOK_DEADLY_1 ? look - LOOK_DEADLY_1 + 1 : 0;
}
int outfit_open(int fighter, int look) {
    extern int is_char_locked(int character, int alternate);
    if (deadly_fighter(fighter)) return look == LOOK_FIRST || look == LOOK_DEADLY_2 && number(fighter, look) >= 0;
    if (look <= LOOK_SECOND) return !is_char_locked(fighter, look);
    return number(fighter, look) >= 0;
}
/* Each player's last outfit of every fighter, kept on this device. Online it is left out: both computers must come to the same. */
enum { FIGHTERS = 64 };
static OUTLIVES unsigned char usual[2][FIGHTERS];
static OUTLIVES int usual_read;
static int usual_place(int player, int fighter) {
    if (player < 0 || player > 1 || fighter < 0 || fighter >= FIGHTERS || flow_together()) return 0;
    if (!usual_read) {
        size_t n = 0; void* was = save_beside_read("outfits", &n);
        usual_read = 1;
        if (was && n == sizeof usual) memcpy(usual, was, n);
        SDL_free(was);
    }
    return 1;
}
int outfit_usual(int player, int fighter) {
    int look = usual_place(player, fighter) ? usual[player][fighter] : LOOK_FIRST;
    return look < LOOKS && outfit_open(fighter, look) ? look : LOOK_FIRST;
}
void outfit_used(int player, int fighter, int look) {
    if (!usual_place(player, fighter) || usual[player][fighter] == look) return;
    usual[player][fighter] = (unsigned char)look;
    save_beside_write("outfits", usual, sizeof usual);
}
const char* outfit_name(int fighter, int look) {
    if (deadly_fighter(fighter)) return look == LOOK_FIRST ? "OUTFIT 1" : "OUTFIT 2";
    if (look <= LOOK_SECOND && number(fighter, LOOK_DEADLY_1) < 0 && number(fighter, LOOK_MONSTER) < 0 && number(fighter, LOOK_GHOST) < 0) return look ? "OUTFIT 2" : "OUTFIT 1";
    static const char* names[] = {"DECEPTION 1", "DECEPTION 2", "DEADLY ALLIANCE 1", "DEADLY ALLIANCE 2", "MONSTER", "GHOST"};
    return names[look];
}

/* ---- loading ---- */

/* The outfit goes in the fighter's slot after his own pictures, where whatever is looked for by its name is found first. -1: none belongs there. */
int outfit_section(int slot) {
    const PlyrInfo* p = who(slot);
    int n = p ? number_of(p) : -1;
    return n < 0 ? -1 : 2 * n + p->flags_14_bits.alternate_palette;
}

/* What the game knows about the fighter, with what is different in the outfit. */
FighterRuntimeData* outfit_data(FighterRuntimeData* d, const PlyrInfo* p) {
    static int tags[OUTFITS][80];
    static const struct { const char *face, *other; } faces[OUTFITS] = {{"rd_bruise", "rd_bruise"}, {"rd_bruise", "rd_bruise"}, {"sc_face", "sc_face"}, {"alt_face", "alt_face"}, {"SZ_HEAD", "SZ_HEAD"},
        {"altSZ_face", "altSZ_face"}, {"lm_face", "APLM_face"}, {"lmface_256", "APALTLM_face"}, {"HI-FACE", "HI-FACE"}, {"blindALT_face", "blindALT_face"}, {"BRC_head", "APBRC_head"}, {"AltBRC_head", "APAltBRC_head"},
        {"jx_face", "jx_face"}, {"jx_face", "jx_face"}, {"ShangTsungTexture3", "ShangTsungTexture3AP"}, {"AltSTface", "APAltSTface"},
        {"sb_face", "sb_face"}, {"sb_face", "sb_face"}, {"hi-face", "hi-face"}, {"hi-face", "hi-face"}, {"jc_face", "jc_face"}, {"jc_face", "jc_face"}, {"QHead", "QHead"}, {"QHEAD", "QHEAD"},
        {"kano_face", "kano_face"}, {"alt_kano_face", "alt_kano_face"}, {"cyrax_head", "ap_cyrax_head"}, {"alt_cyrax_face", "alt_cyrax_face"}, {"HH_head2", "APHH_head2"}, {"AltHH_head2", "APAltHH_head2"},
        {"FR_face", "APFR_face"}, {"AltFR_face", "APAltFR_face"}, {"face", "ap_face"}, {"face", "ap_face"}, {"vamp_damage", "vamp_damage"}, {"alt_vamp_damage", "alt_vamp_damage"}, {"kl_face", "kl_face"},
        {"kl_face", "kl_face"}, {"m_face", "m_face"}, {"m_face", "m_face"}, {"Dface", "Dface"}, {"Dface", "Dface"},
        {"altsc_head", "altsc_head"}, [MOLOCHS] = {"mol-face_hi", "mol-face_hi"}};
    int n = d ? number_of(p) : -1, *t;
    if (n < 0 || n == GHOST) return d;
    t = tags[n];
    for (int i = 0; i <= 0x2D; i++) *t++ = 0x1000 + i;
    *t++ = 0x1036; *t++ = 0x1037;
    static const int frost_face[10] = {4, -1, -1, -1, -1, 1, 2, 3, -1, -1};      /* jaw, lids and brows: in her first outfit they are numbered in an order of their own */
    for (int i = 0; i < 10; i++) *t++ = deadly[n].steps == frost_1 ? frost_face[i] : deadly[n].face >> i & 1 ? i + 1 : -1;
    if (deadly[n].fighter == CYRAX) { *t++ = 51; *t++ = 52; }       /* the two doors in his chest, which his animations count as bones 58 and 59 */
    if (n == MOLOCHS) {     /* his face has thirteen, in an order of their own, and his movements bend his hair and his chains too */
        static const unsigned char face[] = {1, 2, 3, 4, 5, 7, 9, 10, 6, 8, 11, 12, 13};
        t -= 10;
        for (int i = 0; i < 13; i++) *t++ = face[i];
        for (int i = 1; i <= 18; i++) *t++ = 0x2000 + i;
        *t = 0;
    } else { *t++ = 0x2001; *t = 0; }
    d->primary_bone_tags = tags[n];
    d->primary_face_texture = faces[n].face; d->palette_face_texture = faces[n].other;
    return d;
}

static RpAtomic* first_atomic(RpAtomic* atomic, void* out) { if (*(RpAtomic**)out == 0) *(RpAtomic**)out = atomic; return atomic; }
static RwFrame* find_skeleton(RwFrame* frame, void* found) {
    RpHAnimHierarchy** out = found;
    if (*out == 0) *out = RpHAnimFrameGetHierarchy(frame);
    if (*out == 0) RwFrameForAllChildren(frame, find_skeleton, found);
    return *out ? 0 : frame;
}
static int wound(const RpMaterial* m) {
    int id = MK_MATERIAL_PLUGIN(m)->flags & 0xFFF;
    for (int i = 0; limb_meat_chunk_list[i] > -1; i++) if (limb_meat_chunk_list[i] == id) return 1;
    return 0;
}
int outfit_has_wounds(RpClump* clump) {
    RpAtomic* a = 0; RpClumpForAllAtomics(clump, first_atomic, &a);
    for (int i = 0; a && i < a->geometry->matList.numMaterials; i++) if (wound(a->geometry->matList.materials[i])) return 1;
    return 0;
}
static void place(const RwMatrix* m, const float* v, float w, float out[3]) {
    out[0] = v[0] * m->right.x + v[1] * m->up.x + v[2] * m->at.x + w * m->pos.x;
    out[1] = v[0] * m->right.y + v[1] * m->up.y + v[2] * m->at.y + w * m->pos.y;
    out[2] = v[0] * m->right.z + v[1] * m->up.z + v[2] * m->at.z + w * m->pos.z;
}
static void place_back(const RwMatrix* m, const float* v, float w, float out[3]) {      /* these matrices only turn and move */
    float d[3] = {v[0] - w * m->pos.x, v[1] - w * m->pos.y, v[2] - w * m->pos.z};
    out[0] = d[0] * m->right.x + d[1] * m->right.y + d[2] * m->right.z;
    out[1] = d[0] * m->up.x + d[1] * m->up.y + d[2] * m->up.z;
    out[2] = d[0] * m->at.x + d[1] * m->at.y + d[2] * m->at.z;
}

/* In Deadly Alliance nobody loses a limb, so its outfits have nothing to show where one was. Those pieces come from the fighter's own first outfit, moved with the bones they are on.
   Who is only in that game has none either, and borrows just the picture of the flesh (lent). Then the cuts themselves are closed, see cut_ends.c. */
void outfit_wounds(RpClump* clump, RpClump* own, int lent) {
    RpAtomic *a = 0, *from = 0;
    RpHAnimHierarchy *bones = 0, *old = 0;
    RpClumpForAllAtomics(clump, first_atomic, &a); RpClumpForAllAtomics(own, first_atomic, &from);
    find_skeleton(clump->object.parent, &bones); find_skeleton(own->object.parent, &old);
    if (a == 0 || from == 0 || bones == 0 || old == 0) return;
    RpGeometry *g = a->geometry, *h = from->geometry;
    const RpSkin *to_skin = RpSkinGeometryGetSkin(g), *skin = RpSkinGeometryGetSkin(h);
    NativeMesh *mesh = native_mesh(g), *source = native_mesh(h);
    int map[256], more = 0, count = g->matList.numMaterials;
    unsigned int triangles = 0;
    for (int i = 0; i < old->numNodes && i < 256; i++) {
        map[i] = 0;
        for (int k = bones->numNodes - 1, same = 0; k >= 0; k--) {        /* each part that comes off has copies of its bones */
            int differs = old->pNodeInfo[i].nodeID ^ bones->pNodeInfo[k].nodeID;
            if ((differs & 0x7FFF) == 0 && (!same || (differs & 0xF0000) == 0)) { map[i] = k; same = (differs & 0xF0000) == 0; }
        }
    }
    for (int i = 0; i < count; i++) if (wound(g->matList.materials[i])) return;     /* the Monster has his own */
    for (int s = 0; s < source->sub_count; s++) if (wound(h->matList.materials[source->subs[s].material])) { more++; if (!lent) triangles += source->subs[s].index_count; }
    if (more == 0) return;
    RpMaterial** list = rwEngineRecord()->unk134.unk00.unk00((count + more) * sizeof *list, 0x3050d);
    memcpy(list, g->matList.materials, count * sizeof *list);
    rwEngineRecord()->unk134.unk00.unk04(g->matList.materials);
    g->matList.materials = list; g->matList.space = count + more;
    mesh->subs = realloc(mesh->subs, (mesh->sub_count + more) * sizeof *mesh->subs);
    mesh->indices = realloc(mesh->indices, (mesh->index_count + triangles) * sizeof *mesh->indices);
    mesh->vertices = realloc(mesh->vertices, (mesh->vertex_count + triangles) * sizeof *mesh->vertices);
    int wounds[0x1000] = {0};       /* where each is in the list */
    mesh->wounds = mesh->sub_count;
    for (int s = 0; s < source->sub_count; s++) {
        const NativeSubMesh* piece = &source->subs[s];
        RpMaterial* m = h->matList.materials[piece->material];
        if (!wound(m)) continue;
        m->refCount++; list[count] = m; wounds[MK_MATERIAL_PLUGIN(m)->flags & 0xFFF] = count;
        if (lent) { count++; continue; }
        mesh->subs[mesh->sub_count++] = (NativeSubMesh){mesh->index_count, piece->index_count, count++};
        for (unsigned int i = 0; i < piece->index_count; i++) {
            const NativeVertex* v = &source->vertices[source->indices[piece->first_index + i]];
            NativeVertex w = *v;
            memset(w.pos, 0, sizeof w.pos); memset(w.normal, 0, sizeof w.normal);
            for (int k = 0; k < 3; k++) {
                float near[3], there[3];
                w.bone[k] = map[v->bone[k]];
                if (v->weight[k] == 0) continue;
                const RwMatrix *was = &skin->skinToBoneMatrices[v->bone[k]], *is = &to_skin->skinToBoneMatrices[w.bone[k]];
                place(was, v->pos, 1, near); place_back(is, near, 1, there); for (int c = 0; c < 3; c++) w.pos[c] += there[c] * v->weight[k];
                place(was, v->normal, 0, near); place_back(is, near, 0, there); for (int c = 0; c < 3; c++) w.normal[c] += there[c] * v->weight[k];
            }
            mesh->indices[mesh->index_count++] = mesh->vertex_count;
            mesh->vertices[mesh->vertex_count++] = w;
        }
    }
    g->matList.numMaterials = count;
    close_cuts(g, mesh, bones, wounds);
}

/* ---- dressing ---- */

static int dressing;
/* Whether the fighter whose turn it is has other cloth than the game's scripts set up. */
int outfit_other_cloth(void) {
    return !dressing && plyr_obj && plyr_pdata && plyr_pdata->plyr_info && plyr_obj == plyr_pdata->plyr_info->mirror_a && number_of(plyr_pdata->plyr_info) >= 0;
}

int outfit_from_deadly(const MkObj* body) {
    const PlyrInfo* p[2] = {&g_game_info.plyr0, &g_game_info.plyr1};
    for (int i = 0; i < 2; i++) if (body && p[i]->mirror_a == body) return number_of(p[i]) >= 0 && number_of(p[i]) != MONSTER && number_of(p[i]) != GHOST;
    return 0;
}

static void near(int piece, float bias) {
    RpAtomic* a = 0;
    RpClumpForAllAtomics(plyr_obj->clumps[0], first_atomic, &a);
    if (a && piece < a->geometry->matList.numMaterials) {
        material_set_zbias(a->geometry->matList.materials[piece], bias);
        MK_MATERIAL_PLUGIN(a->geometry->matList.materials[piece])->flags |= IN_METRES;     /* there a step is a length at the fighter's own distance */
    }
}
static void start_lightning(int slot, int bareheaded), start_fire(int side, int slot), start_mist(int side, int slot);

/* The head's own movements in place of the fighter's: the burning skull's jaw hangs open with those.
   Reptile's stances ask for five more, which setup does not take from the disc. They are the face at rest: where a stance asks for one that is not there,
   the last blow's grimace came back over and over. */
void outfit_faces(PlyrPdata* p) {
    int slot = p->plyr_info->plyr_num == 0 ? 0x3000A : 0x4000A, n = outfit_section(slot), size = 0;
    char name[16];
    if (n < 0 || n / 2 == MONSTER || n / 2 == GHOST) return;
    for (int i = 0; i < 6; i++) {
        snprintf(name, sizeof name, "FACE_ANI_%d", i);
        AnimScript* a = load_named_binary_block(slot, name, &size);
        if (a == 0) return;
        if (p->face_animations[i]) a->palette_index = p->face_animations[i]->palette_index;
        p->face_animations[i] = a;
    }
    for (int i = 6; i < 11; i++) if (p->face_animations[i] == 0) p->face_animations[i] = p->face_animations[0];
}

/* Deadly Alliance's women have a much looser chest than Deception's, and it swings on after each move. It gets the settings of Deception's
   Sindel, whose chest hangs on one joint like theirs, and Sonya's first outfit gets those of her second. The joints rest where that game's
   weight had pulled them, so standing still they look the same. */
static void calm_chest(int n) {
    static const struct { int fighter, look; unsigned joints; float stiff, on, weight; } chests[] = {
        {LIMEI, 0, 1u << 10, 0.36f, 0.29f, 0.005f}, {LIMEI, 1, 1u << 6, 0.36f, 0.29f, 0.005f}, {FROST, 0, 1u << 16, 0.36f, 0.29f, 0.005f}, {FROST, 1, 1u << 14, 0.36f, 0.29f, 0.005f},
        {KITANA, -1, 1u << 18, 0.36f, 0.29f, 0.005f}, {NITARA, -1, 1u << 21, 0.36f, 0.29f, 0.005f}, {SONYA, 0, 0xFu << 16, 0.4225f, 0.25f, 0.001f}};
    for (int i = 0; i < sizeof chests / sizeof chests[0]; i++) {
        if (chests[i].fighter != deadly[n].fighter || chests[i].look >= 0 && chests[i].look != (n & 1)) continue;
        for (unsigned int k = 0; k < plyr_obj->cloth_bone_count; k++) {
            ClothBone* c = &plyr_obj->cloth_bones[k];
            unsigned int joint = c->bone->tag & 0xFFF;
            Vec* to = &c->local_cloth_position;
            if (!c->active || joint > 31 || !(chests[i].joints >> joint & 1)) continue;
            to->y += c->force_step / c->stiffness_squared + chests[i].weight / chests[i].stiff;
            float longer = c->rest_length / sqrtf(to->x * to->x + to->y * to->y + to->z * to->z);
            to->x *= longer; to->y *= longer; to->z *= longer;
            c->stiffness_squared = chests[i].stiff; c->table_weight = chests[i].on; c->segment_length = sqrtf(chests[i].on); c->force_step = -chests[i].weight;
        }
    }
}

/* After the fighter's own script has started him. */
void outfit_dress(void) {
    PlyrInfo* p = plyr_pdata->plyr_info;
    if (p && tower_place(p) < 0 && outfit_dark_raiden(p->plyr_num) && there(0)) {
        int slot = outfit_lightning_slot(p->plyr_num);
        if (slot >= 0) start_lightning(slot, p->flags_14_bits.alternate_costume);
    }
    if (!outfit_other_cloth()) return;
    int slot = slot_of(p), side = tower_place(p) >= 0 ? 2 : p->plyr_num, n = outfit_section(slot) / 2, size = 0, round = 0;
    dressing = 1;
    ClothInitEntry* table;
    if (n == MONSTER) mks_cloth_bones_init_by_tbl(monster_cloth, 3);
    else if (n == GHOST) mks_cloth_bones_init_by_tbl(ghost_cloth, 5);
    else if ((table = load_named_binary_block(slot, "CLOTH", &size)) && size >= 40) mks_cloth_bones_init_by_tbl(table, size / 40);
    const int* depth = load_named_binary_block(slot, "DEPTH", &size);
    for (const Step* s = deadly[n].steps; s->what; s++) {
        const float* v = s->v;
        if (s->what == FLOOR || s->what == POINT || s->what == OFFSET || s->what == TOWARDS || s->what == BETWEEN || s->what == HANGS) mks_cb1_eq_cloth_bone(s->a);
        if (s->what == TOWARDS || s->what == BETWEEN) mks_cb2_eq_cloth_bone(s->b);
        switch (s->what) {
        case DEPTH: if (n == MONSTER) mks_mat_id_set_zbias(s->a, v[0]); else for (int i = 0; depth && i < size / 8; i++) if (depth[2 * i + 1] == s->a) near(depth[2 * i], v[0]); break;
        case FLOOR: mks_cb1_set_ground_y(v[0]); break;
        case POINT: mks_cb1_add_coll_pt(v[0], v[1], v[2]); break;
        case OFFSET: mks_cb1_set_coll_offset(v[0], v[1], v[2]); break;
        case TOWARDS: mks_set_cb1_target_bone_cb2(); break;
        case BETWEEN: mks_insert_cloth_force_bones(v[0], v[1]); break;
        case SPAN: round = 0; mks_ccp1_eq_insert_cloth_coll_plane_4_pts_ave(4, v[0], 5, v[1], 1, v[2], 2, v[3]); break;
        case PLANE: round = 0; mks_ccp1_eq_insert_cloth_coll_plane(s->a, v[3], v[0], v[1], v[2]); break;
        case ROUND: case ROUND_ABS: case WITHIN:
            round = 1; mks_cc1_eq_insert_cloth_coll(s->a, v[0]); mks_cc1_expand_cyl(v[1], v[2]);
            if (s->what == ROUND_ABS) mks_cc1_set_coll_fnc_eq_cloth_coll_point_cyl_abs();
            if (s->what == WITHIN) mks_cc1_set_coll_fnc_eq_cloth_coll_point_cyl_inside();
            break;
        case HANGS: if (round) mks_cc1_insert_cb1(); else mks_ccp1_insert_cb1(); break;
        }
    }
    dressing = 0;
    calm_chest(n);
    if (deadly[n].fighter == REPTILE && tower_place(p) >= 0)       /* his tail bends by his movements alone; where he stands still it has to be softer and
           curl round his feet, or it sticks out like a rod, through whoever is behind him */
        for (unsigned int i = 0; i < plyr_obj->cloth_bone_count; i++) {
            ClothBone* c = &plyr_obj->cloth_bones[i]; int n = c->bone->tag & 0xFFF; Vec* to = &c->local_cloth_position; float z = to->z;
            if (n > 12) continue;
            c->stiffness_squared *= 0.35f;
            if (n > 3) { to->x += 0.4f * z; to->z = 0.92f * z; }
        }
    if (deadly[n].fighter == REPTILE) {      /* the bones of his face lie in another order than a person's: with a person's list his jaw went to a cheek whenever he stood the other way round */
        static int turned[58]; static MkFlippedBoneMap map = {58, turned};
        for (int i = 0; i < 58; i++) turned[i] = flipped_human_bones.bone_indices[i];
        turned[48] = 49; turned[49] = 48; turned[50] = 50; turned[54] = 54; turned[55] = 56; turned[56] = 55; turned[57] = 57;
        plyr_obj->flipped_bone_map = &map;
    }
    if (deadly[n].fighter == RAIDEN) start_lightning(slot, 0);
    if (deadly[n].fighter == SUBZERO) start_mist(side, slot);
    if (n == 3) start_fire(side, slot);
}

/* ---- Raiden's lightning: a second skin that moves with him, whose pieces flicker each in its own time ---- */

enum { PIECES = 8 };
typedef struct Lightning {
    MkHdr hdr;
    MkObj *skin, *body; unsigned int skin_life, body_life;
    void* bank;
    unsigned int first;                             /* the picture its flip book starts with */
    int slot, frames, pieces, crackle;
    struct { float frame, step, wait; } at[PIECES];
} Lightning;

/* apart from the game's own chance, which others count on */
static unsigned int dice = 1;
static float part(float most) { dice = dice * 1664525u + 1013904223u; return (dice >> 8) / 16777216.0f * most; }
static int lost_a_limb(const MkObj* body, int first, int last) {      /* numbered as the game does: the head, then hand, forearm and arm of either side... */
    MkSobj* shape = (MkSobj*)first_mkhdr((MkPtr**)&body->sobj_list);
    const LimbSet* limbs = shape ? (LimbSet*)shape->matrices : 0;
    return limbs && limbs->moved_bones >> first & ((1u << (last - first + 1)) - 1);
}

/* arena.c asks for its bones when it draws: they are the wearer's. */
static struct { MkObj *skin, *body; unsigned int life; } worn[4];
MkObj* outfit_lightning_on(const MkObj* skin) {
    for (int i = 0; i < 4; i++) if (worn[i].skin == skin && worn[i].life == skin->hdr.instance) return worn[i].body;
    return 0;
}

static float p_lightning(void) {
    Lightning* l = (Lightning*)apdata;
    MkObj *skin = MK_HDR_LIVE(l->skin, l->skin_life), *body = MK_HDR_LIVE(l->body, l->body_life);
    if (skin == 0 || body == 0) return -1.0f;
    skin->flags.hidden = body->flags.hidden || lost_a_limb(body, 0, 14);
    if (--l->crackle <= 0 && !skin->flags.hidden) {
        extern void sound_of_setting(int which, float share);
        extern unsigned int mslBankPlayVolPanPitch(void* bank, int id, int track, int priority, float volume, float pan, float pitch, unsigned int flags);
        l->crackle = 0x32 + (int)part(0x4B);
        sound_of_setting(2, 1);
        if (l->bank) mslBankPlayVolPanPitch(l->bank, (int)part(4), -1, 0x40, game_settings.volume[2], 0, 1, 0);
    }
    RpAtomic* a = 0;
    RpClumpForAllAtomics(skin->clumps[0], first_atomic, &a);
    for (int i = 0; a && i < l->pieces && i < a->geometry->matList.numMaterials; i++) {
        float *f = &l->at[i].frame, *s = &l->at[i].step, *w = &l->at[i].wait;
        if (*s == 0) {
            if ((*w -= game_speed) <= 0) {
                *w = part(30);
                if (*w > 15) { *f = l->frames - 1; *s = -(0.25f + part(0.25f)); } else { *f = 0; *s = 0.25f + part(0.25f); }
            }
        } else {
            *f += *s * game_speed;
            if (*f >= l->frames || *f < 0) *f = *s = 0;
        }
        RwTexture* now = load_tga(l->slot, l->first + (int)*f);
        if (now) RpMaterialSetTexture(a->geometry->matList.materials[i], now);
    }
    return 1.0f;
}

static void start_lightning(int slot, int bareheaded) {
    static const int bones[] = {0x1000, 0x1001, 0x1002, 0x1003, 0x1004, 0x1005, 0x1006, 0x1007, 0x1008, 0x1009, -1, -1, 0x100C, 0x100D, 0x100E, 0x100F, 0x1010, 0x1011, 0x1012, 0x1013, 0x1014, 0x1015, 0x1016,
        0x1017, 0x1018, 0x1019, 0};
    static struct { void (*callback)(void*); int status; void* result; } response;
    extern void mslBankLoadAsync(void* system, unsigned int flags, char* file, void* r);
    const int* book = load_named_binary_block(slot, "ENERGY_BOOK", 0);
    char name[24];
    Lightning* l = 0;
    if (book == 0) return;
    MkObj* skin = load_named_model_from_slot(slot, "ENERGY", 0x500D, 0);
    if (skin == 0 || !build_bones_tbl(skin, bones)) return;
    skin->light_flags = 0x10;
    obj_create_sobjs(skin);
    MkSobj* sobj = (MkSobj*)first_mkhdr(&skin->sobj_list);
    if (sobj) sobj->render_flags = 0x20002;     /* added to the picture */
    insert_fgnd_mkobj(skin);
    mk_insert(&skin->hdr, &plyr_obj->child_list);
    if (_create_mkproc_generic_nostack(0x5025, 0x24, p_lightning, sizeof *l, &l) == 0) return;
    memset(&l->hdr + 1, 0, sizeof *l - sizeof l->hdr);
    snprintf(name, sizeof name, "TEXTURE_%d", book[1]);
    static int next;
    next = (next + 1) & 3; worn[next].skin = skin; worn[next].life = skin->hdr.instance; worn[next].body = plyr_obj;
    l->skin = skin; l->skin_life = skin->hdr.instance; l->body = plyr_obj; l->body_life = plyr_obj->hdr.instance; l->slot = slot; l->frames = book[0]; l->crackle = 50;
    l->first = get_artid_of_named_item_in_slot(slot, name, 0);
    RpAtomic* a = 0;
    RpClumpForAllAtomics(skin->clumps[0], first_atomic, &a);
    l->pieces = a ? a->geometry->matList.numMaterials : 0; if (l->pieces > PIECES) l->pieces = PIECES;
    for (int i = 0; i < l->pieces; i++) l->at[i].wait = part(30);
    if (bareheaded && a) hide_material(a->geometry->matList.materials[0]);        /* the piece about the hat */
    response.callback = 0;
    mslBankLoadAsync(0, 0, "lightning.msb", &response); l->bank = response.status ? 0 : response.result;
}

/* ---- the fire on Scorpion's skull and the mist off Sub-Zero's arms ---- */

enum { MOTES = 220 };
typedef struct Mote { Vec at, by; float age, size, alpha, height; int fading; } Mote;
static struct { int count; Mote all[MOTES]; } fire[3], mist[3];         /* the third for the tower, where nobody is twice */
static const struct FxPfxDefinition fire_look = {4, 0x232, 3, {0, 0, 0}, 0.5f, 255, 255, 255, 255, 5, MOTES}, mist_look = {4, 0x32, 3, {0, 0, 0}, 0.1f, 200, 200, 200, 255, 10, MOTES};

static void show(const Mote* m, int count) {
    PfxVm* vm = &apfx->vm;
    Vec *at = pfx_get_field(vm, -2, 0x100), *by = pfx_get_field(vm, -2, 0x300);
    PfxColor* color = pfx_get_field(vm, -2, 0x101);
    float *size = pfx_get_field(vm, -2, 0x102), *age = pfx_get_field(vm, -2, 0x301);
    int field = vm->transforms[0].particle_field_stride, vector = vm->particles.stride;
    for (int i = 0; i < count; i++, m++) {
        *at = m->at; *by = m->by; *size = m->size; *age = m->age;
        color->r = color->g = color->b = 255; color->a = (unsigned char)m->alpha;
        at = PFX_FIELD_AT(at, field); color = PFX_FIELD_AT(color, field); size = PFX_FIELD_AT(size, field); by = PFX_FIELD_AT(by, vector); age = PFX_FIELD_AT(age, vector);
    }
    vm->particles.cursor = count;
}
static PlyrPdata* wearer(MkObj** body) {
    static PlyrPdata nobody;
    *body = (MkObj*)MK_LIVE((MkHdr*)apfx->tracked_object, apfx->tracked_object_instance);
    if (apfx->effect_state == 2) return *body ? &nobody : 0;
    PlyrInfo* p = &g_game_info.players[apfx->effect_state];
    return *body && *body == p->mirror_a ? p->pdata : 0;
}

/* While he breathes fire himself, that of his head blows back from his face: from 0 to 1 */
static float fire_back[2];
void outfit_fire_back(const PlyrInfo* p, float much) { fire_back[p->plyr_num & 1] = much; }
static float p_fire(void) {
    MkObj* body;
    PlyrPdata* p = wearer(&body);
    int side = apfx->effect_state, n = 0;
    Mote* all = fire[side].all;
    if (p == 0) return -1.0f;
    for (int i = 0; i < fire[side].count; i++) {
        Mote m = all[i];
        if (m.fading) m.alpha -= 20 * game_speed;
        if (m.age > 120 || m.fading && m.alpha < 30) continue;
        if (!m.fading) { m.alpha += 5 * game_speed; if (m.alpha >= 250) { m.alpha = 250; m.fading = 1; } }
        m.age += game_speed;
        m.height += m.by.y * game_speed;
        if (m.height > 0.2f) {
            if (m.size > 0.05f) m.size = fmaxf(0.05f, m.size - 0.01f * game_speed);
            m.at.x += m.by.x * game_speed; m.at.z += m.by.z * game_speed;
        }
        m.at.y += m.by.y * game_speed;
        all[n++] = m;
    }
    if (!body->flags.hidden && !lost_a_limb(body, 0, 0)) {
        Vec head;
        get_bone_world_pos(body, 0x10, &head);
        const float back = 0.075f * fire_back[side]; if (back > 0 && body->bones[0x10]) { const RwMatrix* h = &body->bones[0x10]->matrix; head.x -= back * h->at.x; head.y -= back * h->at.y - 0.5f * back; head.z -= back * h->at.z; }
        for (int i = 0; i < 5 && n < MOTES; i++) {
            Mote* m = &all[n++];
            memset(m, 0, sizeof *m);
            m->height = part(0.2f);
            m->at.x = head.x + part(0.2f) - 0.1f; m->at.y = head.y + m->height; m->at.z = head.z + part(0.2f) - 0.1f;
            float x = head.x - m->at.x, y = head.y - m->at.y, z = head.z - m->at.z, far = sqrtf(x * x + y * y + z * z) + 1e-6f;
            m->by.x = x / far * 0.00053f; m->by.z = z / far * 0.00053f; m->by.y = 0.005f + part(0.005f);
            m->alpha = 95; m->size = 0.1125f;
        }
    }
    show(all, fire[side].count = n);
    return 1.0f;
}

static float p_mist(void) {
    MkObj* body;
    PlyrPdata* p = wearer(&body);
    int side = apfx->effect_state, n = 0;
    Mote* all = mist[side].all;
    if (p == 0) return -1.0f;
    for (int i = 0; i < mist[side].count; i++) {
        Mote m = all[i];
        if ((m.age += game_speed) >= 31) continue;
        m.at.x += m.by.x * game_speed; m.at.y += m.by.y * game_speed; m.at.z += m.by.z * game_speed;
        m.by.y -= 0.0002f * game_speed;
        m.size = 0.1f * (1 - m.age / 31);
        m.alpha = m.age < 5 ? 100 * m.age / 6 : 100 * (1 - (m.age - 5) / 26);
        all[n++] = m;
    }
    for (int arm = 0; arm < 2 && !body->flags.hidden; arm++) {
        const MkBone* bone = body->bones[0x14 + arm];
        if (bone == 0 || lost_a_limb(body, arm ? 4 : 1, arm ? 6 : 3)) continue;
        const RwMatrix* m = &bone->matrix;
        for (int i = 0; i < 5 && n < MOTES; i++) {
            float x = (arm ? -1 : 1) * (0.03f + part(0.3f)), turn = part(6.2831853f), y = 0.003f * cosf(turn), z = 0.003f * sinf(turn);
            Mote* k = &all[n++];
            memset(k, 0, sizeof *k);
            k->at.x = x * m->right.x + 0.01f * m->up.x + m->pos.x; k->at.y = x * m->right.y + 0.01f * m->up.y + m->pos.y; k->at.z = x * m->right.z + 0.01f * m->up.z + m->pos.z;
            k->by.x = y * m->up.x + z * m->at.x; k->by.y = y * m->up.y + z * m->at.y; k->by.z = y * m->up.z + z * m->at.z;
            k->size = 0.1f;
        }
    }
    show(all, mist[side].count = n);
    return 1.0f;
}

static MkPfx* start_motes(int side, int slot, MkProcEntryFn run, const struct FxPfxDefinition* look, const char* picture) {
    MkPfx* e = 0;
    unsigned int id = get_artid_of_named_item_in_slot(slot, picture, 0);
    if (id == 0) return 0;
    create_pfx(0xA00C, 0xA015, run, &e, look, picture);
    if (e == 0) return 0;
    set_pfx_texture(&e->vm, slot, id);
    e->depth_bias = -1000;
    e->effect_state = side; e->tracked_object = plyr_obj; e->tracked_object_instance = plyr_obj->hdr.instance;
    return e;
}
static void start_fire(int side, int slot) {
    MkPfx* e = start_motes(side, slot, p_fire, &fire_look, "HEAD_FIRE");
    fire[side].count = 0; fire_back[side & 1] = 0;
    if (e == 0) return;
    pfx_texture_animate(&e->vm, 0x40, 0x10, 0x10, 0x10, 2);
    e->vm.texture_anim.mode = 0;
}
static void start_mist(int side, int slot) { mist[side].count = 0; start_motes(side, slot, p_mist, &mist_look, "ARM_MIST"); }

/* The burning skull of Deadly Alliance's second outfit under the hood of his others (src/mask_off.h): a skin on his own bones of which only the head is seen */
static struct { MkObj* skin; unsigned int life; float open; } skulls[2];
void outfit_worn_by(MkObj* skin, MkObj* body) { static int next; next = (next + 1) & 3; worn[next].skin = skin; worn[next].life = skin->hdr.instance; worn[next].body = body; }
MkObj* outfit_skull(PlyrInfo* p, int* slot) {
    static const int bones[] = {0x1000, 0x1001, 0x1002, 0x1003, 0x1004, 0x1005, 0x1006, 0x1007, 0x1008, 0x1009, -1, -1, 0x100C, 0x100D, 0x100E, 0x100F, 0x1010, 0x1011, 0x1012, 0x1013, 0x1014, 0x1015, 0x1016, 0x1017, 0x1018, 0x1019, 0};
    extern int outfit_beside(int handle, int n); extern void head_only(MkObj*, int);
    if (!there(0) || (*slot = outfit_beside(0x7D0002 + p->plyr_num, 6 + p->flags_14_bits.alternate_palette)) < 0) return 0;
    MkObj* skin = load_named_model_from_slot(*slot, "COSTUME", 0x500D, 0); if (skin == 0 || !build_bones_tbl(skin, bones)) return 0;
    head_only(skin, 0); skin->light_flags = p->mirror_a->light_flags; skin->flags.hidden = 1; insert_fgnd_mkobj(skin); mk_insert(&skin->hdr, &p->mirror_a->child_list);
    outfit_worn_by(skin, p->mirror_a); skulls[p->plyr_num & 1].skin = skin; skulls[p->plyr_num & 1].life = skin->hdr.instance; skulls[p->plyr_num & 1].open = 0; return skin;
}
void outfit_skull_opens(MkObj* skin, float open) { for (int i = 0; i < 2; i++) if (skulls[i].skin == skin && skulls[i].life == skin->hdr.instance) skulls[i].open = open; }
int outfit_skull_jaw(const MkObj* skin, float* open) { for (int i = 0; i < 2; i++) if (skulls[i].skin == skin && skulls[i].life == skin->hdr.instance) { *open = skulls[i].open; return 1; } return 0; }
void outfit_skull_burns(PlyrInfo* p, int slot) { start_fire(p->plyr_num, slot); }
int outfit_is_monster(const PlyrInfo* p) { return outfit_section(slot_of(p)) / 2 == MONSTER; }
/* where the picture of that fire is, for who has none in his own outfit; -1 without that game's disc */
int outfit_fire_slot(const PlyrInfo* p) { extern int outfit_beside(int handle, int n); return there(0) ? outfit_beside(0x7D0002 + p->plyr_num, 6) : -1; }
int outfit_is_skull(const PlyrInfo* p) { return outfit_section(slot_of(p)) / 2 == 3; }

/* ---- the character select ---- */

extern unsigned char* picture_file(const char* name, int* width, int* height);
extern void *picture_room(size_t size), picture_room_back(void* p);
int outfits_by_touch;
extern int native_outfit_shown(int player);
extern void native_next_outfit(int player), native_turn(int user);
extern int native_turns(int user), native_is_turned(int player);
extern int menu_player, screen_width;
enum { SIDE = 376, ACROSS = 60, DOWN = 36, SOFT = 28 };    /* Deadly Alliance's pictures are 256 by 384 and more of the fighter; so they stand in a larger square */

static void paste(unsigned char* to, const RwTexture* t, int top) {
    const RwRaster* r = t ? t->raster : 0;
    if (r == 0 || r->unk04 == 0) return;
    int wide = r->unk0C;
    for (int y = 0; y < r->unk10 && y + top < SIDE; y++) for (int x = 0; x < wide; x++) {
        unsigned char* d = to + ((y + top) * SIDE + ACROSS + x) * 4;
        int edge = x < wide - 1 - x ? x : wide - 1 - x;         /* what glows goes on to the edge of these pictures, where that game's screen ended */
        memcpy(d, (unsigned char*)r->unk04 + (y * wide + x) * 4, 4);
        if (edge < SOFT) d[3] = (unsigned char)(d[3] * edge / SOFT);
    }
}
/* The Monster, the ghost and the bosses have no picture on the disc. tools/stage_pictures.py takes one of each before black and one before white, and what differs between them is what one sees through. */
unsigned char* picture_taken(const char* who, int* w, int* h) {
    int w2 = 0, h2 = 0;
    char name[2][40];
    snprintf(name[0], sizeof name[0], "outfit_%s.png", who); snprintf(name[1], sizeof name[1], "outfit_%s_white.png", who);
    unsigned char *p = picture_file(name[0], w, h), *white = picture_file(name[1], &w2, &h2);
    if (p == 0 || white == 0 || *w != w2 || *h != h2) { picture_room_back(p); picture_room_back(white); return 0; }
    for (int i = 0; i < *w * *h * 4; i += 4) {
        int through = (white[i] + white[i + 1] + white[i + 2] - p[i] - p[i + 1] - p[i + 2]) / 3, a = 255 - (through < 0 ? 0 : through);
        for (int c = 0; c < 3 && a; c++) { int v = p[i + c] * 330 / a; p[i + c] = (unsigned char)(v > 255 ? 255 : v); }       /* and lighter, as the drawn ones are */
        p[i + 3] = (unsigned char)a;
    }
    picture_room_back(white);
    return p;
}
RwTexture* outfit_picture(int fighter, int look) {
    enum { SLOT = 0x170075 };
    static OUTLIVES unsigned char* pixels[OUTFITS];
    static OUTLIVES int w[OUTFITS], h[OUTFITS];
    static RwTexture* made[sizeof pixels / sizeof *pixels];         /* once each: nothing lets go of a picture here, and one may change outfits for as long as one likes */
    int n = number(fighter, look);
    if (n < 0) return 0;
    if (made[n]) return made[n];
    if (pixels[n] == 0 && (n == MONSTER || n == GHOST)) pixels[n] = picture_taken(n == GHOST ? "ghost" : "monster", &w[n], &h[n]);
    else if (pixels[n] == 0) {
        char top[40];
        snprintf(top, sizeof top, "%s_TOP", deadly[n].picture);
        outfit_load_pictures(SLOT);
        pixels[n] = picture_room(SIDE * SIDE * 4); w[n] = h[n] = SIDE;
        paste(pixels[n], load_named_tga_from_slot(SLOT, top), DOWN);
        paste(pixels[n], load_named_tga_from_slot(SLOT, deadly[n].picture), DOWN + 128);
        unload_section_slot(SLOT);
    }
    if (pixels[n] == 0) return 0;
    RwRaster* r = RwRasterCreate(w[n], h[n], 32, 0x504 | 0x80);
    r->unk04 = pixels[n]; r->unk18 = w[n] * 4; r->unk28 = w[n]; r->unk2C = h[n];
    RwTexture* t = RwTextureCreate(r);
    t->filter_flags = 0x1102;
    return made[n] = t;
}

/* Whose outfit a button changes: in practice one player chooses for both, first the own fighter. -1: nobody's now */
static int choosing(int user) {
    int i = user - 1;
    if (i < 0 || i > 1) return -1;
    if (mode_of_play == 4 && g_game_info.players[i].player_state != 1) i = !i;
    return g_game_info.players[i].player_state == 1 && native_outfit_shown(i) >= 0 ? i : -1;
}
/* Gives what the screen itself is still to hear. */
unsigned int outfits_switches(unsigned int pressed, int user) {
    extern int native_may_leave(int user); extern void native_leave(void);
    pressed = notice_before_leaving(pressed, user);
    if (pressed & pointer_usual_back() && pointer_on_fighters(user) && native_may_leave(user)) { native_leave(); return pressed & ~pointer_usual_back(); }
    if (pressed & PAD_SELECT && pointer_can_turn(user)) native_turn(user);
    if ((pressed & pointer_outfit_button()) == 0 || !pointer_on_fighters(user)) return pressed;
    int i = choosing(user);
    if (i >= 0) native_next_outfit(i);
    return pressed;
}

/* The line above the fighter's name: the button, and which outfit is shown. Only for fighters who have more than one to choose from. */
static const float NAME_END[2] = {291, 348}, LINE = 250, TURN_LINE = LINE - 20, CHESS_END[2] = {213, 427};      /* in Chess Kombat the names of the pieces stand beside it */
static int several(int fighter) {
    int n = 0;
    for (int look = 0; look < LOOKS; look++) n += fighter >= 0 && fighter != 0x20 && outfit_open(fighter, look);
    return n > 1;
}
static float line_words(const char* says, float x, float y, int side, int shade) {
    x += (screen_width - 640) / 2;
    page_words(says, x + 1.2f, y + 1.2f, 0.66f, side, 0);
    return page_words(says, x, y, 0.66f, side, shade);
}
static void line_draw(int i, const float end[2], float y, const char* says, const unsigned char* sign, int shade) {
    if (i == 0) {
        float wide = line_words(says, end[0], y, 2, shade);
        page_sign(sign, end[0] - wide - 13, y, 20);
    } else {
        page_sign(sign, end[1] + 9, y, 20);
        line_words(says, end[1] + (sign ? 22 : 0), y, 0, shade);
    }
}
/* And above that, for who is in both games: which of the two it is, and the button that turns the portrait. */
static const float* turn_end(int user) { return pointer_on_fighters(user) ? NAME_END : CHESS_END; }
static void turns_draw(void) {
    for (int user = 1; user <= 2; user++) {
        int i = pointer_can_turn(user) ? native_turns(user) : -1;
        if (i >= 0 && (user == 1 || mode_of_play != 4 || native_turns(1) != i))
            line_draw(i, turn_end(user), TURN_LINE, native_is_turned(i) ? "DEADLY ALLIANCE" : "DECEPTION", outfits_by_touch ? 0 : input_sign(g_game_info.players[user - 1].pad_index, PAD_SELECT, 0), 235);
    }
}
void outfits_draw(void) {
    if (native_single && input_second()) return;      /* somebody joins, and the screen goes dark */
    turns_draw();
    for (int i = 0; i < 2; i++) {
        const PlyrInfo* p = &g_game_info.players[i];
        int user = mode_of_play == 4 && choosing(menu_player + 1) == i ? menu_player + 1 : i + 1;
        if (p->player_state != 1 && p->player_state != 2 || !pointer_on_fighters(1) && !pointer_on_fighters(2)) continue;
        int fighter = native_outfit_shown(i), mine = choosing(user) == i && pointer_on_fighters(user);
        if (!several(fighter) || mode_of_play == 4 && !mine) continue;        /* in practice, the other side shows the fighting styles */
        const char* says = outfit_name(fighter, outfit_look(p));
        const unsigned char* sign = mine && !outfits_by_touch ? input_sign(g_game_info.players[user - 1].pad_index, pointer_outfit_button(), 0) : 0;      /* of whoever chooses, for the opponent too */
        line_draw(i, NAME_END, LINE, says, sign, mine ? 235 : 160);
    }
}
/* What the screens' own "Press Start" says. In Versus against the computer the list beside the portraits says it (selectlist.c). */
void joining_draw(void) {
    extern void joins_say(int with_keys, int with_pad);     /* src/screens.cpp */
    if (!native_single && flow_second() == SECOND_MAY && !input_second()) joins_say(input_joins() & JOIN_KEYS, input_joins() & JOIN_PAD);
}
int outfits_turn_under(float x, float y) {
    int user = pointer_pad() + 1, i = pointer_can_turn(user) ? native_turns(user) : -1;
    return i >= 0 && fabsf(y - TURN_LINE) < 12 && (i ? x > turn_end(user)[1] - 6 && x < turn_end(user)[1] + 170 : x > turn_end(user)[0] - 170 && x < turn_end(user)[0] + 6);
}
unsigned int outfits_one_button(int user) {
    int turns = pointer_can_turn(user) && native_turns(user) >= 0, i = pointer_on_fighters(user) ? choosing(user) : -1;
    if (i < 0) return turns ? PAD_SELECT : pointer_on_fighters(user) ? pointer_outfit_button() : 0;
    int fighter = native_outfit_shown(i), look = outfit_look(&g_game_info.players[i]);
    do look = (look + 1) % LOOKS; while (look != LOOK_FIRST && !outfit_open(fighter, look));
    return turns && look == LOOK_FIRST ? PAD_SELECT : pointer_outfit_button();
}
int outfits_choices(int user) {
    int i = pointer_on_fighters(user) ? choosing(user) : -1, turns = pointer_can_turn(user) ? native_turns(user) : -1;
    return (i >= 0 && several(native_outfit_shown(i)) ? 2 : 0) | (turns >= 0 ? 4 : 0) | (i == 1 || turns == 1 ? 8 : 0);
}
int outfits_under(float x, float y) {
    int i = choosing(pointer_pad() + 1);
    return i >= 0 && several(native_outfit_shown(i)) && y > 40 && y < 262 && (i ? x > 336 && x < 560 : x > 80 && x < 304);      /* the large picture and its line */
}
