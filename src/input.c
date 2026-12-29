/* What the players press. In the menus no device belongs to anybody. When a match for more than one is chosen, the device that chose it is
   player one's, and the next that presses Start is player two's; whatever has not joined does nothing. They keep their places until the main
   menu. Where only one person plays, every device is his. The keyboard is one player's, and the mouse goes with it.
   In play the buttons do what the players chose on the controls page (controls.c): each gamepad that says which one it is keeps its own
   buttons, all others share a set. In menus they always do the same, so that no choice there can lock anybody out. The game itself keeps
   the original controller's buttons and never learns of any of this, which also keeps two computers in step online. */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "online.h"
#include "host_data.h"
#include "haptics.h"
#include "input.h"
#include "input_host.h"
#include "savefile.h"
#include "scene.h"

/* How far a stick counts as a direction: 48 of 127, as in the original, which makes all eight directions equally wide. What is pressed
   stays so until it is clearly let go; a thumb that rests just at the edge would press again and again, and two presses are a dash. */
enum { MOST_PADS = 8, STICK = 12386, STICK_GONE = 9500, TRIGGER = 8000, TRIGGER_GONE = 5000, IDLE = 120 };
static const unsigned int bits[KEY_DOES] = {PAD_1, PAD_2, PAD_3, PAD_4, PAD_BLOCK, PAD_STYLE, PAD_THROW, PAD_ITEM, PAD_UP, PAD_DOWN, PAD_LEFT, PAD_RIGHT,
    PAD_LOOK_UP, PAD_LOOK_DOWN, PAD_LOOK_LEFT, PAD_LOOK_RIGHT};
static const int usual_pad[PAD_DOES] = {CONTROL_WEST, CONTROL_NORTH, CONTROL_SOUTH, CONTROL_EAST, CONTROL_R2, CONTROL_L1, CONTROL_R1, CONTROL_L2};
/* the keys of Mortal Kombat 9 on the PC; its key to change partners picks up weapons here */
static const int usual_keys[KEY_DOES] = {SDL_SCANCODE_T, SDL_SCANCODE_U, SDL_SCANCODE_G, SDL_SCANCODE_J, SDL_SCANCODE_SPACE, SDL_SCANCODE_LSHIFT, SDL_SCANCODE_LCTRL, SDL_SCANCODE_TAB,
    SDL_SCANCODE_W, SDL_SCANCODE_S, SDL_SCANCODE_A, SDL_SCANCODE_D, SDL_SCANCODE_R, SDL_SCANCODE_F, SDL_SCANCODE_Q, SDL_SCANCODE_E};

/* the usual keys of the first version of the controls page */
static const int first_keys[PAD_DOES] = {SDL_SCANCODE_J, SDL_SCANCODE_I, SDL_SCANCODE_K, SDL_SCANCODE_L, SDL_SCANCODE_SPACE, SDL_SCANCODE_U, SDL_SCANCODE_O, SDL_SCANCODE_Y};

/* ---- what the players chose, kept on this device alone: another one has other gamepads ---- */

enum { NO_VIBRATION = 1, NO_LIGHT = 2, PLAIN_RUMBLE = 4, OWN = 16 };
typedef struct Layout { Sint32 bound[PAD_DOES], still /* NO_… */; } Layout;
static struct Chosen {
    char mark[4]; Uint32 count;
    Layout pads; Sint32 keys[KEY_DOES];
    struct { Uint32 id[2], used; Layout as; } own[OWN];      /* of single gamepads, once something was changed for them; `used` tells which was longest ago */
} chosen;
struct First { char mark[4]; Sint32 bound[3][KEY_DOES], still[2]; };        /* before, there was one for each player's gamepad */
static int ready;
static void usual_layout(Layout* l) { memcpy(l->bound, usual_pad, sizeof usual_pad); }
static int differ(const Sint32* b, int n, int most) { for (int i = 0; i < n; i++) { if (b[i] < 0 || b[i] >= most) return 0; for (int k = 0; k < i; k++) if (b[k] == b[i]) return 0; } return 1; }
static int good(const struct Chosen* c) {
    if (memcmp(c->mark, "MKC2", 4) || !differ(c->pads.bound, PAD_DOES, CONTROLS) || !differ(c->keys, KEY_DOES, SDL_SCANCODE_COUNT)) return 0;
    for (int i = 0; i < OWN; i++) if ((c->own[i].id[0] | c->own[i].id[1]) && !differ(c->own[i].as.bound, PAD_DOES, CONTROLS)) return 0;
    return 1;
}
static void prepare(void) {
    size_t n = 0;
    if (ready) return;
    ready = 1;
    memcpy(chosen.mark, "MKC2", 4); usual_layout(&chosen.pads); memcpy(chosen.keys, usual_keys, sizeof usual_keys);
    void* kept = save_beside_read("controls", &n);
    const struct First* f = kept;
    if (kept && n == sizeof chosen && good(kept)) chosen = *(struct Chosen*)kept;
    else if (kept && n == sizeof *f && !memcmp(f->mark, "MKC1", 4) && differ(f->bound[0], PAD_DOES, CONTROLS) && differ(f->bound[2], KEY_DOES, SDL_SCANCODE_COUNT)) {
        int same = 1;           /* nobody chose these: they were only saved along with something else */
        for (int i = 0; i < KEY_DOES; i++) same &= f->bound[2][i] == (i < PAD_DOES ? first_keys[i] : usual_keys[i]);
        if (!same) memcpy(chosen.keys, f->bound[2], sizeof chosen.keys);
        memcpy(chosen.pads.bound, f->bound[0], sizeof chosen.pads.bound); chosen.pads.still = f->still[0];
    }
    SDL_free(kept);
}
static void keep(void) { save_beside_write("controls", &chosen, sizeof chosen); }

/* ---- the devices ---- */

enum { KEYBOARD = MOST_PADS, REMOTE, TOUCH, DEVICES, NOBODY = -1 };
typedef struct Device {
    int here, player, look;                 /* player: NOBODY has not joined */
    SDL_Gamepad* pad;
    Uint32 id[2]; int kind;                 /* the gamepad itself, 0 if it does not say; and its maker and model */
    Uint32 down, tapped;                    /* by CONTROL_: held now, and pressed since the last step, however briefly */
    unsigned int means[CONTROLS];           /* what a held button was when it went down; it stays that until it is let go */
    int pressed, started;                   /* in this step: anything new, and Start */
    Haptics* feel; Felt felt; int feels;    /* what it is to play in this step */
    int lit; float light[3];                /* its light is ours, and the colour it has */
} Device;
static Device device[DEVICES] = {[KEYBOARD] = {1, 0, LOOK_KEYS}};
static bool key_down[SDL_SCANCODE_COUNT], key_tapped[SDL_SCANCODE_COUNT];
static unsigned int key_means[SDL_SCANCODE_COUNT];
enum { SEATS = 4 };                         /* the third and the fourth only in Motor Kombat; their buttons do what the second player's do */
static int current[SEATS] = {-1, -1, -1, -1};           /* what each player used last */
static int owned;                            /* a match for more than one: the devices have their places */
static struct { int is, kind; Uint32 id[2]; } gone[SEATS];         /* whose gamepad went away */
static int was_in[SEATS], page_pad = -1;     /* page_pad: the gamepad the controls page is about */
static Uint64 current_at[SEATS], steps;         /* counted in steps of the game, 60 a second */
static int listening = -1, heard = HEARD_NOTHING, lost;

SDL_Gamepad* input_remote(void) { return device[REMOTE].pad; }
int input_pads(void) { int n = 0; for (int i = 0; i < MOST_PADS; i++) n += device[i].here; return n; }
int input_seats(void) { if (SDL_getenv("MKD_SEATS")) return SDL_atoi(SDL_getenv("MKD_SEATS")); int n = input_pads() + !!device[KEYBOARD].here; return n > SEATS ? SEATS : n; }
int input_gone(void) { for (int p = 0; p < SEATS; p++) if (gone[p].is) return 1; return 0; }

/* What a gamepad's buttons do: its own set, or the one for all. To change something, one that says which it is gets its own. */
static int own_at(const Device* d) { if (d->id[0] | d->id[1]) for (int i = 0; i < OWN; i++) if (!memcmp(chosen.own[i].id, d->id, sizeof d->id)) return i; return -1; }
static Layout* layout(int pad) { prepare(); int i = pad >= 0 && pad < MOST_PADS ? own_at(&device[pad]) : -1; return i < 0 ? &chosen.pads : &chosen.own[i].as; }
static Layout* to_change(int pad) {
    prepare();
    if (pad < 0 || pad >= MOST_PADS || !(device[pad].id[0] | device[pad].id[1])) return &chosen.pads;
    int i = own_at(&device[pad]);
    if (i < 0) {
        i = 0; for (int k = 1; k < OWN; k++) if (chosen.own[k].used < chosen.own[i].used) i = k;
        memcpy(chosen.own[i].id, device[pad].id, sizeof chosen.own[i].id); chosen.own[i].as = chosen.pads;
    }
    chosen.own[i].used = ++chosen.count;
    return &chosen.own[i].as;
}
static int allowed(int pad, int what) { return !(layout(pad)->still & what); }

int input_lost(void) { int was = lost; lost = 0; return was; }

/* MKD_PAD_LOOK=playstation, xbox or nintendo says it for a gamepad that is taken for another. */
static int look_of(SDL_Gamepad* g) {
    const char* said = SDL_getenv("MKD_PAD_LOOK");
    if (said) return *said == 'p' ? LOOK_PLAYSTATION : *said == 'n' ? LOOK_NINTENDO : LOOK_XBOX;
    switch (SDL_GetGamepadType(g)) {
    case SDL_GAMEPAD_TYPE_PS3: case SDL_GAMEPAD_TYPE_PS4: case SDL_GAMEPAD_TYPE_PS5: return LOOK_PLAYSTATION;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return LOOK_NINTENDO;
    case SDL_GAMEPAD_TYPE_XBOX360: case SDL_GAMEPAD_TYPE_XBOXONE: return LOOK_XBOX;
    default: break;
    }
    /* another maker's: what is written on its lower button, if the system knows; most are like the Xbox's */
    SDL_GamepadButtonLabel l = SDL_GetGamepadButtonLabel(g, SDL_GAMEPAD_BUTTON_SOUTH);
    return l == SDL_GAMEPAD_BUTTON_LABEL_CROSS ? LOOK_PLAYSTATION : l == SDL_GAMEPAD_BUTTON_LABEL_B ? LOOK_NINTENDO : LOOK_XBOX;
}

/* Which gamepad it is. Its number stays on this device as well, but there is no need to write it down, so only this is kept. MKD_PAD_IDS=1,2 gives made-up ones a number. */
static void who_is(Device* d, int at) {
    const char *serial = SDL_GetGamepadSerial(d->pad), *said = SDL_getenv("MKD_PAD_IDS");
    char made[16] = "";
    if (said) { for (int i = 0; i < at && said; i++) { said = strchr(said, ','); if (said) said++; } if (said && *said != ',' && *said) { SDL_snprintf(made, sizeof made, "made %d", atoi(said)); serial = made; } }
    d->kind = SDL_GetGamepadVendor(d->pad) << 16 | SDL_GetGamepadProduct(d->pad);
    int any = 0; for (const char* c = serial; c && *c; c++) any |= *c != '0' && *c != ':' && *c != '-' && *c != ' ';
    if (!any) return;
    Uint64 h = 14695981039346656037ull;
    for (const char* c = serial; *c; c++) h = (h ^ (unsigned char)SDL_tolower(*c)) * 1099511628211ull;
    h = (h ^ (Uint32)d->kind) * 1099511628211ull;
    d->id[0] = (Uint32)h; d->id[1] = (Uint32)(h >> 32);
}

static const struct { SDL_GamepadButton button; int control; } places[] = {
    {SDL_GAMEPAD_BUTTON_SOUTH, CONTROL_SOUTH}, {SDL_GAMEPAD_BUTTON_EAST, CONTROL_EAST}, {SDL_GAMEPAD_BUTTON_WEST, CONTROL_WEST}, {SDL_GAMEPAD_BUTTON_NORTH, CONTROL_NORTH},
    {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, CONTROL_L1}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, CONTROL_R1}, {SDL_GAMEPAD_BUTTON_LEFT_STICK, CONTROL_L3}, {SDL_GAMEPAD_BUTTON_RIGHT_STICK, CONTROL_R3},
    {SDL_GAMEPAD_BUTTON_START, CONTROL_START}, {SDL_GAMEPAD_BUTTON_BACK, CONTROL_SELECT}, {SDL_GAMEPAD_BUTTON_DPAD_UP, CONTROL_UP}, {SDL_GAMEPAD_BUTTON_DPAD_DOWN, CONTROL_DOWN},
    {SDL_GAMEPAD_BUTTON_DPAD_LEFT, CONTROL_LEFT}, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, CONTROL_RIGHT}, {SDL_GAMEPAD_BUTTON_LEFT_PADDLE1, CONTROL_P1}, {SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1, CONTROL_P2},
    {SDL_GAMEPAD_BUTTON_LEFT_PADDLE2, CONTROL_P3}, {SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2, CONTROL_P4}, {SDL_GAMEPAD_BUTTON_TOUCHPAD, CONTROL_TOUCHPAD}};
static Uint32 held_on(SDL_Gamepad* g, Uint32 was) {
    Uint32 d = 0;
    for (size_t i = 0; i < SDL_arraysize(places); i++) if (SDL_GetGamepadButton(g, places[i].button)) d |= 1u << places[i].control;
    if (SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > (was >> CONTROL_R2 & 1 ? TRIGGER_GONE : TRIGGER)) d |= 1u << CONTROL_R2;
    if (SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > (was >> CONTROL_L2 & 1 ? TRIGGER_GONE : TRIGGER)) d |= 1u << CONTROL_L2;
    int x = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTX), y = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTY);
    const struct { int at, control; } ways[] = {{x, CONTROL_RIGHT}, {-x, CONTROL_LEFT}, {y, CONTROL_DOWN}, {-y, CONTROL_UP}};
    for (int i = 0; i < 4; i++) if (ways[i].at > (was >> ways[i].control & 1 ? STICK_GONE : STICK)) d |= 1u << ways[i].control;
    return d;
}

/* The Apple TV's remote counts as a very small gamepad. */
static int is_remote(SDL_Gamepad* g) { return !SDL_GamepadHasButton(g, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) && !SDL_GamepadHasButton(g, SDL_GAMEPAD_BUTTON_START); }

/* Windows asks about Sticky Keys when Shift is pressed five times, which changing styles does all the time. The question is off while the
   game has the keyboard, as Microsoft advises games; the setting is put back afterwards and never saved. Who uses Sticky Keys keeps them.
   A note beside the saves tells the next start to put it back, if the game was killed in between. */
static void sticky_question(int ask) {
#ifdef _WIN32
    static STICKYKEYS before; static int off;
    if (ask == !off) return;
    if (!ask) {
        size_t n = 0;
        DWORD* left = save_beside_read("sticky", &n);
        before.cbSize = sizeof before;
        if (left && n == sizeof *left && *left && SystemParametersInfoW(SPI_GETSTICKYKEYS, sizeof before, &before, 0) && !(before.dwFlags & (SKF_HOTKEYACTIVE | SKF_STICKYKEYSON))) {
            before.dwFlags = *left;
            SystemParametersInfoW(SPI_SETSTICKYKEYS, sizeof before, &before, 0);
        }
        SDL_free(left);
        if (!SystemParametersInfoW(SPI_GETSTICKYKEYS, sizeof before, &before, 0) || (before.dwFlags & SKF_STICKYKEYSON) || !(before.dwFlags & SKF_HOTKEYACTIVE)) return;
        STICKYKEYS quiet = before;
        quiet.dwFlags &= ~(DWORD)(SKF_HOTKEYACTIVE | SKF_CONFIRMHOTKEY);
        save_beside_write("sticky", &before.dwFlags, sizeof before.dwFlags);
        off = SystemParametersInfoW(SPI_SETSTICKYKEYS, sizeof quiet, &quiet, 0) != 0;
    } else { SystemParametersInfoW(SPI_SETSTICKYKEYS, sizeof before, &before, 0); off = 0; DWORD none = 0; save_beside_write("sticky", &none, sizeof none); }
    if (SDL_getenv("MKD_INPUT")) fprintf(stderr, "sticky keys: %s\n", off ? "no question" : "as before");
#else
    (void)ask;
#endif
}
static void sticky_back(void) { sticky_question(1); }

void input_event(const SDL_Event* e, int on_tv) {
    if (e->type == SDL_EVENT_WINDOW_FOCUS_GAINED) { static int told; if (!told++) atexit(sticky_back); sticky_question(0); }
    if (e->type == SDL_EVENT_WINDOW_FOCUS_LOST) sticky_question(1);
    if (e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP) {
        if (e->key.scancode <= 0 || e->key.scancode >= SDL_SCANCODE_COUNT) return;
        key_down[e->key.scancode] = e->type == SDL_EVENT_KEY_DOWN;
        if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat) key_tapped[e->key.scancode] = true;
    }
    if (e->type == SDL_EVENT_WINDOW_FOCUS_LOST) memset(key_down, 0, sizeof key_down);
    if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
        for (int i = 0; i < MOST_PADS; i++) if (device[i].pad && SDL_GetGamepadID(device[i].pad) == e->gbutton.which)
            for (size_t k = 0; k < SDL_arraysize(places); k++) if (places[k].button == e->gbutton.button) device[i].tapped |= 1u << places[k].control;
    if (e->type == SDL_EVENT_GAMEPAD_ADDED) {
        SDL_Gamepad* g = SDL_OpenGamepad(e->gdevice.which);
        if (g == 0) return;
        for (int i = 0; i < DEVICES; i++) if (device[i].pad == g) { SDL_CloseGamepad(g); return; }        /* told of twice */
        int at = 0;
        if (on_tv && is_remote(g)) at = REMOTE; else while (at < MOST_PADS && device[at].here) at++;
        if (at == MOST_PADS || device[at].here) { SDL_CloseGamepad(g); return; }
        device[at] = (Device){1, owned ? NOBODY : 0, at == REMOTE ? LOOK_REMOTE : look_of(g), g};
        who_is(&device[at], at);
        for (int p = 0; p < SEATS && at != REMOTE; p++) if (gone[p].is && gone[p].kind == device[at].kind && !memcmp(gone[p].id, device[at].id, sizeof gone[p].id)) { gone[p].is = 0; device[at].player = p; current[p] = at; current_at[p] = steps; break; }      /* back again */
        device[at].feel = haptics_open(g);
        if (SDL_getenv("MKD_INPUT")) fprintf(stderr, "gamepad %d: %s, type %d, look %d, %s\n", at, SDL_GetGamepadName(g), SDL_GetGamepadType(g), device[at].look, device[at].id[0] | device[at].id[1] ? "says which it is" : "one of its kind");
    }
    if (e->type == SDL_EVENT_GAMEPAD_REMOVED) for (int i = 0; i < DEVICES; i++) if (device[i].pad && SDL_GetGamepadID(device[i].pad) == e->gdevice.which) {
        haptics_close(device[i].feel);
        SDL_CloseGamepad(device[i].pad);
        for (int p = 0; p < SEATS; p++) if (current[p] == i) {
            current[p] = -1; lost = 1;
            if (owned && i != REMOTE) { gone[p].is = 1; gone[p].kind = device[i].kind; memcpy(gone[p].id, device[i].id, sizeof gone[p].id); }
        }
        if (page_pad == i) page_pad = -1;
        device[i] = (Device){0};
    }
}

/* ---- what the buttons mean ---- */

/* In menus. On the Xbox's and Nintendo's gamepads the button that goes back is where their own menus have it. */
static unsigned int menu_pad(int look, int control) {
    unsigned int back = pointer_usual_back();
    static const unsigned int usual[CONTROLS] = {PAD_3, PAD_4, PAD_1, PAD_2, PAD_STYLE, PAD_THROW, PAD_ITEM, PAD_BLOCK, 0, 0, PAD_START, PAD_SELECT, PAD_UP, PAD_DOWN, PAD_LEFT, PAD_RIGHT};
    unsigned int b = usual[control];
    if (look == LOOK_XBOX) return control == CONTROL_EAST ? back : b == back ? PAD_4 : b;
    if (look == LOOK_NINTENDO) return control == CONTROL_EAST ? PAD_3 : control == CONTROL_SOUTH ? back : b == back ? PAD_4 : b;
    return b;
}
static const struct { SDL_Scancode key; unsigned int bit; } menu_keys[] = {       /* the first of each is the one shown */
    {SDL_SCANCODE_T, PAD_1}, {SDL_SCANCODE_U, PAD_2}, {SDL_SCANCODE_J, PAD_4}, {SDL_SCANCODE_LSHIFT, PAD_STYLE}, {SDL_SCANCODE_LCTRL, PAD_THROW}, {SDL_SCANCODE_TAB, PAD_ITEM}, {SDL_SCANCODE_C, PAD_SELECT}, {SDL_SCANCODE_H, PAD_BLOCK},
    {SDL_SCANCODE_SPACE, PAD_START}, {SDL_SCANCODE_G, PAD_3},
    {SDL_SCANCODE_UP, PAD_UP}, {SDL_SCANCODE_DOWN, PAD_DOWN}, {SDL_SCANCODE_LEFT, PAD_LEFT}, {SDL_SCANCODE_RIGHT, PAD_RIGHT},
    {SDL_SCANCODE_W, PAD_UP}, {SDL_SCANCODE_S, PAD_DOWN}, {SDL_SCANCODE_A, PAD_LEFT}, {SDL_SCANCODE_D, PAD_RIGHT}};
static int is_enter(int k) { return k == SDL_SCANCODE_RETURN || k == SDL_SCANCODE_KP_ENTER; }
static unsigned int key_meaning(int k, int menu) {
    if (menu) {
        if (is_enter(k)) return pointer_main();
        if (k == SDL_SCANCODE_ESCAPE || k == SDL_SCANCODE_BACKSPACE) return pointer_back();
        for (size_t i = 0; i < SDL_arraysize(menu_keys); i++) if (menu_keys[i].key == k) return menu_keys[i].bit;
        return 0;
    }
    for (int i = 0; i < KEY_DOES; i++) if (chosen.keys[i] == k) return bits[i];
    if (is_enter(k) || k == SDL_SCANCODE_ESCAPE) return PAD_START;
    if (k == SDL_SCANCODE_C) return PAD_SELECT;       /* as in the menus, unless it was chosen for something else */
    return k == SDL_SCANCODE_UP ? PAD_UP : k == SDL_SCANCODE_DOWN ? PAD_DOWN : k == SDL_SCANCODE_LEFT ? PAD_LEFT : k == SDL_SCANCODE_RIGHT ? PAD_RIGHT : 0;
}
static unsigned int pad_meaning(int pad, int control, int menu) {
    if (menu) return menu_pad(device[pad].look, control);
    if (control == CONTROL_START) return PAD_START;
    if (control >= CONTROL_UP && control <= CONTROL_RIGHT) return bits[DO_UP + control - CONTROL_UP];
    for (int i = 0; i < PAD_DOES; i++) if (layout(pad)->bound[i] == control) return bits[i];
    return control == CONTROL_SELECT ? PAD_SELECT : 0;
}

/* The button that was pressed goes to whoever listens, and to nobody else. */
static int input_page_now(void);
static int hears(void) {
    if (listening < 0) return 0;
    for (int k = 1; k < SDL_SCANCODE_COUNT && heard == HEARD_NOTHING; k++) if (key_tapped[k]) {
        if (k == SDL_SCANCODE_ESCAPE) heard = HEARD_CANCEL;
        else if (listening == SET_KEYS && !is_enter(k) && k != SDL_SCANCODE_LGUI && k != SDL_SCANCODE_RGUI) heard = k;
    }
    for (int i = 0; i < MOST_PADS; i++) if (device[i].here && device[i].pressed) {
        Uint32 fresh = (Uint32)device[i].pressed;
        for (int c = 0; c < CONTROLS && heard == HEARD_NOTHING; c++) if (fresh & 1u << c) {
            if (c == CONTROL_START || (listening == SET_KEYS && menu_pad(device[i].look, c) == pointer_usual_back())) heard = HEARD_CANCEL;
            else if (listening == SET_PAD && i == input_page_now() && !(c >= CONTROL_UP && c <= CONTROL_RIGHT)) heard = c;
        }
    }
    if (heard == HEARD_NOTHING) return 1;
    listening = -1;
    return 1;
}
void input_listen(int set) { listening = set; heard = HEARD_NOTHING; }
int input_heard(void) { return heard; }

/* ---- whose a device is ---- */

static void sit(int i, int p) { device[i].player = p; current[p] = i; current_at[p] = steps; gone[p].is = 0; if (SDL_getenv("MKD_INPUT")) fprintf(stderr, "step %d: device %d is player %d's\n", (int)steps, i, p + 1); }
static void stand(int p) { for (int i = 0; i < DEVICES; i++) if (device[i].player == p) device[i].player = NOBODY; current[p] = -1; gone[p].is = 0; }
static void used(int i) {
    int menu = pointer_wanted();
    if (owned) { if (device[i].player == NOBODY && current[0] < 0 && !gone[0].is) sit(i, 0); return; }
    /* somebody else who tries out another gamepad during a fight does not become the one who plays */
    if (current[0] != i && current[0] >= 0 && !menu && steps - current_at[0] < IDLE) return;
    current[0] = i; current_at[0] = steps;
}
void input_used(int look) { int i = look == LOOK_TOUCH ? TOUCH : look == LOOK_REMOTE ? REMOTE : KEYBOARD; device[i].look = look; used(i); }

static unsigned int touched, touched_before;
static float touch_stick[2][2];
void input_touch(int here, unsigned int buttons, const float left[2], const float right[2]) {
    device[TOUCH].here = here; device[TOUCH].look = LOOK_TOUCH;
    if (!here && current[0] == TOUCH) { current[0] = -1; if (owned) device[TOUCH].player = NOBODY; }       /* so the gamepad that took over is not a second player's */
    touched = here ? buttons : 0;
    memcpy(touch_stick[0], left, sizeof touch_stick[0]); memcpy(touch_stick[1], right, sizeof touch_stick[1]);
}

void input_leave(int p) { stand(p); was_in[p] = 0; }

/* The places in a match. second: flow_second(); more and open: the third and fourth in Motor Kombat. Gives the device whose press only took a place. */
static unsigned int touched_now;
static int places_step(int own, int second, int more, int open, int taken, int* joined) {
    enum { WAIT = 120 };        /* so long the game may take to notice who joined */
    int came = -1;
    *joined = -1;
    if (own < 0) own = owned;       /* a screen between two others */
    if (!own) {
        owned = 0;
        for (int i = 0; i < DEVICES; i++) device[i].player = 0;
        for (int p = 0; p < SEATS; p++) { gone[p].is = was_in[p] = 0; if (p) current[p] = -1; }
        return -1;
    }
    if (!owned) {
        int one = current[0];
        owned = 1;
        for (int i = 0; i < DEVICES; i++) device[i].player = NOBODY;
        if (one >= 0 && device[one].here) sit(one, 0); else current[0] = -1;
    }
    for (int p = 1; p < SEATS; p++) {       /* who left has no place any more */
        int may = p == 1 ? second == SECOND_MAY : open == p, in = p == 1 ? second == SECOND_HERE || second == SECOND_WAITS : more >> p & 1;
        if ((may && (was_in[p] || (current[p] >= 0 && steps - current_at[p] > WAIT))) || (p > 1 && !may && !in && (current[p] >= 0 || gone[p].is))) stand(p);
        if (may || in || p > 1) was_in[p] = in;
    }
    if (taken) return -1;
    for (int i = 0; i < DEVICES; i++) {
        int touch = i == TOUCH, any = touch ? touched_now != 0 : device[i].pressed, start = touch ? any : device[i].started;
        if (!device[i].here || i == REMOTE || device[i].player != NOBODY || !any) continue;
        if (current[0] < 0 && !gone[0].is) { sit(i, 0); continue; }
        if (current[0] == REMOTE && !flow_is_puzzle()) { stand(0); sit(i, 0); continue; }       /* chosen with the remote, to be played with this */
        if (!start) continue;
        int back = -1, to = -1;
        for (int p = SEATS - 1; p >= 0; p--) if (gone[p].is) back = p;
        if (back >= 0) { sit(i, back); came = i; continue; }
        if (touch) continue;
        if (current[1] < 0 && second != SECOND_NONE) { to = 1; if (second == SECOND_HERE) came = i; }
        else if (open > 0 && current[open] < 0) to = open;
        else for (int p = 2; p < SEATS; p++) if (more >> p & 1 && current[p] < 0) { to = p; came = i; break; }
        if (to > 0) { sit(i, to); *joined = i; }
    }
    return came;
}

/* Before each step of the game: what is held on every device, and who it belongs to. */
static unsigned int now[SEATS];
void input_step(int together) {
    int menu = pointer_wanted(), second = together ? SECOND_NONE : flow_second(), joined;
    prepare(); steps++;
    memset(now, 0, sizeof now);
    for (int i = 0; i < MOST_PADS; i++) if (device[i].here) {
        Device* d = &device[i];
        Uint32 held = held_on(d->pad, d->down) | d->tapped, fresh = held & ~d->down;
        d->tapped = 0; d->pressed = (int)fresh; d->started = fresh >> CONTROL_START & 1; d->down = held;
    }
    if (SDL_getenv("MKD_INPUT")) {
        static int was = -1, second_was = -1;
        if (menu != was || second != second_was) fprintf(stderr, "step %d: %s, second player %d\n", (int)steps, menu ? "menu" : "play", second);
        was = menu; second_was = second;
    }
    Device* k = &device[KEYBOARD];
    k->pressed = k->started = 0;
    for (int i = 1; i < SDL_SCANCODE_COUNT; i++) if (key_tapped[i]) { k->pressed = 1; if (is_enter(i) || (menu && i == SDL_SCANCODE_SPACE)) k->started = 1; }

    int taken = hears();
    touched_now = touched & ~touched_before;
    int came = places_step(together ? 0 : flow_owned(), second, together ? 0 : motor_seats(), together ? -1 : motor_seat_open(), taken, &joined);
    if (owned && input_gone() && steps % 60 == 0) {
        static char says[80];
        for (int p = 0; p < SEATS; p++) if (gone[p].is) { SDL_snprintf(says, sizeof says, "PLAYER %d: CONTROLLER DISCONNECTED. PRESS START ON ANOTHER", p + 1); renderer_say(says); break; }
    }
    if (controls_shown() && listening < 0) for (int i = 0; i < MOST_PADS; i++) if (device[i].here && device[i].pressed && device[i].player != NOBODY) page_pad = i;

    for (int i = 0; i < MOST_PADS; i++) if (device[i].here) {
        Device* d = &device[i];
        if (d->pressed && !taken) used(i);
        for (int c = 0; c < CONTROLS; c++) {
            if (!(d->down & 1u << c)) { d->means[c] = 0; continue; }
            if ((Uint32)d->pressed & 1u << c) d->means[c] = taken || came == i ? 0 : pad_meaning(i, c, menu);
            if (d->player != NOBODY) now[d->player] |= d->means[c];
        }
    }
    if (k->pressed && !taken) used(KEYBOARD);
    for (int i = 1; i < SDL_SCANCODE_COUNT; i++) {
        if (!key_down[i] && !key_tapped[i]) { key_means[i] = 0; continue; }
        if (key_tapped[i]) key_means[i] = taken || came == KEYBOARD ? 0 : joined == KEYBOARD && is_enter(i) ? PAD_START : key_meaning(i, menu);      /* the Enter that joins chooses nothing yet */
        if (k->player != NOBODY) now[k->player] |= key_means[i];
        key_tapped[i] = false;
    }
    if (device[TOUCH].here) {
        if (touched & ~touched_before) used(TOUCH);
        if (!taken && came != TOUCH && device[TOUCH].player == 0) now[0] |= touched;
    }
    touched_before = touched;
    for (int p = 0; p < SEATS; p++) if (now[p] & PAD_SELECT && (p > 1 || (!practice_can_reset() && !(menu && pointer_can_turn(online_on() ? online_me() + 1 : p + 1))))) now[p] &= ~PAD_SELECT;       /* nothing else knows this button */
    if (SDL_getenv("MKD_INPUT")) { static unsigned int before[SEATS]; for (int p = 0; p < SEATS; p++) { if (now[p] & ~before[p]) fprintf(stderr, "step %d: player %d presses %x\n", (int)steps, p + 1, now[p] & ~before[p]); before[p] = now[p]; } }
    for (int p = 0; p < SEATS; p++) {           /* of several gamepads, the stick that is pushed furthest */
        float best[2][2] = {{0}};
        if (p == 0 && device[TOUCH].here && device[TOUCH].player == 0) memcpy(best, touch_stick, sizeof best);
        for (int i = 0; i < MOST_PADS; i++) if (device[i].here && device[i].player == p) for (int s = 0; s < 2; s++) {
            float at[2]; for (int a = 0; a < 2; a++) at[a] = SDL_GetGamepadAxis(device[i].pad, SDL_GAMEPAD_AXIS_LEFTX + s * 2 + a) / 32767.0f;
            if (hypotf(at[0], at[1]) > hypotf(best[s][0], best[s][1])) memcpy(best[s], at, sizeof at);
        }
        fight_sticks(p, best[0], best[1]);
    }
}
unsigned int input_buttons(int player) { return now[player]; }
int input_second(void) { for (int i = 0; i < DEVICES; i++) if (device[i].here && device[i].player == 1) return 1; return 0; }
/* What somebody could join with: JOIN_ values. A computer always has a keyboard; a phone or a TV may. */
int input_joins(void) {
    int with = 0;
    for (int i = 0; i < MOST_PADS; i++) if (device[i].here && device[i].player == NOBODY) with |= JOIN_PAD;
#if (defined(__APPLE__) && TARGET_OS_IPHONE) || defined(__ANDROID__)
    if (!SDL_HasKeyboard()) return with;
#endif
    return device[KEYBOARD].player == NOBODY ? with | JOIN_KEYS : with;
}
int input_mouse_may(int player) { return !owned || device[KEYBOARD].player == player || device[TOUCH].player == player || (current[0] < 0 && !gone[0].is); }
int input_remote_may(int player) { return !owned || device[REMOTE].player == player; }


/* ---- the controls page: the keyboard, or the gamepad that was used there last ---- */

static int input_page_now(void) {
    if (page_pad >= 0 && device[page_pad].here) return page_pad;
    for (int i = 0; i < MOST_PADS; i++) if (device[i].here) return i;
    return -1;
}
void input_page(int player) { page_pad = current[player] >= 0 && current[player] < MOST_PADS ? current[player] : -1; }
int input_bound(int set, int what) { prepare(); return set == SET_KEYS ? chosen.keys[what] : layout(input_page_now())->bound[what]; }
void input_bind(int set, int what, int control) {
    prepare();
    Sint32* b = set == SET_KEYS ? chosen.keys : to_change(input_page_now())->bound;
    for (int i = 0; i < (set == SET_KEYS ? KEY_DOES : PAD_DOES); i++) if (b[i] == control) b[i] = b[what];
    b[what] = control;
    keep();
}
void input_reset(int set) { prepare(); if (set == SET_KEYS) memcpy(chosen.keys, usual_keys, sizeof usual_keys); else usual_layout(to_change(input_page_now())); keep(); }
int input_usual(int set) { prepare(); return set == SET_KEYS ? !memcmp(chosen.keys, usual_keys, sizeof usual_keys) : !memcmp(layout(input_page_now())->bound, usual_pad, sizeof usual_pad); }
int input_own(void) { int i = input_page_now(); return i >= 0 && (device[i].id[0] | device[i].id[1]); }
static void allow(int what, int on) { Layout* l = to_change(input_page_now()); if (on) l->still &= ~what; else l->still |= what; keep(); }
int input_vibration(void) { return allowed(input_page_now(), NO_VIBRATION); }
int input_haptics(void) { return allowed(input_page_now(), PLAIN_RUMBLE); }
int input_light(void) { return allowed(input_page_now(), NO_LIGHT); }
void input_set_light(int on) { allow(NO_LIGHT, on); }

/* ---- what the players see ---- */

static int pad_of(int player) {
    if (current[player] >= 0 && current[player] < MOST_PADS) return current[player];
    for (int i = 0; i < MOST_PADS; i++) if (device[i].here && device[i].player == player) return i;
    if (player == 1) for (int i = 0; i < MOST_PADS; i++) if (device[i].here && device[i].player == NOBODY) return i;       /* who may be the second one */
    return -1;
}
static int look_for_tests(void) {       /* MKD_SIGNS=keys, playstation, xbox, nintendo, remote or touch */
    static const char* const names[] = {"keys", "playstation", "xbox", "nintendo", "remote", "touch"};
    const char* said = SDL_getenv("MKD_SIGNS");
    for (int i = 0; said && i < 6; i++) if (!SDL_strcmp(said, names[i])) return i;
    return -1;
}
int input_look(int player) {
    int said = look_for_tests();
    if (said >= 0) return said;
    int c = current[player];
    if (c >= 0) return device[c].look;
    c = pad_of(player);
    return player == 0 && c >= 0 ? device[c].look : player == 0 && device[TOUCH].here ? LOOK_TOUCH : player == 0 && device[REMOTE].here ? LOOK_REMOTE : c >= 0 ? device[c].look : LOOK_KEYS;
}
static int page_look(void) { int said = look_for_tests(); if (said > LOOK_KEYS && said < LOOK_REMOTE) return said; int c = input_page_now(); return c >= 0 ? device[c].look : LOOK_XBOX; }
const char* input_pad_name(void) { int c = input_page_now(); return c >= 0 ? SDL_GetGamepadName(device[c].pad) : 0; }

const char* input_key_name(int k) {
    static const struct { int key; const char* name; } names[] = {{SDL_SCANCODE_UP, "^up"}, {SDL_SCANCODE_DOWN, "^down"}, {SDL_SCANCODE_LEFT, "^left"}, {SDL_SCANCODE_RIGHT, "^right"},
        {SDL_SCANCODE_RETURN, "^enter"}, {SDL_SCANCODE_KP_ENTER, "^enter"}, {SDL_SCANCODE_SPACE, "^space"}, {SDL_SCANCODE_LSHIFT, "^shift"}, {SDL_SCANCODE_RSHIFT, "^shift"}, {SDL_SCANCODE_TAB, "^tab"},
        {SDL_SCANCODE_BACKSPACE, "^back"}, {SDL_SCANCODE_ESCAPE, "ESC"}, {SDL_SCANCODE_LCTRL, "CTRL"}, {SDL_SCANCODE_RCTRL, "CTRL"}, {SDL_SCANCODE_LALT, "ALT"}, {SDL_SCANCODE_RALT, "ALT"},
        {SDL_SCANCODE_CAPSLOCK, "CAPS"}, {SDL_SCANCODE_DELETE, "DEL"}, {SDL_SCANCODE_INSERT, "INS"}, {SDL_SCANCODE_HOME, "HOME"}, {SDL_SCANCODE_END, "END"}, {SDL_SCANCODE_PAGEUP, "PGUP"}, {SDL_SCANCODE_PAGEDOWN, "PGDN"},
        {SDL_SCANCODE_KP_PLUS, "N+"}, {SDL_SCANCODE_KP_MINUS, "N-"}, {SDL_SCANCODE_KP_MULTIPLY, "NX"}, {SDL_SCANCODE_KP_DIVIDE, "N/"}, {SDL_SCANCODE_KP_PERIOD, "N."}, {SDL_SCANCODE_KP_0, "N0"}};
    static char text[8];
    for (size_t i = 0; i < SDL_arraysize(names); i++) if (names[i].key == k) return names[i].name;
    if (k >= SDL_SCANCODE_KP_1 && k <= SDL_SCANCODE_KP_9) { SDL_snprintf(text, sizeof text, "N%d", k - SDL_SCANCODE_KP_1 + 1); return text; }
    const char* n = SDL_GetKeyName(SDL_GetKeyFromScancode((SDL_Scancode)k, SDL_KMOD_NONE, false));     /* what this keyboard has written there */
    if (*n == 0) n = SDL_GetScancodeName((SDL_Scancode)k);
    SDL_strlcpy(text, n, sizeof text);
    if ((unsigned char)n[0] == 0xC3 && ((unsigned char)n[1] == 0xA7 || (unsigned char)n[1] == 0xB1)) text[1] = (char)(n[1] - 0x20);
    /* On Windows a layout with accents now and then gives A or C with one, and other alphabets have letters without a picture: then what is there on an English keyboard. */
    int letter = k >= SDL_SCANCODE_A && k <= SDL_SCANCODE_Z;
    if ((letter && (unsigned char)text[0] >= 0x80) || !button_writes(text)) SDL_strlcpy(text, SDL_GetScancodeName((SDL_Scancode)k), sizeof text);
    return SDL_strlen(text) > 5 ? (text[5] = 0, text) : text;
}
const unsigned char* input_picture(int set, int control) {
    if (set == SET_KEYS) return button_picture(LOOK_KEYS, control, input_key_name(control));
    return button_picture(page_look(), control, 0);
}
const unsigned char* input_sign(int player, unsigned int bit, int playing) {
    int look = input_look(player);
    prepare();
    if (look == LOOK_TOUCH) {               /* the signs on the glass, and in menus the ones on the disc are to be touched */
        for (int i = 0; i < 4; i++) if (bits[i] == bit) return button_picture(LOOK_PLAYSTATION, usual_pad[i], 0);
        return 0;
    }
    if (look == LOOK_REMOTE) {
        int c = playing ? bit == PAD_3 ? CONTROL_SOUTH : bit == PAD_START ? CONTROL_START : bit == PAD_1 && flow_is_puzzle() ? CONTROL_EAST : -1
            : bit == PAD_3 ? CONTROL_SOUTH : bit == pointer_back() ? CONTROL_EAST : bit == PAD_START || bit == pointer_outfit_button() || bit == PAD_SELECT ? CONTROL_START : -1;
        return c < 0 ? 0 : button_picture(look, c, 0);
    }
    if (look == LOOK_KEYS) {
        int k = 0;
        if (playing) for (int i = 0; i < KEY_DOES; i++) { if (bits[i] == bit) k = chosen.keys[i]; }
        else if (bit == PAD_3) k = SDL_SCANCODE_RETURN;
        else if (bit == pointer_back()) k = SDL_SCANCODE_ESCAPE;
        else for (size_t i = 0; k == 0 && i < SDL_arraysize(menu_keys); i++) if (menu_keys[i].bit == bit) k = menu_keys[i].key;
        if (k == 0 && bit == PAD_START) k = SDL_SCANCODE_RETURN;
        return k ? button_picture(look, k, input_key_name(k)) : 0;
    }
    int pad = pad_of(player);
    for (int c = 0; c < CONTROLS; c++) {
        unsigned int means = !playing ? menu_pad(look, c) : pad >= 0 ? pad_meaning(pad, c, 0) : 0;
        if (pad < 0 && playing) { for (int i = 0; i < PAD_DOES; i++) if (chosen.pads.bound[i] == c) means = bits[i]; if (means == 0) means = c == CONTROL_START ? PAD_START : c == CONTROL_SELECT ? PAD_SELECT : 0; }
        if (means == bit) return button_picture(look, c, 0);
    }
    return 0;
}

void input_rumble(int player, int strength, int ticks) {
    int c = current[player];
    if (c < 0 || c >= MOST_PADS || !allowed(c, NO_VIBRATION)) return;
    if (haptics_ready(device[c].feel) && allowed(c, PLAIN_RUMBLE)) { if (ticks) input_felt(player, &(Felt){FELT_RUMBLE, strength, 0, ticks}); return; }
    Uint16 much = ticks ? 0xFFFF : 0;
    SDL_RumbleGamepad(device[c].pad, much, much, (Uint32)ticks * 1000 / 60);
}

/* ---- what a DualSense can do beyond that (felt.c, haptics.c) ---- */

static int portal_goes_on;
int input_has_haptics(void) { int c = input_page_now(); return c >= 0 && haptics_ready(device[c].feel); }
void input_felt(int player, const Felt* what) {
    int c = current[player];
    if (c < 0 || c >= MOST_PADS || !allowed(c, NO_VIBRATION) || !allowed(c, PLAIN_RUMBLE) || !haptics_ready(device[c].feel)) return;
    Device* d = &device[c];
    if (d->feels && (d->felt.kind > what->kind || (d->felt.kind == what->kind && d->felt.level >= what->level))) return;     /* the kinds are in the order of what they say */
    d->felt = *what; d->feels = 1;
}
void input_portal_goes_on(void) { portal_goes_on = 1; }
void input_felt_stop(void) { for (int i = 0; i < MOST_PADS; i++) { device[i].feels = 0; haptics_stop(device[i].feel, 0); } }
static void shake(int c) { if (haptics_ready(device[c].feel) && allowed(c, PLAIN_RUMBLE)) { device[c].felt = (Felt){FELT_HIT, FELT_HEAVY}; device[c].feels = 1; } else SDL_RumbleGamepad(device[c].pad, 0xFFFF, 0xFFFF, 500); }
void input_set_haptics(int on) {
    int c = input_page_now();
    allow(PLAIN_RUMBLE, on);
    if (c < 0) return;
    haptics_stop(device[c].feel, 0);
    if (allowed(c, NO_VIBRATION)) shake(c);       /* to compare them */
}
void input_set_vibration(int on) { int c = input_page_now(); allow(NO_VIBRATION, on); if (on && c >= 0) shake(c); }
/* After each step of the game: one thing for each gamepad, the strongest, at once and not with the next picture. */
void input_feel(void) {
    static int went_on;
    for (int i = 0; i < MOST_PADS; i++) if (device[i].feel) {
        Device* d = &device[i];
        haptics_step(d->feel);
        if (went_on && !portal_goes_on) haptics_stop(d->feel, 1);
        if (d->feels) { d->feels = 0; haptics_play(d->feel, &d->felt); }
    }
    went_on = portal_goes_on; portal_goes_on = 0;
}

/* ---- the light of a DualSense or DualShock 4 (padlight.c has the colours) ---- */

static int has_light(SDL_Gamepad* g) { return SDL_GetBooleanProperty(SDL_GetGamepadProperties(g), SDL_PROP_GAMEPAD_CAP_RGB_LED_BOOLEAN, false); }      /* others have a lamp in their home button, which is left alone */
int input_has_light(void) { int c = input_page_now(); return c >= 0 && has_light(device[c].pad); }
void input_lights(void) {
    static const unsigned char usual_light[SEATS][3] = {{0, 0, 64}, {64, 0, 0}, {0, 64, 0}, {32, 0, 32}};       /* what a console gives the players */
    static Uint64 last;
    Uint64 at = SDL_GetTicks();
    if (at - last < 33) return;         /* each colour is a message to the gamepad */
    last = at;
    for (int i = 0; i < MOST_PADS; i++) {
        Device* d = &device[i];
        unsigned char to[3];
        if (!d->here || !has_light(d->pad)) continue;
        int ours = d->player != NOBODY && allowed(i, NO_LIGHT) && pad_light(d->player, to), moved = !d->lit;
        if (!ours && !d->lit) continue;         /* never touched */
        static const unsigned char free_light[3] = {24, 24, 24};
        if (!ours) memcpy(to, d->player == NOBODY ? free_light : usual_light[d->player], sizeof to);
        for (int k = 0; k < 3; k++) {           /* there in a third of a second */
            float was = d->light[k], way = to[k] - was;
            d->light[k] = !d->lit || fabsf(way) < 2 ? to[k] : was + way * 0.3f;
            moved |= d->light[k] != was;
        }
        d->lit = 1;
        if (moved) SDL_SetGamepadLED(d->pad, (Uint8)d->light[0], (Uint8)d->light[1], (Uint8)d->light[2]);
    }
}
