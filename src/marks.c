/* What Konquest's map shows besides the way, and the gate between the two halves of Earthrealm. All of this is ours.
   - The quest marked in the list (quests.c): whoever asked for it is on the map, where they are now if it is the realm's own, else at their
     usual place. Its number is kept in the last byte of the save's marks for finished quests; the scripts use the first 114.
   - The treasure he has found, as koins, and how much there is. What is not found is never drawn; the list has hints for what comes and goes.
   - The big gate east of Shujinko's village. In the original he leaves through it once and never comes back. */
#include "words.h"
#include "game/game_info.h"
#include "game/konquest.h"
#include "game/konquest_items.h"
#include "game/konquest_npc.h"
#include "game/konquest_pdata.h"
#include "game/konquest_save.h"
#include "game/konquest_trigger.h"
#include "game/settings.h"
#include "libmkparticle/pfx2d.h"
#include "platform/display_metrics.h"
#include "runtime/fonts.h"
#include "runtime/image.h"
#include "runtime/mk_obj.h"
#include "scene.h"
#include "marks.h"
#include "homes.h"
#include "lessons.h"
#include "waypoints.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int get_num_puis(void), get_konq_profile_value(int type, int index), get_konquest_game_mode(void);
extern int is_character_unlocked_in_profile(int character, int alternate);
extern MkObj* konquest_hero(void);
extern ScreenObj* konquest_map_mark(const char* name, float x, float z, float size, int layer);       /* on the map that is up */
extern void enable_trigger(struct KonquestTriggerDefinition* definition, int state);

/* ---- who asked ---- */
static const Giver givers[] = {
#include "givers.inc"
};
const Giver* giver_of(int quest) { for (unsigned int i = 0; i < sizeof givers / sizeof *givers; i++) if (givers[i].quest == quest) return &givers[i]; return 0; }
#define MARK p1_profile_konquest->flags_200_c[24]
int quest_marked(void) { return p1_profile_konquest && giver_of(MARK) ? MARK : 0; }
void quest_mark(int number) { MARK = number; }

static KonquestNpc* person(const char* name) {
    for (MkPtr* p = konquest_pdata->npc_list; p; p = p->next) {
        KonquestNpc* n = (KonquestNpc*)p->hdr;
        if (p->instance == n->hdr.instance && n->name && !strcmp(n->name, name)) return n;
    }
    return 0;
}

/* ---- treasure ---- */
enum { AFTER = 1, KENSHI, EARLY, LOST_KEY, KENSHI_CHEST = 340 };      /* when the story is over; when he is unlocked; before the kamidogu of Chaosrealm is brought back; in Adam's house, which only opens while Shujinko has the key that the boy lost (quest 2) */
static const struct Treasure { int region, bit; float x, z; int when, weekday, day, from, to, twin; } treasure[] = {
#include "treasure.inc"
};
enum { TREASURES = sizeof treasure / sizeof *treasure };
static int has(int bit) { const char* t = getenv("MKD_QUESTS"); if (t && *t >= '2') return *t == '2' && bit % 3; /* a test; 3: nothing */ return get_u8_bit(p1_profile_konquest->inventory_bits, get_num_puis(), bit); }
static int found(const struct Treasure* t) { return has(t->bit) || (t->twin && has(t->twin)); }
static int gone(const struct Treasure* t) { return !found(t) && (t->when == EARLY && get_konq_profile_value(0, 196) || t->when == LOST_KEY && is_mini_mission_completed(2)); }
int treasure_on(void) { return !(game_settings.extras & EXTRA_NO_TREASURE); }
void treasure_count(int region, int* so_far, int* all) {
    *so_far = *all = 0;
    for (int i = 0; i < TREASURES; i++) if (treasure[i].region == region && !gone(&treasure[i])) { ++*all; *so_far += found(&treasure[i]); }
}

/* minutes of the day, as the clock on the screen says it */
static const char* clock_time(int minutes, char* text) {
    int m = (minutes + 1) / 5 * 5 % 1440, h = m / 60;
    if (m == 0) return SAY("midnight");
    if (m == 720) return SAY("noon");
    if (game_language() != ENGLISH) { sprintf(text, "%d:%02d", h, m % 60); return text; }
    if (m % 60) sprintf(text, "%d:%02d %s", h % 12 ? h % 12 : 12, m % 60, h < 12 ? "AM" : "PM"); else sprintf(text, "%d %s", h % 12, h < 12 ? "AM" : "PM");
    return text;
}
static const char* side(const struct Treasure* t) {
    static const char* const names[3][3] = {{"northwest", "north", "northeast"}, {"west", "middle", "east"}, {"southwest", "south", "southeast"}};
    float wide = t->region == 1 ? 40 : 80;
    return names[t->z < -wide ? 0 : t->z > wide ? 2 : 1][t->x < -wide ? 0 : t->x > wide ? 2 : 1];
}
void treasure_told(void) {       /* for tests: what of the village is found */
    printf("treasure:"); for (int i = 0; i < TREASURES; i++) if (treasure[i].region == 1) printf(" %d%s", treasure[i].bit, found(&treasure[i]) ? "+" : "-"); puts(""); fflush(stdout);
}
int treasure_hint(int region, int n, char* text, int room) {
    static const char* const days[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    int over = get_konq_profile_value(0, 0);
    for (int i = 0; i < TREASURES; i++) {
        const struct Treasure* t = &treasure[i];
        char on[40] = "", a[16], b[16], hours[48] = ""; const char* first = "";
        if (t->region != region || found(t) || gone(t) || (!t->when && t->from < 0 && t->day < 0 && t->weekday < 0)) continue;
        if (t->when == AFTER && over && t->from < 0 && t->day < 0 && t->weekday < 0) continue;       /* there all the time now */
        if (n-- > 0) continue;
        if (t->when == LOST_KEY) { snprintf(text, room, "%s", SAY("In a locked house by the park, before its key is given back.")); return 1; }
        if (t->x == 0 && t->z == 0) { snprintf(text, room, SAY("%sSomebody here has one."), t->when == AFTER && !over ? SAY("After the story: ") : ""); return 1; }
        if (t->weekday >= 0) { snprintf(on, sizeof on, "on %ss", days[t->weekday]); const char* says = SAY(on); if (says != on) snprintf(on, sizeof on, "%s", says); }
        if (t->day >= 0) snprintf(on, sizeof on, SAY("on day %d of the month"), t->day + 1);
        if (t->from >= 0) snprintf(hours, sizeof hours, SAY("from %s to %s"), clock_time(t->from, a), clock_time(t->to, b));
        if (t->when == AFTER && !over) first = SAY("after the story, ");
        if (t->when == KENSHI) first = SAY("once Kenshi is unlocked, ");
        if (t->when == EARLY) first = SAY("before the Kamidogu of Chaosrealm is delivered, ");
        char in[40]; snprintf(in, sizeof in, "In the %s, ", side(t));
        snprintf(text, room, "%s%s%s%s%s", SAY(in), first, on, *on && *hours ? ", " : "", hours);
        for (int k = strlen(text) - 1; k > 0 && (text[k] == ' ' || text[k] == ','); k--) text[k] = 0;
        if (strlen(text) + 2 < (size_t)room) strcat(text, ".");
        return 1;
    }
    return 0;
}

/* ---- the map ---- */
enum { MARK_TEXT = 0x9F11, MARK_PICTURES = 0x8315 };     /* konquest_map_mark gives them this number */
static ScreenObj* mark;
static int here, beat;
static void tint(ScreenObj* o, int r, int g, int b, int a) { for (int i = 0; i < 4; i++) { o->pfx2d->verts[i].r = r; o->pfx2d->verts[i].g = g; o->pfx2d->verts[i].b = b; o->pfx2d->verts[i].a = a; } }

extern int konquest_map_koin;
void marks_map(int region, int left) {
    static char name[64], count[48];
    mark = 0; beat = 0;
    if (treasure_on()) {
        int so_far, all;
        for (int i = 0; i < TREASURES; i++) {
            const struct Treasure* t = &treasure[i];
            if (t->region != region || !found(t) || (t->x == 0 && t->z == 0)) continue;
            ScreenObj* o = konquest_map_mark(0, t->x, t->z, 15, 0x20);
            if (o) tint(o, 225, 225, 225, 255);
        }
        treasure_count(region, &so_far, &all);
        if (all) { snprintf(count, sizeof count, "Treasure: %d of %d", so_far, all); string_left_xy(MARK_TEXT, 6, count, left + 34, 0x32, 0x1E); ScreenObj* koin = konquest_map_mark(0, 0, 0, 18, 0x1E); if (koin) { koin->x = left + 12; koin->y = 0x31; } }
    }
    float shop_x, shop_z;
    if (trader_place(region, &shop_x, &shop_z)) {
        konquest_map_koin = 0;       /* platinum, like his sign: the treasures are gold */
        ScreenObj* o = konquest_map_mark(0, shop_x, shop_z, 24, 0x1F);
        if ((o = konquest_map_mark(0, 0, 0, 18, 0x1E))) { o->x = left + 12; o->y = 0x49; }
        string_left_xy(MARK_TEXT, 6, "Koin trader", left + 34, 0x4A, 0x1E);
        konquest_map_koin = 5;
    }
    int colour, line = 0x4A + 24;
    for (int n = 0; challenge_sign(region, n, &shop_x, &shop_z, &colour); n++) if (colour >= 0) {
        konquest_map_koin = colour;
        konquest_map_mark(0, shop_x, shop_z, 24, 0x1F);
        ScreenObj* o = konquest_map_mark(0, 0, 0, 18, 0x1E);
        if (o) { o->x = left + 12; o->y = line - 1; }
        string_left_xy(MARK_TEXT, 6, challenge_name(n), left + 34, line, 0x1E);
        konquest_map_koin = 5; line += 24;
    }
    for (int n = 0; lessons_sign(region, n, &shop_x, &shop_z); n++) if (shop_x < 1e5f) {        /* who gives lessons here */
        char text[48]; snprintf(text, sizeof text, SAY("%s's training"), lessons_name(n));
        konquest_map_koin = 2;
        konquest_map_mark(0, shop_x, shop_z, 24, 0x1F);
        ScreenObj* o = konquest_map_mark(0, 0, 0, 18, 0x1E);
        if (o) { o->x = left + 12; o->y = line - 1; }
        string_left_xy(MARK_TEXT, 6, text, left + 34, line, 0x1E);
        konquest_map_koin = 5; line += 24;
    }
    const Giver* g = giver_of(quest_marked());
    int at = g ? quest_region(g->quest) : 0;
    if (!g || (at != region && !(at == 1 && region == 2))) return;
    float x = g->x, z = g->z;
    const char* where = "";
    here = 1;
    if (at != region) { const Waypoint* w = gate_place(0); x = w->x; z = w->z; }       /* he has to go back through the gate */
    else if (region == konquest_pdata->region_index) {
        KonquestNpc* n = person(g->name);
        if (n && n->animation && n->animation->object && n->animation->object->pos.value.x < 900 && !(n->flags & 0x810)) { x = n->animation->object->pos.value.x; z = n->animation->object->pos.value.z; }
        else if (n == 0) where = strstr(g->who, "indoors") ? "" : " (indoors)";       /* people in houses are only there once he is */
        else if (n->flags & 0x810) { here = 0; where = " (away now)"; }
        if (getenv("MKD_QUESTS")) for (unsigned int i = 0; i < sizeof givers / sizeof *givers; i++) if (quest_region(givers[i].quest) == region) {
            KonquestNpc* k = person(givers[i].name);
            printf("giver %d %s: %s flags %x at %.1f, usually %.1f %.1f\n", givers[i].quest, givers[i].name, k ? "listed" : "not listed", k ? k->flags : 0, k && k->animation && k->animation->object ? k->animation->object->pos.value.x : 0, givers[i].x, givers[i].z);
        }
        if (getenv("MKD_QUESTS")) printf("marked %d: %s %s flags %x at %.1f %.1f\n", g->quest, g->name, n ? "is here" : "is not here", n ? n->flags : 0, x, z);
    }
    mark = konquest_map_mark("DRAGON_LOGO", x, z, 28, 0x1D);
    if (mark == 0) return;
    snprintf(name, sizeof name, "%s%s", SAY(g->who), SAY(where));
    if (name[0] >= 'a') name[0] -= 32;
    int middle = mark->x + 14, half = quest_width(name) / 2 + 12;
    if (middle < left + half) middle = left + half;
    if (middle > left + 0x200 - half) middle = left + 0x200 - half;
    string_center_xy(MARK_TEXT, 6, name, middle, mark->y > screen_height - 110 ? mark->y - 22 : mark->y + 30, 0x1C);
}
void marks_map_step(void) {
    float pulse = 0.65f + 0.35f * sinf(++beat * 0.12f);
    if (mark) { if (here) tint(mark, 255 * pulse, 190 * pulse, 40 * pulse, 255); else tint(mark, 150, 140, 115, 220); }
}
void marks_map_close(void) { mark = 0; delete_screen_obj_oid(MARK_PICTURES); del_string_obj_by_id(MARK_TEXT); }

/* ---- the gate ---- */
static const Waypoint gates[GATES] = {     /* where he comes out, with the gate behind him: its other side leads here */
    {1, 99.0f, 0, -119.7f, -1.5707963f, ""}, {2, -230.0f, 0, 61.0f, 1.5707963f, ""},
};
static const struct { int region; float x, z, reach; } doors[GATES] = {{2, -239.0f, 60.3f, 7.0f}, {1, 116.0f, -119.7f, 9.0f}};
static int was_on;
int gate_on(void) { return !(game_settings.extras & EXTRA_NO_GATE); }
int gate_been(int region) { return p1_profile_konquest->regions_dirty >> (region - 1) & 1; }
const Waypoint* gate_place(int i) { static Waypoint before = {2, -236.0f, 0, 60.5f, 0, ""}; return i >= GATE ? &gates[i - GATE] : &before; }
const char* gate_words(int i) { return i == GATE ? "Enter the village" : "Leave the village"; }
int gate_before_him(void) {
    MkObj* hero = konquest_hero();
    if (!hero) return -1;
    if (konquest_pdata->region_index == 2 && is_character_unlocked_in_profile(12, 0) && !has(KENSHI_CHEST) && hypotf(-233.3f - hero->pos.value.x, 60.5f - hero->pos.value.z) < 2.2f) return -1;     /* a chest before the gate, which the same button opens */
    for (int i = 0; i < GATES; i++) {
        if (doors[i].region != konquest_pdata->region_index || hypotf(doors[i].x - hero->pos.value.x, doors[i].z - hero->pos.value.z) > doors[i].reach) continue;
        if (i == 0 ? gate_on() && gate_been(1) : gate_been(2)) return GATE + i;       /* the way out is there whatever the setting says */
    }
    return -1;
}
static void set_trigger(const char* name, int state) {
    MkPtr* lists[2] = {konquest_pdata->triggers, konquest_pdata->temporary_triggers};
    for (int i = 0; i < 2; i++) for (MkPtr* p = lists[i]; p; p = p->next) {
        struct KonquestTriggerStruct* t = (struct KonquestTriggerStruct*)p->hdr;
        if (p->instance == t->hdr.instance && t->table_name && !strcmp(t->table_name, name)) {
            enable_trigger(t->owned_data, state);
            if (getenv("MKD_QUESTS")) printf("trigger %s: %d\n", name, state);
        }
    }
}
void gate_load(void) { was_on = -1; }
/* The original's words at the gate, and in the village what Bo' Rai Cho did when Shujinko left it */
void gate_tick(void) {
    if (was_on == gate_on()) return;
    was_on = gate_on();
    if (konquest_pdata->region_index == 2 && gate_been(1)) set_trigger("trigger_reenter_village", !was_on);
    if (konquest_pdata->region_index == 1 && gate_been(2)) {
        set_trigger("trigger_bad_question_mark_1", 0);       /* Apep's trick. It leaves a mark that hides Kung Lao until Apep is met again */
        set_trigger("boraicho_trigger", 0); set_trigger("boraicho_trigger_after_last_dojo", 0);
        KonquestNpc* n = person("npc_boraicho");
        if (n) n->flags |= 0x10800;       /* he has gone to live elsewhere; as the scripts hide people */
    }
}
