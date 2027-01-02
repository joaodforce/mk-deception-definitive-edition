/* OPTIONS in the pause menu: what can change while playing and leaves the game itself as it is, under the same topics as in Game
   Options (ListMenus in screens.cpp): first the list of them, then a page for each. It lies at the side, over the
   paused picture without the menu's dimming, so that each change shows at once. It is saved when the page closes.
   Everything here but the drawing is part of the game and goes by the buttons alone. So online it runs on both computers alike and
   can be gone back over; only the one of the player who paused shows the page and changes anything. */
#include "game/settings.h"
#include "game/game_info.h"
#include "platform/display_metrics.h"
#include "runtime/fonts.h"
#include "runtime/mk_proc.h"
#include "online.h"
#include "scene.h"
#include "look.h"
#include "window.h"
#include "lessons.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void menu_sound(int sound), sound_setting(int which, float volume), sound_through_pause(int on);
extern int pause_player, mode_of_play;

enum { STEPS, SWITCH, BLOOD, VOLUME, RULE, PAGE, TOPIC, SIDES };        /* RULE: a switch that online both players share; PAGE: opens a page of its own; TOPIC: the lines whose `in` is its id */
enum { LIST = -1, MOTOR, KOMBAT, KONQUEST, AUDIO, VIDEO };       /* also their places in rows[] */
enum { BLACKS = 13, CRT, FILTER, HDR, METER, WHOLE, WAYPOINTS, TREASURE, GATE_ROW, HERO, FIGHTERS, PEOPLE, LAMPS, SOFT, WINDOWS, AIR, SHADOWS, GRASS, WAYLIGHT, CHESTS, WET, SMOKE_ROW, LAVA, BIRDS, STEP_ROW, HOMES, TRADER, DOORS, LESSONS, LIGHT, HAPTICS, TILT, GAS, SIDE, VULKAN /* the last, so that the others keep the numbers of 1.0.1, which can play online with this */, DPAD, PORTRAIT, ROWS, ROW = 28, SEEN = 11, TOP = 108, WIDE = 330 };       /* SEEN: how many lines fit; a longer page rolls */
static const struct { const char* name; int in, kind, id; } rows[ROWS] = {
    {"MOTOR KOMBAT", LIST, TOPIC, MOTOR}, {"KOMBAT", LIST, TOPIC, KOMBAT}, {"KONQUEST", LIST, TOPIC, KONQUEST}, {"AUDIO", LIST, TOPIC, AUDIO}, {"VIDEO", LIST, TOPIC, VIDEO}, {"CONTROLS", LIST, PAGE},
    {"BLOOD LEVEL", KOMBAT, BLOOD}, {"DARK FATALITIES", KOMBAT, RULE},
    {"GAME MUSIC", AUDIO, VOLUME, 0}, {"ENVIRONMENT", AUDIO, VOLUME, 1}, {"ANNOUNCER", AUDIO, VOLUME, 2}, {"EFFECTS", AUDIO, VOLUME, 3}, {"SPEECH", AUDIO, VOLUME, 4},
    [BLACKS] = {"DEEP BLACKS", VIDEO, SWITCH}, [CRT] = {"CRT LOOK", VIDEO, STEPS}, [FILTER] = {"TEXTURE FILTER", VIDEO, SWITCH}, [HDR] = {"HDR", VIDEO, SWITCH}, [METER] = {"FRAME RATE", VIDEO, SWITCH}, [WHOLE] = {"FULL SCREEN", VIDEO, SWITCH},
    [WAYPOINTS] = {"WAYPOINTS", KONQUEST, SWITCH}, [TREASURE] = {"TREASURE ON MAP", KONQUEST, SWITCH}, [GATE_ROW] = {"VILLAGE GATE", KONQUEST, SWITCH},
    [HERO] = {"PLAYABLE SHUJINKO", KONQUEST, SWITCH}, [FIGHTERS] = {"PLAYABLE FIGHTERS", KONQUEST, SWITCH}, [PEOPLE] = {"DETAILED PEOPLE", KONQUEST, SWITCH},
    [LAMPS] = {"WARM LAMPS", KONQUEST, SWITCH}, [SOFT] = {"SOFT PICTURE", KONQUEST, SWITCH}, [WINDOWS] = {"LIT WINDOWS", KONQUEST, SWITCH}, [AIR] = {"LEAVES AND EMBERS", KONQUEST, SWITCH}, [SHADOWS] = {"SOFT SHADOWS", KONQUEST, SWITCH}, [GRASS] = {"GRASS", KONQUEST, SWITCH}, [WAYLIGHT] = {"WAYPOINT LIGHT", KONQUEST, SWITCH}, [CHESTS] = {"GLOWING CHESTS", KONQUEST, SWITCH}, [WET] = {"WET GROUND", KONQUEST, SWITCH}, [SMOKE_ROW] = {"SMOKE", KONQUEST, SWITCH}, [LAVA] = {"LAVA GLOW", KONQUEST, SWITCH}, [BIRDS] = {"BIRDS AND CRICKETS", KONQUEST, SWITCH}, [STEP_ROW] = {"FOOTPRINTS", KONQUEST, SWITCH}, [HOMES] = {"LIVED-IN HOMES", KONQUEST, SWITCH}, [TRADER] = {"KOIN TRADER", KONQUEST, SWITCH}, [DOORS] = {"DOOR CHALLENGES", KONQUEST, SWITCH}, [LESSONS] = {"FIGHTER TRAINING", KONQUEST, SWITCH}, [LIGHT] = {"CONTROLLER LIGHT", KONQUEST, SWITCH}, [HAPTICS] = {"CONTROLLER HAPTICS", KONQUEST, SWITCH},
    [TILT] = {"TILT TO STEER", MOTOR, SWITCH}, [GAS] = {"AUTO ACCELERATE", MOTOR, SWITCH}, [SIDE] = {"YOU CONTROL", LIST, SIDES}, [VULKAN] = {"VULKAN", VIDEO, SWITCH}, [DPAD] = {"TOUCH D-PAD", KOMBAT, SWITCH}, [PORTRAIT] = {"PORTRAIT MODE", VIDEO, SWITCH}};       /* in practice, whom the player moves */
static int open, topic, row, first, closing, changed, repeat;       /* first: the line of the page that is at its top */
static unsigned int before;

/* Without blood there are no fatalities: that is for the menu before the fight. */
static int offered(int r) { return r == PORTRAIT ? by_touch() && !online_on() : r == DPAD ? by_touch() && !online_on() /* the other one's device may not have the line */ && !flow_is_puzzle() && !motor_running() : r == VULKAN ? renderer_can_vulkan() && !online_on() : r == WHOLE ? renderer_can_whole() && !online_on() : /* online the game goes back over ticks, and would switch it again */ rows[r].kind == SIDES ? practice_sides() : rows[r].in == MOTOR ? motor_running() == 2 && motor_by_touch() : rows[r].in == KONQUEST ? mode_of_play == 7 && (r != LESSONS || lessons_there()) : rows[r].kind == RULE || rows[r].kind == PAGE ? !online_on() : rows[r].kind == BLOOD ? !online_on() && game_settings.blood_level > 0 : 1; }
static int there(int r) {
    if (rows[r].in != topic || rows[r].kind != TOPIC) return rows[r].in == topic && offered(r);
    for (int i = 0; i < ROWS; i++) if (rows[i].in == rows[r].id && offered(i)) return 1;
    return 0;
}
static int place(int r) { int n = 0; for (int i = 0; i < r; i++) n += there(i); return n; }       /* its number on the page */
static int hidden(void) { int n = place(ROWS) - SEEN; return n > 0 ? n : 0; }
static void follow(void) {
    int at = place(row);
    if (first > at) first = at;
    if (first < at - SEEN + 1) first = at - SEEN + 1;
    if (first > hidden()) first = hidden();
}
static void show(int which, int from) { topic = which; row = from; first = 0; while (!there(row)) row = (row + 1) % ROWS; follow(); }
static int mine(void) { return !online_on() || online_me() == pause_player; }
int pause_options_up(void) { return open && !menu_elsewhere(); }
int pause_options_drawn(void) { return open && mine(); }
void pause_options_open(void) { open = 1; show(LIST, 0); before = ~0u; changed = 0; repeat = 0; if (!online_on()) sound_through_pause(1); }

static int value(int r) {
    if (rows[r].kind == PAGE || rows[r].kind == TOPIC) return 0;
    if (rows[r].kind == SIDES) return practice_side();
    if (rows[r].kind == BLOOD) return game_settings.blood_level;
    if (rows[r].kind == VOLUME) return (get_volume(rows[r].id) + 5) / 10;
    switch (r) {
    case CRT: return get_crt_look();
    case FILTER: return get_texture_filter();
    case HDR: return (game_settings.extras & EXTRA_HDR) != 0;
    case TILT: return (game_settings.more & MORE_TILT) != 0;
    case GAS: return !(game_settings.more & MORE_GAS_BUTTON);
    case PORTRAIT: return native_portrait(-1);
    case DPAD: return (game_settings.more & MORE_DPAD) != 0;
    case WHOLE: return renderer_is_whole();
    case VULKAN: return renderer_vulkan();
    case METER: return (game_settings.more & MORE_FRAME_RATE) != 0;
    case BLACKS: return (game_settings.extras & EXTRA_DEEP_BLACKS) != 0;
    case WAYPOINTS: return !(game_settings.extras & EXTRA_NO_WAYPOINTS);
    case TREASURE: return !(game_settings.extras & EXTRA_NO_TREASURE);
    case GATE_ROW: return !(game_settings.extras & EXTRA_NO_GATE);
    case HOMES: return !(game_settings.more & MORE_BARE_HOMES);
    case DOORS: return !(game_settings.more & MORE_NO_CHALLENGES);
    case LESSONS: return !(game_settings.more & MORE_NO_TRAINING);
    case LIGHT: return !(game_settings.more & MORE_NO_REALM_LIGHT);
    case HAPTICS: return !(game_settings.more & MORE_NO_WORLD_HAPTICS);
    case TRADER: return !(game_settings.more & MORE_NO_TRADER);
    case HERO: return !(game_settings.extras & EXTRA_SMALL_HERO);
    case FIGHTERS: return !(game_settings.more & MORE_SMALL_FIGHTERS);
    case PEOPLE: return !(game_settings.extras & EXTRA_PLAIN_PEOPLE);
    case LAMPS: return !(game_settings.extras & EXTRA_DARK_LAMPS);
    case SHADOWS: return !(game_settings.more & MORE_HARD_SHADOWS);
    case GRASS: return !(game_settings.more & MORE_SHORT_GRASS);
    case WAYLIGHT: return !(game_settings.more & MORE_DARK_WAYPOINTS);
    case CHESTS: return !(game_settings.more & MORE_DARK_CHESTS);
    case WET: return !(game_settings.more & MORE_DRY_GROUND);
    case SMOKE_ROW: return !(game_settings.more & MORE_NO_SMOKE);
    case LAVA: return !(game_settings.more & MORE_DULL_LAVA);
    case BIRDS: return !(game_settings.more & MORE_NO_BIRDS);
    case STEP_ROW: return !(game_settings.more & MORE_NO_STEPS);
    case AIR: return !(game_settings.more & MORE_EMPTY_AIR);
    case WINDOWS: return !(game_settings.more & MORE_DARK_WINDOWS);
    case SOFT: return (game_settings.extras & EXTRA_SOFT_PICTURE) != 0;
    default: return !game_settings.lit_finishers;
    }
}
static int least(int r) { return rows[r].kind == BLOOD; }
static int most(int r) { int k = rows[r].kind; return k == STEPS || k == VOLUME ? 10 : k == BLOOD ? 3 : 1; }
static void set(int r, int v) {
    if (!mine() || v < least(r) || v > most(r) || v == value(r)) return;
    if (rows[r].kind == SIDES) { practice_choose_side(v); return; }
    changed = 1;
    if (rows[r].kind == VOLUME) { set_volume(rows[r].id, v * 10); sound_setting(rows[r].id, game_settings.volume[rows[r].id]); return; }
    if (rows[r].kind == BLOOD) { game_settings.blood_level = v; return; }
    switch (r) {
    case CRT: set_crt_look(v); break;
    case FILTER: set_texture_filter(v); break;
    case HDR:
        if (v && !online_on()) hdr_setup_open();        /* its pages would stop one of the two games only */
        game_settings.extras = v ? game_settings.extras | EXTRA_HDR : game_settings.extras & ~EXTRA_HDR;
        break;
    case TILT: game_settings.more = v ? game_settings.more | MORE_TILT : game_settings.more & ~MORE_TILT; break;
    case GAS: game_settings.more = v ? game_settings.more & ~MORE_GAS_BUTTON : game_settings.more | MORE_GAS_BUTTON; break;
    case PORTRAIT: native_portrait(v); break;
    case DPAD: game_settings.more = v ? game_settings.more | MORE_DPAD : game_settings.more & ~MORE_DPAD; break;
    case WHOLE: renderer_whole(v); break;
    case VULKAN: renderer_choose_vulkan(v); break;
    case METER: game_settings.more = v ? game_settings.more | MORE_FRAME_RATE : game_settings.more & ~MORE_FRAME_RATE; break;
    case BLACKS: game_settings.extras = v ? game_settings.extras | EXTRA_DEEP_BLACKS : game_settings.extras & ~EXTRA_DEEP_BLACKS; break;
    case SHADOWS: game_settings.more = v ? game_settings.more & ~MORE_HARD_SHADOWS : game_settings.more | MORE_HARD_SHADOWS; break;
    case FIGHTERS: game_settings.more = v ? game_settings.more & ~MORE_SMALL_FIGHTERS : game_settings.more | MORE_SMALL_FIGHTERS; break;
    case HOMES: game_settings.more = v ? game_settings.more & ~MORE_BARE_HOMES : game_settings.more | MORE_BARE_HOMES; break;
    case LESSONS: game_settings.more = v ? game_settings.more & ~MORE_NO_TRAINING : game_settings.more | MORE_NO_TRAINING; break;
    case DOORS: game_settings.more = v ? game_settings.more & ~MORE_NO_CHALLENGES : game_settings.more | MORE_NO_CHALLENGES; break;
    case LIGHT: game_settings.more = v ? game_settings.more & ~MORE_NO_REALM_LIGHT : game_settings.more | MORE_NO_REALM_LIGHT; break;
    case HAPTICS: game_settings.more = v ? game_settings.more & ~MORE_NO_WORLD_HAPTICS : game_settings.more | MORE_NO_WORLD_HAPTICS; break;
    case TRADER: game_settings.more = v ? game_settings.more & ~MORE_NO_TRADER : game_settings.more | MORE_NO_TRADER; break;
    case GRASS: game_settings.more = v ? game_settings.more & ~MORE_SHORT_GRASS : game_settings.more | MORE_SHORT_GRASS; break;
    case WAYLIGHT: game_settings.more = v ? game_settings.more & ~MORE_DARK_WAYPOINTS : game_settings.more | MORE_DARK_WAYPOINTS; break;
    case CHESTS: game_settings.more = v ? game_settings.more & ~MORE_DARK_CHESTS : game_settings.more | MORE_DARK_CHESTS; break;
    case WET: game_settings.more = v ? game_settings.more & ~MORE_DRY_GROUND : game_settings.more | MORE_DRY_GROUND; break;
    case SMOKE_ROW: game_settings.more = v ? game_settings.more & ~MORE_NO_SMOKE : game_settings.more | MORE_NO_SMOKE; break;
    case LAVA: game_settings.more = v ? game_settings.more & ~MORE_DULL_LAVA : game_settings.more | MORE_DULL_LAVA; break;
    case BIRDS: game_settings.more = v ? game_settings.more & ~MORE_NO_BIRDS : game_settings.more | MORE_NO_BIRDS; break;
    case STEP_ROW: game_settings.more = v ? game_settings.more & ~MORE_NO_STEPS : game_settings.more | MORE_NO_STEPS; break;
    case AIR: game_settings.more = v ? game_settings.more & ~MORE_EMPTY_AIR : game_settings.more | MORE_EMPTY_AIR; break;
    case WINDOWS: game_settings.more = v ? game_settings.more & ~MORE_DARK_WINDOWS : game_settings.more | MORE_DARK_WINDOWS; break;
    case SOFT: game_settings.extras = v ? game_settings.extras | EXTRA_SOFT_PICTURE : game_settings.extras & ~EXTRA_SOFT_PICTURE; break;
    case WAYPOINTS: case TREASURE: case GATE_ROW: case HERO: case PEOPLE: case LAMPS: {
        int off = r == WAYPOINTS ? EXTRA_NO_WAYPOINTS : r == TREASURE ? EXTRA_NO_TREASURE : r == GATE_ROW ? EXTRA_NO_GATE : r == HERO ? EXTRA_SMALL_HERO : r == LAMPS ? EXTRA_DARK_LAMPS : EXTRA_PLAIN_PEOPLE;
        game_settings.extras = v ? game_settings.extras & ~off : game_settings.extras | off;
        break;
    }
    default: game_settings.lit_finishers = !v; break;
    }
}
/* Motor Kombat by touch. For tests MKD_TILTS and MKD_GAS, 0 or 1. */
int motor_tilting(void) { return getenv("MKD_TILTS") ? atoi(getenv("MKD_TILTS")) : (game_settings.more & MORE_TILT) != 0; }
int motor_gas_itself(void) { return getenv("MKD_GAS") ? atoi(getenv("MKD_GAS")) : (game_settings.more & MORE_GAS_BUTTON) == 0; }
int fight_dpad(void) { return getenv("MKD_DPAD") ? atoi(getenv("MKD_DPAD")) : !(game_settings.more & MORE_DPAD) ? 0 : touch_both() ? 2 : 1; }      /* fights by touch; MKD_DPAD for tests */
void fight_choose_dpad(int how) {
    touch_set_both(how == 2);           /* kept with the buttons' places, so TOUCH D-PAD stays a switch: on brings back both */
    game_settings.more = how ? game_settings.more | MORE_DPAD : game_settings.more & ~MORE_DPAD;
    look_save(1);
}
static void heard(void) { menu_sound(0); }        /* only where the menu is seen */

/* Every tick: takes the buttons of both while the page is up. */
void pause_options(unsigned int held[2]) {
    int owner = 0;
    if (!open && !closing) return;
    for (int i = 0; i < 2; i++) if (g_game_info.pads[i].player && g_game_info.pads[i].player->plyr_num == pause_player) owner = i;
    if (closing && !(online_on() ? held[owner] : held[0] | held[1])) closing = 0;
    if (!open && !closing) return;
    unsigned int now = online_on() ? held[owner] : held[0] | held[1], pressed = now & ~before;
    before = now;
    if (online_on()) held[owner] = 0; else held[0] = held[1] = 0;      /* the other one fights on */
    if (!open) return;
    if (find_mkproc_pid(0x208B) == 0 && find_mkproc_pid(0x902B) == 0) { open = 0; sound_through_pause(0); return; }
    int along = now & (PAD_LEFT | PAD_RIGHT), way = (pressed & PAD_RIGHT) ? 1 : (pressed & PAD_LEFT) ? -1 : 0, go = (pressed & PAD_DOWN) ? 1 : (pressed & PAD_UP) ? -1 : 0;
    repeat = along ? repeat + 1 : 0;
    if (repeat > 24 && repeat % 6 == 0 && most(row) == 10) way = along & PAD_RIGHT ? 1 : -1;
    if (go) { do row = (row + go + ROWS) % ROWS; while (!there(row)); follow(); heard(); }
    else if (rows[row].kind == PAGE && pressed & PAD_3) { heard(); controls_open(1); }
    else if (rows[row].kind == TOPIC && pressed & PAD_3) { heard(); show(rows[row].id, 0); }
    else if (rows[row].in == LIST && rows[row].kind != SIDES && way) {}
    else if (way || (pressed & PAD_3 && most(row) < 10)) {
        if (most(row) == 1) set(row, !value(row));
        else if (way) set(row, value(row) + way);
        else set(row, value(row) == most(row) ? least(row) : value(row) + 1);
        heard();
    } else if (topic != LIST && pressed & (PAD_1 | PAD_2 | PAD_4)) { heard(); show(LIST, topic); }      /* the topics' own lines come first, in their order */
    else if (pressed & (PAD_1 | PAD_2 | PAD_4 | PAD_START)) {
        open = 0; closing = 1; heard(); sound_through_pause(0);
        if (changed && !online_on()) look_save(1);      /* online it is saved after the match: flow.c */
    }
}

static float left(void) { return -(screen_width - 640) / 2 + 36; }
float pause_options_right(void) { return left() + WIDE; }
static float top_of(int r) { return TOP + (place(r) - first) * ROW; }
static int seen(int r) { int at = place(r) - first; return there(r) && at >= 0 && at < SEEN; }
static void roll(int by) {
    int to = first + by;
    to = to < 0 ? 0 : to > hidden() ? hidden() : to;
    if (to == first) return;
    first = to;
    while (place(row) < first) do row++; while (!there(row));
    while (place(row) > first + SEEN - 1) do row--; while (!there(row));
    heard();
}

/* The mouse: never online, where only buttons count. */
unsigned int pause_options_point(const Pointer* p) {
    static int on = -1;
    float x = p->x * screen_width - (screen_width - 640) / 2 - left(), y = p->y * 480;
    int r = -1;
    for (int i = 0; i < ROWS; i++) if (seen(i) && x >= 0 && x < WIDE - 24 * (hidden() > 0) && y >= top_of(i) && y < top_of(i) + ROW) r = i;
    if (p->back & 2) return PAD_2;
    if (p->wheel) { roll(-p->wheel); return 0; }
    if (p->choose & 2 && hidden() && x >= WIDE - 24 && x < WIDE + 10) { roll(y < TOP + SEEN * ROW / 2 ? -5 : 5); return 0; }
    if (!(p->choose & 1)) on = -1;
    if (p->moved && r >= 0 && on < 0 && r != row) { row = r; heard(); }
    if (p->choose & 2 && r >= 0) { row = r; if (most(r) < 10) return PAD_3; on = r; }
    if (on >= 0) {
        int v = (int)((x - 192) / 12 + 1);
        v = v < 0 ? 0 : v > 10 ? 10 : v;
        if (v != value(on)) { set(on, v); heard(); }
    }
    return 0;
}

void pause_options_draw(void) {
    static const unsigned char gold[3] = {190, 140, 30}, white[3] = {255, 255, 255}, grey[3] = {110, 125, 120}, dim[3] = {70, 74, 70};
    static const char* const bloods[] = {"NONE", "LOW", "MEDIUM", "MAX"};
    if (!pause_options_drawn() || controls_shown()) return;
    int count = place(ROWS);
    float l = left(), end = TOP + (count > SEEN ? SEEN : count) * ROW, right = l + WIDE - (hidden() ? 20 : 4);
    native_menu_layer(1);
    window_frame(l, TOP - WINDOW_TOP - 4, l + WIDE, end + 18);
    window_words(window_font(FONT_TITLE), topic == LIST ? "OPTIONS" : rows[topic].name, l + WIDE / 2, TOP - WINDOW_TOP - 4 + WINDOW_TITLE, 1, gold);
    for (int r = 0; r < ROWS; r++) if (seen(r)) {
        float y = top_of(r);
        const unsigned char* c = r == row ? white : grey;
        PfxFontSlot* font = window_font(FONT_LINE);
        window_row(l + 4, right, y, y + ROW - 4, r == row);       /* as far from the next as in the menu itself */
        window_words(font, r == VULKAN ? renderer_vulkan_line() : rows[r].name, l + 12, y + 18, 0, c);
        if (most(r) == 10) for (int i = 0; i < 10; i++) {
            int full = i < value(r);
            static const unsigned char lit[3] = {235, 150, 30}, set[3] = {130, 82, 18}, off[3] = {45, 40, 36};
            window_box(l + 192 + i * 12, y + 7, l + 202 + i * 12, y + ROW - 10, !full ? off : r == row ? lit : set);
        }
        else if (rows[r].kind == SIDES) window_words(font, value(r) ? "THE OPPONENT" : "YOUR FIGHTER", right - 12 - window_width(font, value(r) ? "THE OPPONENT" : "YOUR FIGHTER"), y + 18, 0, c);
        else if (rows[r].in != LIST) window_words(font, rows[r].kind == BLOOD ? bloods[value(r)] : value(r) ? "ON" : "OFF", l + 251, y + 18, 1, c);
    }
    if (hidden()) {
        float tall = SEEN * ROW - 4, part = tall * SEEN / count, at = TOP + (tall - part) * first / hidden();
        window_box(l + WIDE - 13, TOP, l + WIDE - 9, TOP + tall, dim); window_box(l + WIDE - 13, at, l + WIDE - 9, at + part, gold);
    }
    native_menu_layer(0);
}
