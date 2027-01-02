/* The arcade ladder of Deadly Alliance: eleven fights on that game's stages, the last three against Moloch, Quan Chi and Shang Tsung. Between them
   one sees its globe with small models of the stages, which turns on to the next one. The globe comes from the PS2 disc (tools/deadly_ladder.py);
   the lists, the places, the times and the lamps are what the original's program has. */
#include "game/game_info.h"
#include "game/plyr_globals.h"
#include "game/settings.h"
#include "platform/display_metrics.h"
#include "runtime/cam.h"
#include "runtime/fonts.h"
#include "runtime/image.h"
#include "runtime/mk_fileinfo.h"
#include "runtime/mk_obj.h"
#include "runtime/mk_pdata.h"
#include "runtime/mk_proc.h"
#include "runtime/outlive.h"
#include "runtime/section.h"
#include "runtime/sound.h"
#define random game_random
#include "runtime/utils.h"
#undef random
#include "deadly.h"
#include "files.h"
#include "ladders.h"
#include "scene.h"
#include "stages.h"
#include <stdio.h>
#include <string.h>

extern void sound_of_setting(int which, float share), mslBankLoadAsync(void* system, unsigned int flags, char* file, void* r), arena_ladder(SceneLights* lights), fade_from_black(int frames, int flag);
extern MkObj* load_named_model_from_slot(int slot, const char* name, int type, int see_through);
extern unsigned int mslBankPlayVolPanPitch(void* bank, int id, int track, int priority, float volume, float pan, float pitch, unsigned int flags);

/* ---- who and where, in that game's numbers ---- */
enum { MOLOCHS_LAIR = 24, FORTRESS = 5, KUATAN = 7, THEIR_MOLOCH = 8 };
static const signed char lists[DEADLY_LISTS][DEADLY_FIGHTS][2] = {      /* stage, fighter */
    {{0, 0}, {5, 3}, {6, 9}, {7, 14}, {9, 19}, {23, 6}, {11, 15}, {1, 16}, {24, 8}, {5, 12}, {13, 2}},
    {{4, 13}, {6, 1}, {10, 10}, {14, 17}, {1, 21}, {12, 0}, {2, 18}, {9, 11}, {24, 8}, {13, 2}, {5, 12}},
    {{5, 17}, {11, 7}, {15, 11}, {10, 16}, {0, 20}, {3, 14}, {6, 6}, {4, 9}, {24, 8}, {5, 12}, {13, 2}},
    {{11, 14}, {7, 18}, {14, 0}, {13, 21}, {2, 3}, {6, 4}, {0, 11}, {4, 1}, {24, 8}, {13, 2}, {5, 12}},
    {{10, 21}, {4, 16}, {6, 7}, {0, 20}, {9, 19}, {1, 5}, {23, 10}, {12, 13}, {24, 8}, {5, 12}, {13, 2}},
    {{1, 3}, {10, 5}, {9, 15}, {3, 4}, {7, 10}, {11, 6}, {5, 17}, {15, 19}, {24, 8}, {13, 2}, {5, 12}},
    {{7, 4}, {9, 18}, {0, 3}, {2, 11}, {14, 1}, {4, 0}, {1, 15}, {10, 14}, {24, 8}, {13, 2}, {5, 12}},
    {{23, 10}, {10, 13}, {4, 16}, {0, 20}, {7, 19}, {1, 21}, {12, 5}, {9, 7}, {24, 8}, {5, 12}, {13, 2}},
    {{7, 6}, {11, 10}, {0, 17}, {15, 19}, {1, 3}, {10, 5}, {9, 15}, {3, 13}, {24, 8}, {13, 2}, {5, 12}},
    {{6, 16}, {4, 9}, {0, 20}, {3, 14}, {15, 17}, {10, 7}, {5, 18}, {11, 1}, {24, 8}, {5, 12}, {13, 2}}};
/* their fighters in our numbers; who is in both games comes as he is in that one */
static const unsigned char fighters[24] = {DA_SCORPION, 33, 40, 36, DA_LIMEI, DA_KENSHI, 46, 49, 56, 38, DA_RAIDEN, 41, 35, 48, 37, 42, 47, 39, 43, DA_SUBZERO, DA_BORAICHO, 45};
enum { THEIR_STAND_IN = 18 };        /* the other Oni, in Moloch's place while the setup has not got him */
static int shown(int theirs) { return theirs == THEIR_MOLOCH && !disc_file("mkda_moloch.ssf") ? THEIR_STAND_IN : theirs; }

/* ---- the stages' small models. scrolls: how a part's picture moves; z: which is drawn first; rocks: how far a part swings ---- */
typedef struct Mini {
    int stage, ours, board, one;        /* ours: 100 + n is the nth of src/stages.c; one: only this part, of those that count as parts */
    struct { int part; float u, v, v2; } scrolls[4];
    struct { int part, z; } order[3];
    struct { int part; float z, x; } rocks;
} Mini;
static const Mini minis[] = {       /* in the order of the file */
    {0, 100 + 6, 0x0C, 0x0E, {{0x0B, 0.005f, 0}}, {{0x0E, -1000}}},
    {KUATAN, 10, 0x3A, 0, {{0x35, 0, 0.0012f}}},
    {9, 100 + 4, 0xCA, 0, {{0xCB, 0, 0.0012f}}, {{0xCC, -1000}}},
    {13, 100 + 3, 0xA2, 0, {{0xA1, 0.01f, 0}, {0xA3, 0, 0.0012f}}},
    {6, 100 + 7, 0x52, 0, {{0x51, 0, -0.00125f}, {0x50, 0, 0.0012f}}, {{0x53, -800}, {0x54, -800}, {0x55, -800}}},
    {4, 100 + 10, 0x29, 0, {{0x2A, 0, 0.0012f}}, {{0x2C, -650}, {0x2A, -1000}}},
    {15, 100 + 12, 0x66, 0, {{0x64, 0, 0.0012f}}},
    {14, 100 + 8, 0x62, 0, {{0x5B, 0, -0.001f, -0.0015f}, {0x61, 0, 0.0012f}}, {{0x5C, -200}}},
    {1, 100 + 1, 0x87, 0, {{0x85, 0, 0.0012f}}},
    {2, 100 + 0, 0x48, 0, {{0x46, 0, 0.0006f}, {0x47, 0, 0.0012f}}, {{0x49, -800}, {0x46, -1500}}},
    {3, 100 + 9, 0x99, 0, {{0x96, 0, 0.0012f}, {0x97, 0, 0.0012f}}, {{0x97, -1500}}},
    {11, 100 + 11, 0xBC, 0, {{0xBA, 0, 0.0012f}, {0xB9, 0, 0.01f}}, {{0xBA, -200}}, {0xB6, 0.04f, 0.1f}},
    {10, 100 + 14, 0x1A, 0, {{0x15, 0.008f, 0}, {0x16, 0.005f, 0}, {0x17, 0.005f, 0}, {0x18, 0.005f, 0}}, {{0x16, -700}, {0x17, 800}, {0x18, -1800}}, {0x19, 0.08f, 0.2f}},
    {23, 100 + 5, 0xC7, 0, {{0xC4, 0, 0.0012f}}, {{0xC4, -1000}}},
    {FORTRESS, 7, 0x3D, 0, {{0x43, 0, 0.0012f}}, {{0x44, -500}, {0x43, -600}}},
    {MOLOCHS_LAIR, 100 + 13, 0x1F, 0, {{0x22, 0, 0.0012f}}, {{0x21, -1000}, {0x22, -600}}},
    {12, 100 + 2, 0xA2, 0, {{0}}}};
enum { MINIS = sizeof minis / sizeof *minis, SECTIONS = 1 + MINIS };
static int mini_of(int stage) { for (int i = 0; i < MINIS; i++) if (minis[i].stage == stage) return i; return 0; }
static int our_stage(int stage) { int n = minis[mini_of(stage)].ours; return n < 100 ? n : FIRST_STAGE + n - 100; }

/* ---- the file, as the disc's own are listed ---- */
static MkFileInfo file_info = {"da_ladder.ssf", 0, 0}, info[SECTIONS];
static MkFileEntry table[SECTIONS + 2];
static int read_table(void) {
    static char names[SECTIONS][16];
    unsigned int head[7 + 4 * SECTIONS];
    const DiscFile* f = disc_file(file_info.name);
    if (table[0].info) return 1;
    if (f == 0 || !disc_read(f, head, 0, sizeof head) || head[4] != SECTIONS) return 0;
    for (int i = 0; i < SECTIONS; i++) {
        snprintf(names[i], sizeof names[i], "da_ladder_%d", i);
        info[i] = (MkFileInfo){names[i], 0, MK_FILE_TYPE_SECTION};
        table[i + 1].info = &info[i]; table[i + 1].offset = head[7 + 4 * i + 1]; table[i + 1].size = head[7 + 4 * i + 2];
    }
    table[0].info = &file_info;
    return 1;
}

static OUTLIVES int playing;
static OUTLIVES int list[DEADLY_FIGHTS][4], list_number;       /* as the tower's are: stage and fighter, and those for when one is locked */
int deadly_ladder_there(void) { return deadly_here() && stages_to_choose() > 0 && disc_file(file_info.name) != 0; }
int deadly_ladder(void) { return playing; }
void deadly_ladder_begin(void) { playing = 1; }
void deadly_ladder_leave(void) { playing = 0; }
struct LadderEntry* deadly_ladder_list(int which) {
    list_number = which % DEADLY_LISTS;
    for (int i = 0; i < DEADLY_FIGHTS; i++) {
        const signed char* e = lists[list_number][i];
        list[i][0] = list[i][1] = our_stage(e[0]);
        list[i][2] = list[i][3] = fighters[shown(e[1])];
    }
    return (struct LadderEntry*)list;
}
int deadly_ladder_koins(int position) {
    static const short koins[DEADLY_FIGHTS] = {20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 200};
    return position < 0 || position >= DEADLY_FIGHTS ? 0 : koins[position];
}

void ladder_sound(int which) {
    struct { void (*callback)(void*); int status; void* result; } r = {0};
    enum { MUSIC, EFFECTS = 3 };
    int setting = which == LADDER_CHAMPION ? MUSIC : EFFECTS; float loud = which == LADDER_CHAMPION ? 1 : 0.83f;
    mslBankLoadAsync(0, 0, "da_ladder.msb", &r);
    if (r.status) return;
    sound_of_setting(setting, loud);
    mslBankPlayVolPanPitch(r.result, which, -1, 0x40, loud * game_settings.volume[setting], 0, 1, 0);
}

/* ---- the globe ---- */
enum { ART = 0x70110, SHOWN = 3, OID = 0x7250, NAME, OPPONENT };
#define TURN (-0.00308f)
static const float tilt = -0.565f, half_round = 3.14f;
static void rest(float ticks) { _mkproc_sleep_ticks = ticks; aproc->vtbl->sleep(); }

typedef struct Swing { int part; float z, x; MkObj* on; } Swing;
static Swing swings[SHOWN];
static void swing(float* angle, int* way, float limit) {
    float step = 0.002f * (limit - (*angle < 0 ? -*angle : *angle)) / limit;
    *angle += (step > 0.0004f ? step : 0.0004f) * (float)*way;
    if (*angle > limit) *way = -1; else if (*angle < -limit) *way = 1;
}
static float p_swings(void) {
    int way[SHOWN][2];
    for (int i = 0; i < SHOWN; i++) way[i][0] = way[i][1] = 1;
    for (;;) {
        for (int i = 0; i < SHOWN; i++) {
            MkSobj* s = swings[i].on ? obj_find_sobj_by_id(swings[i].on, swings[i].part) : 0;
            if (s == 0) continue;
            s->flags.ang_enabled = 1; swing(&s->ang.z, &way[i][0], swings[i].z); swing(&s->ang.x, &way[i][1], swings[i].x);
        }
        rest(1);
    }
}

static MkObj* turned(MkObj* o, float z, int turns) {
    if (o == 0) return 0;
    o->light_flags = 0x1009;        /* lamps and fog, as an arena has them */
    o->ang.x = tilt; o->ang.y = half_round; o->ang.z = z;
    if (turns) { o->ang_vel.x = o->ang_vel.y = 0; o->ang_vel.z = TURN; o->flags.rotation_enabled = 1; }
    o->flags.transform_dirty = 1;
    unhide_obj(o);
    insert_fgnd_mkobj(o);
    return o;
}
static MkObj* mini(int which, int fighter, float z, int slot) {
    static const unsigned char faces[24] = {18, 4, 19, 9, 10, 7, 1, 5, 13, 20, 16, 3, 15, 11, 0, 8, 17, 23, 2, 21, 14, 6, 22, 12};
    const Mini* m = &minis[which];
    load_art_section(slot, &info[1 + which]);
    MkObj* o = load_named_model_from_slot(slot, "MODEL_0", 0x1004, 0);
    if (o == 0) return 0;
    if (m->one) obj_create_sobjs_by_id(o, m->one); else obj_create_sobjs(o);
    MkSobj* board = obj_find_sobj_by_id(o, m->board);
    if (board == 0) board = obj_create_sobjs_by_id(o, m->board);
    AniTextureControl* face = board ? replace_sobj_texture_with_named_wiff(board, ART, "PORTRAITS", "mug_black") : 0;
    if (face) { set_ani_texture_framerate(face, 0); set_ani_texture_frame(face, faces[shown(fighter)]); }
    for (int i = 0; i < 4 && m->scrolls[i].part; i++) start_sobj_uv_scroll(o, m->scrolls[i].part, m->scrolls[i].u, m->scrolls[i].v, 0, m->scrolls[i].v2);
    for (int i = 0; i < 3 && m->order[i].part; i++) { MkSobj* s = obj_find_sobj_by_id(o, m->order[i].part); if (s) s->z_offset = m->order[i].z; }
    return turned(o, z, 1);
}

float deadly_ladder_screen(int position, int opponent) {
    MkObj* on[2 + SHOWN] = {0};
    const int first = position > 0 ? position - 1 : 0, off = (screen_width - 640) / 2;
    Vec eye = {-881.07f, 385.37f, 253.59f};
    if (!read_table()) return -1;
    load_ssf(table);
    load_art_section(ART, &info[0]);
    arena_ladder(stage_lights());
    turn_camera_on();
    go_to_camera_cut_with_angle(&eye, &(Vec){5.94f, 1.67f, 0});
    if ((on[0] = load_named_model_from_slot(ART, "SKY", 0x201F, 0))) { obj_create_sobjs(on[0]); on[0]->light_flags = 0; unhide_obj(on[0]); insert_fgnd_mkobj(on[0]); g_game_info.sky = on[0];       /* it stands still */
        float wide = screen_width / 640.0f;
        if (wide > 1) { on[0]->flags.scale_active = 1; on[0]->scale = (Vec){1, 1 + 0.15f * (wide - 1), wide}; on[0]->pos.value.z = eye.z * (1 - wide); on[0]->flags.bit08_7 = 1; } }     /* no wider than a television's screen */
    if ((on[1] = load_named_model_from_slot(ART, "GLOBE", 0x1004, 0))) { obj_create_sobjs(on[1]); start_sobj_uv_scroll(on[1], 1, 0, 0.0005f, 0, -0.0005f); turned(on[1], 5.75f, 1); }
    memset(swings, 0, sizeof swings);
    for (int i = 0; i < SHOWN && first + i < DEADLY_FIGHTS; i++) {
        const signed char* e = lists[list_number][first + i]; int which = mini_of(e[0]);
        on[2 + i] = mini(which, e[1], 0.369599f * (float)i - 0.5f, ART + 1 + i);
        if (minis[which].rocks.part) swings[i] = (Swing){minis[which].rocks.part, minis[which].rocks.z, minis[which].rocks.x, on[2 + i]};
    }
    _create_mkproc_generic_bigstack(0x7251, 0x1F, p_swings, 0, 0);
    load_named_2d_pfxobj_xy(ART, OID, "EMBLEM", 0, 0x20E + 2 * off, 0x28, 0x1E);
    ladder_sound(LADDER_BEGINS);
    fade_from_black(8, 0);
    rest(position == 0 ? 88 : 208);
    for (int i = 0; i < 2 + SHOWN; i++) if (on[i]) { on[i]->ang_vel.z = 0; on[i]->flags.rotation_enabled = 0; }
    StringObj* name = string_center_xy(OPPONENT, 0, global_player_data[opponent].name, 0x175 + off, 0x1A4 + PS2_HIGHER, 0x1D);
    for (int a = 0; name && a <= 255; a += 8) { set_string_obj_alpha(name, (unsigned char)a); rest(1); }
    if (name) set_string_obj_alpha(name, 255);
    rest(120);
    return -1;
}
