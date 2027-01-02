/* Scorpion in the fight stance, drawn natively.
   scorpion [data file] [--shot picture.png] [--frame n] [--size 1920x1080]
            [--turn degrees] [--pitch d] [--distance d] [--height h] [--fov d] [--bench frames] */
#include <unistd.h>
#ifdef _WIN32
#include <wchar.h>
#endif
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#if defined(SDL_PLATFORM_TVOS) || defined(SDL_PLATFORM_IOS)
#include <os/proc.h>
#include <sys/sysctl.h>
#elif defined(__ANDROID__)
#include "android_host.h"
#define TARGET_OS_SIMULATOR 0
#endif
#ifdef SDL_PLATFORM_TVOS
enum { ON_TV = 1 };
#else
enum { ON_TV = 0 };
#endif
#ifdef MKD_PHONE
enum { ON_PHONE = 1, SIMULATED = TARGET_OS_SIMULATOR };       /* an iPhone, an iPad or an Android device; Apple's simulator always has a gamepad, whether there is one or not */
#else
enum { ON_PHONE = 0, SIMULATED = 0 };
#endif
enum { IN_APP = ON_TV || ON_PHONE };      /* always the whole screen, and files only where the system lets an app write */
#include "host_data.h"
#include "agree.h"
#include "msl.h"
#include "net.h"
#include "tailnet.h"
#include "touch.h"
#include "online.h"
#include "motornet.h"
int motor_tracks_hides(void), motor_tracks_up(void), stage_page_up(void);       /* motormenu.cpp */
#include "center.h"
#include "rewind.h"
#include "input.h"
#include "input_host.h"
#include "savefile.h"
#include "scene.h"
#include "snapshot.h"

int renderer_whole_event(const SDL_Event* e);       /* renderer.c */
static float eye_matrix[4][4];
static int empty;
static float alone = -1;      /* from black to white: only the first fighter, before that */
static int in_arena;
static float aim[3];
static float turn = 0, pitch = 0, distance = 3.4f, aim_height = 0.92f, fov = 40;

/* The engine's cameras look along +z with +x on the left. */
static void camera(float vp[4][4], SceneLights* lights) {
    float a = turn * 3.14159265f / 180, p = pitch * 3.14159265f / 180, f = 1 / tanf(fov * 3.14159265f / 360);
    float at[3] = {sinf(a) * cosf(p), sinf(p), cosf(a) * cosf(p)};
    float left[3] = {cosf(a), 0, -sinf(a)};
    float up[3] = {at[1] * left[2] - at[2] * left[1], at[2] * left[0] - at[0] * left[2], at[0] * left[1] - at[1] * left[0]};
    float eye[3] = {aim[0] - at[0] * distance, aim_height - at[1] * distance, aim[2] - at[2] * distance};
    float n = lights->near_clip, z = lights->far_clip, wide = f * renderer_height() / renderer_width();
    float d[3];
    for (int r = 0; r < 3; r++) d[r] = 0;
    for (int i = 0; i < 3; i++) { d[0] -= left[i] * eye[i]; d[1] -= up[i] * eye[i]; d[2] -= at[i] * eye[i]; }
    for (int c = 0; c < 4; c++) {
        float x = c < 3 ? left[c] : d[0], y = c < 3 ? up[c] : d[1], w = c < 3 ? at[c] : d[2];
        vp[c][0] = -x * wide; vp[c][1] = y * f;
        vp[c][2] = w * z / (z - n) - (c == 3 ? n * z / (z - n) : 0); vp[c][3] = w;
    }
    memcpy(lights->eye_at, at, sizeof at);
    for (int i = 0; i < 3; i++) { eye_matrix[0][i] = left[i]; eye_matrix[1][i] = up[i]; eye_matrix[2][i] = at[i]; eye_matrix[3][i] = eye[i]; }
    for (int i = 0; i < 3 && !in_arena; i++) {   /* without an arena: a lamp over the viewer's shoulder */
        lights->dir[0][i] = lights->shine_dir[i] = at[i] * 0.72f - left[i] * 0.45f - up[i] * 0.53f;
        lights->dir[1][i] = at[i] * 0.2f + left[i] * 0.95f - up[i] * 0.2f;
    }
}

/* From right, up, forward and place, and the half width and height of the view at distance 1. */
static void look_through(float eye[4][4], const float window[2], float vp[4][4], SceneLights* l) {
    float n = l->near_clip, z = l->far_clip;
    for (int c = 0; c < 4; c++) {
        float d[3];
        for (int r = 0; r < 3; r++) d[r] = c < 3 ? eye[r][c] : -(eye[r][0] * eye[3][0] + eye[r][1] * eye[3][1] + eye[r][2] * eye[3][2]);
        vp[c][0] = -d[0] / window[0]; vp[c][1] = d[1] / window[1];
        vp[c][2] = d[2] * z / (z - n) - (c == 3 ? n * z / (z - n) : 0); vp[c][3] = d[2];
    }
    memcpy(l->eye_at, eye[2], 12);
    memcpy(l->eye_from, eye[3], 12);
    memcpy(eye_matrix, eye, sizeof eye_matrix);
}

/* A view copied from the reference build, so both can be compared directly. */
static int load_view(const char* path, float vp[4][4], SceneLights* l) {
    FILE* f = fopen(path, "r");
    float eye[4][4] = {{0}}, world[4][4] = {{0}}, window[2];
    int got = 0;
    if (f == 0) return 0;
    for (int r = 0; r < 4; r++) got += fscanf(f, "%f%f%f", &eye[r][0], &eye[r][1], &eye[r][2]);
    got += fscanf(f, "%f%f", &window[0], &window[1]);
    for (int r = 0; r < 4; r++) got += fscanf(f, "%f%f%f", &world[r][0], &world[r][1], &world[r][2]);
    got += fscanf(f, "%f%f%f", &l->ambient[0], &l->ambient[1], &l->ambient[2]);
    for (int i = 0; i < 2; i++) got += fscanf(f, "%f%f%f%f%f%f", &l->dir[i][0], &l->dir[i][1], &l->dir[i][2], &l->color[i][0], &l->color[i][1], &l->color[i][2]);
    got += fscanf(f, "%f%f%f%f%f%f", &l->shine_dir[0], &l->shine_dir[1], &l->shine_dir[2], &l->shine_color[0], &l->shine_color[1], &l->shine_color[2]);
    float at[3];
    int look = fscanf(f, "%f%f%f", &at[0], &at[1], &at[2]) == 3;
    float other[4][4] = {{0}};
    int second = 1;
    for (int r = 0; r < 4; r++) second &= fscanf(f, "%f%f%f", &other[r][0], &other[r][1], &other[r][2]) == 3;
    other[3][3] = 1;
    fclose(f);
    if (got != 47) return 0;
    world[3][3] = 1;
    look_through(eye, window, vp, l);
    stage_place(0, world);
    if (look) stage_look_at(at);
    if (second) stage_place(1, other);
    return 1;
}

/* Everything to draw this frame. */
static SceneModel** scene(int* count) {
    static SceneModel** all;
    static int room;
    int n;
    SceneModel* parts = arena_parts(&n);
    int k = 0;
    if (motor_tracks_hides()) n = 0;
    if (alone >= 0) { SceneLights* l = stage_lights(); n = 0; l->back[0] = l->back[1] = l->back[2] = alone; }
    if (n + STAGE_FIGHTERS + 1 > room) all = realloc(all, (room = n + 64) * sizeof *all);
    for (int i = 0; i < (alone >= 0 ? 1 : STAGE_FIGHTERS) && !empty; i++) if (stage_model(i)) all[k++] = stage_model(i);
    const char* skip = getenv("MKD_SKIP");      /* leaves one part out, to find which one draws what */
    for (int i = 0; i < n; i++) if (skip == 0 || atoi(skip) != i) all[k++] = &parts[i];
    if (grass_model()) all[k++] = grass_model();
    *count = k;
    return all;
}

/* ---- playing ---- */

static int fighting;

/* For tests: "30:r,90:-,100:1" holds right from tick 30, lets go at 90, presses attack 1 at 100. */
/* MKD_PASS=n: every lesson and fight in Konquest counts as won from game tick n of the program on */
int native_pass_trials(void) {
    extern int exec_tick_ctr;
    static const char* from; if (from == 0) from = getenv("MKD_PASS") ? getenv("MKD_PASS") : "";
    return *from && exec_tick_ctr >= atoi(from);
}
/* The buttons of a list for this tick; see below. */
static unsigned int scripted(const char* list, int tick) {
    if (list && !strncmp(list, "any", 3)) {              /* "any7": random buttons, always the same ones for the same number; with MKD_NO_START nobody pauses */
        static unsigned int seed[4], held[4];
        int which = atoi(list + 3) & 3;
        if (tick == 0) seed[which] = atoi(list + 3) * 2654435761u + 1;
        if (tick % 7 == 0) {
            seed[which] = seed[which] * 1103515245u + 12345u;
            unsigned int r = seed[which] >> 8;
            held[which] = (r >> 9 & 63 || getenv("MKD_NO_START") ? 0 : PAD_START) | (r & 3 ? 0x1000u << (r >> 2 & 3) : 0) | (r >> 4 & 1 ? 1u << (r >> 5 & 7) : 0);
        }
        return tick < 20 ? 0 : held[which];
    }
    static const char names[] = "udlr1234bstipxqewzc";
    static const unsigned int bits[] = {PAD_UP, PAD_DOWN, PAD_LEFT, PAD_RIGHT, PAD_1, PAD_2, PAD_3, PAD_4, PAD_BLOCK, PAD_STYLE, PAD_THROW, PAD_ITEM, PAD_START, 0, PAD_LOOK_LEFT, PAD_LOOK_RIGHT, PAD_LOOK_UP, PAD_LOOK_DOWN, PAD_SELECT};
    unsigned int now = 0;
    while (list && *list) {
        char* end;
        long at = strtol(list, &end, 10);
        unsigned int held = 0;
        if (*end == ':') end++;
        for (; *end && *end != ','; end++) { const char* n = strchr(names, *end); if (n) held |= bits[n - names]; }
        if (at <= tick) now = held;
        list = *end ? end + 1 : end;
    }
    return now;
}

/* The Apple TV's own remote counts as a very small controller. It must not take a player's place, so it only helps player 1.
   In the menus a finger moving on it moves the choice (remote_step); elsewhere its place on the ring is the direction. A press
   on the ring's sides is a direction, a click is the lower button, Back goes back in a menu and pauses a fight, Play/Pause is Start.
   While a round of Puzzle Kombat is played the finger does not count, and Back is the super move. The first remotes have no ring to
   press, so there the finger still steers. */
static unsigned int remote_pads(Remote r, bool has_ring) {
    static int menu_was, held;
    int menu = pointer_wanted(), puzzle = flow_is_puzzle() && flow_place() == PLACE_FIGHT, down = r.click | r.back << 1 | r.start << 2;
    if (menu != menu_was) held = down;      /* one press does one thing: the Back that closes the pause menu is not a super move as well */
    menu_was = menu; held &= down;
    if (held & 1) r.click = 0; if (held & 2) r.back = 0; if (held & 4) r.start = 0;
    unsigned int b = remote_step(&r);
    if (menu) return b;
    b = r.ring | (r.click ? PAD_3 : 0) | (r.start ? PAD_START : 0) | (r.back ? puzzle ? PAD_1 : PAD_START : 0);
    if (puzzle && has_ring) return b;
    if (fabsf(r.x) > 0.61f && fabsf(r.x) > fabsf(r.y)) b |= r.x > 0 ? PAD_RIGHT : PAD_LEFT;
    if (fabsf(r.y) > 0.61f && fabsf(r.y) >= fabsf(r.x)) b |= r.y > 0 ? PAD_DOWN : PAD_UP;
    return b;
}
static unsigned int remote_buttons(void) {
    static const struct { SDL_GamepadButton button; unsigned int bit; } ring[] = {{SDL_GAMEPAD_BUTTON_DPAD_UP, PAD_UP},
        {SDL_GAMEPAD_BUTTON_DPAD_DOWN, PAD_DOWN}, {SDL_GAMEPAD_BUTTON_DPAD_LEFT, PAD_LEFT}, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, PAD_RIGHT}};
    SDL_Gamepad* remote = input_remote();
    if (remote == 0) return 0;
    int x = SDL_GetGamepadAxis(remote, SDL_GAMEPAD_AXIS_LEFTX), y = SDL_GetGamepadAxis(remote, SDL_GAMEPAD_AXIS_LEFTY);
    Remote r = {x / 32767.0f, y / 32767.0f, SDL_GetGamepadButton(remote, SDL_GAMEPAD_BUTTON_SOUTH), SDL_GetGamepadButton(remote, SDL_GAMEPAD_BUTTON_EAST),
        SDL_GetGamepadButton(remote, SDL_GAMEPAD_BUTTON_WEST)};
    for (size_t i = 0; i < SDL_arraysize(ring); i++) if (SDL_GetGamepadButton(remote, ring[i].button)) r.ring |= ring[i].bit;
    return remote_pads(r, SDL_GamepadHasButton(remote, SDL_GAMEPAD_BUTTON_DPAD_UP));
}
/* Fights, Chess and Konquest need more buttons than the Apple TV's remote has, so the main menu asks. Elsewhere there is a keyboard.
   For tests, MKD_GAMEPAD_AT=tick is a television where a gamepad is connected at that tick. */
static int ticks_done;
int gamepad_here(void) {
    const char* at = getenv("MKD_GAMEPAD_AT");
    if (at) return ticks_done >= atoi(at);
    return !ON_TV || input_pads();
}
/* The Apple TV's home screen has shortcuts to the game (src/shortcut.c), and an option for them. For tests, MKD_TOP_SHELF=1 has the option elsewhere. */
int native_portrait(int set) { if (set >= 0) portrait_choose(set); return portrait_mode(); }        /* for the Video page */
int by_touch(void) { return ON_PHONE || getenv("MKD_BY_TOUCH"); }     /* the options for it are there */
#ifndef MKD_PHONE      /* for tests of the pages: there is nothing to touch */
static int both_movers;
void touch_arrange(int on) {}
void touch_usual_places(void) {}
void touch_set_both(int on) { both_movers = on; }
int touch_place_size(int step) { static int size = 10; return size = SDL_clamp(size + step, 6, 16); }
int touch_place_one(void) { return 0; }
int touch_both(void) { return both_movers; }
#endif
int has_top_shelf(void) { return ON_TV || getenv("MKD_TOP_SHELF"); }
/* A test does not change the player's home screen, unless it asks to. */
void set_top_shelf(int shown) {
    static int was = -1;
    if (shown == was || (getenv("MKD_SAVES") && !getenv("MKD_TOP_SHELF"))) return;
    was = shown;
#ifdef SDL_PLATFORM_TVOS
    extern void shelf_shown(int);
    shelf_shown(shown);
#else
    if (has_top_shelf()) fprintf(stderr, "Top Shelf: %s\n", shown ? "on" : "off");
#endif
}
/* The game does not notice: afterwards its memory is as it was. */
static void load_pointer(void) {
    snapshot_take(SNAPSHOT_CLEAN);
    stage_pointer("data/scorpion.ssf"); cursor_make();
    snapshot_restore(SNAPSHOT_CLEAN);
}
/* For tests: tick:x:y or tick:x:y:what with the finger's place in hundredths, moving evenly from one to the next; 0:0 is lifted;
   what: c a click, b Back, s Play/Pause, u d l r a side of the ring, for four ticks. MKD_NO_RING=1 is a remote without a ring. */
static unsigned int scripted_remote(const char* list, int tick) {
    Remote r = {0};
    int at = 0, x = 0, y = 0, any = list != 0;
    while (list && *list) {
        int then, tx, ty; char what = 0;
        if (sscanf(list, "%d:%d:%d:%c", &then, &tx, &ty, &what) < 3) break;
        if (tick >= then) { r.x = tx / 100.0f; r.y = ty / 100.0f; if (tick < then + 4) { r.click = what == 'c'; r.back = what == 'b'; r.start = what == 's';
                r.ring = what == 'u' ? PAD_UP : what == 'd' ? PAD_DOWN : what == 'l' ? PAD_LEFT : what == 'r' ? PAD_RIGHT : 0; } }
        else { if ((tx || ty) && tick >= at) { float f = (float)(tick - at) / (then - at); r.x = (x + (tx - x) * f) / 100; r.y = (y + (ty - y) * f) / 100; } break; }
        at = then; x = tx; y = ty;
        list = strchr(list, ','); if (list) list++;
    }
    return any ? remote_pads(r, getenv("MKD_NO_RING") == 0) : 0;
}

/* The mouse, for the menus (pointer.cpp). It hides when it has been still for a while, and in a fight. */
static Pointer mouse;
static float mouse_at[2];           /* in the window, 0 to 1 */
static Uint64 mouse_seen;
/* Another window is in front: the player may be writing there. Only controllers still count then. */
static bool behind(void) { return !IN_APP && SDL_GetKeyboardFocus() == 0; }
static void point(const SDL_Event* e) {
    if (behind()) { if (e->type >= SDL_EVENT_MOUSE_MOTION && e->type <= SDL_EVENT_MOUSE_WHEEL) mouse.choose = mouse.back = 0; return; }
    SDL_Window* w = SDL_GetWindowFromEvent(e);
    int width, height;
    if (e->type == SDL_EVENT_MOUSE_MOTION || e->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        float x = e->type == SDL_EVENT_MOUSE_MOTION ? e->motion.x : e->button.x, y = e->type == SDL_EVENT_MOUSE_MOTION ? e->motion.y : e->button.y;
        if (w == 0 || !SDL_GetWindowSize(w, &width, &height) || width == 0 || height == 0) return;
        mouse_at[0] = x / width; mouse_at[1] = y / height;
        mouse.moved = 1;
    }
    if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && e->button.button == SDL_BUTTON_LEFT) mouse.choose = 3;
    if (e->type == SDL_EVENT_MOUSE_BUTTON_UP && e->button.button == SDL_BUTTON_LEFT) mouse.choose &= ~1;
    if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && e->button.button == SDL_BUTTON_RIGHT) mouse.back = 3;
    if (e->type == SDL_EVENT_MOUSE_BUTTON_UP && e->button.button == SDL_BUTTON_RIGHT) mouse.back &= ~1;
    if (e->type == SDL_EVENT_MOUSE_WHEEL) mouse.wheel += (e->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1 : 1) * e->wheel.integer_y;
    if (e->type >= SDL_EVENT_MOUSE_MOTION && e->type <= SDL_EVENT_MOUSE_WHEEL) mouse_seen = SDL_GetTicks();
}
static unsigned int mouse_buttons(void) {
    unsigned int b;
    mouse.x = mouse_at[0]; mouse.y = mouse_at[1];
    renderer_point(&mouse.x, &mouse.y);
    if (!input_mouse_may(pointer_pad())) mouse.moved = mouse.wheel = mouse.back = mouse.choose = 0;       /* its player is somebody else */
    b = pointer_step(&mouse);
    mouse.moved = mouse.wheel = 0; mouse.choose &= 1; mouse.back &= 1;
    return b;
}
/* Fingers on an iPhone's or iPad's screen: buttons for player 1, and in the menus a mouse. */
static void touched(void) {
#ifdef MKD_PHONE
    float left[2], right[2];
    if (getenv("MKD_FINGERS")) touch_pretend(getenv("MKD_FINGERS"), ticks_done);
    if (getenv("MKD_TILT")) tilt_pretend(getenv("MKD_TILT"), ticks_done);
    touch_step(input_pads());
    if (touch_menu(&mouse, mouse_at)) mouse_seen = 0;
    touch_sticks(left, right);
    input_touch(input_pads() == 0, touch_buttons(), left, right);
#endif
}
static void show_mouse(void) {
    bool show = behind() || (pointer_wanted() && input_mouse_may(pointer_pad()) && SDL_GetTicks() - mouse_seen < 3000);
    if (show != SDL_CursorVisible()) { if (show) SDL_ShowCursor(); else SDL_HideCursor(); }
}
/* For tests: tick:x:y or tick:x:y:what, one after the other with commas: from then on the mouse is there, on the game's 640 by 480
   and out to its sides; what: l a click, r a right click, h held until the next one, u and d the wheel. */
static unsigned int scripted_mouse(const char* list, int tick) {
    if (list == 0) return 0;
    extern int screen_width;
    mouse.choose &= 1;
    while (list && *list) {
        int at, x, y; char what = 0;
        if (sscanf(list, "%d:%d:%d:%c", &at, &x, &y, &what) < 3) break;
        if (at == tick) {
            mouse.x = (x + (screen_width - 640) / 2.0f) / screen_width; mouse.y = y / 480.0f; mouse.moved = 1;
            mouse.choose = what == 'l' ? 2 : what == 'h' ? 3 : 0; mouse.back = what == 'r' ? 2 : 0; mouse.wheel = what == 'u' ? 1 : what == 'd' ? -1 : 0;
        }
        list = strchr(list, ','); if (list) list++;
    }
    if (!input_mouse_may(pointer_pad())) mouse.moved = mouse.wheel = mouse.back = mouse.choose = 0;
    unsigned int b = pointer_step(&mouse);
    mouse.moved = mouse.wheel = mouse.back = 0; mouse.choose &= 1;
    return b;
}

/* MKD_LIGHT=1 prints the colours that made-up PlayStation gamepads get. */
static bool SDLCALL made_light(void* which, Uint8 r, Uint8 g, Uint8 b) {
    if (getenv("MKD_LIGHT")) printf("tick %d: light of gamepad %d is %d %d %d\n", ticks_done, (int)(size_t)which, r, g, b);
    return true;
}
static bool SDLCALL made_rumble(void* which, Uint16 low, Uint16 high) {
    if (getenv("MKD_FELT") || getenv("MKD_HAPTICS")) printf("tick %d: rumble of gamepad %d is %d %d\n", ticks_done, (int)(size_t)which, low >> 8, high >> 8);
    return true;
}
/* For tests: the same scripts as --input, but played on made-up gamepads and as key presses, through the ordinary window loop with
   its window hidden. MKD_MADE_PADS=ps5,xbox says what the gamepads are. */
static const struct { unsigned int bit; int button; SDL_Scancode key; } made_of[] = {
    {PAD_UP, SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_SCANCODE_W}, {PAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_SCANCODE_S},
    {PAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_SCANCODE_A}, {PAD_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_SCANCODE_D},
    {PAD_1, SDL_GAMEPAD_BUTTON_WEST, SDL_SCANCODE_T}, {PAD_2, SDL_GAMEPAD_BUTTON_NORTH, SDL_SCANCODE_U},
    {PAD_3, SDL_GAMEPAD_BUTTON_SOUTH, SDL_SCANCODE_G}, {PAD_4, SDL_GAMEPAD_BUTTON_EAST, SDL_SCANCODE_J},
    {PAD_STYLE, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_SCANCODE_LSHIFT}, {PAD_THROW, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_SCANCODE_LCTRL},
    {PAD_START, SDL_GAMEPAD_BUTTON_START, SDL_SCANCODE_RETURN}, {PAD_SELECT, SDL_GAMEPAD_BUTTON_BACK, SDL_SCANCODE_C}, {PAD_LOOK_LEFT, SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_SCANCODE_ESCAPE},
    {PAD_BLOCK, -1, SDL_SCANCODE_SPACE}, {PAD_ITEM, -2, SDL_SCANCODE_TAB}};
static void pretend_pad(int which, const char* script, int tick) {
    static SDL_Joystick* made[4]; static SDL_JoystickID id[4];
    if (script == 0) return;
    const char* gone = getenv("MKD_UNPLUG");        /* tick of that: the second one, or the only one, or that of a number is taken away; and from another tick on it is there again */
    const char *of = getenv("MKD_UNPLUG_WHICH"), *again = getenv("MKD_UNPLUG_BACK");
    if (gone && tick >= atoi(gone) && !(again && tick >= atoi(again)) && which == (of ? atoi(of) : getenv("MKD_UNPLUG_FIRST") == 0)) { if (id[which]) { SDL_CloseJoystick(made[which]); SDL_DetachVirtualJoystick(id[which]); made[which] = 0; id[which] = 0; } return; }
    unsigned int now = scripted(script, tick);
    if (made[which] == 0) {
        const char *kind = getenv("MKD_MADE_PADS"), *comma = kind ? strchr(kind, ',') : 0;
        for (int i = 0; i < which && comma; i++) { kind = comma + 1; comma = strchr(kind, ','); }
        SDL_VirtualJoystickDesc d;
        SDL_INIT_INTERFACE(&d);
        d.Rumble = made_rumble; d.userdata = (void*)(size_t)(which + 1);
        if (kind && *kind == 'p') { d.SetLED = made_light; d.userdata = (void*)(size_t)(which + 1); }
        d.type = SDL_JOYSTICK_TYPE_GAMEPAD; d.naxes = SDL_GAMEPAD_AXIS_COUNT; d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        if (kind) switch (*kind) {
        case 'p': d.vendor_id = 0x054C; d.product_id = 0x0CE6; d.name = "DualSense Wireless Controller"; break;
        case 'x': d.vendor_id = 0x045E; d.product_id = 0x02EA; d.name = "Xbox One Controller"; break;
        case 'n': d.vendor_id = 0x057E; d.product_id = 0x2009; d.name = "Nintendo Switch Pro Controller"; break;
        }
        id[which] = SDL_AttachVirtualJoystick(&d); made[which] = SDL_OpenJoystick(id[which]);
        if (made[which] == 0) { fprintf(stderr, "no made-up controller: %s\n", SDL_GetError()); return; }
    }
    for (size_t i = 0; i < SDL_arraysize(made_of); i++) {
        if (made_of[i].button >= 0) SDL_SetJoystickVirtualButton(made[which], made_of[i].button, (now & made_of[i].bit) != 0);
        else SDL_SetJoystickVirtualAxis(made[which], made_of[i].button == -1 ? SDL_GAMEPAD_AXIS_RIGHT_TRIGGER : SDL_GAMEPAD_AXIS_LEFT_TRIGGER, now & made_of[i].bit ? 32767 : -32768);
    }
    for (const char* s = which == 0 ? getenv("MKD_MADE_STICK") : 0; s && *s; s = strchr(s, ',') ? strchr(s, ',') + 1 : 0) {       /* tick:x:y in hundredths, right and down */
        int at, x, y;
        if (sscanf(s, "%d:%d:%d", &at, &x, &y) == 3 && at == tick) { SDL_SetJoystickVirtualAxis(made[which], SDL_GAMEPAD_AXIS_LEFTX, (Sint16)(x * 32767 / 100)); SDL_SetJoystickVirtualAxis(made[which], SDL_GAMEPAD_AXIS_LEFTY, (Sint16)(y * 32767 / 100)); }
    }
}
/* After the program was away, or a player's gamepad went: Start is pressed for them until the fight is paused. The game only
   pauses once the fighters stand ready, so this may take a while. */
static int pausing;
static void pause_soon(void) { if (!menu_running() && !fight_paused()) pausing = 300; }
static unsigned int pause_press(int player) { return pausing && pausing % 20 == 0 && player == fight_person() ? PAD_START : 0; }
static void pause_step(void) { if (pausing) pausing = fight_paused() || menu_running() ? 0 : pausing - 1; }

static void pretend(const char* const pads[4], const char* keys, int tick) {
    static unsigned int before;
    unsigned int typed = scripted(keys, tick);
    for (int i = 0; i < 4; i++) pretend_pad(i, pads[i], tick);
    for (size_t i = 0; i < SDL_arraysize(made_of); i++) if ((typed ^ before) & made_of[i].bit) {
        SDL_Event e = {0};
        e.type = typed & made_of[i].bit ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        e.key.scancode = made_of[i].key; e.key.down = (typed & made_of[i].bit) != 0;
        SDL_PushEvent(&e);
    }
    before = typed;
}

static void made_step(const char* const pads[4], const char* keys, int tick) {
    static int ready;
    SDL_Event e;
    if (!ready) { ready = 1; SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1"); SDL_Init(SDL_INIT_GAMEPAD); }
    pretend(pads, keys, tick);
    while (SDL_PollEvent(&e)) input_event(&e, ON_TV);
    input_step(0);
}

/* The game's camera, with more to see at the sides when the picture is wider than the original's 4:3. */
/* The fight's sound. In a window the sound card asks for it; a test without one makes it tick by tick, and
   MKD_WAV=file keeps what would have been heard. */
static void SDLCALL sound_wanted(void* user, SDL_AudioStream* to, int more, int total) {
    float some[2 * 480];
    for (int frames = more / 8; frames > 0;) { int n = SDL_min(frames, 480); sound_mix(some, n); SDL_PutAudioStreamData(to, some, n * 8); frames -= n; }
}
static void sound_start(void) {
    static const SDL_AudioSpec spec = {SDL_AUDIO_F32, 2, SOUND_RATE};
    SDL_AudioStream* s = 0;
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512");        /* a hundredth of a second: a hit is heard when it is seen */
    if (SDL_InitSubSystem(SDL_INIT_AUDIO)) s = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, sound_wanted, 0);
    if (s == 0 || !SDL_ResumeAudioStreamDevice(s)) fprintf(stderr, "no sound: %s\n", SDL_GetError());
}
static void sound_tick(int last) {
    static FILE* f;
    static Uint32 bytes;
    float some[2 * SOUND_RATE / 60];
    Sint16 out[2 * SOUND_RATE / 60];
    if (last && f) {
        Uint32 h[11] = {0x46464952, 36 + bytes, 0x45564157, 0x20746D66, 16, 0x20001, SOUND_RATE, SOUND_RATE * 4, 0x100004, 0x61746164, bytes};
        fseek(f, 0, SEEK_SET); fwrite(h, 1, sizeof h, f); fclose(f); f = 0;
    }
    if (last) return;
    sound_mix(some, SOUND_RATE / 60);
    if (f == 0 && getenv("MKD_WAV") && (f = fopen(getenv("MKD_WAV"), "wb"))) fseek(f, 44, SEEK_SET);
    if (f == 0) return;
    for (int i = 0; i < 2 * SOUND_RATE / 60; i++) out[i] = (Sint16)(some[i] * 32767);
    bytes += fwrite(out, 1, sizeof out, f);
}

static float viewed[4][4];
int view_point(const float at[3], float* x, float* y) {
    float c[4];
    for (int i = 0; i < 4; i++) c[i] = at[0] * viewed[0][i] + at[1] * viewed[1][i] + at[2] * viewed[2][i] + viewed[3][i];
    if (c[3] <= 0) return 0;
    *x = (c[0] / c[3] + 1) / 2; *y = (1 - c[1] / c[3]) / 2;
    return 1;
}
static void game_view(float vp[4][4], SceneLights* lights, float shape) {
    float eye[4][4] = {{0}}, window[2];
    fight_camera(eye, window);
    if (getenv("MKD_EYE")) for (int i = 0; i < 4; i++) printf("eye %g %g %g window %g %g\n", eye[i][0], eye[i][1], eye[i][2], window[0], window[1]);
    if (getenv("MKD_FLY")) {        /* for tests: looks from one place at another, x,y,z,x,y,z,degrees */
        float e[3] = {0}, t[3] = {0}, wide = 60, l; sscanf(getenv("MKD_FLY"), "%f,%f,%f,%f,%f,%f,%f", &e[0], &e[1], &e[2], &t[0], &t[1], &t[2], &wide);
        float f[3] = {t[0] - e[0], t[1] - e[1], t[2] - e[2] + 0.0001f}; l = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]); for (int k = 0; k < 3; k++) f[k] /= l;
        float r[3] = {f[2], 0, -f[0]}; l = sqrtf(r[0] * r[0] + r[2] * r[2]); r[0] /= l; r[2] /= l;
        memcpy(eye[0], r, 12); eye[1][0] = f[1] * r[2]; eye[1][1] = f[2] * r[0] - f[0] * r[2]; eye[1][2] = -f[1] * r[0]; memcpy(eye[2], f, 12); memcpy(eye[3], e, 12);
        window[1] = tanf(wide * 0.00872665f); window[0] = window[1] * shape;
    }
    if (getenv("MKD_FACE")) {        /* for tests: side,distance,half height of the view,turn,lift,from below: close to a fighter's head */
        int side = 0; float away = 1, half = 0.2f, turned = 0, lift = 0, below = 0;
        sscanf(getenv("MKD_FACE"), "%d,%f,%f,%f,%f,%f", &side, &away, &half, &turned, &lift, &below);
        SceneModel* p = stage_model(side);
        if (p) {
            float top[3], a = turned * 0.0174533f;
            stage_head(side, top);       /* a banner or a raised hand can be higher than the head */
            float* z = p->world[2]; float f[3] = {-(z[0] * cosf(a) + z[2] * sinf(a)), 0, -(z[2] * cosf(a) - z[0] * sinf(a))};
            float r[3] = {f[2], 0, -f[0]};
            memcpy(eye[0], r, 12); below *= 0.0174533f; eye[1][0] = -f[0] * sinf(below); eye[1][1] = cosf(below); eye[1][2] = -f[2] * sinf(below);
            f[0] *= cosf(below); f[1] = sinf(below); f[2] *= cosf(below); memcpy(eye[2], f, 12);
            for (int k = 0; k < 3; k++) eye[3][k] = top[k] - f[k] * away; eye[3][1] += lift - 0.12f;
            window[1] = half / away;
            if (getenv("MKD_FACE_ON")) {       /* looks at the face along its own front, this high above the head's bone, however the head is held */
                extern void stage_head_ways(int, float[3][3]); float w[3][3], high = atof(getenv("MKD_FACE_ON")); stage_head_ways(side, w); top[1] -= 0.2f;
                for (int k = 0; k < 3; k++) { float front = w[2][k] * cosf(a) + w[0][k] * sinf(a); eye[2][k] = -front; eye[1][k] = w[1][k]; eye[3][k] = top[k] + w[1][k] * high + front * away; }
                eye[0][0] = eye[1][1] * eye[2][2] - eye[1][2] * eye[2][1]; eye[0][1] = eye[1][2] * eye[2][0] - eye[1][0] * eye[2][2]; eye[0][2] = eye[1][0] * eye[2][1] - eye[1][1] * eye[2][0];
            }
        }
    }
    extern int tour_see(float[4][4], float*); tour_see(eye, &window[1]);
    window[1] *= renderer_taller();
    window[0] = window[1] * shape;
    look_through(eye, window, vp, lights);
    memcpy(viewed, vp, sizeof viewed);
}

static int menus;       /* the game's screens lead to each other; 0: the command line says who fights */
static void follow_shape(void) { if (menus) renderer_narrow(flow_shape(), flow_shape() != 0); }

/* The view, or those of all who share the screen in Motor Kombat. */
static void game_views(float vp[4][4], SceneLights* lights) {
    Share s[SHARES]; int n = motor_shares(); static int track;
    if (track != (motor_tracks_up() || stage_page_up())) { track = !track; renderer_narrow(track ? 0 : flow_shape(), !track && flow_shape() != 0); }
    else if (!track) follow_shape();      /* a phone may have been turned. the track behind that page goes on to the window's edges */
    for (int i = n - 1; i >= 0; i--) {      /* the first one last: it stays */
        const float* part = motor_place_of(i); s[i].x = part[0]; s[i].y = part[1]; s[i].w = part[2]; s[i].h = part[3];
        motor_look_from(i); fight_look(); game_view(vp, lights, renderer_shape() * part[2] / part[3]);
        memcpy(s[i].view_projection, vp, sizeof s[i].view_projection); memcpy(s[i].eye_at, lights->eye_at, 16); memcpy(s[i].eye_from, lights->eye_from, 16);
    }
    renderer_shares(s, n);
    if (n == 0) game_view(vp, lights, renderer_shape());
}

extern void computer_skill(int difficulty);
static int quitting;
void native_quit(void) { quitting = 1; }       /* the main menu's QUIT GAME; the game goes on until the end of the step */

static int moved_on(void) {
    if (!flow_changed()) return 0;
    follow_shape();
    return 1;
}

/* A picture stays on the screen for whole refreshes, but the clock is read a little early or late. Without this, a 60 Hz screen
   now and then got no tick in one picture and two in the next, which looks like a dropped picture. */
static float steady(float seconds) {
    const SDL_DisplayMode* m = SDL_GetCurrentDisplayMode(SDL_GetPrimaryDisplay());
    float rate = m && m->refresh_rate > 0 ? m->refresh_rate : 60, shown = roundf(seconds * rate);
    static float owing;     /* what rounding left out. On another screen than the one asked about, or one without a fixed rate, it adds up and must be paid */
    if (shown < 1 || fabsf(seconds * rate - shown) >= 0.3f) return seconds;
    owing += seconds - shown / rate;
    if (fabsf(owing) * rate < 0.5f) return shown / rate;
    seconds = shown / rate + owing; owing = 0;
    return seconds;
}

/* On an Apple TV, iPhone or iPad the home screen can take over at any time, and drawing behind it is forbidden. */
static SDL_AtomicInt away, was_away;
extern void stay_a_while(void), stay_no_more(void);     /* stay_apple.m */
static bool SDLCALL leaving(void* user, SDL_Event* e) {
    if (e->type == SDL_EVENT_WILL_ENTER_BACKGROUND) { SDL_SetAtomicInt(&away, 1); SDL_SetAtomicInt(&was_away, 1);
#if defined(SDL_PLATFORM_IOS) && !defined(SDL_PLATFORM_TVOS)
        if (net_wants_reply()) stay_a_while();
#endif
    }
    if (e->type == SDL_EVENT_DID_ENTER_FOREGROUND) {
        SDL_SetAtomicInt(&away, 0);
#if defined(SDL_PLATFORM_IOS) && !defined(SDL_PLATFORM_TVOS)
        stay_no_more();
#endif
    }
    return true;
}

/* For tests, without a window. MKD_AGREE=1 prints after each tick what two players' games must agree on. MKD_BACK=7 (or 7,1000: from that tick on) does what online
   play does after a wrong guess: every fifteen ticks it goes back seven, plays them with other buttons, goes back again and plays them right. */
static void test_agree(int tick) { unsigned int a[3]; agree(a); printf("A %d %08x %08x %08x\n", tick, a[0], a[1], a[2]); }
static unsigned int pressed[2][256];     /* what the last ticks were played with */
static void test_step(int tick, unsigned int other) {
    for (int p = 0; p < 2; p++) fight_buttons(p, other ? other << p : pressed[p][tick & 255]);
    fight_step(); moved_on();
}
static void test_back(int now, int ticks) {
    static Uint64 spent; static int times;
    static int from; if (from == 0) { const char* comma = strchr(getenv("MKD_BACK"), ','); from = comma ? atoi(comma + 1) : 200; }
    if (now < from || now % 15) return;
    for (int again = 0; again < 2; again++) {
        Uint64 t = SDL_GetTicksNS();
        if (!rewind_back(ticks)) { printf("cannot go back from %d\n", now); return; }
        spent += SDL_GetTicksNS() - t; times++;
        sound_back(); renderer_went_back();
        for (int i = now - ticks; i < now; i++) { if (i > now - ticks) rewind_mark(); test_step(i, again ? 0 : 0x1000u << (i / 3 & 3) | 1u << (i / 5 & 7)); sound_ticked(); }
        if (again) sound_settled();         /* in between is not heard */
    }
    if (times % 80 == 0) printf("going back takes %.2f ms\n", spent / 1e6 / times);
}

static int sent_afresh;     /* another screen came up: the renderer must forget */
static int pointed_place[2] = {-1, -1};
int online_pointed(int pad) { return online_on() && (pad == 0 || pad == 1) ? pointed_place[pad] : -1; }
void online_tick(const unsigned int buttons[2]) {
    for (int p = 0; p < 2; p++) {
        int place = (buttons[p] & ONLINE_PLACE) == ONLINE_PLACE;
        pointed_place[p] = place ? (int)(buttons[p] & 0xFFF) : -1;
        fight_buttons(p, place ? 0 : buttons[p]);
    }
    pointer_ticks_online();
    fight_step();
    if (moved_on()) sent_afresh = 1;
}
/* MKD_HOST=0, 1 or 2 waits for another player as soon as the main menu is there, for versus, Puzzle or Chess, and prints an invite; 3 opens a room for Motor Kombat;
   MKD_JOIN=invite, or MKD_JOIN=lan for the first one on the local network. MKD_LINE makes the line between them worse (net.c).
   MKD_TAILNET=only: they meet over the built-in Tailscale and no other way. */
static int asked_at_start;
static void online_begin(void) {
    static int begun;
    const char *host = getenv("MKD_HOST"), *to = getenv("MKD_JOIN"), *name = getenv("MKD_NAME");
    char address[NET_WAYS][16] = {{0}}, code[NET_CODE];
    if (begun++) return;
    if (getenv("MKD_REPLAY")) { asked_at_start = online_again(getenv("MKD_REPLAY")); if (!asked_at_start) fprintf(stderr, "that is no match to play again\n"); return; }
    if (host == 0 && to == 0) return;
    asked_at_start = 1;
    int only = getenv("MKD_TAILNET") && !strcmp(getenv("MKD_TAILNET"), "only");
    if (getenv("MKD_CENTER")) {       /* center.c: as if Game Center had connected the two */
        if (host) center_invite(); else center_accept();
        center_found();
        if (host) online_host_center(SDL_clamp(atoi(host), 0, ONLINE_MODES - 1), name); else online_join_center(name);
        return;
    }
    if (only) { tailnet_start(1); for (int i = 0; i < 1500 && tailnet_state() != TAILNET_ON; i++) { SDL_Delay(20); tailnet_step(); } }
    if (host && atoi(host) == ONLINE_RACE ? !motornet_host(name) : host ? !online_host(SDL_clamp(atoi(host), 0, ONLINE_MODES - 1), name) : !online_join(strcmp(to, "lan") ? to : 0, name)) { fprintf(stderr, "%s\n", online_said()); return; }
    if (host && getenv("MKD_AT_ADDRESS")) SDL_strlcpy(address[0], getenv("MKD_AT_ADDRESS"), 16);
    if (host && only && !tailnet_address(address[0])) { fprintf(stderr, "Tailscale is not on\n"); return; }
    if (host && (address[0][0] ? net_invite((const char(*)[16])address, code) : online_invite(code))) printf("invite: %s\n", code), fflush(stdout);
}

enum { MOST_LINES = 1440, FEW_LINES = 750 };      /* on an iPad; on an old iPhone */
/* How old an iPhone or iPad is: 2 with a chip up to the A11 (iPhone 6s to X), which gets a plainer picture; 1 with an A12 or A13, which only
   gets fewer lines where it is late; 0 for all others. For tests, MKD_WEAK. */
static int weak;
int own_clock;      /* pictures are not held back for the screen (renderer.c) */
#ifdef __ANDROID__
static const char* slow_mark(void) {
    static char path[1024];
    if (*path == 0) SDL_snprintf(path, sizeof path, "%s/slow", SDL_GetAndroidInternalStoragePath());
    return path;
}
#endif
static int how_weak(void) {
    if (getenv("MKD_WEAK")) return atoi(getenv("MKD_WEAK"));
#if defined(MKD_PHONE) && defined(__APPLE__)
    static const struct { const char* name; int plain, late; } kinds[] = {{"iPhone", 10, 12}, {"iPad", 7, 12}, {"iPod", 9, 9}};
    char model[64] = ""; size_t size = sizeof model; int number = 0;
    if (sysctlbyname("hw.machine", model, &size, 0, 0)) return 0;
    for (int i = 0; i < 3; i++) {
        size_t n = strlen(kinds[i].name);
        if (strncmp(model, kinds[i].name, n) || sscanf(model + n, "%d,", &number) != 1) continue;
        return number <= kinds[i].plain ? 2 : number <= kinds[i].late;
    }
#elif defined(__ANDROID__)
    return SDL_GetPathInfo(slow_mark(), 0) ? 2 : 1;       /* too many kinds to list; a slow one is found out by playing */
#endif
    return 0;
}
void device_too_slow(void) {
#ifdef __ANDROID__
    if (weak == 1 && !getenv("MKD_WEAK") && SDL_SaveFile(slow_mark(), "", 0)) printf("too slow: a plainer picture from the next start on\n");
#endif
}
int deep_blacks;        /* asked for at the start; else the Video page says */
float hdr_asked;        /* and for HDR, how strong */
int crt_asked = -1;     /* the same for the CRT look, in percent */
int filter_asked;       /* the same for the texture filter */
int filter_at_first = !ON_TV, crt_at_first = ON_TV ? 0 : 2;    /* until someone chooses; what they cost an Apple TV is not measured yet */
int finishers_go_dark = 1;       /* the arena darkens during a finishing move, as on the consoles; 0 leaves it lit */

static int go_to(const char* folder) {      /* SDL tells folders in UTF-8, which Windows' chdir does not take: a name with an accent would not be found */
#ifdef _WIN32
    wchar_t* w = (wchar_t*)SDL_iconv_string("UTF-16LE", "UTF-8", folder, SDL_strlen(folder) + 1);
    int failed = w == 0 || _wchdir(w);
    SDL_free(w);
    return failed;
#else
    return chdir(folder);
#endif
}

int main(int argc, char** argv) {
#ifdef __ANDROID__
    android_start();
#elif defined(SDL_PLATFORM_TVOS) || defined(SDL_PLATFORM_IOS) || defined(MKD_ICLOUD)      /* an app, with its data inside */
    if (go_to(SDL_GetBasePath())) fprintf(stderr, "cannot reach the app's files\n");
#else
    char beside[1024];                 /* its own data, whatever folder it is started from */
    SDL_snprintf(beside, sizeof beside, "%sdata/gameart.ssf", SDL_GetBasePath() ? SDL_GetBasePath() : "");
    if (SDL_GetBasePath() && SDL_GetPathInfo(beside, 0) && go_to(SDL_GetBasePath())) fprintf(stderr, "cannot reach the game's files\n");
#endif
    if (ON_PHONE) {
        SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");        /* touch.c does it better */
        SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
        SDL_SetHint(SDL_HINT_IOS_HIDE_HOME_INDICATOR, "2");        /* a swipe from the lower edge only counts the second time: thumbs are there in a fight */
    }
    int sized = 0;
    if ((weak = how_weak()) > 1) { extern void settings_for_weak(void); settings_for_weak(); renderer_light(); filter_at_first = crt_at_first = 0; }
    setvbuf(stdout, 0, _IOLBF, 0);
    const char *made_mouse = 0, *made_remote = 0, *made_pad[4] = {0}, *made_keys = 0;
    int window_test = 0, filter = filter_at_first, turn_every = getenv("MKD_TURN") ? atoi(getenv("MKD_TURN")) : 0;
    const char *file = 0, *shot = 0, *dump = 0, *view = 0, *arena = 0, *stance = 0, *second = 0, *second_stance = 0;
    const char *one = 0, *two = 0, *input[2] = {0, 0}, *more_input[2] = {0, 0};
    int looks[2] = {0, 0}, hard = 2, report = 0, practice = 0, computer = 0, select = 0, begin = 1;
    int dump_which = 0, palette = 0, second_palette = 0;
    float second_frame = -1;
    int w = 1920, h = 1080, bench = 0, before = 0, draw_from = 0, every = 0;
    float frame = -1, vp[4][4];
    for (int i = 1; i < argc; i++) {
    setvbuf(stdout, 0, _IOLBF, 0);
        const char* v = i + 1 < argc ? argv[i + 1] : "0";
        if (!strcmp(argv[i], "--fight") && i + 2 < argc) { one = argv[++i]; two = argv[++i]; continue; }
        else if (!strcmp(argv[i], "--select")) { select = 1; begin = 2; continue; }        /* against the computer */
        else if (!strcmp(argv[i], "--versus")) { select = 1; begin = 3; continue; }        /* two people */
        else if (!strcmp(argv[i], "--screen")) { select = 1; begin = atoi(v); }
        else if (!strcmp(argv[i], "--mode")) { select = 1; begin = 0; if (!shortcut_take(v)) { fprintf(stderr, "no such mode: %s\n", v); return 2; } }      /* as from an Apple TV's Top Shelf */
        else if (!strcmp(argv[i], "--alone")) alone = atof(v);              /* for tools/stage_pictures.py too */
        else if (!strcmp(argv[i], "--practice")) { practice = 1; continue; }
        else if (!strcmp(argv[i], "--fatality")) { extern int native_training; practice = native_training = 1; continue; }
        else if (!strcmp(argv[i], "--empty")) { empty = 1; continue; }        /* only the arena, for its picture (tools/stage_pictures.py) */
        else if (!strcmp(argv[i], "--lit-finishers")) { finishers_go_dark = 0; continue; }
        else if (!strcmp(argv[i], "--deep-blacks")) { renderer_deep_blacks(deep_blacks = 1); continue; }
        else if (!strcmp(argv[i], "--crt")) renderer_crt((crt_asked = atoi(v)) / 100.0f);
        else if (!strcmp(argv[i], "--texture-filter")) { filter_asked = 1; filter = atoi(v) != 0; }
        else if (!strcmp(argv[i], "--looks")) sscanf(v, "%d,%d", &looks[0], &looks[1]);
        else if (!strcmp(argv[i], "--input")) input[0] = v;
        else if (!strcmp(argv[i], "--input2")) input[1] = v;
        else if (!strcmp(argv[i], "--input3")) more_input[0] = v;
        else if (!strcmp(argv[i], "--input4")) more_input[1] = v;
        else if (!strcmp(argv[i], "--cpu")) computer = atoi(v);
        else if (!strcmp(argv[i], "--skill")) hard = atoi(v);
        else if (!strcmp(argv[i], "--report")) report = atoi(v);
        else if (!strcmp(argv[i], "--hdr")) renderer_hdr(hdr_asked = atof(v));
        else if (!strcmp(argv[i], "--shot")) shot = v;
        else if (!strcmp(argv[i], "--every")) every = atoi(v);
        else if (!strcmp(argv[i], "--window-test")) window_test = atoi(v);
        else if (!strcmp(argv[i], "--made-pad")) made_pad[0] = v;
        else if (!strcmp(argv[i], "--made-pad2")) made_pad[1] = v;
        else if (!strcmp(argv[i], "--made-pad3")) made_pad[2] = v;
        else if (!strcmp(argv[i], "--made-pad4")) made_pad[3] = v;
        else if (!strcmp(argv[i], "--made-keys")) made_keys = v;
        else if (!strcmp(argv[i], "--made-mouse")) made_mouse = v;
        else if (!strcmp(argv[i], "--made-remote")) made_remote = v;
        else if (!strcmp(argv[i], "--frame")) frame = atof(v);
        else if (!strcmp(argv[i], "--size")) sized = sscanf(v, "%dx%d", &w, &h);
        else if (!strcmp(argv[i], "--turn")) turn = atof(v);
        else if (!strcmp(argv[i], "--pitch")) pitch = atof(v);
        else if (!strcmp(argv[i], "--distance")) distance = atof(v);
        else if (!strcmp(argv[i], "--height")) aim_height = atof(v);
        else if (!strcmp(argv[i], "--fov")) fov = atof(v);
        else if (!strcmp(argv[i], "--view")) view = v;
        else if (!strcmp(argv[i], "--arena")) arena = v;
        else if (!strcmp(argv[i], "--stance")) stance = v;
        else if (!strcmp(argv[i], "--second")) second = v;
        else if (!strcmp(argv[i], "--palette")) palette = atoi(v);
        else if (!strcmp(argv[i], "--second-palette")) second_palette = atoi(v);
        else if (!strcmp(argv[i], "--second-stance")) second_stance = v;
        else if (!strcmp(argv[i], "--second-frame")) second_frame = atof(v);
        else if (!strcmp(argv[i], "--dump-second")) dump = v, dump_which = 1;
        else if (!strcmp(argv[i], "--dump")) dump = v;
        else if (!strcmp(argv[i], "--run")) before = atoi(v);
        else if (!strcmp(argv[i], "--draw-from")) draw_from = atoi(v);
        else if (!strcmp(argv[i], "--bench")) bench = atoi(v);
        else { file = argv[i]; continue; }
        i++;
    }
    if (ON_TV && !sized && SDL_Init(SDL_INIT_VIDEO)) {       /* as fine as the television: 4K or 1080p */
        const SDL_DisplayMode* m = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
        if (m && m->w * m->pixel_density > 1920) w = 3840, h = 2160;
    }
    if (ON_PHONE && !sized && SDL_Init(SDL_INIT_VIDEO)) {        /* the screen's own shape, lying down; more lines than MOST_LINES would only cost battery */
        const SDL_DisplayMode* m = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
        if (m && m->w && m->h) {
            float wide = SDL_max(m->w, m->h) * m->pixel_density, high = SDL_min(m->w, m->h) * m->pixel_density, k = SDL_min(1, (weak > 1 ? FEW_LINES : MOST_LINES) / high);
            w = (int)(wide * k / 2 + 0.5f) * 2; h = (int)(high * k / 2 + 0.5f) * 2;
        }
    }
    if (IN_APP && shot && *shot != '/') {        /* an app cannot write next to itself there */
        static char inside[1024];
        snprintf(inside, sizeof inside, "%s/%s", getenv("TMPDIR"), shot); shot = inside;
    }
    if (!IN_APP && !shot && !bench && !window_test && !dump && getenv("SDL_AUDIODRIVER") && !strcmp(getenv("SDL_AUDIODRIVER"), "dummy")) {
        fprintf(stderr, "a silent test must not open a window: give --shot or --window-test\n"); return 2;
    }
    if (one == 0 && !file && !second && !select) { select = 1; begin = 0; }      /* just the game */
    if (!file) file = "data/scorpion.ssf";
    renderer_filter(filter);
    fighting = one != 0 || select;
    if (fighting) { if (!engine_start()) return 1; if (!IN_APP && (!shot || getenv("MKD_CURSOR"))) load_pointer(); screen_shape((float)w / h); fight_prepare(shot || bench || window_test ? 1 : (unsigned int)time(0)); }
    if (!fighting && !stage_start(file, stance, palette)) return 1;
    if (!fighting && second && !stage_start(second, second_stance, second_palette)) return 1;
    SceneLights* lights = stage_lights();
    if (one && !arena && !select) arena = "data/skytemple.ssf";     /* a fight needs somewhere to stand */
    if (select) { menus = 1; save_open(!shot && !bench && !window_test); flow_start(begin); moved_on(); arena = 0; }
    if (arena && !arena_load(arena, lights)) return 1;
    in_arena = arena != 0 || select;
    if (fighting && !select) computer_skill(hard);
    if (fighting && !select && !fight_start(one, two, looks[0], looks[1], practice, computer)) return 1;
    if (view && !load_view(view, vp, lights)) { fprintf(stderr, "cannot read %s\n", view); return 1; }
    int model_count;
    SceneModel** models = scene(&model_count);
    if (every && !draw_from) draw_from = 1;
    if (draw_from && !renderer_start(w, h, 0)) return 1;
    int back = getenv("MKD_BACK") ? atoi(getenv("MKD_BACK")) : 0, agreeing = getenv("MKD_AGREE") != 0;
    if (back) rewind_start();
    if (back || agreeing) sound_by_ticks(1);
    if (fighting) online_begin();
    for (int i = 0; fighting && i < before; i++) {
        if (online_busy() || motornet_on() || getenv("MKD_PACED")) {        /* at the real speed, as there is another computer */
            static Uint64 due; if (due == 0) due = net_ns();
            due += getenv("MKD_REPLAY") ? 0 : 16666667; while (due > net_ns() + 200000) SDL_DelayNS(100000); if (due + 100000000 < net_ns()) due = net_ns();
            if (motornet_on()) { if (i % 600 == 599) motornet_report(); goto alone; }
            if (!online_on()) { online_wait(); if (asked_at_start && !motornet_on()) { i--; continue; } if (online_on()) { i--; continue; } goto alone; }
            int made = made_pad[0] || made_keys;
            if (made) made_step(made_pad, made_keys, i);
            static int clicked = -1; unsigned int clicks = made_mouse && clicked != i ? scripted_mouse(made_mouse, i) : 0; clicked = i;       /* once, however long this tick waits */
            if (!online_step(clicks | scripted(input[0], i) | (made ? input_buttons(0) | input_buttons(1) : 0))) { i--; if (!online_on()) { printf("%s\n", online_said()); if (asked_at_start && !getenv("MKD_STAY")) break; } continue; }
            if (i % 600 == 599) online_report();
            input_feel(); if (getenv("MKD_WAV")) sound_tick(0);
            goto stepped;
        }
    alone:
        if (back) { test_back(i, back); static Uint64 t; t -= SDL_GetTicksNS(); rewind_mark(); t += SDL_GetTicksNS(); if (i % 600 == 599) printf("noting a tick takes %.2f ms\n", t / 1e6 / (i + 1)); }
        unsigned int clicks = scripted_mouse(made_mouse, i) | scripted_remote(made_remote, i);
        int made = made_pad[0] || made_pad[1] || made_keys;
        if (made) {
            made_step(made_pad, made_keys, i);
            if (input_lost()) { printf("a controller is gone in tick %d\n", i); if (fight_person() >= 0) pause_soon(); }
        }
        for (int p = 2; p < 4; p++) fight_buttons(p, scripted(more_input[p - 2], i) | (made ? input_buttons(p) : 0));
        for (int p = 0; p < 2; p++) fight_buttons(p, pressed[p][i & 255] = scripted(input[p], i) | (made ? input_buttons(p) | pause_press(p) : 0) | (p == pointer_pad() ? clicks : 0));
        ticks_done = i; fight_step(); input_feel(); pause_step(); if (moved_on() && draw_from) renderer_forget(); sound_tick(0);
        if (quitting) { printf("quit in tick %d\n", i); return 0; }
        if (back || agreeing) sound_ticked();
    stepped:
        if (sent_afresh && draw_from) renderer_forget(); sent_afresh = 0;
        if (agreeing) test_agree(i);
        if (in_arena) arena_update(eye_matrix);
        if (in_arena && getenv("MKD_BLOCKED") && i % atoi(getenv("MKD_BLOCKED")) == 0) { extern void arena_blocked(int); arena_blocked(i); }
        if (report && i % report == 0) fight_report(i);
        if (turn_every && draw_from && i > draw_from && i % turn_every == 0) filter_turn();
        if (draw_from && getenv("MKD_RESIZE")) { int at = 0; float shape = 0; sscanf(getenv("MKD_RESIZE"), "%d,%f", &at, &shape); if (i == at) renderer_resize(shape); }      /* for tests: as if the window changed */
        if (draw_from && i >= draw_from && i + 1 < before && (!every || i % every == 0)) {       /* as in play: a picture for every tick */
            game_views(vp, lights);
            if (in_arena) arena_camera(eye_matrix);
            if (in_arena) arena_update(eye_matrix);
            models = scene(&model_count);
            sprites_gather();
            renderer_draw(models, model_count, lights, vp);
            if (shot && every) {
                char name[512];
                snprintf(name, sizeof name, "%.*s-%06d.png", (int)strlen(shot) - 4, shot, i);
                renderer_save(name);
            }
            if (shot && getenv("MKD_SHOTS")) {      /* pictures of a finishing move, that many ticks apart */
                extern int finishing_since, exec_tick_ctr;
                int since = exec_tick_ctr - finishing_since, every = atoi(getenv("MKD_SHOTS"));
                static int match, last;
                char name[512];
                if (finishing_since && since < last) match++;
                if (finishing_since) last = since;
                snprintf(name, sizeof name, "%.*s%s%.*d-%04d.png", (int)strlen(shot) - 4, shot, match ? "-m" : "", match != 0, match, since);
                if (finishing_since && since % every == 0) renderer_save(name);
            }
        }
    }
    sound_tick(1);
    if (fighting && getenv("MKD_WALLS")) fight_walls();
    if (getenv("MKD_END")) arena_state();     /* every part as it is at the end */
    if (fighting) { before = 0; models = scene(&model_count); }
    if (fighting && getenv("MKD_CEILING")) { extern void arena_ceilings(void); arena_ceilings(); }
    if (getenv("MKD_LIGHTS")) { for (int i = 0; i < 2; i++) printf("scenery light %g %g %g from %g %g %g\n", lights->scenery_color[i][0], lights->scenery_color[i][1], lights->scenery_color[i][2], lights->scenery_dir[i][0], lights->scenery_dir[i][1], lights->scenery_dir[i][2]);
        printf("scenery all round %g %g %g fog %g %g %g %g from %g to %g back %g %g %g\n", lights->scenery_ambient[0], lights->scenery_ambient[1], lights->scenery_ambient[2], lights->fog[0], lights->fog[1], lights->fog[2], lights->fog[3], lights->fog_from, lights->fog_to, lights->back[0], lights->back[1], lights->back[2]); }
    if (getenv("MKD_LIGHTS")) for (int i = 0; i < 2; i++) printf("light %g %g %g from %g %g %g, all round %g %g %g\n", lights->color[i][0], lights->color[i][1], lights->color[i][2], lights->dir[i][0], lights->dir[i][1], lights->dir[i][2], lights->ambient[0], lights->ambient[1], lights->ambient[2]);
    if (dump) return !stage_dump(dump_which, dump);
    if (!IN_APP) SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");      /* a controller plays on while another window is in front; so does a test, whose hidden window never is */
    if (!draw_from && !renderer_start(w, h, window_test && !IN_APP && !getenv("MKD_SHOWN") ? 2 : !shot && !bench)) return 1;
    if (fighting) game_views(vp, lights); else if (!view) camera(vp, lights);
    if (in_arena) arena_camera(eye_matrix);
    if (frame >= 0) stage_play(2, frame, second_frame);
    if (fighting) sprites_gather();     /* models on the flat screens show from the second picture on */
    if (in_arena) arena_update(eye_matrix);
    for (int i = 0; i < before; i++) { stage_step(1); if (in_arena) arena_update(eye_matrix); }
    if (fighting) sprites_gather();
    if (empty || alone >= 0) sprites_clear(1);
    if (alone >= 0) models = scene(&model_count);
    if (shot) {
        renderer_draw(models, model_count, lights, vp);
        if (!renderer_save(shot)) return 1;
    }
    if (bench) {
        Uint64 t = SDL_GetTicksNS();
        for (int i = 0; i < bench; i++) { if (!fighting) stage_step(1); if (in_arena) arena_update(eye_matrix); }
        printf("animation and arena: %.3f ms a frame\n", (SDL_GetTicksNS() - t) / 1e6 / bench);
        printf("drawing %dx%d, 4x edge smoothing: %.3f ms a frame\n", w, h, renderer_gpu_ms(bench, models, model_count, lights, vp));
    }
    if (!shot && !bench) {
        if (IN_APP) SDL_AddEventWatch(leaving, 0);
        cursor_show();
        if (fighting) sound_start();
        Uint64 last = SDL_GetTicksNS();
        int ticks = 0, pictures = 0, late = 0, drawn = 0, uneven = 0, moved = 1;
        float longest = 0, spent[3] = {0}, most[3] = {0};
        if (!window_test || getenv("MKD_CENTER")) center_start(0);        /* at the start, because an invitation may be what started the game */
        for (int run = 1; run;) {
            SDL_Event e;
            if (window_test) { static int last_turn; if (turn_every && ticks / turn_every > last_turn) { last_turn = ticks / turn_every; filter_turn(); } pretend(made_pad, made_keys, ticks); if (ticks >= window_test) run = 0; }
            while (SDL_PollEvent(&e)) {
                if (renderer_whole_event(&e)) continue;
                if (!SIMULATED || e.type != SDL_EVENT_GAMEPAD_ADDED || getenv("MKD_PAD")) input_event(&e, ON_TV);
                point(&e);
#ifdef MKD_PHONE
                touch_event(&e, SDL_GetWindowFromEvent(&e));
                if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.scancode == SDL_SCANCODE_AC_BACK) touch_back();
#endif
                if (IN_APP && e.type == SDL_EVENT_DROP_FILE && e.drop.data && shortcut_take(e.drop.data)) pausing = 0;      /* an address from the Top Shelf */
                if (e.type == SDL_EVENT_QUIT || (!fighting && e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE)) run = 0;       /* in the game, Escape goes back or pauses */
                if (e.type == SDL_EVENT_MOUSE_MOTION && (e.motion.state & SDL_BUTTON_LMASK)) {
                    turn += e.motion.xrel * 0.4f;
                    pitch = SDL_clamp(pitch - e.motion.yrel * 0.3f, -80, 80);
                }
                if (e.type == SDL_EVENT_MOUSE_WHEEL) distance = SDL_clamp(distance * (1 - e.wheel.y * 0.05f), 0.8f, 12);
            }
            if (SDL_GetAtomicInt(&away)) { net_away(); SDL_WaitEventTimeout(0, 100); last = SDL_GetTicksNS(); continue; }
            if (SDL_SetAtomicInt(&was_away, 0) && fighting) pause_soon();      /* come back to a paused fight */
            Uint64 beat = 0;
#ifdef __ANDROID__
            if (own_clock) beat = android_beat();
#endif
            Uint64 now = SDL_GetTicksNS(), stepped, gathered;
            float step = SDL_min(steady((beat ? beat : now - last) / 1e9f) * 60, 4);
            if (window_test && ticks > 60) { float ms = (now - last) / 1e6f; if (!own_clock || moved) { pictures++; late += own_clock ? moved > 1 : ms > 25; uneven += moved != 1; } longest = SDL_max(longest, ms); }
            float since_last = (now - last) / 1e6f; static float ours; last = now; int jumped = moved; moved = ticks;
            if (since_last > 20 && getenv("MKD_LATE")) { extern int exec_tick_ctr; printf("late at tick %d: %.1f ms, %.1f of them the game\n", exec_tick_ctr, since_last, ours); }      /* for tests */
            if (((ON_TV || weak) && !sized) || getenv("MKD_EASE")) { extern int mode_of_play; if (fighting && !(own_clock && jumped == 0)) ease_step(arena_place() * 31 + mode_of_play, own_clock && jumped > 1 ? 34 : since_last, weak ? ours / 2 : ours); }
            if (fighting) {
                static float owed;
                if (online_busy() && !online_on()) online_wait();
                static int told; if (!center_invited()) told = 0; else if (!told && !online_busy()) { told = 1; if (!flow_at_lobby()) { shortcut_take("online"); pausing = 0; } }      /* the player accepted a friend's invitation: to the page that answers it */
                for (owed += step; owed >= 0.999f && !quitting; owed -= 1) {
                    if (online_on()) {
                        touched();
                        unsigned int clicks = made_mouse ? scripted_mouse(made_mouse, ticks) : mouse_buttons();
                        screen_touch(touch_shown() || getenv("MKD_TOUCH"));
                        input_step(1);
                        if (clicks) input_used(ON_PHONE && input_pads() == 0 ? LOOK_TOUCH : LOOK_KEYS);
                        if (!online_step(clicks | (window_test ? scripted(input[0], ticks) : 0) | input_buttons(0) | input_buttons(1) | (made_remote ? scripted_remote(made_remote, ticks) : remote_buttons()))) { if (online_on()) { owed = 0; break; } continue; }
                        if (sent_afresh) renderer_forget(); sent_afresh = 0;
                        input_feel();
                        ticks_done = ++ticks;
                        continue;
                    }
                    touched();      /* first, as it moves the mouse */
                    unsigned int clicks = made_mouse ? scripted_mouse(made_mouse, ticks) : mouse_buttons(), remote_now = made_remote ? scripted_remote(made_remote, ticks) : remote_buttons();
                    screen_touch(touch_shown() || getenv("MKD_TOUCH"));
                    input_step(0);
                    if (!input_remote_may(pointer_pad())) remote_now = 0;
                    if (input_lost() && fight_person() >= 0) pause_soon();        /* its battery is empty: pause, and any other can go on */
                    if (clicks) input_used(ON_PHONE && input_pads() == 0 ? LOOK_TOUCH : LOOK_KEYS); if (remote_now) input_used(LOOK_REMOTE);
                    for (int i = 0; i < 4; i++) fight_buttons(i, (i == pointer_pad() ? clicks : 0) | input_buttons(i) | (i == pointer_pad() ? remote_now : 0) | pause_press(i));
                    fight_step();
                    input_feel();
                    pause_step();
                    if (moved_on()) renderer_forget();
                    ticks_done = ++ticks;
                    if (report && ticks % report == 0) fight_report(ticks);
                }
            } else if (step > 0) stage_step(step);
            if (quitting) break;
            if (fighting) input_lights();
            if (fighting) show_mouse();
            stepped = SDL_GetTicksNS(); moved = ticks - moved;
            if (ON_PHONE && fighting && moved == 0) { if (!beat) SDL_DelayNS(1500000); continue; }      /* a screen with 120 pictures a second would show each one twice, for twice the heat */
            if (!ON_TV) renderer_follow_window();
            if (fighting) game_views(vp, lights); else if (!view) camera(vp, lights);
            if (in_arena) arena_camera(eye_matrix);
            if (in_arena) arena_update(eye_matrix);
            models = scene(&model_count);
            if (fighting) sprites_gather();
            gathered = SDL_GetTicksNS(); ours = (gathered - now) / 1e6f;
            renderer_draw(models, model_count, lights, vp);
            if (window_test && ticks > 60) {
                drawn++;
                float ms[3] = {(stepped - now) / 1e6f, (gathered - stepped) / 1e6f, (SDL_GetTicksNS() - gathered) / 1e6f};
                for (int i = 0; i < 3; i++) { spent[i] += ms[i]; most[i] = SDL_max(most[i], ms[i]); }
            }
        }
        if (window_test && getenv("MKD_LAST")) renderer_save(getenv("MKD_LAST"));       /* the last picture of the test */
        if (window_test && online_on()) online_report();
        if (window_test) printf("%d pictures in %d ticks, %d late, the longest took %.1f ms; %d did not move the game by one tick\n", pictures, ticks - 60, late, longest, uneven);
        if (window_test) printf("%d were drawn\n", drawn);       /* a phone goes round without drawing while the game has not moved, and those are in the number above */
        if (window_test && pictures) printf("the game %.2f ms (most %.1f), gathering %.2f (%.1f), drawing with waiting %.2f (%.1f)\n", spent[0] / pictures, most[0], spent[1] / pictures, most[1], spent[2] / pictures, most[2]);
#if defined(SDL_PLATFORM_TVOS) || defined(SDL_PLATFORM_IOS)
        if (window_test) printf("%dx%d, %zu MB left\n", renderer_width(), renderer_height(), os_proc_available_memory() >> 20);
#elif defined(__ANDROID__)
        if (window_test) printf("%dx%d, %d MB left\n", renderer_width(), renderer_height(), android_left());
#endif
    }
    if (window_test) motornet_report();
    online_end();       /* the other player is told */
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    renderer_stop();
    if (IN_APP) exit(0);      /* SDL would leave an empty app running there */
    return 0;
}
