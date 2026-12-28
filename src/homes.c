/* What makes the houses of Konquest worth a visit: more furniture than the game gives them. All of this is ours, made of things that stand
   outdoors in the same realm. All houses of a realm are one place far away, which the game fills when he goes in. */
#include "game/collision.h"
#include "game/game_info.h"
#include "game/konquest.h"
#include "game/konquest_npc.h"
#include "game/konquest_pdata.h"
#include "game/konquest_time.h"
#include "game/settings.h"
#include "runtime/mk_fileinfo.h"
#include "runtime/mk_cmdscript.h"
#include "runtime/mk_obj.h"
#include "runtime/mk_pebble.h"
#include "runtime/mk_plugins.h"
#include "runtime/section.h"
#include "rw/rpworld_types.h"
#include "scene.h"
#include "native.h"
#include "homes.h"
#include "assets.h"
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SLOT = 0x7C0000, SPOTS = 12, RESIDENT = 0x7F00 /* a number no table has */ };
extern RpClump* load_part_from_slot(int handle, const char* name, unsigned int id, const char* const* pictures);
extern MkObj* load_named_model_from_slot(int slot, const char* name, int type, int see_through);
extern MkObj* add_scene_object(RpClump* clump, int type);
extern void load_ssf(const struct MkFileEntry* table);

/* ---- a test: MKD_PARTS=1 tells what there is ---- */
static RpAtomic* tell(RpAtomic* a, void* what) {
    RwSphere* b = &a->geometry->morphTarget->sphere;
    printf("part %s %d (%x) around %.2f %.2f %.2f wide %.2f:", (const char*)what, MK_ATOMIC_PLUGIN(a)->flags & 0xFFF, MK_ATOMIC_PLUGIN(a)->flags, b->center.x, b->center.y, b->center.z, b->radius);
    for (int k = 0; k < a->geometry->matList.numMaterials; k++) printf(" %s", a->geometry->matList.materials[k]->texture ? a->geometry->matList.materials[k]->texture->name : "-");
    printf("\n");
    return a;
}
static void tell_all(const char* section, const char* model) {
    extern MkFileInfo* find_section_by_name(const char* name);
    MkFileInfo* i = find_section_by_name(section);
    if (!i) { printf("no %s\n", section); return; }
    load_ssf(i->table); load_art_section(SLOT, i);
    MkObj* o = load_named_model_from_slot(SLOT, model, 0x1004, 0);
    if (o) RpClumpForAllAtomics(o->clumps[0], tell, (void*)section);
    unload_section_slot(SLOT);
}
/* ---- the things ---- */
enum { RUG, MAT, POTS, POT, SACKS, BARREL, KEG, LANTERN, PLANT, TWIGS, WASHING, TABLE, STOOL, BOARD, THINGS };
static const struct Thing { int inside, kind; float wide; /* what he walks into, 0: nothing */ } things[THINGS] = {
    [RUG] = {0, 41, 0}, [MAT] = {1, 26, 0}, [POTS] = {0, 42, 0.62f}, [POT] = {0, 46, 0.3f}, [SACKS] = {0, 43, 0.62f}, [BARREL] = {0, 70, 0.38f}, [KEG] = {0, 72, 0.4f},
    [LANTERN] = {0, 56, 0}, [PLANT] = {0, 86, 0.35f}, [TWIGS] = {0, 12, 0}, [WASHING] = {0, 45, 0}, [TABLE] = {0, 44, 0.6f}, [STOOL] = {1, 22, 0.3f},
    [BOARD] = {0, 72, 0},      /* the head of a keg, for the signs over doors */
};
typedef struct Spot { int thing; float x, z, turn, size, y, narrow; } Spot;       /* size, narrow: 0 stands for 1. From the middle of the room; the camera looks towards -x, or from a corner in the large room */
#define LAYOUTS 5        /* the last is the trader's */
static const Spot layouts[3][LAYOUTS][SPOTS] = {
#include "homes.inc"
};
/* Every house of the village: the number of its building, its door, which layout, and who is home at night. By day they walk about. */
static const struct House { int building, door; int layout; const char* who; } houses[] = {
#include "houses.inc"
};
static struct { MkObj* object; unsigned int instance; } models[THINGS];
static struct { float x, y, z; } lamps[4];
static int lamp_count;
#define BOARD_WIDE 0.694f       /* the keg lies: its head and its length */
#define BOARD_TALL 1.05f
#define BOARD_DEEP 0.09f
static float reach[THINGS][4];       /* how far each goes from its middle: the least x and z, the greatest x and z */
static MkPtr* hits;
static KonquestNpcData* at_home;

static MkObj* alive(int i) { return models[i].object && models[i].object->hdr.instance == models[i].instance ? models[i].object : 0; }
int homes_on(void) { return !(game_settings.more & MORE_BARE_HOMES); }
extern void trader_enter(KonquestNpcData* who, const Vec* table);

static void in_places(MkObj* o, int count) {
    for (MkPtr* p = o->sobj_list; p; p = p->next) { PebbleData* d = create_pebble_userdata((MkSobj*)p->hdr, count, 0); if (d) d->count = 0; }
}
static RpAtomic* measure(RpAtomic* a, void* to) {
    float* r = to; NativeMesh* m = native_mesh(a->geometry);
    for (unsigned i = 0; m && i < m->vertex_count; i++) {
        const float* p = m->vertices[i].pos;
        r[0] = fminf(r[0], p[0]); r[1] = fminf(r[1], p[2]); r[2] = fmaxf(r[2], p[0]); r[3] = fmaxf(r[3], p[2]);
    }
    return a;
}
void homes_load(void) {
    if (getenv("MKD_PARTS")) {
        static const char* const realms[] = {"earthrealm_1", "earthrealm_2", "netherrealm_1", "chaosrealm_1", "outworld_1", "orderrealm_1", "edenia_1"};
        char name[64];
        for (int i = 0; i < 7; i++) { snprintf(name, sizeof name, "kon_%s_obj.sec", realms[i]); tell_all(strdup(name), "OBJECTS"); snprintf(name, sizeof name, "kon_%s_int.sec", realms[i]); tell_all(strdup(name), "BACKGROUND"); }
    }
    trader_load();
    memset(models, 0, sizeof models); lamp_count = 0; hits = 0; at_home = 0;
    if (konquest_pdata->region_index != 1) return;
    extern MkFileInfo sec_kon_earthrealm_1_obj, sec_kon_earthrealm_1_int;
    for (int inside = 0; inside < 2; inside++) {
        MkFileInfo* from = inside ? &sec_kon_earthrealm_1_int : &sec_kon_earthrealm_1_obj;
        load_ssf(from->table); load_art_section(SLOT, from);
        for (int i = 0; i < THINGS; i++) if (things[i].inside == inside) {
            RpClump* clump = load_part_from_slot(SLOT, inside ? "BACKGROUND" : "OBJECTS", things[i].kind, 0);
            MkObj* o = clump ? add_scene_object(clump, 0x1004) : 0;
            if (o == 0) continue;
            o->light_flags = 1;
            insert_fgnd_mkobj(o); obj_create_sobjs(o); in_places(o, SPOTS);
            reach[i][0] = reach[i][1] = 1e9f; reach[i][2] = reach[i][3] = -1e9f;
            RpClumpForAllAtomics(clump, measure, reach[i]);
            if (getenv("MKD_PARTS") || getenv("MKD_WALK")) printf("thing %d from %.3f %.3f to %.3f %.3f\n", i, reach[i][0], reach[i][1], reach[i][2], reach[i][3]);
            models[i].object = o; models[i].instance = o->hdr.instance;
        }
        unload_section_slot(SLOT);
    }
}

/* ---- in a house ---- */
static void put(MkObj* o, int n, const Vec* at, float turn, float wide, float high, float deep) {
    float c = cosf(turn), s = sinf(turn);
    for (MkPtr* p = o->sobj_list; p; p = p->next) {
        MkSobj* part = (MkSobj*)p->hdr;
        PebbleData* d = MK_HDR_LIVE((PebbleData*)part->bound_hdr, part->bound_instance);
        if (d == 0 || n >= d->capacity) continue;
        RwMatrix* m = &d->pebbles[n].matrix;
        RwMatrixSetIdentityMacro(m);
        m->right.x = c * wide; m->right.z = -s * wide; m->up.y = high; m->at.x = s * deep; m->at.z = c * deep;
        m->pos.x = at->x; m->pos.y = at->y; m->pos.z = at->z;
        d->count = n + 1;
    }
}
static void none(MkObj* o) {
    for (MkPtr* p = o->sobj_list; p; p = p->next) { MkSobj* s = (MkSobj*)p->hdr; PebbleData* d = MK_HDR_LIVE((PebbleData*)s->bound_hdr, s->bound_instance); if (d) d->count = 0; }
}
static KonquestNpc* listed(const char* name) {
    for (MkPtr* p = konquest_pdata->npc_list; p; p = p->next) { KonquestNpc* n = (KonquestNpc*)p->hdr; if (p->instance == n->hdr.instance && n->name && !strcmp(n->name, name)) return n; }
    return 0;
}
/* The villager of that name while he is at home: from a little after the last thing on his day's list, which sends him home, until the first */
static KonquestNpc* gone_home(const char* name) {
    float hour = konquest_pdata->time_of_day;
    KonquestNpc* n = listed(name);
    KonquestTimedEvent* e = n ? AT(n->data->timed_events) : 0;
    int last = e ? get_row_count_for_table_by_pointer(konquest_pdata->script_owner, e) - 1 : 0;
    return last > 0 && (hour < e[0].time.hour + e[0].time.minute / 60.0f || hour > e[last].time.hour + e[last].time.minute / 60.0f + 0.2f) ? n : 0;
}

/* The board that a koin hangs on over a door: a keg's head, as wide as told and thin, with its back to the wall */
void homes_board(int n, const Vec* at, float way, float wide) {
    MkObj* o = alive(BOARD);
    if (o == 0) return;
    if (n < 0) { none(o); return; }
    float s = sinf(way), c = cosf(way), deep = BOARD_DEEP / BOARD_TALL; wide /= BOARD_WIDE;
    for (MkPtr* p = o->sobj_list; p; p = p->next) {
        MkSobj* part = (MkSobj*)p->hdr;
        PebbleData* d = MK_HDR_LIVE((PebbleData*)part->bound_hdr, part->bound_instance);
        if (d == 0 || n >= d->capacity) continue;
        RwMatrix* m = &d->pebbles[n].matrix;
        RwMatrixSetIdentityMacro(m);
        m->right.x = c * wide; m->right.y = 0; m->right.z = -s * wide;
        m->up.y = wide;
        m->at.x = s * deep; m->at.z = c * deep;
        m->pos.x = at->x; m->pos.y = at->y - BOARD_WIDE / 2 * wide; m->pos.z = at->z;
        d->count = n + 1;
    }
}

/* Something of the game's stands there: a koin, a chest, a person */
static int taken(const HomeRoom* r, float x, float z, float wide) {
    for (int i = 0; i < r->count; i++) if (hypotf(x - r->at[i][0], z - r->at[i][1]) < wide + 0.55f) return 1;
    return 0;
}

void homes_enter(const HomeRoom* r) {
    int count[THINGS] = {0}, room = !strcmp(r->room, "small_square_room") ? 0 : !strcmp(r->room, "small_round_room") ? 1 : !strcmp(r->room, "med_square_room") ? 2 : -1;
    const struct House* h = 0;
    Vec middle = konquest_pdata->fallback_tile_position;
    homes_leave();
    int shop = trader_lives(r->building);
    if ((!homes_on() && !shop) || konquest_pdata->region_index != 1 || room < 0) return;
    for (unsigned i = 0; i < sizeof houses / sizeof *houses; i++) if (houses[i].building == r->building && houses[i].door == r->door) h = &houses[i];
    if (getenv("MKD_HOUSES")) printf("home %d door %d %s: %s\n", r->building, r->door, r->room, h ? h->who ? h->who : "nobody" : "not listed");
    if (h == 0) return;
    for (int i = 0; i < SPOTS; i++) {
        const Spot* s = &layouts[room][shop ? LAYOUTS - 1 : h->layout][i];
        const struct Thing* t = &things[s->thing];
        MkObj* o = alive(s->thing);
        float size = s->size ? s->size : 1;
        Vec at = {middle.x + s->x, middle.y + s->y + (s->thing == RUG || s->thing == MAT ? 0.004f : 0), middle.z + s->z};
        if (s->size == 0 && s->x == 0 && s->z == 0) break;
        if (o == 0 || (t->wide && taken(r, at.x, at.z, t->wide * size))) continue;
        put(o, count[s->thing]++, &at, s->turn, size * (s->narrow ? s->narrow : 1), size, size);
        if (s->thing == LANTERN && lamp_count < 4) { lamps[lamp_count].x = at.x; lamps[lamp_count].y = at.y + 0.5f * size; lamps[lamp_count++].z = at.z; }
        int row = s->thing == TABLE || s->thing == SACKS || s->thing == POTS || s->thing == WASHING;      /* longer than deep */
        if ((t->wide == 0 && !row)) continue;
        CollisionShape shape; Vec foot = {at.x, at.y - 1, at.z};
        if (row) {
            const float* m = reach[s->thing]; float c = cosf(s->turn), d = sinf(s->turn), x = (m[0] + m[2]) / 2 * size, z = (m[1] + m[3]) / 2 * size;
            foot.x += c * x + d * z; foot.z += c * z - d * x;
            float half[2] = {(m[2] - m[0]) / 2 * size, (m[3] - m[1]) / 2 * size}; int near = 0;
            for (int k = 0; k < r->count; k++) {
                float ax = r->at[k][0] - foot.x, az = r->at[k][1] - foot.z;
                near |= hypotf(fmaxf(fabsf(c * ax - d * az) - half[0], 0), fmaxf(fabsf(d * ax + c * az) - half[1], 0)) < 0.5f;
            }
            if (near) { if (getenv("MKD_WALK")) printf("open: %d of house %d\n", s->thing, r->building); continue; }        /* nothing keeps him from a koin beside it */
            build_col_shape_vertical_box(&shape, &foot, (m[2] - m[0]) * size, 3, fmaxf((m[3] - m[1]) * size, 0.2f), s->turn);
        } else build_col_shape_vertical_cylinder(&shape, &foot, t->wide * size, 3);
        if (getenv("MKD_WALK")) printf("furniture %d at %.2f %.2f turn %.2f size %.2f\n", s->thing, s->x, s->z, s->turn, size);
        CollisionObj* c = add_shape_to_global_collision_list(&shape, 0x80000000);
        if (c) mk_insert(&c->hdr, &hits);
    }
    if (getenv("MKD_WALK")) for (int k = 0; k < r->count; k++) printf("koin or so at %.2f %.2f\n", r->at[k][0] - middle.x, r->at[k][1] - middle.z);
    KonquestNpc* villager = shop ? listed("npc_61_walk") : h->who ? gone_home(h->who) : 0;
    if (shop && !villager) villager = listed("npc_vender3");
    KonquestTimedEvent* e = villager ? AT(villager->data->timed_events) : 0;
    if (e == 0) return;
    /* A copy of the villager: the one outdoors has gone home. The last thing on his day's list says how he answers. */
    static const float stand[3][3] = {{-1.5f, -0.6f, 1.1f}, {-1.4f, -0.4f, 1.1f}, {-1.6f, -2.2f, 0.9f}};
    int events = get_row_count_for_table_by_pointer(konquest_pdata->script_owner, e);
    at_home = game_alloc(sizeof *at_home);
    *at_home = *villager->data;
    POINT(at_home->timed_events, 0);
    at_home->position.x = middle.x + stand[room][0]; at_home->position.y = middle.y; at_home->position.z = middle.z + stand[room][1]; at_home->angle_y = stand[room][2];
    at_home->events[3].script_function = shop ? 0 : e[events - 1].event_slot_3_script;
    if (shop) { at_home->position.x = middle.x - 1.25f; at_home->position.z = middle.z - 1.0f; at_home->angle_y = 1.5707963f; }
    add_npc(at_home);
    KonquestNpc* n = find_npc_by_data(at_home);
    if (n) { n->flags_1D_bit6 = 1; n->data_table_index = RESIDENT; n->name = "resident"; }
    if (shop) { Vec table = {middle.x, middle.y + 0.92f, middle.z - 1.0f}; trader_enter(at_home, &table); }
    if (getenv("MKD_HOUSES")) printf("resident %s: %d, answers with %u, hour %.2f\n", h->who, n != 0, at_home->events[3].script_function, konquest_pdata->time_of_day);
}

static void outside(float hour, unsigned char c[4]) {
    static const unsigned char night[3] = {52, 60, 96};
    float day = (hour < 12 ? hour - 5.5f : 19 - hour) / 1.5f;
    day = day > 1 ? 1 : day < 0 ? 0 : day;
    for (int i = 0; i < 3; i++) c[i] = night[i] + (255 - night[i]) * day;
    c[3] = 255;
}
void homes_outside(unsigned char c[4]) { outside(homes_on() ? konquest_pdata->time_of_day : 12, c); }
void dojo_outside(unsigned char c[4]) { outside(dojo_fight() ? dojo_hour() : 12, c); }
void homes_talk(void) { extern void npc_signal_event(KonquestNpc*, int); KonquestNpc* n = at_home ? find_npc_by_data(at_home) : 0; if (n) npc_signal_event(n, 3); }        /* a test */
void homes_leave(void) {
    trader_leave();
    for (int i = 0; i < THINGS; i++) if (alive(i)) none(alive(i));
    lamp_count = 0;
    if (hits) { destroy_list(&hits); hits = 0; }
    if (at_home) { KonquestNpc* n = find_npc_by_data(at_home); if (n) { n->reaction_active = 0; remove_npc(at_home); } game_free(at_home); at_home = 0; }
}

void homes_light(struct SceneLights* s) {
    extern int exec_tick_ctr; extern MkObj* konquest_hero(void);
    if (getenv("MKD_WALK") && lamp_count && konquest_hero() && exec_tick_ctr % 10 == 0) printf("in the house at %.2f %.2f\n", konquest_hero()->pos.value.x - konquest_pdata->fallback_tile_position.x, konquest_hero()->pos.value.z - konquest_pdata->fallback_tile_position.z);      /* a test */
    for (int i = 0; i < lamp_count && s->lantern_count < 128; i++) {
        float* to = s->lantern[s->lantern_count]; float* color = s->lantern_color[s->lantern_count++];
        float breath = 0.95f + 0.05f * sinf(exec_tick_ctr * 0.05f + i * 2);
        to[0] = lamps[i].x; to[1] = lamps[i].y; to[2] = lamps[i].z; to[3] = 5.5f;
        color[0] = 0.95f * breath; color[1] = 0.60f * breath; color[2] = 0.27f * breath;
    }
}
