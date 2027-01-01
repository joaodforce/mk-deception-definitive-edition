/* Where one picks the track and the driver for Motor Kombat: Armageddon's own screen (data/motor_screens.ssf, written by
   tools/armageddon.py), shown by the game's screens as the menus are. What it asks for, what it does and when it is done is told here,
   as the original's code tells it (0x52AB30 to 0x52C3C0 in its program). */
#include "mwScreenEngine/GameVariables.h"
#include "mwScreenEngine/Screen.h"
#include "mwScreenEngine/ScreenAction.h"
#include "mwScreenEngine/ScreenAnimScene.h"
#include "mwScreenEngine/ScreenControl.h"
#include "mwScreenEngine/ScreenMgr.h"
#include "mwScreenEngine/ScreenObject.h"
#include "mwScreenEngine/ScreenParams.h"
#include "mwScreenEngine/ScreenUtil.h"
#include "mwScreenEngine/TextureCollection.h"
extern "C" {
#include "runtime/mk_fileinfo.h"
#include "runtime/mk_proc.h"
#include "runtime/mk_pdata.h"
#include "runtime/asset.h"
#include "runtime/section.h"
#include "runtime/image.h"

#include "platform/main_jump.h"
#include "game/game_info.h"
#include "game/plyr.h"
#include "game/controller.h"
#include "game/settings.h"
#include "files.h"
#include "motormenu.h"
#include "motornet.h"
#include "input.h"
#include "runtime/fonts.h"
#include "scene.h"
#include "snapshot.h"
#include "runtime/outlive.h"
#include "runtime/mtRand2.h"
extern int motor_running(void), motor_asks_track(void), screen_width, screen_height, exec_tick_ctr;
void motor_dress(int slot); float motor_band_scale(void);        /* screens.cpp */
extern const MkFileEntry screen_engine_file_table[], loading_images_file_table[];
PfxFontSlot* motor_font(int which);       /* screens.cpp: 0 small, 1 the names', 2 the players' */
void sprite_add(int which, const RwTexture* texture, int from, int to, const SpriteVertex corners[4]);
GcPadSlot* fight_pad(int which);          /* fight.c */
extern int target_game_mode;
void load_screen(const char* name, int slot, MkHdr* share, int unload), snd_stop_all(void);
void turn_camera_on(void), turn_controllers_on(void), turn_controllers_off(void), push_game_state(int), fade_to_black(int, int), fade_from_black(int, int);
void motorsound_menu(const void* rows, int bytes), motorsound_say(int id);
float p_main_menu(void), p_motor_mode(void), p_online_page(void);
unsigned short randu0(unsigned short max);
char* getenv(const char*);
unsigned long long SDL_GetTicksNS(void); void game_heap(void** from, size_t* size);
}
#include <stdio.h>
#include <string.h>
extern ScreenMgr screen_manager;

enum { DRIVERS = 10, TRACKS_HERE = 5, PLAYERS = 2, SEATS = 4, PICTURES = 8, SLOT = 0x90046, KARTS = 0x90047, WINDOW = 0x90048, METER = 0x90049, BAR = 960 };      /* the last: how long the movement of the bar is that fills up */
enum { GONE = 0, PICKS = 1, READY = 2 };                       /* a player's state here */
enum { IDLE = 0x18, ALL_READY = 2, BACK = 4 };                  /* what the screens' own words for a mode say */
enum { S_READY = 0x12534, S_UNREADY = 0x12536, S_STARTS = 0x12539, S_OPENS = 0x1253B, S_TURNS = 0x12535 };

/* ---- the file, as the game's own table of files has it ---- */
enum { SCREENS = 6 };          /* the select screen, and what is shown while each track is read */
static MkFileInfo file = {"motor_screens.ssf", 0, 0}, screens[SCREENS] = {{"scr_kart.sec", 0, MK_FILE_TYPE_SECTION}, {"scr_kartice.sec", 0, MK_FILE_TYPE_SECTION}, {"scr_kartlava.sec", 0, MK_FILE_TYPE_SECTION},
    {"scr_kartjungle.sec", 0, MK_FILE_TYPE_SECTION}, {"scr_kartdsrt.sec", 0, MK_FILE_TYPE_SECTION}, {"scr_karttown.sec", 0, MK_FILE_TYPE_SECTION}};
static const char* const waits[SCREENS - 1] = {"common/kartice/kart_icetrack", "common/kartlava/kart_lavatrk", "common/kartjungle/kart_jungletrk", "common/kartdsrt/kart_deserttrk", "common/karttown/kart_towntrk"};
static MkFileEntry table[SCREENS + 2];
extern "C" MkFileInfo* motor_screen_set(const char* name) {
    unsigned int head[7 + 4 * SCREENS]; int which = 0;
    while (which < SCREENS && strcmp(name, screens[which].name)) which++;
    const DiscFile* f = which == SCREENS ? 0 : disc_file(file.name);
    if (f == 0 || !disc_read(f, head, 0, sizeof head) || head[4] != SCREENS) return 0;
    table[0].info = &file;
    for (int i = 0; i < SCREENS; i++) { table[i + 1].info = &screens[i]; table[i + 1].offset = head[8 + 4 * i]; table[i + 1].size = head[9 + 4 * i]; }
    load_ssf(table);
    return &screens[which];
}

/* ---- the drivers and the tracks, in the original's order ---- */
static const char* const names[DRIVERS] = {"BARAKA", "BO' RAI CHO", "CAGE", "CYRAX", "JAX", "KITANA", "MILEENA", "RAIDEN", "SCORPION", "SUB-ZERO"};
static const int called[DRIVERS] = {0x80023, 0x80025, 0x80036, 0x80027, 0x80035, 0x8003D, 0x80044, 0x80050, 0x80055, 0x80061};
/* The driver, his car, and the wheels in front and behind as they turn. */
static const char* const pictures[DRIVERS][PICTURES] = {
    {"DRIVER_BARAKA", "CAR_BARAKA", "WHEEL_BARAKA_1", "WHEEL_BARAKA_2", "WHEEL_BARAKA_3", "WHEEL_BARAKA_1", "WHEEL_BARAKA_2", "WHEEL_BARAKA_3"},
    {"DRIVER_BO", "CAR_BORAICHO", "WHEEL_BO_1", "WHEEL_BO_2", "WHEEL_BO_3", "WHEEL_BO_1", "WHEEL_BO_2", "WHEEL_BO_3"},
    {"DRIVER_CAGE", "CAR_CAGE", "WHEEL_CAGE_1", "WHEEL_CAGE_2", "WHEEL_CAGE_3", "WHEEL_CAGE_1", "WHEEL_CAGE_2", "WHEEL_CAGE_3"},
    {"DRIVER_CYRAX", "CAR_CYRAX", "WHEEL_CYRAX_1", "WHEEL_CYRAX_2", "WHEEL_CYRAX_3", "WHEEL_CYRAX_1", "WHEEL_CYRAX_2", "WHEEL_CYRAX_3"},
    {"DRIVER_JAX", "CAR_JAX", "WHEEL_JAX_1", "WHEEL_JAX_2", "WHEEL_JAX_3", "WHEEL_JAX_1", "WHEEL_JAX_2", "WHEEL_JAX_3"},
    {"DRIVER_KITANA", "CAR_KITANA", "WHEEL_KITANA_F1", "WHEEL_KITANA_F2", "WHEEL_KITANA_F3", "WHEEL_KITANA_B1", "WHEEL_KITANA_B2", "WHEEL_KITANA_B3"},
    {"DRIVER_MILEENA", "CAR_MILEENA", "WHEEL_MILEENA_1", "WHEEL_MILEENA_2", "WHEEL_MILEENA_3", "WHEEL_MILEENA_1", "WHEEL_MILEENA_2", "WHEEL_MILEENA_3"},
    {"DRIVER_RAIDEN", "CAR_RAIDEN"},
    {"DRIVER_SCORPION", "CAR_SCORPION", "WHEEL_SCORP_1", "WHEEL_SCORP_2", "WHEEL_SCORP_3", "WHEEL_SCORP_1", "WHEEL_SCORP_2", "WHEEL_SCORP_3"},
    {"DRIVER_SUBZERO", "CAR_SUBZERO", 0, 0, 0, "WHEEL_SUBZERO_1", "WHEEL_SUBZERO_2", "WHEEL_SUBZERO_3"}};
static const char* const track_names[TRACKS_HERE] = {"LIN KUEI RACEWAY", "OUTWORLD REFINERY", "BOTAN JUNGLE", "THE LOST PYRAMID", "BO' RAI CHO'S BREWERY"};
static const char* const track_pictures[TRACKS_HERE] = {"ICON_ICETRACK", "ICON_LAVATRACK", "ICON_JUNGLETRACK", "ICON_DESERTTRACK", "ICON_TRACK5TRACK"};

static struct {
    int track, driver[SEATS], next;                            /* next: the one a player who joins gets */
    unsigned int taken;
    const unsigned int* sound;                                  /* the screen's own numbers for its sounds */
    int by[2];                                                  /* who drive by meanwhile */
    int read;                                                   /* how much of the track, of a hundred */
    int lit, turned;                                            /* whether our own part of the screen is up, and since which tick */
    int more[SEATS];                                            /* the state of the third and the fourth, for whom the screen itself has no place */
    int own;                                                    /* the seat of the player here, when the others are elsewhere */
    int last, still, shown; float seen;                  /* the page with the tracks: which was marked, for how long now, and how much of the track itself is seen */
    int says[SEATS], told, wait, called;                      /* drivers still to be called, how many were, for how long none other is, and whose name comes after his engine */
} m;

static int state(int player) { return player < PLAYERS ? g_game_info.players[player].player_state : m.more[player]; }
static void set_state(int player, int to) { if (player < PLAYERS) g_game_info.players[player].player_state = to; else m.more[player] = to; }
static int around(int n, int of) { return n < 0 ? n + of : n >= of ? n - of : n; }
static int somebody(void) {       /* nobody else's yet */
    for (int i = 0; i < DRIVERS; i++) { int d = m.next = around(m.next, DRIVERS); m.next++; if (!(m.taken >> d & 1)) return d; }
    return 0;
}
static void set_ready(int player, int ready) {
    set_state(player, ready ? READY : PICKS);
    if (!ready) { motorsound_say(S_UNREADY); m.told--; m.says[player] = -1; return; }
    m.taken |= 1u << m.driver[player]; m.says[player] = m.driver[player];
}
/* The engine starts, the announcer calls the name, and the next one waits for that. */
static void call_drivers(void) {
    if (m.wait > 0) { if (m.wait == 100 && m.called >= 0) motorsound_say(called[m.called]); if (--m.wait == 0) m.told++; return; }
    for (int i = 0; i < SEATS; i++) if (m.says[i] >= 0) { motorsound_say(S_STARTS); m.called = m.says[i]; m.says[i] = -1; m.wait = 120; return; }
}

/* ---- the third and the fourth player: two small places in the empty strip below the others', there when somebody could take them ---- */
extern "C" int motor_second(void) { int at = motor_running(); return at && motornet_on() ? SECOND_NONE : at == 0 ? -1 : at == 1 ? (state(1) == GONE ? SECOND_MAY : SECOND_HERE) : motor_pick(1) >= 0 ? SECOND_HERE : SECOND_NONE; }
extern "C" int motor_seats(void) { int bits = 0, at = motornet_on() ? 0 : motor_running(); for (int i = PLAYERS; at && i < SEATS; i++) if (at == 1 ? m.more[i] != GONE : motor_pick(i) >= 0) bits |= 1 << i; return bits; }
extern "C" int motor_seat_open(void) {
    if (motornet_on() || motor_running() != 1 || motor_asks_track() || state(0) == GONE || state(1) == GONE) return -1;
    int free = -1, here = 0; for (int i = SEATS - 1; i >= 0; i--) if (state(i) == GONE) free = i; else here++;
    return input_seats() > here ? free : -1;
}
static void step_more(void) {
    if (motornet_on() || motor_asks_track()) return;
    int open = motor_seat_open();
    for (int i = PLAYERS; i < SEATS; i++) {
        unsigned int now = fight_pad(i)->edge; int* s = &m.more[i];
        if (*s == GONE) { if (i == open && now & PAD_START) { *s = PICKS; m.driver[i] = m.driver[i] < 0 ? somebody() : m.driver[i]; motorsound_say(S_READY); } continue; }
        if (*s == READY) { if (now & PAD_2) set_ready(i, 0); continue; }
        int way = !!(now & PAD_RIGHT) - !!(now & PAD_LEFT);
        if (way) { m.driver[i] = around(m.driver[i] + way, DRIVERS); motorsound_say(S_TURNS); }
        else if (now & PAD_3) set_ready(i, 1);
        else if (now & PAD_2) { *s = GONE; motorsound_say(S_UNREADY); }
    }
}
/* With three or four, everybody gets a quarter: the screen's own two halves are covered then, though they still do what the first two press. */
enum { TOP = 97, MIDDLE = 258, BOTTOM = 417, FADE = 8 };
static int light(void) { int t = exec_tick_ctr - m.turned; if (t > FADE) t = FADE; return m.lit ? t : FADE - t; }
static int brightness(int shade) { return shade * light() / FADE; }
static void quad(const char* name, float l, float t, float r, float b, int mirrored, float across, int shade) {
    RwTexture* p = name ? load_named_tga_from_slot(SLOT, name) : 0; if (name && p == 0) return;
    float x[4] = {l, l, r, r}, y[4] = {b, t, t, b}, u[4] = {0, 0, across, across}; SpriteVertex v[4]; memset(v, 0, sizeof v);
    for (int i = 0; i < 4; i++) {
        v[i].pos[0] = (x[i] + (screen_width - 640) / 2) / screen_width; v[i].pos[1] = y[i] / screen_height;
        v[i].uv[0] = mirrored ? across - u[i] : u[i]; v[i].uv[1] = i == 0 || i == 3;
        v[i].color[0] = v[i].color[1] = v[i].color[2] = brightness(shade); v[i].color[3] = 255;
    }
    sprite_add(1, p, 5, 6, v);
}
static void words(int font, const char* text, float x, float y, int shade) {      /* x: its middle */
    PfxFontSlot* slot = motor_font(font); if (slot == 0 || slot->face == 0) return;
    static PfxFontString s; pfxfont_string_init(&s); pfxfont_string_set(&s, slot, (char*)text, 0, 0);
    for (PfxFontInstance* i = &s.instance0; i; i = i->next) i->rgba[0] = i->rgba[1] = i->rgba[2] = brightness(shade);
    pfxfont_begin_render(); pfxfont_string_render(&s, (int)(x - s.width / 2), (int)(screen_height - y)); pfxfont_end_render(); pfxfont_string_cleanup(&s);
}
static void one_kart(int driver, float x, float y, float size, int mirrored) {       /* x: its middle; the pieces lie as they do on the screen, 256 wide */
    const char* const* p = pictures[driver]; int turn = exec_tick_ctr / 3 % 3;
    struct { const char* name; float x, y, w, h; int mirrored; } piece[] = {{p[1], 0, 27, 256, 128, 0}, {p[5 + turn], 22, 108, 64, 64, 0}, {p[2 + turn], 169, 107, 64, 64, 1}, {p[0], 42, 0, 128, 128, 0}};
    for (auto& i : piece) if (i.name) {
        float l = (i.x - 128) * size, r = l + i.w * size; if (mirrored) { float was = l; l = -r; r = -was; }
        quad(i.name, x + l, y + i.y * size, x + r, y + (i.y + i.h) * size, i.mirrored ^ mirrored, 1, 255);
    }
}
static void label(int i, float x, float y, int shade) { char text[32]; if (i < PLAYERS) return; snprintf(text, sizeof text, "PLAYER %d", i + 1); words(2, text, x, y + 16, shade); }      /* the first two have theirs above */
static void quarter(int i, int open) {
    if (i == 1 && state(1) == GONE) { int here = 0; for (int j = 0; j < SEATS; j++) here += state(j) != GONE; if (input_seats() > here) open = 1; }      /* before the others: the screen itself waits for him */
    float x = i & 1 ? 480 : 160, y = i < 2 ? TOP : MIDDLE + 1;
    if (state(i) == GONE) { label(i, x, y, i == open ? 255 : 90); if (i == open) words(0, "Press START button", x, y + 85, 255); return; }
    for (int side = 0; side < 2; side++) quad("M_STREETMASK", x - 77 + 77 * side, y, x + 77 * side, y + 124, side, 1, 255);
    one_kart(m.driver[i], x, y + 20, 0.6f, i & 1);
    label(i, x, y, 255);
    words(1, names[m.driver[i]], x, y + 146, 255);
    if (state(i) == PICKS) for (int side = 0; side < 2; side++) quad("ARROW_TOGGLE", x + (side ? 88 : -106), y + 122, x + (side ? 106 : -88), y + 153, !side, 0.91f, 255);
}
extern "C" int motor_own_side(void) { return motornet_on() ? m.own : -1; }
/* Online the other half has everybody else: with what they drive, and whether they are ready. */
static void others(void) {
    float side = (screen_width - 640) / 2, l = m.own ? -side : 322, r = m.own ? 320 : 640 + side; int n = 0, wait = 0;
    native_menu_layer(1);
    quad(0, l, TOP, r, BOTTOM, 0, 1, 6); quad(0, 321, TOP, 322, BOTTOM, 0, 1, 255);
    for (int i = 0; i < MOTOR_KARTS; i++) {
        const MotorSeat* s = motornet_seat(i); if (!s->there || i == motornet_me()) continue;
        float x = m.own ? 8 : 330, y = TOP + 8 + 44 * n++; wait += !s->ready;
        one_kart(s->driver, x + 38, y - 5, 0.3f, 1);
        words(2, s->name, x + 150, y + 26, 255); words(0, s->ready ? "READY" : "CHOOSING", x + 268, y + 24, s->ready ? 255 : 110);
    }
    if (state(m.own) == READY && wait) words(0, "Waiting for the others", m.own ? 480 : 160, 398, 170);
    native_menu_layer(0);
}
/* Online there is one player here, and only the host is asked for the track: for the others that window closes by itself. */
static int passes_window(void) { return motornet_on() && !motornet_hosts() && motor_asks_track(); }

/* ---- the page with the tracks: the marked one itself, with the camera's flight over it, and below it all five to choose from ----
   Armageddon's window is still there behind it and does what it does, but is not drawn.
   A track is an arena, and nothing in the game takes one down again without leaving the screen. So all is remembered before the first one is
   read, and put back before the next (snapshot.c), but for what was chosen meanwhile. If somebody has joined since, the screen begins afresh. */
enum { SETTLES = 14, SHOWS = 16 };       /* so long one track has to be marked before it is read, and so long it takes to appear */
static OUTLIVES struct { int wants, reads, taken, there, players; unsigned long long took; } live;     /* there: which track is read, plus one; players: who was here as all was remembered */
static int who_is_here(void) { int all = 0; for (int i = 0; i < SEATS; i++) all = all * 4 + state(i); return all; }
static int opened, read_all;       /* read_all: everything of this screen is up, so that it can be remembered */
extern "C" int motor_tracks_up(void) { return motor_running() == 1 && read_all && !passes_window() && motor_asks_track(); }
extern "C" int motor_tracks_hides(void) { return motor_running() == 1 && !(motor_tracks_up() && live.there); }
extern "C" void motor_tracks_forget(void) { snapshot_drop(SNAPSHOT_TRACK); memset(&live, 0, sizeof live); }
extern "C" void renderer_unlink(void); extern "C" void renderer_put_back(void); extern "C" void sound_remember(int); extern "C" void sound_recall(int);
extern "C" void motor_tracks_between(void) {
    if (!live.wants) return;
    live.wants = 0; live.took = SDL_GetTicksNS();
    if (!live.taken) { renderer_unlink(); snapshot_take(SNAPSHOT_TRACK); sound_remember(2); live.taken = 1; live.players = who_is_here(); live.reads = 1; live.took = SDL_GetTicksNS() - live.took; return; }
    static OUTLIVES char kept[sizeof m]; memcpy(kept, &m, sizeof m);
    int seconds = g_game_info.elapsed_seconds, all_seconds = g_game_info.play_seconds, ticks = exec_tick_ctr; unsigned int seed = genlrand(), down[2] = {g_game_info.pads[0].buttons, g_game_info.pads[1].buttons};
    if (!snapshot_restore(SNAPSHOT_TRACK)) return;
    memcpy(&m, kept, sizeof m); exec_tick_ctr = ticks;
    g_game_info.elapsed_seconds = seconds; g_game_info.play_seconds = all_seconds; sgenrand(seed); reload_rnd_tbl();
    for (int i = 0; i < 2; i++) g_game_info.pads[i].buttons = down[i];       /* what is held was not pressed just now */
    renderer_put_back(); sound_recall(2);
    live.reads = 1; live.there = 0; live.took = SDL_GetTicksNS() - live.took;
}
/* -> whether the screen has to begin afresh */
static int look_at_track(void) {
    if (!motor_tracks_up()) return 0;
    for (int i = 0; i < 2; i++) if (g_game_info.pads[i].player) { unsigned int now = g_game_info.pads[i].edge; m.track = around(m.track + !!(now & PAD_RIGHT) - !!(now & PAD_LEFT), TRACKS_HERE); }
    if (++opened < SETTLES) return 0;
    if (live.reads) {
        unsigned long long began = SDL_GetTicksNS(); live.reads = 0; motor_track(m.track); live.there = motor_preview_load() ? m.track + 1 : 0;
        if (getenv("MKD_KSEL")) { void* at; size_t size; game_heap(&at, &size); printf("track %d read in %.1f ms, remembered and put back in %.1f ms, the game has %zu MB\n", m.track, (SDL_GetTicksNS() - began) / 1e6, live.took / 1e6, size >> 20); }
        m.shown = 0; m.still = -100000 * !live.there;
    }
    if (live.there == m.track + 1) { m.still = 0; m.seen = motor_preview_step(); if (m.shown < SHOWS) m.shown++; return 0; }
    if (m.shown) m.shown--;
    if (live.there && m.shown) motor_preview_step();
    if (m.last != m.track) { m.last = m.track; m.still = 0; }
    if (++m.still == SETTLES) { if (live.taken && who_is_here() != live.players) return 1; live.wants = 1; }
    return 0;
}

/* Where things are, in the menus' own 640 by 480. On a wider screen the page goes on to the sides, as far as 16 to 9. */
struct Place { float l, t, r, b; };
static Place box(float l, float t, float r, float b) { Place p = {l, t, r, b}; return p; }
static float beyond(void) { float side = (screen_width - 640) / 2; return side < 106 ? side : 106; }
static Place card(int i) { enum { GAP = 8, EDGE = 22, LOW = 424 }; float whole = 640 + 2 * beyond() - 2 * EDGE, w = (whole - (TRACKS_HERE - 1) * GAP) / TRACKS_HERE, l = EDGE - beyond() + i * (w + GAP); return box(l, LOW - w / 2, l + w, LOW); }
static Place plate(int right) { Place c = card(right ? TRACKS_HERE - 1 : 0); return box(c.l, 431, c.r, 469); }
static int in(Place p, float x, float y, float more) { return x >= p.l - more && x <= p.r + more && y >= p.t - more && y <= p.b + more; }
extern "C" unsigned int motor_tracks_click(float x, float y) {
    if (in(plate(0), x, y, 3)) return PAD_2;
    if (in(plate(1), x, y, 3)) return PAD_3;
    for (int i = 0; i < TRACKS_HERE; i++) if (in(card(i), x, y, 4)) { if (i == m.track) return PAD_3; m.track = i; motorsound_say(S_TURNS); return 0; }
    return 0;
}
static void shade(float l, float t, float r, float b, int above, int below) {      /* how dark, of 255 */
    SpriteVertex v[4]; memset(v, 0, sizeof v); float x[4] = {l, l, r, r}, y[4] = {b, t, t, b};
    for (int i = 0; i < 4; i++) { v[i].pos[0] = (x[i] + (screen_width - 640) / 2) / screen_width; v[i].pos[1] = y[i] / screen_height; v[i].color[3] = i == 0 || i == 3 ? below : above; }
    sprite_add(1, 0, 5, 6, v);
}
static void piece(int slot, const char* name, Place at, float u0, float v0, float u1, float v1, int bright, int alpha) {
    RwTexture* p = name ? load_named_tga_from_slot(slot, name) : 0; if (name && p == 0) return;
    float x[4] = {at.l, at.l, at.r, at.r}, y[4] = {at.b, at.t, at.t, at.b}, u[4] = {u0, u0, u1, u1}, w[4] = {v1, v0, v0, v1}; SpriteVertex v[4]; memset(v, 0, sizeof v);
    for (int i = 0; i < 4; i++) {
        v[i].pos[0] = (x[i] + (screen_width - 640) / 2) / screen_width; v[i].pos[1] = y[i] / screen_height; v[i].uv[0] = u[i]; v[i].uv[1] = w[i];
        v[i].color[0] = v[i].color[1] = v[i].color[2] = bright; v[i].color[3] = alpha;
    }
    sprite_add(1, p, 5, 6, v);
}
static void rim(Place p, float thick, int red, int green, int blue) {
    Place side[4] = {{p.l - thick, p.t - thick, p.r + thick, p.t}, {p.l - thick, p.b, p.r + thick, p.b + thick}, {p.l - thick, p.t, p.l, p.b}, {p.r, p.t, p.r + thick, p.b}};
    for (auto& s : side) {
        SpriteVertex v[4]; memset(v, 0, sizeof v); float x[4] = {s.l, s.l, s.r, s.r}, y[4] = {s.b, s.t, s.t, s.b};
        for (int i = 0; i < 4; i++) { v[i].pos[0] = (x[i] + (screen_width - 640) / 2) / screen_width; v[i].pos[1] = y[i] / screen_height; v[i].color[0] = red; v[i].color[1] = green; v[i].color[2] = blue; v[i].color[3] = 255; }
        sprite_add(1, 0, 5, 6, v);
    }
}
static void name_plate(Place p, int bright) {     /* the arenas' name plate, whose picture is its right half */
    float middle = (p.l + p.r) / 2;
    piece(WINDOW, "ARENANAME_BKGD", box(middle, p.t, p.r, p.b), 0, 0, 1, 1, bright, 255); piece(WINDOW, "ARENANAME_BKGD", box(p.l, p.t, middle, p.b), 1, 0, 0, 1, bright, 255);
}
static void tracks_draw(void) {
    enum { ACROSS = 381, DOWN = 188, SIGN = 180 };          /* so much of a track's picture is filled; and half the title's width */
    float side = (screen_width - 640) / 2; Place all = {-side, 0, 640 + side, 480}; char text[40];
    int cover = 255 - (int)(255 * m.seen * m.shown / SHOWS);
    native_menu_layer(1);
    if (cover) {            /* until the track itself is there, its picture, over the whole screen */
        float high = ACROSS / (all.r - all.l) * 480, from = high < DOWN ? (DOWN - high) / 2 : 0, wide = high < DOWN ? ACROSS : DOWN / 480.0f * (all.r - all.l), left = (ACROSS - wide) / 2;
        if (high > DOWN) high = DOWN;
        piece(SLOT, track_pictures[m.track], all, left / 512, from / 256, (left + wide) / 512, (from + high) / 256, m.shown ? 0 : 120, cover);
    }
    shade(all.l, 0, all.r, 90, 170, 0); shade(all.l, 250, all.r, 360, 0, 190); shade(all.l, 360, all.r, 480, 190, 235);
    /* the title stands in the arenas' window, whose middle is left out */
    static const float cut[2][2] = {{0, 0.2f}, {0.9f, 1}}; float at = 12;
    for (int i = 0; i < 2; i++) {
        float high = (cut[i][1] - cut[i][0]) * SIGN;
        piece(WINDOW, "ARENAPIECE2", box(320, at, 320 + SIGN, at + high), 0, cut[i][0], 1, cut[i][1], 255, 255); piece(WINDOW, "ARENAPIECE2", box(320 - SIGN, at, 320, at + high), 1, cut[i][0], 0, cut[i][1], 255, 255);
        at += high;
    }
    words(1, "Select A Track", 320, 49, 255);
    Place name = box(180, 262, 460, 322);
    name_plate(name, 255); words(1, track_names[m.track], 320, (name.t + name.b) / 2 + 8, 255);
    for (int i = 0; i < TRACKS_HERE; i++) {
        Place c = card(i); int on = i == m.track;
        rim(c, on ? 3 : 1, on ? 226 : 90, on ? 178 : 84, on ? 84 : 70);
        piece(SLOT, track_pictures[i], c, 0, 0, ACROSS / 512.0f, DOWN / 256.0f, on ? 255 : 120, 255);
    }
    for (int i = 0; i < 2; i++) {
        Place p = plate(i); name_plate(p, 255); int sign = __builtin_ctz(i ? PAD_3 : PAD_2);
        snprintf(text, sizeof text, i ? "SELECT %c" : "%c BACK", "]>[<+={}"[sign]); words(0, text, (p.l + p.r) / 2, (p.t + p.b) / 2 + 6, 255);
    }
    native_menu_layer(0);
}

extern "C" void motor_seats_draw(void) {
    if (motor_tracks_up()) { tracks_draw(); return; }
    if (motor_running() != 1 || light() == 0 || motor_asks_track()) return;
    if (motornet_on()) { others(); return; }
    int open = motor_seat_open(); char text[40];
    native_menu_layer(1);
    if (m.more[2] == GONE && m.more[3] == GONE) {
        if (open >= PLAYERS) { snprintf(text, sizeof text, "PLAYER %d: Press START button", open + 1); words(0, text, 321, 392, 170); }
    } else {
        float side = (screen_width - 640) / 2;
        quad(0, -side, TOP, 640 + side, BOTTOM, 0, 1, 6);
        quad(0, 321, TOP, 322, BOTTOM, 0, 1, 255); quad(0, -side, MIDDLE, 640 + side, MIDDLE + 1, 0, 1, 255);
        for (int i = 0; i < SEATS; i++) quarter(i, open);
    }
    native_menu_layer(0);
}

/* ---- what the screen asks and does ---- */
class MotorVariables : public GameVariables {
public:
    enum { DRIVES_BY = 0x10DEC, READ = 0x10DEE, NAME = 0x10E50, DRIVER = 0x10E54, TRACK = 0x10E58, TRACK_NAME = 0xBB84 };
    const bool acts;                /* there is one for each range of numbers, and an action is for one of them */
    MotorVariables(int first, int last, bool does) : acts(does) { SetOptionRange(first, last); SetCollectionRange(first, last); }
    void Init() {}
    void Dispose() {}
    int HandleAction(ScreenMgr* mgr, const ScreenAction* action) {
        ScreenParams* with = action->m_params;
        if (!acts || with == 0) return 0;
        int who = action->m_flags - 1;
        switch (action->m_arg) {
        case 1: if (ScreenAnimScene* bar = action->m_object->m_screen->GetAnimScene(with->GetInt(0))) bar->SnapToTime(GetInt(with->GetInt(1)) * BAR / 100); break;     /* a movement stands where a number says */
        case 0x40E: step(with); break;
        case 0x417: { unsigned int n = with->GetInt(0); if (m.sound && n < 80) motorsound_say(m.sound[n]); break; }
        case 0xBBFB: if (who >= 0 && who < PLAYERS && state(who) == READY) action->m_object->ProcessSubActions(action, 0); break;
        case 0xBC5A: if (mine(with->GetInt(1) - 1)) m.driver[with->GetInt(1) - 1] = with->GetInt(0) - 1; break;
        case 0x10D8E: if (mine(with->GetInt(0) - 1)) set_ready(with->GetInt(0) - 1, with->GetBoolean(1)); break;
        case 0x10D8F: if (mine(with->GetInt(0) - 1)) {
            int p = with->GetInt(0) - 1; g_game_info.players[p].player_state = PICKS;
            if (m.driver[p] < 0) m.driver[p] = somebody();
            motorsound_say(S_READY); break;
        }
        }
        return 0;
    }
    int GetInt(int id) { return id == READ ? m.read : id == TRACK ? m.track : id >= NAME && id < NAME + PLAYERS ? m.driver[id - NAME] : id >= DRIVER && id < DRIVER + PLAYERS ? m.driver[id - DRIVER] : 0; }
    void SetInt(int id, int value) {
        if (id == TRACK && !motor_tracks_up()) m.track = around(value, TRACKS_HERE);       /* its own count goes back with the snapshot: see look_at_track */
        if (id >= DRIVER && id < DRIVER + PLAYERS) m.driver[id - DRIVER] = around(value, DRIVERS);
    }
    float GetFloat(int) { return 0; }
    void SetFloat(int, float) {}
    char* GetString(int id) { return id == TRACK_NAME ? (char*)track_names[m.track] : 0; }
    void SetString(int, char*) {}
    /* Three drivers pass by, and the one in the middle counts. The pictures have the last one before the first and the first after the last. */
    void GetIntArray(int id, int* to, int) { if (id >= DRIVER && id < DRIVER + PLAYERS) { to[0] = to[2] = 0; to[1] = m.driver[id - DRIVER]; to[3] = to[1] + 1; } }
    void SetIntArray(int, int*, int) {}         /* only says that the list begins at its first */
    int GetStringCollection(int id, char*** to) { if (id < NAME || id >= NAME + PLAYERS) return 0; *to = (char**)names; return DRIVERS; }
    int GetStringMatrixCollection(int, char***, int&) { return 0; }
    void FreeStringCollection(int, char**, unsigned int) {}
    int GetNumStrings(int) { return 0; }
    int GetTextureCollection(int id, GMTextureInfo_t* to, unsigned int& across) {
        if (id == TRACK) { put(to, track_pictures, TRACKS_HERE); across = 1; return TRACKS_HERE; }
        if (id == DRIVES_BY || id == DRIVES_BY + 1) { put(to, pictures[m.by[id - DRIVES_BY]], PICTURES, KARTS); across = PICTURES; return 1; }
        if (id < DRIVER || id >= DRIVER + PLAYERS) return 0;
        const char* round[DRIVERS + 2][PICTURES];
        for (int i = 0; i < DRIVERS + 2; i++) memcpy(round[i], pictures[(i + DRIVERS - 1) % DRIVERS], sizeof round[i]);
        put(to, round[0], (DRIVERS + 2) * PICTURES); across = PICTURES; return DRIVERS + 2;
    }
    void FreeTextureCollection(int, GMTextureInfo_t* of) { if (of->data) ScreenUtil::Free(of->data); of->data = 0; of->ready = 0; }
private:
    static bool mine(int player) { return player >= 0 && player < PLAYERS; }
    /* A sum in a small language of its own. The screen has it for one thing, the next driver or the one before: which number, itself, more or less, how much. */
    static void step(ScreenParams* with) {
        const unsigned char* sum = (const unsigned char*)with->GetName(0);
        if (with->GetCount() != 2 || sum == 0 || sum[0] != 'A' || sum[1] != 'A' || (sum[2] != 0x81 && sum[2] != 0x82) || sum[3] != 0xC0) return;
        int p = with->GetInt(1) - DRIVER; if (mine(p)) m.driver[p] = around(m.driver[p] + (sum[2] == 0x81 ? sum[4] : -sum[4]), DRIVERS);
    }
    static void put(GMTextureInfo_t* to, const char* const* names, int n, int from = SLOT) {
        size_t size = sizeof(GVTextureCollection) + 2 * n * sizeof(void*);
        GVTextureCollection* c = (GVTextureCollection*)ScreenUtil::Malloc(size, 0, (char*)"motor pictures"); memset((void*)c, 0, size);
        c->colors = (RwTexture**)(c + 1); c->alphas = c->colors + n; c->count = n;
        for (int i = 0; i < n; i++) if (names[i]) c->colors[i] = load_named_tga_from_slot(from, names[i]);
        to->data = c; to->ready = 1;
    }
};
static MotorVariables variables(0x10D88, 0x1116F, true), more(0xBB80, 0xBC5A, false);

/* The game's own bar and lines, as p_load_screen in game.c sets them up. */
enum { WAITS = 0x2058, ACROSS = 183 };
static ScreenObj* meter_up(void) {
    load_ssf(loading_images_file_table);
    load_art_section_by_name(METER, "loading_ashrah.sec");          /* on the PS2's disc the bar comes with every picture */
    load_art_section_by_name(METER, "loading_common.sec");          /* and by itself on the GameCube's */
    float scale = motor_band_scale(), low = 240 - 128 * scale;
    for (int i = 0; i < 2; i++) if (ScreenObj* line = load_named_2d_pfxobj(METER, WAITS, "LOADING_LINE", 0, 4)) {
        line->flag_bits.scaled = 1; line->scale_x = screen_width; line->scale_y = 1; line->x = 0; line->y = i ? low + 257 * scale : low - 3;
    }
    ScreenObj *icon = load_named_2d_pfxobj(METER, WAITS, "LOADING_IMAGE", 0, 2), *meter = load_named_2d_pfxobj(METER, WAITS, "LOADING_METER", 0, 3);
    if (icon == 0 || meter == 0) return 0;
    icon->flag_bits.scaled = meter->flag_bits.scaled = 1; icon->scale_x = icon->scale_y = meter->scale_y = scale; meter->scale_x = 0;
    icon->x = 380 * scale; icon->y = 240 - (240 - 115) * scale; meter->x = icon->x + 57 * scale; meter->y = icon->y + 24 * scale;
    return meter;
}

extern "C" void motor_online_buttons(unsigned int held[4]) {
    if (motor_running() != 1 || !motornet_on()) return;
    for (int i = 0; i < 4; i++) if (i != m.own) held[i] = 0;
    if (passes_window()) held[m.own] = exec_tick_ctr & 8 ? PAD_3 : 0;
}

static void rest(void) { _mkproc_sleep_ticks = 1; aproc->vtbl->sleep(); }

/* The picture for the track that was picked, for as long as it takes to see: the track itself is there in a moment. */
static void wait_for_track(void) {
    enum { LASTS = 120 };
    if (game_settings.extras & EXTRA_SKIP_LOADING) return;
    m.read = 0; m.by[0] = randu0(DRIVERS); m.by[1] = around(m.by[0] + 1 + randu0(DRIVERS - 1), DRIVERS);
    load_ssf(table); load_art_section(KARTS, &screens[0]);                       /* the drivers' pictures are with the select screen's */
    load_screen(waits[m.track], SLOT, 0, 1);
    ScreenObj* meter = meter_up();
    fade_from_black(8, 0);
    for (int i = 0; i < LASTS; i++) { m.read = i * 100 / (LASTS - 10); if (m.read > 100) m.read = 100; if (meter) meter->scale_x = ACROSS * m.read / 100 / 2 * motor_band_scale(); rest(); }
    fade_to_black(8, 1);
    delete_screen_obj_oid(WAITS);
    screen_manager.Dispose(0);
    unload_section_slot(METER); unload_section_slot(KARTS);
}

extern "C" float p_motor_select(void) {
    GameVariableDispatcher* all = ScreenControl::m_pGameVariables;
    if (all->m_head != &variables) { more.m_next = all->m_head; variables.m_next = &more; all->m_head = &variables; }     /* before the game's own, which take any number */
    int here = state(0) == GONE && (state(1) != GONE || (motor_pick(0) < 0 && motor_pick(1) >= 0));      /* who came here from the menu; the screen asks at once */
    int other = !motornet_on() && motor_pick(!here) >= 0;                              /* who raced with him stays, also when the pause menu ended it */
    memset(&m, 0, sizeof m); m.track = motornet_on() && !motornet_hosts() ? motornet_track() : motor_track(-1); m.called = -1; m.own = here;
    for (int i = 0; i < PLAYERS; i++) { m.says[i] = -1; m.driver[i] = -1; }
    for (int i = PLAYERS; i < SEATS; i++) { m.says[i] = -1; m.driver[i] = motor_pick(i); m.more[i] = m.driver[i] >= 0 ? PICKS : GONE; }
    m.driver[here] = motor_pick(here) >= 0 ? motor_pick(here) : 8; m.next = m.driver[here] + 1; m.driver[!here] = motor_pick(!here) >= 0 ? motor_pick(!here) : somebody();
    snd_stop_all();
    turn_camera_on();
    push_game_state(0xE);
    target_game_mode = IDLE;
    g_game_info.players[here].player_state = PICKS;
    if (other) { if (state(!here) == GONE) bind_player_to_port(&g_game_info.players[!here], !here); set_state(!here, PICKS); }
    load_screen("common/kart/kart_main2v2", SLOT, 0, 1);
    load_ssf(screen_engine_file_table); load_art_section_by_name(WINDOW, "scr_p_select.sec");      /* the frame of the window with the tracks */
#ifdef MKD_GAMECUBE
    add_art_section_by_name_async(WINDOW, "scr_options.sec");       /* the button beside BACK */
#endif
    motor_dress(WINDOW);
    int size = 0; const void* rows = load_named_binary_block(SLOT, "MOTOR_SOUNDS", &size);
    m.sound = (const unsigned int*)load_named_binary_block(SLOT, "SCREEN_SOUNDS", 0);
    motorsound_menu(rows, size); motorsound_say(S_OPENS);
    turn_controllers_on();
    int online = motornet_on(), asked = 0;
    if (online && !motornet_hosts()) for (int i = 0; i < 120 && asked < 10; i++) { rest(); asked = motor_asks_track() ? 0 : asked + 1; }
    asked = 0; read_all = 1; m.last = -1; m.lit = 1; m.turned = exec_tick_ctr;
    fade_from_black(8, 0);
    for (;;) {
        call_drivers(); step_more();
        if (look_at_track()) {        /* with everybody who is here now */
            motor_track(m.track); for (int i = 0; i < SEATS; i++) motor_picks(i, state(i) != GONE ? m.driver[i] : -1);
            fade_to_black(8, 1); gamelogic_jump(6, p_motor_select); return -1;
        }
        if (online && motornet_on()) {
            if (!motornet_hosts()) { m.track = motornet_track(); if (motor_asks_track()) target_game_mode = BACK; }       /* back from the drivers: out of the room */
            if (getenv("MKD_ROOM") && ++asked == 60) { if (getenv("MKD_KART")) m.driver[here] = getenv("MKD_KART")[0] - '0'; set_state(here, READY); }        /* for tests: a player without hands */
            motornet_choose(m.driver[here], state(here) == READY, m.track);
            if (target_game_mode == BACK) { snd_stop_all(); if (motornet_hosts()) motornet_to(MEET_ROOM); else motornet_leave(); gamelogic_jump(6, p_online_page); return -1; }
            if (motornet_place() == MEET_RACE) { m.track = motornet_lineup()->track; break; }
            rest(); continue;
        }
        if (target_game_mode == BACK) { snd_stop_all(); for (int i = 0; i < SEATS; i++) if (i != here) motor_picks(i, -1); gamelogic_jump(6, p_main_menu); return -1; }
        int picking = 0; for (int i = 0; i < SEATS; i++) picking += state(i) == PICKS;
        if (picking == 0) break;
        if (getenv("MKD_KSEL")) { static int last = -1; int now = m.track * 100 + m.driver[here] * 10 + state(here); if (now != last) printf("select: track %d driver %s state %d\n", m.track, names[m.driver[here]], state(here)); last = now; }
        rest();
    }
    turn_controllers_off();
    int ready = 0; for (int i = 0; i < SEATS; i++) ready += state(i) == READY;
    for (int i = 180; i > 0 && m.told < ready; i--) { rest(); call_drivers(); }
    motor_track(m.track); for (int i = 0; i < SEATS; i++) motor_picks(i, state(i) == READY ? m.driver[i] : -1);
    for (int i = 0; i < PLAYERS; i++) if (state(i) == READY) g_game_info.players[i].player_state = PICKS;      /* he plays, as the game says it */
    m.lit = 0; m.turned = exec_tick_ctr;
    fade_to_black(8, 1);
    screen_manager.Dispose(0);
    unload_section_slot(WINDOW);
    snd_stop_all();
    if (online) motor_track(m.track);
    wait_for_track();
    gamelogic_jump(6, p_motor_mode);
    return -1;
}
