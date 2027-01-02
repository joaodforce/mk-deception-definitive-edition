/* The training of Deadly Alliance's Konquest. There each fighter had ten lessons; here the fighters whom Deception does not train stand in its
   realms, as its own do, and give them. What a lesson says and wants is that game's own, brought over by tools/deadly_training.py into
   data/da_training.bin, and so is the room (stages.c). Deception's lessons work the same way, one version later: lessons_run does with its functions
   what its scripts do with them. Shujinko turns into the fighter for it, as in Deception's own lessons. */
#include "words.h"
#include "assets.h"
#include "game/ai.h"
#include "game/game_info.h"
#include "game/konquest.h"
#include "game/konquest_items.h"
#include "game/konquest_missions.h"
#include "game/konquest_npc.h"
#include "game/konquest_pdata.h"
#include "game/konquest_save.h"
#include "game/plyr_globals.h"
#include "game/settings.h"
#include "platform/display_metrics.h"
#include "platform/io.h"
#include "runtime/fonts.h"
#include "runtime/mk_cmdscript.h"
#include "runtime/mk_obj.h"
#include "runtime/mk_proc.h"
#include "runtime/outlive.h"
#include "runtime/plyr_pdata.h"
#define random game_random
#include "runtime/utils.h"
#undef random
#include "scene.h"
#include "files.h"
#include "homes.h"
#include "game/konquest_trigger.h"
#include "stages.h"
#include "lessons.h"
#include "window.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SLEEP = 1, WORDS, KOINS, ROUNDS, TIMER, TICK, ENDINGS, HEALTH, FIGHT, CONDITION, COUNTDOWN, TYPE, SHOWN, SEQUENCE, ATTACK, SWITCHES, DISPATCH, STYLE, SPECIAL, NEXT, MOVE, LEVEL, DIRECTIONS, DAMAGE };       /* as in tools/deadly_training.py */
enum { LESSONS = 10, NOTE_TEXT = 0x9F14, TEACHER = 0x7F01 /* a number no table has */, KEPT_AT = 400 /* where the game's own lessons, which are fewer, leave their counts empty */ };
typedef struct Move { int part, type, number, times, counts, name; } Move;
typedef struct Fighter { int who, region, moves, count, lesson[LESSONS][2]; } Fighter;
/* like: somebody of that realm with a small model of him, whom he is a copy of. quest: not before it is done (and `after`, where the story needs him until then).
   own: the one who is in the realm anyway. He asks when he is spoken to, as Bo' Rai Cho does, and after a no he says what he always said;
   the copy stands in his place only if the story has taken him away. */
static const struct Teacher { int fighter, region; float x, z, turn; const char *model, *like; int quest, after; const char* own; } teachers[] = {
    {33, 2, -184.2f, 66.8f, 2.7f, "KON_JAX", "npc_special_forces_guarding_bridge"},
    {39, 5, 235.7f, 27.3f, 2.4f, "KON_NITARA", "npc_fetch_nitara", 98, 0, "npc_fetch_nitara"},
    {41, 5, 198.2f, 101.2f, 4.3f, "KON_FROST", "npc_frost", 94, 0, "npc_frost"},
    {47, 5, 37.6f, -23.1f, 2.9f, "KON_REPTILE", "npc_reptile", 92, 0, "npc_reptile"},
    {50, 4, -117.0f, -68.0f, 4.2f, "KON_SCORPION", "npc_chaos_scorpion", 104, 0, "npc_chaos_scorpion"},
    {42, 7, -83.9f, -25.7f, 0, "KON_KITANA", "npc_kitana_ring", 76, 0, "npc_kitana_ring"},
    {49, 7, 65.1f, -228.9f, 4.1f, "KON_HSU", "npc_hsuhao_afterquest", 77, 0, "npc_hsuhao_afterquest"},
    {48, 7, 61.8f, -229.9f, 0.8f, "KON_MAVADO", "npc_mavado_afterquest", 77, 0, "npc_mavado_afterquest"},
    {43, 3, -74.5f, 99.8f, 1.0f, "KON_DRAHMIN", "npc_drahmin", 44, 0, "npc_drahmin"},
    {35, 3, 48.0f, -106.0f, 0.8f, "KON_QUANCHI", "npc_quanchi", 47, 51, 0},
    {36, 2, -90.2f, 172.4f, 3.14f, "KON_KUNGLAO", "npc_kunglao", 29, 0, "npc_kunglao"},
    {55, 2, -81.9f, -57.1f, 0, "KON_BORAICHO", "npc_boraicho", 37, 0, "npc_boraicho"},
    {38, 5, 134.0f, -14.0f, 2.4f, "KON_SONYA", "npc_hidden_sonya"},
    {37, 5, -164.0f, 80.0f, 0.8f, "KON_CAGE", "npc_mission261_nightwolf"},
    {45, 5, -82.0f, -112.0f, 0.8f, "KON_KANO", "npc_kano"},
    {46, 3, 134.0f, 40.0f, 0.8f, "KON_CYRAX", "npc_cyrax_2"},
    {40, 3, -170.0f, -54.0f, 0.8f, "KON_SHANGMK5", "npc_fight_shangtsung"},
    {52, 2, -78.0f, 122.0f, 0.8f, "KON_RAIDENMK5", "npc_good_raiden"},
    {53, 6, 156.0f, 2.0f, 0.8f, "KON_KENSHI", "npc_mission311_kenshi"},
    {54, 4, 113.0f, 134.0f, 0.8f, "KON_LIMEI", "npc_chaos_limeifight"},
    {51, 7, 155.0f, -4.0f, 0.8f, "KON_SUBZERO", "npc_mission360_subzero"}};
enum { TEACHERS = sizeof teachers / sizeof *teachers };

extern void menu_sound(int sound);
extern MkObj* konquest_hero(void);
extern int get_konquest_game_mode(void), get_game_state(void), mode_of_play;
extern float quest_width(const char* text);
extern void konquest_transition_to_fight(int);
extern MslSoundHandle bgnd_music_ptr1;
extern int exec_tick_ctr;
extern void turn_controllers_on(void), turn_controllers_off(void);
extern void set_monk_position(float x, float y, float z, float angle);
extern int npc_get_punch_count(void), display_konquest_text(float left, float bottom, float wide, unsigned int text, unsigned int flags);
extern void npc_run_script(unsigned int function);

static OUTLIVES struct { int on, back, teacher, lesson, passed; } now;     /* the lesson that is on, or was; back: his page opens again */
static struct { KonquestNpcData* data; int tried, apart; } here[TEACHERS];      /* apart: he is not one of the realm's own people today */
static int decided, near_now, open, closing, row, page, pages, teacher;
static unsigned int before;

static const char* file(void) { static const DiscFile* f; if (f == 0) f = disc_file("da_training.bin"); return f && f->size > 12 && !memcmp(f->data, "DATR\1\0\0", 8) ? (const char*)f->data : 0; }
int lessons_there(void) { static int is = -1; if (is < 0) is = file() && disc_file("da_training.ssf"); return is; }
static int lessons_on(void) { return !(game_settings.more & MORE_NO_TRAINING) && lessons_there(); }
static const Fighter* fighter(int t) {
    const Fighter* f = (const Fighter*)(file() + 12); int n = *(const int*)(file() + 8);
    for (int i = 0; i < n; i++) if (f[i].who == teachers[t].fighter) return f + i;
    return f;
}
static const int* lesson(int t, int l) { return (const int*)(file() + fighter(t)->lesson[l][0]); }        /* its title, how many functions, where each begins */
static const int* code(const int* l, int function) { return l + 2 + l[1] + l[2 + function]; }

/* ---- what the profile keeps: which lessons are done ---- */
static int place_of(int t) { return KEPT_AT + 2 * (int)(fighter(t) - (const Fighter*)(file() + 12)); }
static int done(int t, int l) { return p1_profile_konquest->trained_characters[place_of(t) + l / 8] >> (l & 7) & 1; }
static void set_done(int t, int l) { p1_profile_konquest->trained_characters[place_of(t) + l / 8] |= 1 << (l & 7); }

/* ---- the lesson, while it is on ---- */
int lessons_fight(void) { return now.on; }
int lessons_part(void) { return now.on && !trial_show_standard_fight_messages(); }
int lessons_region(void) { return now.on ? fighter(now.teacher)->region : 0; }
const char* lessons_words(int id, const char* usual) { return now.on ? file() + id : usual; }
void lessons_music(void) {
    static MslSoundHandle mine;
    if (lessons_part() && mine && mine == bgnd_music_ptr1 && mslSoundIsValid(mine)) return;       /* also when a part starts over */
    if (bgnd_music_ptr1) snd_stop(bgnd_music_ptr1);
    mine = bgnd_music_ptr1 = stage_tune((8 + now.teacher * LESSONS + now.lesson) % 9);      /* that game takes the next one for each lesson passed, of all fighters, and the first eight teach the basics */
}
static void rest(int ticks) { _mkproc_sleep_ticks = ticks; aproc->vtbl->sleep(); }
/* Nobody who teaches says a word at the end, there or here: it is the announcer who praises, in four ways that take turns */
void lessons_passed(void) {
    static OUTLIVES int praise; extern void deadly_says(int which);
    set_done(now.teacher, now.lesson); now.passed = 1; rest(15);
    deadly_says(1 + praise++ % 4);
    if (getenv("MKD_TRAINING")) printf("training: lesson %d passed\n", now.lesson + 1);
}

/* How a move is shown: the discs of the PS2 and the GameCube have other letters for the four attacks, and these are the former's */
#ifdef MKD_PS2
#define ATTACKS "YAXB"
#else
#define ATTACKS "BYAX"
#endif
static const char* shown(const char* move) {
#ifdef MKD_PS2
    return move;
#else
    static char kept[16][48]; static int next; char* t = kept[next++ & 15];     /* a lesson has twelve at most, and keeps where they are */
    snprintf(t, sizeof kept[0], "%s", move);
    for (char* c = t; *c; c++) *c = *c == 'Y' ? 'B' : *c == 'A' ? 'Y' : *c == 'X' ? 'A' : *c == 'B' ? 'X' : *c;
    return t;
#endif
}
static float real(int word) { float f; memcpy(&f, &word, 4); return f; }
/* That game presses the buttons of the move for him, so nothing comes of it while he is hit, lies or is still at the last one. Started right away all the time, the move never
   got past its first picture, and whoever was thrown meanwhile stayed in the air. */
static void special(int player, PlyrInfo* he, int function) {
    static MkProcEntryFn at_it; int state = he->pdata->state;
    if (at_it && he->idle_proc->entry == at_it) return;
    if (state != 0 && (state & 0xF000) != 0x2000) return;
    drone_do_special_move(player, function); at_it = he->idle_proc->entry;
}
void lessons_run(int function) {
    const int* l = lesson(now.teacher, now.lesson); const char* text = file();
    if (function < 0 || function >= l[1]) return;
    if (getenv("MKD_TRAINING")) { static int last = -1; if (last != function) printf("training: function %d of %d\n", last = function, l[1]); }
    for (const int* c = code(l, function); *c; c += 1 + (*c & 0xFFFF)) {
        const int* a = c + 1;
        switch (*c >> 16) {
        case SLEEP: rest(a[0]); break;
        case WORDS: {                           /* a last lesson says something after its fight is won, when the controllers are off, and waits for a button */
            int off = g_game_info.flag_bits.controllers_disabled; if (off) turn_controllers_on();
            trial_show_text_window(a[0], real(a[1]), real(a[2]), real(a[3]), a[4], a[5]);
            if (off) turn_controllers_off();
            break; }
        case KOINS: give_koin_award(a[0], a[1] < 6 ? a[1] : 2 + randu0(4)); break;
        case ROUNDS: trial_set_num_rounds(a[0]); break;
        case TIMER: trial_set_round_timer(a[0] * (getenv("MKD_LESSON_TIME") ? atoi(getenv("MKD_LESSON_TIME")) : 1)); break;
        case TICK: trial_set_tick_function(a[0]); break;
        case ENDINGS: trial_set_ending_functions(a[0], a[1]); break;
        case HEALTH: drone_set_health(a[0], real(a[1])); break;
        case FIGHT: break;                      /* the page has seen to it */
        case CONDITION: trial_add_success_condition(a[0], a[1], a[2]); break;
        case COUNTDOWN: trial_start_countdown(a[0], real(a[1]), real(a[2])); break;
        case TYPE: trial_set_type(a[0]); break;
        case SHOWN: trial_setup_onscreen_display_items(a[0], a[1], text + a[2]); break;
        case SEQUENCE: trial_add_required_sequence(text + a[0], shown(text + a[1])); break;
        case ATTACK: trial_add_required_attack(a[0], a[1], a[2]); break;
        case SWITCHES: drone_set_switch_state(a[0], a[1]); break;
        case DISPATCH: drone_dispatch_switches(a[0]); break;
        case STYLE: drone_change_to_style(a[0], a[1]); break;
        case SPECIAL: { int side = (g_game_info.plyr0.player_state == 2) == (a[0] != 0);
            PlyrInfo* he = &g_game_info.plyr0 + side; int f = get_script_function_by_name(he->pdata->cmo, text + a[1]); if (f) special(a[0], he, f); break; }
        case NEXT: trial_set_next_setup_function(a[0]); break;
        case MOVE: trial_set_move_message(text + a[0], shown(text + a[1])); break;
        case LEVEL: drone_set_difficulty_level(a[0]); break;
        case DIRECTIONS: drone_set_special_directions(a[0], a[1]); break;
        case DAMAGE: drone_apply_damage(a[0], real(a[1])); break;
        }
    }
}
/* That game's fighters said in their scripts which move this is, by numbers of its own. The scripts here are the same, under the same names, so a table does. */
void lessons_move(struct ScriptSlot* script, const char* name) {
    const Fighter* f = fighter(now.teacher); const Move* m = (const Move*)(file() + f->moves);
    if (plyr_pdata->plyr_num != (g_game_info.plyr0.player_state == 2 ? 0 : 1)) return;
    int part = script == plyr_pdata->cmo ? 0 : 1 + plyr_pdata->player_slot;
    if (getenv("MKD_TRAINING")) printf("training: %s, part %d\n", name, part);
    if (!strcmp(name, "belly_vomit")) trial_increment_state_value(plyr_pdata->plyr_num, 33, 0);        /* the puddle itself said so there */
    for (int i = 0; i < f->count; i++) if (m[i].part == part && !strcmp(file() + m[i].name, name)) {
        if (m[i].counts) trial_increment_state_value(plyr_pdata->plyr_num, m[i].counts, 0);
        if (m[i].type) { trial_register_attack(plyr_pdata->plyr_num, m[i].type == 3 ? 3 : plyr_pdata->player_slot, m[i].number); trial_set_tries(m[i].times); }
    }
}

/* ---- him, in the realm ---- */
static KonquestNpc* npc(int t) { return here[t].data ? find_npc_by_data(here[t].data) : 0; }
void lessons_load(void) { memset(here, 0, sizeof here); if (getenv("MKD_LESSON_QUESTS")) { const char* m = getenv("MKD_LESSON_QUESTS"); int kind, n, w; while (sscanf(m, "%d:%d%n", &kind, &n, &w) == 2) { set_konq_profile_value(kind, n, 1); m += w; m += *m == ','; } }        /* for tests: other marks of the story, kind:number, ... */
    if (getenv("MKD_LESSON_QUESTS")) for (int t = 0; t < TEACHERS; t++) for (int kind = 2; kind <= 4; kind += 2) { if (teachers[t].quest) set_konq_profile_value(kind, teachers[t].quest, 1); if (teachers[t].after) set_konq_profile_value(kind, teachers[t].after, 1); } decided = near_now = open = closing = 0; if (now.on) { now.on = 0; now.back = 1; } }
static KonquestNpc* somebody(const char* name) {
    for (MkPtr* p = konquest_pdata->npc_list; p; p = p->next) { KonquestNpc* n = (KonquestNpc*)p->hdr; if (p->instance == n->hdr.instance && n->name && !strcmp(n->name, name)) return n; }
    return 0;
}
static int earned(int t) { return (!teachers[t].quest || get_konq_profile_value(4, teachers[t].quest)) && (!teachers[t].after || get_konq_profile_value(4, teachers[t].after)); }
int lessons_sign(int region, int n, float* x, float* z) {
    if (n >= TEACHERS) return 0;
    *x = teachers[n].x; *z = teachers[n].z;
    if (teachers[n].region != region || !lessons_on() || !earned(n)) *x = 1e6f;
    else if (teachers[n].own && region == konquest_pdata->region_index && !here[n].data) {
        KonquestNpc* him = somebody(teachers[n].own);
        if (him && !him->skip_visibility) { *x = him->data->position.x; *z = him->data->position.z; } else *x = 1e6f;
    }
    return 1;
}
const char* lessons_name(int n) {        /* JAX is Jax here */
    static char name[32]; int start = 1;
    snprintf(name, sizeof name, "%s", global_player_data[teachers[n].fighter].name);
    for (char* c = name; *c; c++) { if (!start && *c >= 'A' && *c <= 'Z') *c += 32; start = *c == ' ' || *c == '-'; }
    return name;
}
static void come(int t) {
    KonquestNpc* model = somebody(teachers[t].like); KonquestNpcData* like = model ? model->data : 0;
    if (like == 0) { fprintf(stderr, "training: nobody like %s here\n", teachers[t].model); return; }
    KonquestNpcData* d = here[t].data = game_alloc(sizeof *d);
    *d = *like;
    POINT(d->timed_events, 0);
    d->position.x = teachers[t].x; d->position.z = teachers[t].z; d->angle_y = teachers[t].turn;
    Vec hit, up = {d->position.x, 50, d->position.z}, down = {d->position.x, -50, d->position.z};
    extern int collide_segment_against_global_collision_list_quads(const Vec*, const Vec*, Vec*);
    if (!teachers[t].quest || !teachers[t].own) d->position.y = collide_segment_against_global_collision_list_quads(&up, &down, &hit) ? hit.y : 0;
    for (int i = 0; i < 7; i++) d->events[i].script_function = 0;        /* 7 is not one: it says that the small model is his alone */
    add_npc(d);
    KonquestNpc* n = npc(t);
    if (n) { n->flags_1D_bit6 = 1; n->data_table_index = TEACHER + t; n->name = "teacher"; }
    if (getenv("MKD_TRAINING")) printf("training: %s stands at %.2f %.2f %.2f, %d\n", teachers[t].model, d->position.x, d->position.y, d->position.z, n != 0);
}
static void go_away(int t) { KonquestNpc* n = npc(t); if (n) { n->reaction_active = 0; remove_npc(here[t].data); } if (here[t].data) game_free(here[t].data); here[t].data = 0; }

static int free_to_talk(void) { return konquest_hero() && !open && !closing && get_konquest_game_mode() == 0 && get_game_state() != 0x14 && !g_game_info.flag_bits.controllers_disabled; }
static int before_him(void) {
    MkObj* hero = konquest_hero();
    if (free_to_talk()) for (int t = 0; t < TEACHERS; t++) if (here[t].data && hypotf(hero->pos.value.x - here[t].data->position.x, hero->pos.value.z - here[t].data->position.z) < 2.4f) return t + 1;
    return 0;
}
static void go(void);
static void page_opens(int t, int at) {
    open = 1; closing = page = 0; before = ~0u; teacher = t; row = at;
    hero_stop_moving();
}
void lessons_tick(void) {
    if (konquest_pdata == 0 || get_game_state() == 0x14) return;
    if (getenv("MKD_TRAINING") && free_to_talk()) {
        static int told = -1; int is = now.back | now.passed << 1;
        if (told != is) { told = is; printf("training: in the realm; done:"); for (int t = 0; t < TEACHERS; t++) { int n = 0; for (int l = 0; l < LESSONS; l++) n += done(t, l); if (n) printf(" %s %d", lessons_name(t), n); } printf("\n"); }
        if (getenv("MKD_LESSON_ONCE") && now.passed) exit(0);       /* only here, for the way back is a part of it */
    }
    if (!decided && free_to_talk()) {        /* once in each visit, or he would appear before one's eyes */
        decided = 1;
        for (int t = 0; t < TEACHERS; t++) {
            KonquestNpc* him = teachers[t].own && teachers[t].region == konquest_pdata->region_index ? somebody(teachers[t].own) : 0;
            here[t].apart = earned(t) && !(him && !him->skip_visibility);
        }
    }
    if (free_to_talk()) for (int t = 0; t < TEACHERS; t++) {
        int wanted = here[t].apart && lessons_on() && teachers[t].region == konquest_pdata->region_index;
        if (wanted && !here[t].data && here[t].tried < 3) { here[t].tried++; come(t); }
        if (!wanted && here[t].data) { go_away(t); here[t].tried = 0; }
    }
    if (getenv("MKD_LESSON_AT") && free_to_talk() && exec_tick_ctr >= 60) {        /* for tests: before the teacher with this number, whenever nothing else is going on; again and again, for he may walk */
        int t = atoi(getenv("MKD_LESSON_AT")); static int since; KonquestNpc* him = here[t].data ? npc(t) : teachers[t].own ? somebody(teachers[t].own) : 0;
        MkPtr** lists[] = {&konquest_pdata->temporary_triggers, &konquest_pdata->triggers};      /* no story on the way */
        for (int i = 0; i < 2; i++) for (MkPtr* p = *lists[i]; p; p = p->next) if (p->instance == p->hdr->instance) { struct KonquestTriggerStruct* g = (struct KonquestTriggerStruct*)p->hdr; if (g->owned_data) { g->owned_data->radius = 0; g->owned_data->position.x = 9999; } }
        if (him && since++ % 120 == 0) {
            const Vec* p = &him->data->position; float turn = him->data->angle_y;
            set_monk_position(p->x + 1.7f * sinf(turn), p->y, p->z + 1.7f * cosf(turn), turn + 3.14159f);
            printf("training: before %s, %.1f %.1f %.1f, %s\n", him->name, p->x, p->y, p->z, him->skip_visibility ? "hidden" : "there");
        }
    }
    if (getenv("MKD_LESSON") && free_to_talk() && !now.back && !now.passed && now.lesson == 0) { static int once; if (!once++) { teacher = atoi(getenv("MKD_LESSON")) / 100; row = atoi(getenv("MKD_LESSON")) % 100 - 1; go(); return; } }      /* for tests: teacher * 100 + lesson */
    if (now.back && free_to_talk()) { now.back = 0; if (lessons_on()) page_opens(now.teacher, now.lesson + (now.passed && now.lesson < LESSONS - 1)); }
    int is = before_him();
    if (is == near_now) return;
    near_now = is;
    del_string_obj_by_id(NOTE_TEXT);
    if (is == 0) return;
    char text[48];
#ifdef MKD_PS2
    snprintf(text, sizeof text, SAY("{  Prepare for training: %s"), lessons_name(is - 1));
#else
    snprintf(text, sizeof text, SAY("+  Prepare for training: %s"), lessons_name(is - 1));
#endif
    string_center_xy(NOTE_TEXT, 6, text, screen_width / 2, 0x48, 0xB);
}
/* The button that talks. 1: it was for him */
static int next_of(int t) { int next = 0; while (next < LESSONS - 1 && done(t, next)) next++; return next; }
int lessons_press(void) {
    int t = before_him() - 1;
    if (t < 0) return 0;
    page_opens(t, next_of(t));
    lessons_tick();
    return 1;
}
int lessons_up(void) { return open; }

/* Somebody of the realm is spoken to, and this is his own process. 1: he trains him; else he says what he has to say */
static char question[96];
const char* lessons_question(const char* usual) { return question[0] ? question : usual; }
static void his(const char* script, unsigned int argument) {
    int f = get_script_function_by_name(konquest_pdata->script_owner, script);
    if (!f) return;
    cmdscript_set_parameters(active_cmdscript, 1, argument);
    npc_run_script(f);
}
int lessons_offer(KonquestNpc* him) {
    int t = 0, yes;
    if (!lessons_on() || !him->name || npc_get_punch_count()) return 0;
    while (t < TEACHERS && !(teachers[t].own && teachers[t].region == konquest_pdata->region_index && !strcmp(him->name, teachers[t].own))) t++;
    if (t == TEACHERS || !earned(t)) return 0;
    his("npc_start_training_interact", get_script_function_by_name(konquest_pdata->script_owner, "camera_interact_flyin"));
    snprintf(question, sizeof question, SAY(teachers[t].fighter == 55 ? "%s offers you a second training. Do you wish to train?" : "%s offers you training. Do you wish to train?"), lessons_name(t));       /* his own question comes after it */
    yes = display_konquest_text(0.2f, 0.6f, 0.6f, 0, 19) == 1;        /* where and how the game asks it */
    question[0] = 0;
    if (getenv("MKD_TRAINING")) printf("training: %s asks, %s\n", him->name, yes ? "yes" : "no");
    if (yes) for (page_opens(t, next_of(t)); open || closing; ) rest(1);        /* he stays and waits */
    his("npc_end_interact", 0);
    return yes;
}

/* ---- the page: first the ten lessons, then what is said before the chosen one ---- */
static const int* said(int n) { for (const int* c = code(lesson(teacher, row), 0); *c; c += 1 + (*c & 0xFFFF)) if (*c >> 16 == WORDS && n-- == 0) return c + 1; return 0; }
static const int* find(int t, int l, int what) {
    const int* s = lesson(t, l);
    for (int f = 0; f < s[1]; f++) for (const int* c = code(s, f); *c; c += 1 + (*c & 0xFFFF)) if (*c >> 16 == what) return c + 1;
    return 0;
}
static void go(void) {
    const int* f = find(teacher, row, FIGHT);
    menu_sound(2);
    open = 0; closing = 1;
    now.on = 1; now.back = now.passed = 0; now.teacher = teacher; now.lesson = row;
    konquest_map_setup_fight(0, 0, 0, 0, 0, f[1], f[2], 0, 0);
    konquest_save_data.player_a = teachers[teacher].fighter;
    konquest_save_data.player_b = f[0] | (f[0] == teachers[teacher].fighter ? 1 << 16 : 0);        /* against himself, in his other clothes */
    konquest_save_data.background_and_flags = TRAINING_ROOM;
    konquest_transition_to_fight(1);
}
/* MKD_LESSON_PLAY=1: plays the lessons by itself, one after the other, as a test that each can be passed; a larger number is how many ticks it reads for */
static unsigned int play(void) {
    static int tick, rest, pressing, attempt, pace, patience; static unsigned int keys;
    int blow, blows, style, right; const char* want; float far = 0;
    tick++;
    if (!now.on || !g_game_info.flag_bits.lens_flare_enabled) { pressing = 0; if (pace == 0 && (pace = atoi(getenv("MKD_LESSON_PLAY"))) < 9) pace = 30; return tick % pace > pace - 5 ? PAD_3 : 0; }
    want = trial_asked(&blow, &blows, &style, &right);
    PlyrInfo *me = &g_game_info.plyr0, *other = &g_game_info.plyr1;
    if (me->player_state != 2) { me = &g_game_info.plyr1; other = &g_game_info.plyr0; }
    if (me->pdata == 0 || me->mirror_a == 0 || other->mirror_a == 0) return 0;
    unsigned int to = right ? PAD_LEFT : PAD_RIGHT, away = right ? PAD_RIGHT : PAD_LEFT;
    if (getenv("MKD_LESSON_STATES")) { static int a, b; if (a != me->pdata->state || b != other->pdata->state) printf("states: %d: %x %x, %.2f apart, at %.1f %.1f and %.1f %.1f, %.1f high\n", tick, a = me->pdata->state, b = other->pdata->state, hypotf(me->mirror_a->pos.value.x - other->mirror_a->pos.value.x, me->mirror_a->pos.value.z - other->mirror_a->pos.value.z), me->mirror_a->pos.value.x, me->mirror_a->pos.value.z, other->mirror_a->pos.value.x, other->mirror_a->pos.value.z, other->mirror_a->pos.value.y); }
    if (pressing > 0) { pressing--; return pressing > 5 ? keys & 0xF000 : pressing > 1 ? keys : 0; }
    static int waits; if (waits > 0) { waits--; return 0; }
    if (rest > 0) { rest--; return 0; }
    far = hypotf(me->mirror_a->pos.value.x - other->mirror_a->pos.value.x, me->mirror_a->pos.value.z - other->mirror_a->pos.value.z);
    static const char* last; static int row_of, pause[20], kept[20], best = -1, most, sure; static unsigned int dice = 1;
    static struct { char want[48]; int pause[20], best; } known[64], *memory;       /* the rhythm that did it is what he remembers the next time */
   
    static struct { unsigned int keys; int late, any; } part[20]; int parts = 0;
    if (want != last) { if (getenv("MKD_TRAINING")) printf("training: wants %s\n", want && *want ? want : "nothing"); last = want; row_of = 0; best = -1; most = 0; if (attempt) attempt--; rest = 20;
        if (memory) { memory->best = 19; memcpy(memory->pause, pause, sizeof pause); }
        memory = 0; for (int i = 0; want && *want && i < 64 && memory == 0; i++) if (!known[i].want[0] || !strcmp(known[i].want, want)) { memory = &known[i]; snprintf(memory->want, sizeof memory->want, "%s", want); }
        if (memory && memory->best) { best = memory->best; memcpy(kept, memory->pause, sizeof kept); sure = 3; }
        return 0; }
    memset(part, 0, sizeof part);
    for (const char* c = want && *want ? want : tick / 90 % 2 ? "A,A,Y" : "X,X,B"; *c && parts < 19; c++) {      /* a comma more: until he comes down again. A 2 is the sign for any button at all */
        unsigned int key = *c == ATTACKS[0] ? PAD_1 : *c == ATTACKS[1] ? PAD_2 : *c == ATTACKS[2] ? PAD_3 : *c == ATTACKS[3] ? PAD_4 : *c == '{' ? PAD_DOWN : *c == '(' ? PAD_UP : *c == '/' ? to : *c == ':' ? away : *c == 'l' ? PAD_STYLE : *c == 'r' ? PAD_THROW : *c == '<' ? PAD_BLOCK : 0;
        if (*c == ',') { if (part[parts].keys) parts++; else if (parts) part[parts - 1].late = 1; }
        part[parts].keys |= key;
    }
    if (part[parts].keys) parts++;
    if (parts == 0) return 0;
    if (parts && part[parts - 1].late) part[parts++].keys = "YAXB"[attempt / 5 % 4] == 'Y' ? PAD_1 : attempt / 5 % 4 == 1 ? PAD_2 : attempt / 5 % 4 == 2 ? PAD_3 : PAD_4;
    if (want && strstr(want, "2,,,") && parts < 19) { part[parts] = part[parts - 1]; parts++; }        /* two of them in the air */
    int special = !(part[0].keys & ~0xF000u);           /* he throws something, or runs in from afar */
    int turns = parts == 1 && part[0].keys == PAD_THROW && blows == 0;        /* it may be what turns a blow back, and that needs one */
    if ((want == 0 || !*want) && find(now.teacher, now.lesson, CONDITION) && find(now.teacher, now.lesson, CONDITION)[0] == 24) {      /* blood: what stays in him draws it all the time, and a blade more than a fist */
        style = 2; if (attempt % 6 == 0) { part[0].keys = PAD_THROW; parts = 1; }
        if (me->pdata->state == 0 && attempt > 400) attempt = 1;
    }
    if (row_of == 0) {
        static int change;
        MkObj *a = me->mirror_a, *b = other->mirror_a;      /* back to the middle: with the wall behind the other some blows go past him */
        if (getenv("MKD_LESSON_MIDDLE") && hypotf(b->pos.value.x, b->pos.value.z) > 7) { float x = (a->pos.value.x + b->pos.value.x) / 2, z = (a->pos.value.z + b->pos.value.z) / 2; a->pos.value.x -= x; b->pos.value.x -= x; a->pos.value.z -= z; b->pos.value.z -= z; }
        if (blows == 1 && parts > 1 && attempt > 8) style = attempt / 9 % 3;       /* some special moves belong to one style, and the lesson leaves it to him to change */
        static const float near[] = {1.7f, 1.7f, 1.3f, 0.95f};
        static const float close[] = {1.7f, 1.7f, 1.3f, 3, 1.7f, 4.5f, 1.3f, 6};
        if (far > 3 && other->pdata->state & 0x1000 && tick % 200 < 100) return tick % 50 < 6 ? PAD_UP : 0;       /* out of the way of what he throws */
        if (special && far < close[attempt % 8] - 0.8f && patience < 90) { patience++; return away; }
        if (far > (special ? close[attempt % 8] : near[attempt % 4])) return tick % 240 < 4 ? PAD_3 : to;        /* that button closes what is said, too */
        if (style >= 0 && me->pdata->player_slot != style) return ++change % 40 < 4 ? PAD_STYLE : 0;
        if (turns && attempt % 4 && !(other->pdata->state & 0x1000)) { if (++patience < 900) return 0; }
        patience = 0; attempt++;
        if (sure > 0) { if (--sure == 0) best = -1; }
        else if (most > best || best < 0) { best = most; memcpy(kept, pause, sizeof kept); }        /* what got furthest stays, and the rest is tried anew */
        most = 0;
        for (int i = 0; i < 20; i++) { dice = dice * 1103515245 + 12345; int n = dice >> 16 & 0x7FFF; pause[i] = sure || (i + 1 < best && attempt % 8) ? kept[i] : part[i].late ? 4 + n % (attempt % 2 ? 60 : 160) : getenv("MKD_QUICK") ? n % atoi(getenv("MKD_QUICK")) : attempt < 5 ? attempt * 4 : n % 40; }
    }
    if (row_of && blow > most) most = blow;
    keys = part[row_of].keys;
    pressing = keys & 0xF000 && keys & ~0xF000u ? 9 : 5;
    if (!(keys & ~0xF000u)) { pressing = getenv("MKD_TIGHT") ? 5 : 6; if (part[row_of + 1].keys == PAD_3 && keys == PAD_UP) { part[row_of + 1].keys |= keys; keys |= PAD_3; row_of++; pressing = 9; } }         /* a direction of a special move */
    else rest = pause[row_of];                 /* some combos want them quicker than others */
    if (part[row_of].late && getenv("MKD_TIGHT")) { dice = dice * 1103515245 + 12345; const char* r = getenv("MKD_TIGHT"); int from = 10, to_ = 90; for (int i = 0; i < row_of; i++) if (part[i].late && strchr(r, ',')) r = strchr(r, ',') + 1; sscanf(r, "%d-%d", &from, &to_); rest = 0; waits = from + (dice >> 16 & 0x7FFF) % (to_ - from); }
    if (++row_of >= parts) { row_of = 0; rest = blows == 0 && !turns ? 5 + attempt * 11 % 70 : blows > 1 ? 60 : 40; }
    return 0;
}
/* Who is thrown over somebody at the wall, as Kenshi can, must not come down behind it: the way back is closed */
static void stay_inside(void) {
    const float most = 10.3f;                  /* nobody who walks gets further */
    if (now.on && g_game_info.flag_bits.lens_flare_enabled) for (int i = 0; i < 2; i++) {
        MkObj* o = (&g_game_info.plyr0)[i].mirror_a; float r = o ? hypotf(o->pos.value.x, o->pos.value.z) : 0;
        if (r > most + 0.3f) { o->pos.value.x *= most / r; o->pos.value.z *= most / r; }
    }
}
void lessons_step(unsigned int held[2]) {
    stay_inside();
    if (getenv("MKD_LESSON_PLAY") && (now.on || open) && !(now.passed && getenv("MKD_LESSON_HANDS"))) held[0] = play();       /* MKD_LESSON_HANDS=1: once it has passed, somebody else presses, by --made-pad or --made-keys */
    unsigned int is = held[0] | held[1], pressed = is & ~before;
    if (closing && !is) closing = 0;
    if (!open && !closing) return;
    before = is; held[0] = held[1] = 0;
    if (!open) return;
    int back = pressed & (PAD_1 | PAD_2 | PAD_4 | PAD_START);
    if (page) {
        if (pressed & PAD_3) { if (said(page)) { page++; menu_sound(0); } else go(); }
        else if (back) { page--; menu_sound(0); }
        return;
    }
    if (pressed & PAD_UP) { row = (row + LESSONS - 1) % LESSONS; menu_sound(0); }
    else if (pressed & PAD_DOWN) { row = (row + 1) % LESSONS; menu_sound(0); }
    else if (pressed & PAD_3) { if (said(0)) { page = 1; menu_sound(2); } else go(); }
    else if (back) { open = 0; closing = 1; menu_sound(0); }
}

enum { LEFT = 70, RIGHT = 570, TOP = 56, BOTTOM = 424, LINES = 112, HIGH = 27 };
/* The mouse, a finger or the wheel */
unsigned int lessons_point(const Pointer* p) {
    float x = p->x * screen_width - (screen_width - 640) / 2, y = p->y * 480;
    if (p->back & 2) return PAD_2;
    if (p->wheel) return page ? 0 : p->wheel > 0 ? PAD_UP : PAD_DOWN;
    if (!(p->choose & 2)) return 0;
    if (x < LEFT || x > RIGHT || y < TOP || y > BOTTOM) return PAD_2;
    if (y > BOTTOM - 30) return x > (LEFT + RIGHT) / 2 ? PAD_3 : PAD_2;
    if (page) return PAD_3;
    if (y >= LINES && y < LINES + LESSONS * HIGH) { row = (y - LINES) / HIGH; return PAD_3; }
    return 0;
}
static void paragraph(const char* text, float x, float y, float wide, const unsigned char* colour) {
    char line[160] = ""; int n = 0;
    text = SAY(text);
    for (;; ) {
        int word = strcspn(text, " \n");
        char longer[160]; snprintf(longer, sizeof longer, "%.*s%s%.*s", n, line, n ? " " : "", word, text);
        if (n && word && quest_width(longer) > wide) { window_words(&font_table[6].slot, line, x, y, 0, colour); y += 22; n = 0; line[0] = 0; continue; }
        if (word) { memcpy(line, longer, sizeof line); n = strlen(line); }
        text += word;
        if (*text == '\n' || !*text) { if (n) window_words(&font_table[6].slot, line, x, y, 0, colour); y += 22; n = 0; line[0] = 0; }
        if (!*text) return;
        text++;
    }
}
void lessons_draw(void) {
    static const unsigned char gold[3] = {190, 140, 30}, white[3] = {235, 235, 230}, grey[3] = {140, 150, 146};
    char text[96];
    float middle = (LEFT + RIGHT) / 2;
    if (!open) return;
    PfxFontSlot* small = &font_table[6].slot;
    const char *first = file(), *say = "Fight";
    native_menu_layer(1);
    window_frame(LEFT, TOP, RIGHT, BOTTOM);
    if (page) {
        window_words(window_font(FONT_TITLE), first + lesson(teacher, row)[0], middle, TOP + WINDOW_TITLE, 1, gold);
        paragraph(first + said(page - 1)[4], LEFT + 24, TOP + WINDOW_TOP + 34, RIGHT - LEFT - 48, white);
        if (said(page)) say = "Next";
    } else {
        snprintf(text, sizeof text, "%s", lessons_name(teacher));
        window_words(window_font(FONT_TITLE), text, middle, TOP + WINDOW_TITLE, 1, gold);
        for (int i = 0; i < LESSONS; i++) {
            float y = LINES + i * HIGH; const int* koins = find(teacher, i, KOINS);
            window_row(LEFT + 10, RIGHT - 10, y, y + HIGH - 3, i == row);
            snprintf(text, sizeof text, "%d", i + 1); window_words(small, text, LEFT + 34, y + 18, 1, i == row ? white : grey);
            window_words(small, first + lesson(teacher, i)[0], LEFT + 56, y + 18, 0, i == row ? white : grey);
            if (done(teacher, i)) snprintf(text, sizeof text, "Done"); else snprintf(text, sizeof text, "%d koins", koins ? koins[0] : 0);
            window_words(small, text, RIGHT - 26 - quest_width(text), y + 18, 0, done(teacher, i) ? gold : i == row ? white : grey);
        }
        say = "Choose";
    }
    window_line(LEFT + 6, RIGHT - 6, BOTTOM - 28, 60);
#ifdef MKD_PS2
    const char ok = '{', back = pointer_usual_back() == PAD_1 ? '}' : pointer_usual_back() == PAD_4 ? '=' : '+';
#else
    const char ok = '+', back = pointer_usual_back() == PAD_1 ? '=' : pointer_usual_back() == PAD_4 ? '{' : '}';
#endif
    snprintf(text, sizeof text, "%c  %s", back, page ? "Back" : "Leave"); window_words(small, text, LEFT + 20, BOTTOM - 8, 0, grey);
    snprintf(text, sizeof text, "%c  %s", ok, say); window_words(small, text, RIGHT - 22 - quest_width(text), BOTTOM - 8, 0, white);
    native_menu_layer(0);
}
