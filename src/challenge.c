/* Doors in Konquest with something to do behind them. Ours: in the original these doors are locked or lead to an empty room.
   A dojo, where one fights a master for koins in the hall that Shujinko was taught in, and Test Your Might, for those who have Deadly
   Alliance's disc. A trial so far: one of each, in the starting village. The koin over the door is red here and green there. */
#include "words.h"
#include "game/game_info.h"
#include "game/konquest.h"
#include "game/konquest_items.h"
#include "game/konquest_pdata.h"
#include "game/plyr_globals.h"
#include "game/plyrprofile.h"
#include "game/settings.h"
#include "platform/display_metrics.h"
#include "platform/io.h"
#include "runtime/fonts.h"
#include "runtime/mk_obj.h"
#include "runtime/outlive.h"
#include "scene.h"
#include "homes.h"
#include "might.h"
#include "window.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { DOJO, MIGHT, NOTE_TEXT = 0x9F13, LEVELS = 3, HALL = 1 /* which part of Earthrealm's arena */, FREE_FIGHT = 13 /* the mission with the last lesson: a plain fight of two rounds */ };
static const struct Door { int region, kind; float x, z, reach, way; /* that he comes from */ float wall[3]; /* where the sign hangs */ } doors[] = {{1, DOJO, -71.5f, -98.0f, 2.6f, 3.1416f, {-71.5f, 3.3f, -98.08f}}, {1, MIGHT, 3.8f, 128.0f, 2.6f, 3.1416f, {3.8f, 2.8f, 126.92f}}};
static const struct { const char* name; int drone, koins; } levels[LEVELS] = {{"Novice", 2, 50}, {"Adept", 4, 120}, {"Master", 7, 250}};
static const struct { const char* name; int object; } things[LEVELS] = {{"First three", 0}, {"Next three", 3}, {"Last two", 6}};

extern void menu_sound(int sound);
extern MkObj* konquest_hero(void);
extern int get_konquest_game_mode(void), get_game_state(void), get_monk_age(void);
extern float quest_width(const char* text);
extern void konquest_map_setup_fight(int, int, int, int, int, int, int, int, const char*), konquest_transition_to_fight(int), konquest_transition_to_might(void);

static OUTLIVES struct { int on, level, who; float hour; } dojo;       /* the fight that is on */
static int near_now, open, closing, row, level;
static unsigned int before;

int challenges_on(void) { return !(game_settings.more & MORE_NO_CHALLENGES); }
static int there(const struct Door* d) { return challenges_on() && (d->kind != MIGHT || might_there()); }
int challenge_sign(int region, int n, float* x, float* z, int* colour) {
    if (n < 0 || n >= (int)(sizeof doors / sizeof *doors)) return 0;
    *x = doors[n].x; *z = doors[n].z; *colour = doors[n].region != region || !there(&doors[n]) ? -1 : doors[n].kind == DOJO ? 4 : 3;
    return 1;
}
const float* challenge_wall(int n) { return doors[n].wall; }
float challenge_way(int n) { return doors[n].way; }
const char* challenge_name(int n) { return doors[n].kind == DOJO ? "Dojo" : "Test Your Might"; }

/* Another master each day */
static int master(void) {
    static const unsigned char who[] = {3, 23, 7, 12, 9, 5, 21, 24, 22, 11} /* Sub-Zero, Raiden, Ashrah, Kenshi, Li Mei, Nightwolf, Jade, Darrius, Dairou, Hotaru */;
    const KonquestTime* t = &konquest_pdata->current_time;
    return who[(t->day_of_month + t->month * 5) % sizeof who];
}
static int before_him(void) {
    MkObj* hero = konquest_hero();
    if (!hero || open || closing || get_konquest_game_mode() != 0 || get_game_state() == 0x14 || g_game_info.flag_bits.controllers_disabled) return -1;
    for (unsigned i = 0; i < sizeof doors / sizeof *doors; i++) if (doors[i].region == konquest_pdata->region_index && there(&doors[i]) && hypotf(hero->pos.value.x - doors[i].x, hero->pos.value.z - doors[i].z) < doors[i].reach) return i;
    return -1;
}
/* For tests, MKD_STORY=1: all that the story remembers, each time Konquest starts. It must be the same after a dojo fight. */
static void tell_story(void) {
    extern int get_konq_profile_value(int, int);
    static const int many[] = {300, 0, 200, 200, 200, 256};
    unsigned sum = 0; int set = 0;
    printf("story: passed %d, objective %d, age %d;", konquest_save_data.passed_last_mission, p1_profile_konquest->objective_index, get_monk_age());
    for (int t = 0; t < 6; t++) for (int i = 0; i < many[t]; i++) { int v = get_konq_profile_value(t, i); sum = sum * 31 + v; set += v != 0; if (t == 5 && v) printf(" lesson %d: %d", i, v); }
    printf("; %d set, sum %08x\n", set, sum);
}
void challenge_load(void) { near_now = -1; open = closing = 0; dojo.on = 0; if (getenv("MKD_STORY")) tell_story(); }
void challenge_tick(void) {
    char text[48];
    int now = before_him();
    if (now == near_now) return;
    near_now = now;
    del_string_obj_by_id(NOTE_TEXT);
    if (now < 0) return;
#ifdef MKD_PS2
    snprintf(text, sizeof text, "{  %s", challenge_name(now));
#else
    snprintf(text, sizeof text, "+  %s", challenge_name(now));
#endif
    string_center_xy(NOTE_TEXT, 6, text, screen_width / 2, 0x48, 0xB);
}
static int door;
/* The button that opens doors. 1: it was for one of these */
int challenge_press(void) {
    int i = before_him();
    if (i < 0) return 0;
    door = i; open = 1; before = ~0u; row = 0; level = 1;
    hero_stop_moving();
    challenge_tick();
    return 1;
}
int challenge_up(void) { return open; }
static void go(void) {
    menu_sound(2);
    open = 0; closing = 1;
    if (doors[door].kind == MIGHT) { might_from_konquest(things[level].object); konquest_transition_to_might(); return; }
    int age = get_monk_age();
    if (getenv("MKD_STORY")) tell_story();
    dojo.on = 1; dojo.level = level; dojo.who = master(); dojo.hour = konquest_pdata->time_of_day;
    if (getenv("MKD_TRADER")) printf("dojo: %d, %s\n", dojo.who, levels[level].name);
    konquest_map_setup_fight(FREE_FIGHT, age < 2 ? 26 : 25, 0, dojo.who, 0, 1, 9, HALL, 0);
    konquest_transition_to_fight(1);
}
void challenge_step(unsigned int held[2]) {
    unsigned int now = held[0] | held[1], pressed = now & ~before;
    if (closing && !now) closing = 0;
    if (!open && !closing) return;
    before = now; held[0] = held[1] = 0;
    if (!open) return;
    int way = pressed & PAD_RIGHT ? 1 : pressed & PAD_LEFT ? -1 : 0;
    if (way) { level = (level + LEVELS + way) % LEVELS; menu_sound(0); }
    else if (pressed & PAD_3) go();
    else if (pressed & (PAD_1 | PAD_2 | PAD_4 | PAD_START)) { open = 0; closing = 1; menu_sound(0); }
}

/* ---- in the fight: src/game/konquest_missions.c asks ---- */
float dojo_hour(void) { return dojo.hour; }
int dojo_fight(void) { return dojo.on; }
int dojo_level(int usual) { return dojo.on && usual != 8 ? levels[dojo.level].drone : usual; }
int dojo_koins(int usual) { return dojo.on ? levels[dojo.level].koins : usual; }
/* What the lesson says there. 0: nothing, and no window */
const char* dojo_words(int id, const char* usual) {
    if (!dojo.on) return usual;
    return id == 131171 ? "So you want to test yourself? Then show me what you have learned." : id == 131174 ? "You fought bravely, but you are not ready yet. The door stays open." : 0;
}

enum { LEFT = 120, RIGHT = 520, TOP = 110, BOTTOM = 350, LINES = 218, HIGH = 34 };
unsigned int challenge_point(const Pointer* p) {
    float x = p->x * screen_width - (screen_width - 640) / 2, y = p->y * 480;
    if (p->back & 2) return PAD_2;
    if (p->wheel) return p->wheel > 0 ? PAD_RIGHT : PAD_LEFT;
    if (!(p->choose & 2)) return 0;
    if (x < LEFT || x > RIGHT || y < TOP || y > BOTTOM) return PAD_2;
    if (y > BOTTOM - 30) return x > (LEFT + RIGHT) / 2 ? PAD_3 : PAD_2;
    return y >= LINES && y < LINES + HIGH ? x > 390 ? PAD_RIGHT : PAD_LEFT : 0;
}
void challenge_draw(void) {
    static const unsigned char gold[3] = {190, 140, 30}, white[3] = {235, 235, 230}, grey[3] = {140, 150, 146};
    char text[96];
    float middle = (LEFT + RIGHT) / 2;
    if (!open) return;
    PfxFontSlot *line = window_font(FONT_LINE), *small = &font_table[6].slot;
    int fight = doors[door].kind == DOJO;
    native_menu_layer(1);
    window_frame(LEFT, TOP, RIGHT, BOTTOM);
    window_words(window_font(FONT_TITLE), fight ? "DOJO" : "TEST YOUR MIGHT", middle, TOP + WINDOW_TITLE, 1, gold);
    if (fight) snprintf(text, sizeof text, SAY("%s teaches here today."), global_player_data[master()].name);
    else snprintf(text, sizeof text, "Break it with your bare hands.");
    window_words(small, text, middle, TOP + 88, 1, white);
    window_row(LEFT + 10, RIGHT - 10, LINES, LINES + HIGH - 4, 1);
    window_words(line, fight ? "FIGHT AS" : "START WITH", LEFT + 26, LINES + 20, 0, white);
    window_words(line, fight ? levels[level].name : things[level].name, 400, LINES + 20, 1, white);
    window_arrow(318, LINES + 15, 8, 7, gold); window_arrow(484, LINES + 15, -8, 7, gold);
    if (fight) snprintf(text, sizeof text, "Win and get %d koins.", levels[level].koins);
    else snprintf(text, sizeof text, "Each thing you break is worth koins.");
    window_words(small, text, middle, LINES + 58, 1, grey);
    window_line(LEFT + 6, RIGHT - 6, BOTTOM - 28, 60);
#ifdef MKD_PS2
    const char ok = '{', back = pointer_usual_back() == PAD_1 ? '}' : pointer_usual_back() == PAD_4 ? '=' : '+';
#else
    const char ok = '+', back = pointer_usual_back() == PAD_1 ? '=' : pointer_usual_back() == PAD_4 ? '{' : '}';
#endif
    snprintf(text, sizeof text, "%c  Leave", back); window_words(small, text, LEFT + 20, BOTTOM - 8, 0, grey);
    snprintf(text, sizeof text, "%c  %s", ok, fight ? "Fight" : "Begin"); window_words(small, text, RIGHT - 22 - quest_width(text), BOTTOM - 8, 0, white);
    native_menu_layer(0);
}
