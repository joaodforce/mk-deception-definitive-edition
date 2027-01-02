/* What the fighters from Deadly Alliance share: src/deadly.c, and their moves that are more than a script, in files of their own. */
#ifndef MKD_DEADLY_OWN_H
#define MKD_DEADLY_OWN_H
#include "platform/display_metrics.h"
#include "tables.h"
#include "deadly.h"
#include "flames.h"
#include "game/game_info.h"
#include "game/moves.h"
#include "game/anim_tables.h"
#include "game/ai.h"
#include "game/collision.h"
#include "game/constrain.h"
#include "game/ejb.h"
#include "game/konquest_missions.h"
#include "game/settings.h"
#include "game/fx.h"
#include "game/ground_fx.h"
#include "game/plyr.h"
#include "game/plyr_globals.h"
#include "game/pwrbar.h"
#include "game/reactions.h"
#include "game/weapon.h"
#include "libmkparticle/texture_anim.h"
#include "platform/main.h"
#include "game/weapon_types.h"
#include "math/gxMath.h"
#include "math/mk_math.h"
#include "libmkparticle/fields.h"
#include "libmkparticle/particle_render.h"
#include "runtime/anim_api_ext.h"
#include "runtime/anim_pdata.h"
#include "runtime/cam.h"
#include "runtime/plyr_anim_pdata.h"
#include "runtime/asset.h"
#include "runtime/mk_cmdscript.h"
#include "runtime/mk_obj.h"
#include "runtime/mk_obj_bone.h"
#include "runtime/bone_matcher.h"
#include "runtime/mk_particle.h"
#include "runtime/mk_pdata.h"
#include "runtime/mk_proc.h"
#include "runtime/section.h"
#include "runtime/sound.h"
#include "platform/io.h"
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "runtime/plyr_pdata.h"

enum { JAX = 33, QUAN_CHI = 35, KUNG_LAO, CAGE, SONYA, NITARA, SHANG_TSUNG, FROST, KITANA, DRAHMIN, KANO = 45, CYRAX, REPTILE, MAVADO, HSU_HAO };      /* and from DA_SCORPION on in deadly.h */

extern float frand(float max), sfrand(float max);
extern int simple_3d_projectile_collision(Vec*, Vec*, Vec*, int, float, float, float);
extern void load_aux_weapon(WeaponDefinition* definition);
static inline void rest(float ticks) { _mkproc_sleep_ticks = ticks; aproc->vtbl->sleep(); }
static inline float go(MkProcEntryFn next) { aproc->vtbl->jump_sleep(next, 0); return 0; }
/* an attack ends: for so long he stands before he attacks, reads the buttons and blocks again */
static inline float leave(int ticks, int attacks, int input, int block, int a, int b) {
    plyr_pdata->script_exit_value_int = ticks; plyr_pdata->script_exit_args[0] = attacks; plyr_pdata->input_unlock_tick = input;
    plyr_pdata->blocking_disable_tick_1 = block; plyr_pdata->script_exit_args[1] = a; plyr_pdata->script_exit_arg_2 = b;
    return go(j_exit_6);
}
static inline float to_stance(float ticks) { plyr_pdata->summon_position_x = ticks; return go(j_blend_to_stance_in_x); }
static inline PlyrInfo* him(void) { return plyr_pdata == g_game_info.plyr0.pdata ? &g_game_info.plyr1 : &g_game_info.plyr0; }
static inline int art_slot(void) { return get_shared_art_section_for_plyr_pdata(plyr_pdata); }

void noise(int old);                                /* a sound by its number in Deadly Alliance */
void noise_later(int old, int ticks);
unsigned int heard(int id, int setting, float volume);      /* one of data/sound/da_fighters.bank */
void fighters_tune(int old);                        /* one of its tunes, by the same numbers */
int mslSoundIsValid(unsigned int handle);
void laser_burns(MkObj* mine, MkObj* his);
#define HIT (0.75f / 0.8f)                          /* a hit takes 0.75 of its number there and 0.8 here */

/* What a hit does, by the number that tools/deadly_fighters.py gives it: SCRIPTED + n for the nth of its SCRIPTS. */
enum { SCRIPTED = OWN_REACTIONS + 20, FIREBALL = 317, SOUL_STEAL = 318, SHOT_CLOSE = 319, SHOT_FAR = 320, ZAP = 331, PROJECTILE_HIT = 221, KISSED = 210, LIFTED = 218, FROZEN = 160, SLID_INTO = 176, SKULL_BITES = OWN_REACTIONS + 40, IN_THE_FACE, FLIES_BITE, CLAP_SOFT, SPUN, QUAKE, EYE_LASER, FLOWN_HIGH, KANO_BALL = 174, CUT_BY_SAW = 216, STAMPED = 187 };

/* ---- something that flies at the opponent, as Deadly Alliance's tra_projectile ---- */
enum { TRA = 0x501D, SPARKS = 200, HAT_TRAIL = 240, HAT_SPARKS = HAT_TRAIL + 150, SWARM_BURST = 500, WAITS = 1, FLIES, PASSED, SPENT, HAND_R = 0x19, HAND_L = 0x18 };
typedef struct Tra Tra;
struct Tra {
    MkHdr hdr; MkProc* his_proc; unsigned int his_proc_life; PlyrPdata* him; MkObj* his_obj;       /* as reaction_xfer_him wants it */
    PlyrPdata* me; MkObj* obj; AnimPdata* anim; AnimScript* script; unsigned int obj_life, his_life, anim_life;
    int state, twin, bone, reaction, duckable, burst, ticks, style;
    float size, radius, life, far, turn, turning, harm; Vec at, base, speed, side, there, offset;
    void (*starts)(Tra*), (*moves)(Tra*), (*bursts)(Tra*), (*ends)(Tra*); int (*meets)(Tra*);        /* those of the later fighters: when a script lets go of it, what it does each tick, when it touches him, and when it is over */
    MkObj *thing, *other; unsigned int thing_life, other_life; float fall; int left, blocked;
    Cloud fire, ball; Flame flames[SWARM_BURST], glow[1];
};
Tra* tra_new(int bone, int reaction, float radius);        /* from this hand, in state WAITS; with its flames still to be started by flames_start */
void tra_flames(Tra* t, const char* fire, int wide, int one, int frames, float ticks, const char* ball);
void tra_each_waiting(void (*what)(Tra*));
void tra_stops(Tra* t);
void tra_done(Tra* t);
void tra_away(void);                                /* those that still wait are gone: before a new one */
typedef struct Puffs { const char* picture; int frames; float ticks, size, fades, rises, lasts; } Puffs;
void smoke_on(MkObj* obj, int bone, Puffs how);     /* behind a hand or a foot, for so many ticks */
void cloud_fades(Cloud* c, float by, float least);
enum { STARTS = 100, HIS_GUN };
const char* hat_place(const PlyrPdata* me); void hat_to(PlyrPdata* me, MkObj* hat, const char* place), hair(MkObj* obj, int covered);     /* Kung Lao's hat */
/* Moloch: his blows on others, then what blows do to him; both follow the others in the table of src/deadly.c */
enum { MOLOCHS_BLOWS = 5, MOLOCH_REELS = 7 };
float r_molochs_throw(void), r_molochs_other_throw(void), r_molochs_blow(void), r_molochs_fist(void), r_molochs_breath(void);
float r_moloch_1(void), r_moloch_2(void), r_moloch_3(void), r_moloch_4(void), r_moloch_5(void), r_moloch_6(void), r_moloch_7(void);
int deadly_moves(int n);                            /* src/deadly_moves.c: whether that call is one of theirs */
const char* deadly_worn(const PlyrInfo* who, MkObj* body);
WeaponDefinition* gun_place(const char* name);      /* where something is held, by the name that the fighter's script has for it */
#endif
