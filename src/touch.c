/* See touch.h. Sizes are in points, which are about as large on every phone and tablet; so are thumbs. */
#include "touch.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host_data.h"
#include "outfits.h"
#include "savefile.h"

enum { FINGERS = 10, BUTTONS = 10 };
enum { FREE, ON_STICK, ON_BUTTONS, ON_CAMERA, ON_MENU, ON_PAUSE, ON_BACK, ON_COMPASS, ON_CALENDAR, ON_PLACE };
typedef struct Finger { SDL_FingerID id; int use; float x, y, from[2], moved; int button; bool gas; } Finger;
typedef struct Button { int sign; unsigned int bit; float x, y, r; } Button;

static Finger fingers[FINGERS];
static float width = 1, height = 1, safe[4];       /* the window, and what its corners and the camera leave free: left, top, right, below */
static int layout, shown, skips, was_layout = -1, menu_shown;
static int portraits;                   /* pointer_on_portraits(), for as long as the buttons beside them stay */
static int driving;                     /* motor_stage() */
static unsigned int tapped;             /* pressed since the last step, however briefly */
static bool running, was_shown;        /* was_shown: no gamepad was there when the buttons were last wanted */
static int weapon_for;                  /* steps for which picking up is still offered, so that the button does not flicker at the edge */
static int skipping;                     /* steps since skipping was asked for. The game only listens once somebody speaks, so it is told until the talk ends */
static float owed[2];                   /* how far the camera still has to follow the finger */
static float stick_at[2], stick_r;      /* the middle of the stick; in Konquest it is where the thumb comes down */
static float pad_at[2], pad_r;          /* the D-pad's in fights, which is in the stick's place or above it */
static Pointer pointed; static float pointed_at[2]; static bool pointed_any; static float wheel_way;

static const float STICK = 72, KNOB = 32, SMALL = 26, LARGE = 29, SELECT = 36, PAUSE = 17;

/* PORTRAIT MODE: the picture follows how the phone is held, and where its system keeps it upright, the game is upright too. Without it the game always
   lies down, whatever the system is set to. It belongs to this device and is not in the saves, which other devices share. MKD_PORTRAIT for tests. */
static int portrait;
int portrait_mode(void) { return portrait; }
static void allow(void) { SDL_SetHint(SDL_HINT_ORIENTATIONS, portrait ? "LandscapeLeft LandscapeRight Portrait PortraitUpsideDown" : "LandscapeLeft LandscapeRight"); }
void portrait_begin(void) {
    size_t n = 0; int* was = getenv("MKD_PORTRAIT") ? 0 : save_beside_read("portrait", &n);
    portrait = was ? n == sizeof *was && *was == 1 : getenv("MKD_PORTRAIT") && atoi(getenv("MKD_PORTRAIT"));
    SDL_free(was); allow();
}
void portrait_choose(int on) {
    SDL_Window* w = SDL_GetKeyboardFocus();
    if (on == portrait) return;
    portrait = on; save_beside_write("portrait", &portrait, sizeof portrait); allow();
#ifdef __ANDROID__
    if (w) { SDL_SetWindowResizable(w, false); SDL_SetWindowResizable(w, true); }        /* SDL only asks the system again then */
#else
    extern void screen_turns(void); (void)w; screen_turns();
#endif
}

/* Steering by tilting. Without the sensor the stick stays. MKD_TILT for tests, as there is none in a simulator: tick:degrees, one after
   the other with commas. */
static float pretended_tilt; static bool pretends;
static bool tilts(void) { return motor_tilting() && (pretends || tilt_there()); }
static float tilt_angle(void) {      /* degrees that the device is turned like a wheel, to the right above 0 */
    float down[3], side;
    if (pretends) return pretended_tilt;
    if (!tilt_down(down)) return 0;
    switch (SDL_GetCurrentDisplayOrientation(SDL_GetPrimaryDisplay())) {        /* down is told as the device is held upright */
    case SDL_ORIENTATION_LANDSCAPE: side = -down[1]; break;
    case SDL_ORIENTATION_LANDSCAPE_FLIPPED: side = down[1]; break;
    case SDL_ORIENTATION_PORTRAIT_FLIPPED: side = -down[0]; break;
    default: side = down[0]; break;
    }
    return asinf(SDL_clamp(side, -1, 1)) * 180 / (float)M_PI;        /* the same however far it leans back */
}

/* Held upright, the picture is at the top: the original's 4:3 across the whole width, and a little more above and below it, so that the camera or the
   phone's round corners are not over the life bars. The rest is for the thumbs. */
static bool upright(void) { return height > width; }
static float picture_high(void) {
    enum { THUMBS = 300 };
    float usual = width * 0.75f, more = SDL_max(safe[1], width * 0.14f);
    return !upright() ? height : SDL_clamp(height - THUMBS, usual, usual + 2 * more);
}
/* A place in the game's own picture, which is 480 high and in the middle of the window, or of that part of it; x is on the menus' 640. */
static float scale_of_picture(void) { extern int screen_width, screen_height; return SDL_min(width / screen_width, picture_high() / screen_height); }
static float picture_x(float x) { return width / 2 + (x - 320) * scale_of_picture(); }
static float picture_y(float y) { return picture_high() / 2 + (y - 240) * scale_of_picture(); }

/* ---- a phone held upright: all buttons are under the picture. The stick is under the left thumb, the rest round the right one. ---- */
static bool in_menu;                    /* the menus are far from the thumbs then, and their lines small, so there are a D-pad and SELECT as well */
static bool small(void) { return upright() && width < 600; }       /* a tablet has room for the usual places */
static float thumbs_y(void) {
    enum { ABOVE = 124, UNDER = 146 };        /* what the buttons need from there */
    float end = height - SDL_max(safe[3], 12), room = end - picture_high() - ABOVE - UNDER;
    return end - UNDER - SDL_max(room, 0) * 0.4f;
}
enum { UPRIGHT_EDGE = 12 };      /* round corners, which a phone may count as unsafe all along its sides, are far from there */
static float thumb_x(void) { return width - UPRIGHT_EDGE - 79; }       /* the right one's */
static int upright_select(Button* b) {
    float x = thumb_x(), y = thumbs_y();
    int n = 0;
    b[n++] = (Button){SIGN_SELECT, PAD_3, x + 30, y + 10, SELECT};
    if (portraits & 2) b[n++] = (Button){SIGN_OUTFIT, pointer_outfit_button(), x - 46, y - 24, LARGE};
    if (portraits & 4) b[n++] = (Button){SIGN_VERSION, PAD_SELECT, x + 24, y - 66, LARGE};
    return n;
}
static int upright_buttons(Button* b) {
    const float x = thumb_x(), y = thumbs_y(), left = UPRIGHT_EDGE + STICK;
    int n = 0;
    if (layout == TOUCH_KONQUEST) {
        b[n++] = (Button){SIGN_INTERACT, PAD_3, x + 36, y + 20, 36}; b[n++] = (Button){SIGN_PUNCH, PAD_1, x - 42, y + 34, LARGE};
        b[n++] = (Button){SIGN_ITEMS, PAD_2, x + 38, y - 56, SMALL}; b[n++] = (Button){SIGN_RUN, 0, left + 62, y - 84, 20};
    } else if (layout == TOUCH_PUZZLE) {
        b[n++] = (Button){SIGN_TURN_LEFT, PAD_3, x - 34, y + 24, LARGE}; b[n++] = (Button){SIGN_TURN_RIGHT, PAD_4, x + 34, y + 24, LARGE}; b[n++] = (Button){SIGN_SUPER, PAD_1, x, y - 43, LARGE};
    } else if (layout == TOUCH_MOTOR) {
        const bool gas = !motor_gas_itself(), tilting = tilts();
        if (gas) b[n++] = (Button){SIGN_GAS, PAD_BLOCK, x + 38, y + 44, 38};
        b[n++] = (Button){SIGN_SLIDE, PAD_STYLE, x + (gas ? -44 : 38), y + 44, 38}; b[n++] = (Button){SIGN_FIRE, PAD_3, x + 42, y - 36, 34};
        b[n++] = (Button){SIGN_BUMP_RIGHT, PAD_4, tilting ? x - 32 : x + 38, tilting ? y - 30 : y + 117, LARGE};
        b[n++] = (Button){SIGN_BUMP_LEFT, PAD_1, tilting ? left : x - 38, tilting ? y - 30 : y + 117, LARGE};
        b[n++] = (Button){SIGN_BRAKE, PAD_ITEM, tilting ? left : x - 40, tilting ? y + 44 : gas ? y - 32 : y + 8, LARGE};
        b[n++] = (Button){SIGN_LOOK, PAD_2, tilting ? left + 64 : gas ? x : x - 36, tilting ? y + 44 : gas ? y - 92 : y - 58, SMALL};
    } else {        /* a fight: the attacks as on the controller, above them style and pick up, below them throw and block */
        enum { GAP = 50, ROW = 98 };
        b[n++] = (Button){SIGN_1, PAD_1, x - GAP, y, 27}; b[n++] = (Button){SIGN_3, PAD_3, x, y + GAP, 27}; b[n++] = (Button){SIGN_4, PAD_4, x + GAP, y, 27}; b[n++] = (Button){SIGN_2, PAD_2, x, y - GAP, 27};
        b[n++] = (Button){SIGN_BLOCK, PAD_BLOCK, x + 45, y + ROW, 33};
        if (layout == TOUCH_MIGHT) return n;
        b[n++] = (Button){SIGN_THROW, PAD_THROW, x - 35, y + ROW, SMALL}; b[n++] = (Button){SIGN_STYLE, PAD_STYLE, x + 45, y - ROW, SMALL};
        if (weapon_for) b[n++] = (Button){SIGN_PICK_UP, PAD_ITEM, x - 35, y - ROW, SMALL};
    }
    return n;
}

/* Where one picks a fighter: a tap on a portrait shows who it is, and these are for the rest. The outfit's button is beside the large
   picture, on the side it is on. SELECT is under the right thumb, or where there is no room beside the portraits, above them at the edge, with the outfit's below it if that is there too. */
static int select_buttons(Button* b) {
    if (small()) return upright_select(b);
    enum { PORTRAITS_END = 618, BESIDE = 46, OUTFIT_AT = 236 };
    float edge = SDL_max(safe[2], 16), left = SDL_max(safe[0], 16) + SMALL, right = width - edge - SMALL, x = portraits & 8 ? SDL_min(picture_x(640 - BESIDE), right) : SDL_max(picture_x(BESIDE), left), y = picture_y(OUTFIT_AT);
    int n = 0, beside = width - edge - picture_x(PORTRAITS_END) >= 2 * SELECT + 6, below = height - picture_y(480) >= 2 * SELECT + 40;
    b[n++] = beside ? (Button){SIGN_SELECT, PAD_3, (picture_x(PORTRAITS_END) + width - edge) / 2 + 3, height - SDL_max(safe[3], 17) - SELECT - 24, SELECT}
        : below ? (Button){SIGN_SELECT, PAD_3, width - edge - SELECT - 14, height - 60 - SELECT, SELECT} : (Button){SIGN_SELECT, PAD_3, width - edge - SELECT, portraits & 8 ? y - 4 * LARGE - 24 - SELECT + LARGE - 12 : y, SELECT};
    if (portraits & 2) b[n++] = (Button){SIGN_OUTFIT, pointer_outfit_button(), x, y, LARGE};
    if (portraits & 4) b[n++] = (Button){SIGN_VERSION, PAD_SELECT, x, y - LARGE * 2 - 12, LARGE};
    return n;
}

/* Motor Kombat, by the two options for it. The right thumb has what is held longest at the edge: the gas if the kart does not accelerate
   by itself, sliding, then the weapon. The left one steers. When the device is tilted for that it is free, so it brakes, and each thumb
   has the lunge to its side. */
static int motor_buttons(Button* b, float right, float below) {
    const float left = SDL_max(safe[0] - 23, 16);
    const bool gas = !motor_gas_itself();
    int n = 0;
    if (tilts()) b[n++] = (Button){SIGN_FIRE, PAD_3, right - (gas ? 116 : 114), below - (gas ? 118 : 34), 33};       /* the lunges are above the corners on both sides */
    else b[n++] = (Button){SIGN_FIRE, PAD_3, right - 36, below - 120, 34};
    if (gas) b[n++] = (Button){SIGN_GAS, PAD_BLOCK, right - 38, below - 38, 38};
    b[n++] = (Button){SIGN_SLIDE, PAD_STYLE, right - (gas ? 124 : 38), below - 38, 38};
    if (tilts()) {
        b[n++] = (Button){SIGN_BUMP_RIGHT, PAD_4, right - 38, below - 112, LARGE};
        b[n++] = (Button){SIGN_BRAKE, PAD_ITEM, left + 38, below - 38, LARGE};
        b[n++] = (Button){SIGN_BUMP_LEFT, PAD_1, left + 38, below - 112, LARGE};
        b[n++] = (Button){SIGN_LOOK, PAD_2, left + 106, below - 32, SMALL};
        return n;
    }
    b[n++] = (Button){SIGN_BRAKE, PAD_ITEM, right - (gas ? 110 : 116), below - (gas ? 112 : 92), LARGE};
    b[n++] = (Button){SIGN_BUMP_RIGHT, PAD_4, right - (gas ? 199 : 118), below - 29, LARGE};
    b[n++] = (Button){SIGN_BUMP_LEFT, PAD_1, right - (gas ? 265 : 184), below - 29, LARGE};
    b[n++] = (Button){SIGN_LOOK, PAD_2, right - (gas ? 180 : 182), below - (gas ? 96 : 92), SMALL};
    return n;
}

/* The attack buttons lie as on the controller. Round them: pick up, style, throw and block. */
static int buttons(Button* b) {
    float right = width - SDL_max(safe[2] - 23, 16), below = height - (height > 600 ? 60 : 17);
    float x = right - 134, y = below - 98, gap = 55;
    int n = 0;
    if (skips && !skipping) b[n++] = (Button){SIGN_SKIP, 0, small() ? thumb_x() + 36 : width - SDL_max(safe[2], 16) - SMALL, small() ? thumbs_y() + 20 : SDL_max(safe[1], 16) + SMALL, SMALL};
    if (portraits) return select_buttons(b);
    if (in_menu) return upright_select(b);
    if (!shown || layout == TOUCH_SIGHT) return n;      /* there the jars themselves are tapped */
    if (small() && (layout != TOUCH_MOTOR || driving == MOTOR_DRIVES)) return n + upright_buttons(b + n);
    if (layout == TOUCH_KONQUEST) {      /* the map and meditating are behind the compass and the calendar, see on_display */
        b[n++] = (Button){SIGN_INTERACT, PAD_3, right - 36, below - 36, 36};
        b[n++] = (Button){SIGN_PUNCH, PAD_1, right - 118, below - 29, LARGE};
        b[n++] = (Button){SIGN_ITEMS, PAD_2, right - 36, below - 114, SMALL};
        b[n++] = (Button){SIGN_RUN, 0, SDL_max(safe[0] + 9, 40) + 2 * STICK + 30, height - (height > 600 ? 106 : 63), 20};       /* beside where the stick rests */
        return n;
    }
    if (layout == TOUCH_MOTOR) return driving == MOTOR_DRIVES ? motor_buttons(b, right, below) : 0;
    if (layout == TOUCH_PUZZLE) {       /* beside the right board, or on an iPad below it. Up and down drop the pieces */
        b[n++] = (Button){SIGN_TURN_LEFT, PAD_3, right - 97, below - 38, LARGE};
        b[n++] = (Button){SIGN_TURN_RIGHT, PAD_4, right - 29, below - 38, LARGE};
        b[n++] = (Button){SIGN_SUPER, PAD_1, right - 63, below - 105, LARGE};
        return n;
    }
    b[n++] = (Button){SIGN_1, PAD_1, x - gap, y, LARGE}; b[n++] = (Button){SIGN_3, PAD_3, x, y + gap, LARGE}; b[n++] = (Button){SIGN_4, PAD_4, x + gap, y, LARGE};
    b[n++] = (Button){SIGN_2, PAD_2, x, y - gap, LARGE};
    b[n++] = (Button){SIGN_BLOCK, PAD_BLOCK, right - 33, below - 33, 33};
    if (layout == TOUCH_MIGHT) return n;        /* it strikes, and the others gather strength */
    b[n++] = (Button){SIGN_THROW, PAD_THROW, x - gap - 50, y + gap - 3, SMALL};
    b[n++] = (Button){SIGN_STYLE, PAD_STYLE, right - 33, y - gap - 7, SMALL};
    if (weapon_for) b[n++] = (Button){SIGN_PICK_UP, PAD_ITEM, x - gap - 50, y - gap + 3, SMALL};
    return n;
}
static bool with_stick(void) { return !(layout == TOUCH_MOTOR && tilts()) && layout != TOUCH_MIGHT && layout != TOUCH_SIGHT && (layout != TOUCH_MOTOR || driving == MOTOR_DRIVES); }
static bool dpad(void) { return in_menu || (layout == TOUCH_FIGHT && fight_dpad() != 0); }      /* only what is drawn differs: each of its arms is where the stick gives one direction alone, and between two arms it gives both */
static bool sticks(void) { return !in_menu && with_stick() && (!dpad() || fight_dpad() == 2); }      /* the stick is there, alone or below the D-pad */
static bool floating(void) { return layout == TOUCH_KONQUEST || layout == TOUCH_MOTOR; }      /* the stick is where the thumb comes down */
static void usual_stick(void) {
    if (small()) { stick_at[0] = UPRIGHT_EDGE + STICK; stick_at[1] = thumbs_y(); return; }
    stick_at[0] = SDL_max(safe[0] + 9, 40) + STICK - (layout == TOUCH_PUZZLE ? 10 : 0); stick_at[1] = height - (height > 600 ? 158 : 115); }

/* In fights the player chooses where the buttons are and how large (the page is in controls.c). A window that is higher than wide has places
   of its own. Each is kept from the nearest edges, so that it stays under the same thumb in a window of another size, and what was never
   moved stays where it usually is. They belong to this device, so they are in a file beside the saves. */
static const short placed[] = {SIGN_STICK, SIGN_DPAD, SIGN_1, SIGN_2, SIGN_3, SIGN_4, SIGN_BLOCK, SIGN_THROW, SIGN_STYLE, SIGN_PICK_UP, SIGN_PAUSE};     /* the order in the file: more only at the end */
enum { PLACES = 32, PLACED = sizeof placed / sizeof *placed, MOVED = 1, FROM_RIGHT = 2, FROM_BELOW = 4, LEAST_SIZE = 6, MOST_SIZE = 16 };
typedef struct Place { float x, y; Sint32 how, size; } Place;      /* size: tenths of the usual one, 0 for that */
static struct Places { char mark[4]; Sint32 both; Place at[2][PLACES]; } places;
static bool places_read, arranging;
static int arranged = -1;               /* the sign that was touched last on that page, or all */
static void read_places(void) {
    size_t n = 0;
    if (places_read) return;
    places_read = true;
    struct Places* was = save_beside_read("touch", &n);
    bool good = was && n == sizeof *was && !memcmp(was->mark, "MKT1", 4);
    for (int i = 0; good && i < 2 * PLACES; i++) { const Place* p = &was->at[i / PLACES][i % PLACES]; good = isfinite(p->x) && isfinite(p->y) && (p->size == 0 || (p->size >= LEAST_SIZE && p->size <= MOST_SIZE)); }
    if (good) places = *was;
    memcpy(places.mark, "MKT1", 4);
    SDL_free(was);
}
static void keep_places(void) { save_beside_write("touch", &places, sizeof places); }        /* at once: the phone may close the game on this page */
static Place* place_of(int sign) {
    if (layout != TOUCH_FIGHT) return 0;
    read_places();
    for (int i = 0; i < PLACED; i++) if (placed[i] == sign) return &places.at[upright()][i];
    return 0;
}
static void put(int sign, float* x, float* y, float* r) {
    const Place* p = place_of(sign);
    if (p == 0 || (p->how == 0 && p->size == 0)) return;
    if (p->size) *r *= p->size / 10.0f;
    if (p->how & MOVED) { *x = p->how & FROM_RIGHT ? width - p->x : p->x; *y = p->how & FROM_BELOW ? height - p->y : p->y; }
    *x = SDL_clamp(*x, *r + 2, width - *r - 2); *y = SDL_clamp(*y, *r + 2, height - *r - 2);       /* all of it in the window */
}
static void stick_home(void) {
    usual_stick();
    stick_r = pad_r = STICK; pad_at[0] = stick_at[0]; pad_at[1] = stick_at[1];
    if (layout != TOUCH_FIGHT) return;
    if (fight_dpad() == 2) {            /* one above the other, and on a phone held across both a little smaller */
        if (height <= 600 || small()) { stick_r = pad_r = 59; stick_at[1] = height - 17 - stick_r; }
        if (small()) { stick_at[0] = pad_at[0] = UPRIGHT_EDGE + 59; stick_at[1] = thumbs_y() + 63; }
        pad_at[1] = stick_at[1] - stick_r - pad_r - 8;
    }
    put(SIGN_STICK, &stick_at[0], &stick_at[1], &stick_r); put(SIGN_DPAD, &pad_at[0], &pad_at[1], &pad_r);
}
/* The buttons where they are now. */
static int buttons_now(Button* b) { int n = buttons(b); for (int i = 0; i < n; i++) put(b[i].sign, &b[i].x, &b[i].y, &b[i].r); return n; }
static void pause_at(float at[2]) {
    if (small()) { at[0] = width / 2; at[1] = picture_high() + PAUSE + 12; return; }
    bool races = layout == TOUCH_MOTOR; at[0] = width * (races ? 0.67f : 0.5f); at[1] = races ? SDL_max(safe[1], 16) + PAUSE : height - 32; }      /* a race tells its news at the bottom and the wrong way at the top */
static float pause_now(float at[2]) { float r = PAUSE; pause_at(at); put(SIGN_PAUSE, &at[0], &at[1], &r); return r; }       /* how large it is */
static void back_at(float at[2]) {
    if (small()) { at[0] = thumb_x() - 46; at[1] = thumbs_y() + 62; return; }
    if (pause_options_up()) { at[0] = picture_x(pause_options_right()) + PAUSE + 14; at[1] = SDL_max(picture_y(64), safe[1] + PAUSE + 6); return; }      /* its window is in the corner */
    at[0] = SDL_max(safe[0], 16) + PAUSE; at[1] = SDL_max(safe[1], 16) + PAUSE + (layout == TOUCH_CHESS ? 44 : 0);
}      /* there the player's name is in the corner */
static bool near(const Finger* f, const float at[2], float r) { return hypotf(f->x - at[0], f->y - at[1]) <= r; }

/* A thumb covers more than it points at, so a button takes what is a little beside it, and the nearest one wins. A finger may slide
   from one to the next. */
static int button_under(const Finger* f) {
    Button b[BUTTONS];
    int n = buttons_now(b), best = -1;
    float least = 16;
    for (int i = 0; i < n; i++) { float d = hypotf(f->x - b[i].x, f->y - b[i].y) - b[i].r; if (d < least) { least = d; best = i; } }
    return best < 0 ? -1 : b[best].sign;
}
static bool on_button(const Finger* f) { Button b[BUTTONS]; for (int i = 0, n = buttons_now(b); i < n; i++) if (hypotf(f->x - b[i].x, f->y - b[i].y) <= b[i].r) return true; return false; }
static unsigned int bit_of(int sign) {
    Button b[BUTTONS];
    int n = buttons_now(b);
    for (int i = 0; i < n; i++) if (b[i].sign == sign) return b[i].bit;
    return 0;
}
static void enter(Finger* f) {
    int now = button_under(f);
    if (now == f->button) return;
    f->button = now;
    if (now == SIGN_GAS || now == SIGN_BRAKE) f->gas = now == SIGN_GAS;       /* the thumb can go on to another button and keeps the gas */
    tapped |= bit_of(now);
}

/* Which of the stick and the D-pad a finger is for. While both are where they usually are, all of the lower left is theirs; one that was moved
   takes what is a little round it, as buttons may be anywhere then. */
static float from_mover(const Finger* f, int sign) { return sign == SIGN_DPAD ? hypotf(f->x - pad_at[0], f->y - pad_at[1]) / pad_r : hypotf(f->x - stick_at[0], f->y - stick_at[1]) / stick_r; }
static int mover_under(const Finger* f) {
    bool stick = sticks(), pad = dpad(), moved = false;
    if (!stick && !pad) return -1;
    int sign = !pad ? SIGN_STICK : !stick || from_mover(f, SIGN_DPAD) < from_mover(f, SIGN_STICK) ? SIGN_DPAD : SIGN_STICK;
    for (int i = 0; i < 2; i++) { const Place* p = place_of(i ? SIGN_DPAD : SIGN_STICK); moved |= p && (i ? pad : stick) && p->how & MOVED; }
    if (from_mover(f, sign) <= 1.4f) return sign;       /* in a narrow window it reaches out of that corner */
    return !moved && f->x < width * (small() ? 0.5f : 0.36f) && f->y > (upright() ? picture_high() : height * 0.3f) ? sign : -1;
}

static unsigned int directions(void) {
    if (layout == TOUCH_MOTOR) return 0;        /* it is steered with the stick itself, see touch_sticks */
    for (int i = 0; i < FINGERS; i++) if (fingers[i].use == ON_STICK) {
        const float* middle = fingers[i].button == SIGN_DPAD ? pad_at : stick_at;
        float x = fingers[i].x - middle[0], y = fingers[i].y - middle[1], ax = fabsf(x), ay = fabsf(y);
        unsigned int b = 0;
        if (hypotf(x, y) < 0.24f * (fingers[i].button == SIGN_DPAD ? pad_r : stick_r)) return 0;
        if (ax > 0.5f * ay) b |= x > 0 ? PAD_RIGHT : PAD_LEFT;         /* the straight directions get 53 degrees each, the slanted ones 37 */
        if (ay > 0.5f * ax) b |= y > 0 ? PAD_DOWN : PAD_UP;
        return b;
    }
    return 0;
}

/* Konquest's compass opens the map, and its calendar lets time pass. Both are in the game's own picture, which is 480 high and lies in
   the middle of the window. */
static int on_display(const Finger* f) {
    extern int screen_width, screen_height;
    if (!shown || layout != TOUCH_KONQUEST || !konquest_display()) return FREE;
    float k = scale_of_picture(), x = (f->x - width / 2) / k + screen_width / 2.0f, y = (f->y - picture_high() / 2) / k + screen_height / 2.0f;
    if (x < 156 && y < 168) return ON_COMPASS;
    return x > screen_width - 236 && y < 136 ? ON_CALENDAR : FREE;
}

/* The page to arrange them. A finger on a button takes it along; anywhere else it is a tap on the page, as in the menus. */
typedef struct Spot { int sign; float x, y, r; } Spot;
static int spots(Spot* s) {
    Button b[BUTTONS];
    float at[2], r = pause_now(at);
    int n = 0, count = buttons_now(b);
    for (int i = 0; i < count; i++) s[n++] = (Spot){b[i].sign, b[i].x, b[i].y, b[i].r};
    s[n++] = (Spot){SIGN_PAUSE, at[0], at[1], r};
    if (dpad()) s[n++] = (Spot){SIGN_DPAD, pad_at[0], pad_at[1], pad_r};
    if (sticks()) s[n++] = (Spot){SIGN_STICK, stick_at[0], stick_at[1], stick_r};
    return n;
}
static void take(Finger* f) {
    Spot s[BUTTONS + 3];
    int n = spots(s), best = -1;
    float least = 8;
    for (int i = 0; i < n; i++) { float d = hypotf(f->x - s[i].x, f->y - s[i].y) - s[i].r; if (d < least) { least = d; best = i; } }
    if (best < 0) {
        for (int i = 0; i < FINGERS; i++) if (fingers[i].use == ON_MENU) { f->use = FREE; return; }
        f->use = ON_MENU; wheel_way = 0;
        return;
    }
    f->use = ON_PLACE; f->button = arranged = s[best].sign; f->from[0] = f->x - s[best].x; f->from[1] = f->y - s[best].y;
}
static void carry(Finger* f, float dx, float dy) {
    Place* p = place_of(f->button);
    f->moved += hypotf(dx, dy);
    if (p == 0 || f->moved < 6) return;         /* only touched, to choose it */
    Spot s[BUTTONS + 3];
    float r = 0;
    for (int i = 0, n = spots(s); i < n; i++) if (s[i].sign == f->button) r = s[i].r;
    float x = SDL_clamp(f->x - f->from[0], r + 2, width - r - 2), y = SDL_clamp(f->y - f->from[1], r + 2, height - r - 2);
    p->how = MOVED | (x > width / 2 ? FROM_RIGHT : 0) | (y > height / 2 ? FROM_BELOW : 0);
    p->x = p->how & FROM_RIGHT ? width - x : x; p->y = p->how & FROM_BELOW ? height - y : y;
    stick_home();
}
void touch_arrange(int on) {
    read_places();
    arranging = on != 0; arranged = -1;
}
void touch_usual_places(void) { read_places(); memset(places.at[upright()], 0, sizeof places.at[0]); arranged = -1; stick_home(); keep_places(); }
int touch_place_size(int step) {         /* in tenths, of the one that was touched, or of all. Gives what it is now */
    int now = 10;
    read_places();
    for (int i = 0; i < PLACED; i++) {
        Place* p = &places.at[upright()][i];
        if (arranged >= 0 && placed[i] != arranged) continue;
        int to = SDL_clamp((p->size ? p->size : 10) + step, LEAST_SIZE, MOST_SIZE);
        p->size = to == 10 ? 0 : to;
        if (arranged >= 0 || i == 0) now = to;
    }
    stick_home();
    if (step) keep_places();
    return now;
}
int touch_place_one(void) { return arranged >= 0; }
int touch_both(void) { read_places(); return places.both != 0; }
void touch_set_both(int on) { read_places(); places.both = on != 0; keep_places(); stick_home(); }

static void down(Finger* f) {
    float at[2], r;
    f->from[0] = f->x; f->from[1] = f->y; f->moved = 0; f->button = -1; f->gas = false;
    if (arranging) { take(f); return; }
    if (layout == TOUCH_MOTOR && driving == MOTOR_FLIES) { f->use = FREE; tapped |= PAD_3; return; }        /* any touch ends the flight over the track */
    r = pause_now(at);
    int mover = shown || in_menu ? mover_under(f) : -1;
    const bool on_mover = layout == TOUCH_FIGHT && mover >= 0 && from_mover(f, mover) <= 1;        /* there a button only takes what is on itself */
    if ((shown || layout == TOUCH_CHESS) && near(f, at, on_mover ? r : r + 14)) { f->use = ON_PAUSE; tapped |= PAD_START; return; }
    if (layout == TOUCH_MENU || layout == TOUCH_CHESS) {
        back_at(at);
        if (menu_shown && near(f, at, PAUSE + 14)) { f->use = ON_BACK; pointed.back = 2; pointed_any = true; return; }
        if (button_under(f) >= 0) { f->use = ON_BUTTONS; enter(f); return; }
        for (int i = 0; i < FINGERS; i++) if (fingers[i].use == ON_MENU || fingers[i].use == ON_STICK) { f->use = FREE; return; }       /* one finger at a time */
        if (mover >= 0) { f->use = ON_STICK; f->button = mover; tapped |= directions(); return; }
        f->use = ON_MENU; wheel_way = 0;
        return;
    }
    if ((f->use = on_display(f)) != FREE) { tapped |= f->use == ON_COMPASS ? PAD_THROW : PAD_4; return; }
    if (shown && layout == TOUCH_SIGHT) {
        extern unsigned int sight_tap(float x);
        f->use = FREE; tapped |= sight_tap((f->x - width / 2) / scale_of_picture());
        return;
    }
    if (on_mover ? on_button(f) : button_under(f) >= 0) {
        f->use = ON_BUTTONS; enter(f);
        if (f->button == SIGN_RUN) running = !running;
        if (f->button == SIGN_SKIP) skipping = 1;
        return;
    }
    if (!shown) { f->use = FREE; return; }
    bool taken = false;
    for (int i = 0; i < FINGERS; i++) taken |= fingers[i].use == ON_STICK;
    if (mover >= 0 && !taken) {
        f->use = ON_STICK; f->button = mover;
        if (floating()) { stick_at[0] = SDL_max(f->x, safe[0] + STICK / 2); stick_at[1] = f->y; } else stick_home();
        tapped |= directions();
        return;
    }
    f->use = layout == TOUCH_KONQUEST ? ON_CAMERA : ON_BUTTONS;
}
static void point_there(const Finger* f) { pointed_at[0] = f->x / width; pointed_at[1] = f->y / height; pointed.moved = 1; pointed_any = true; }
static void moved(Finger* f, float dx, float dy) {
    if (f->use == ON_PLACE) { carry(f, dx, dy); return; }
    f->moved = SDL_max(f->moved, hypotf(f->x - f->from[0], f->y - f->from[1]));
    if (f->use == ON_BUTTONS && f->button != SIGN_RUN) enter(f);
    if (f->use == ON_STICK) tapped |= directions();
    if (f->use == ON_CAMERA) { owed[0] += dx; owed[1] += dy; }
    if (f->use == ON_MENU && f->moved > 12) {
        /* a stroke up or down goes through a list, one line for each 30 points; sideways it drags, such as a volume */
        if (portraits) { point_there(f); return; }          /* it goes over the fighters, and whoever is under it is shown */
        if (pointed.choose & 1) { point_there(f); return; }
        if (fabsf(f->x - f->from[0]) > 1.5f * fabsf(f->y - f->from[1])) { Finger start = *f; start.x = f->from[0]; start.y = f->from[1]; point_there(&start); pointed.choose = 3; return; }
        wheel_way += dy;
        while (fabsf(wheel_way) >= 30) { pointed.wheel += wheel_way > 0 ? 1 : -1; wheel_way -= wheel_way > 0 ? 30 : -30; pointed_any = true; }
    }
}
static void up(Finger* f) {
    if (f->use == ON_MENU) { if (pointed.choose & 1) pointed.choose &= ~1; else if (f->moved <= 12) { point_there(f); pointed.choose = 2; } pointed_any = true; }
    if (f->use == ON_STICK && floating()) stick_home();
    if (f->use == ON_PLACE) keep_places();
    f->use = FREE; f->id = 0;
}

/* Apple's windows are measured in points and Android's in dots, of which the system says how many make a point. The buttons need 360 points
   from top to bottom, and a player can ask for larger letters everywhere, which leaves fewer. */
float touch_window(SDL_Window* w, float* across, float* down) {
    int x, y;
    if (w == 0 || !SDL_GetWindowSize(w, &x, &y) || x <= 0 || y <= 0) return 0;
#ifdef __ANDROID__
    float dots = SDL_GetWindowDisplayScale(w), least = SDL_min(x, y) / 360.0f;
    if (dots <= 0 || dots > least) dots = least;
    *across = x / dots; *down = y / dots;
    return dots;
#else
    *across = x; *down = y;
    return SDL_GetWindowPixelDensity(w);
#endif
}
static void measure(SDL_Window* w) {
    float x, y; SDL_Rect r; int whole;
    if (touch_window(w, &x, &y) <= 0) return;
    bool other = width != x || height != y;
    width = x; height = y;
    if (SDL_GetWindowSafeArea(w, &r) && SDL_GetWindowSize(w, &whole, 0)) { float k = x / whole; safe[0] = r.x * k; safe[1] = r.y * k; safe[2] = x - (r.x + r.w) * k; safe[3] = y - (r.y + r.h) * k; }
    static float was; other |= was != picture_high(); was = picture_high();
    if (other) stick_home();
}

float touch_upright(SDL_Window* w) { measure(w); return upright() ? width / picture_high() : 0; }
int hud_lifted(void) { return layout == TOUCH_FIGHT || layout == TOUCH_WATCH; }

void touch_event(const SDL_Event* e, SDL_Window* w) {
    if (e->type == SDL_EVENT_WINDOW_FOCUS_LOST || e->type == SDL_EVENT_WILL_ENTER_BACKGROUND) { if (arranging) keep_places(); for (int i = 0; i < FINGERS; i++) fingers[i].use = FREE, fingers[i].id = 0; tapped = 0; pointed.choose = 0; return; }
    if (e->type < SDL_EVENT_FINGER_DOWN || e->type > SDL_EVENT_FINGER_CANCELED) return;
    measure(w);
    Finger* f = 0;
    for (int i = 0; i < FINGERS; i++) if (fingers[i].id == e->tfinger.fingerID) f = &fingers[i];
    if (f == 0 && e->type == SDL_EVENT_FINGER_DOWN) for (int i = 0; i < FINGERS && f == 0; i++) if (fingers[i].id == 0) f = &fingers[i];
    if (f == 0) return;
    float x = e->tfinger.x * width, y = e->tfinger.y * height, dx = x - f->x, dy = y - f->y;
    f->x = x; f->y = y;
    if (e->type == SDL_EVENT_FINGER_DOWN) { f->id = e->tfinger.fingerID; down(f); }
    else if (e->type == SDL_EVENT_FINGER_MOTION) moved(f, dx, dy);
    else if (e->type == SDL_EVENT_FINGER_CANCELED) { f->moved = 1e6f; up(f); }
    else up(f);
}

/* Android's own way back, a stroke from the edge or a button: what goes back in the menus, and elsewhere the pause sign. */
void touch_back(void) {
    if (arranging) { pointed.back = 2; pointed_any = true; return; }
    if (layout == TOUCH_MENU) { pointed.back = 2; pointed_any = true; }
    else if (layout == TOUCH_TALK && skips) skipping = 1;
    else tapped |= PAD_START;
}

/* The sign for going back comes a moment after a screen, and only if that does not show another way. */
static int wants_back(void) {
    static int for_long;
    for_long = pointer_wants_back() ? SDL_min(for_long + 1, 12) : SDL_max(for_long - 4, 0);
    static int there;
    return there = for_long == 12 || (there && for_long > 0);
}
void touch_step(int gamepad) {
    measure(SDL_GetKeyboardFocus());
    layout = arranging ? TOUCH_FIGHT : touch_layout();
    int stage = motor_stage();
    if (stage != driving && layout == TOUCH_MOTOR) { for (int i = 0; i < FINGERS; i++) if (fingers[i].use != ON_PAUSE) fingers[i].use = FREE; stick_home(); }
    driving = stage;
    tilt_wanted(!gamepad && layout == TOUCH_MOTOR && motor_tilting());
    weapon_for = layout != TOUCH_FIGHT ? 0 : arranging || weapon_near() ? 20 : SDL_max(weapon_for - 1, 0);
    menu_shown = (layout == TOUCH_MENU || layout == TOUCH_CHESS) && flow_place() != PLACE_TITLE && flow_place() != PLACE_KRYPT && wants_back();      /* the Krypt has its own sign for it */
    shown = arranging || (!gamepad && (layout == TOUCH_FIGHT || layout == TOUCH_PUZZLE || layout == TOUCH_KONQUEST || layout == TOUCH_MOTOR || layout == TOUCH_MIGHT || layout == TOUCH_SIGHT));
    in_menu = !gamepad && small() && (layout == TOUCH_MENU || layout == TOUCH_CHESS) && flow_place() != PLACE_TITLE;
    int on = !gamepad && layout == TOUCH_MENU ? pointer_on_portraits() : 0;
    static int gone;                        /* while the menu is busy with a new picture it listens to nobody, but the buttons stay */
    if (on) { portraits = on; gone = 0; } else if (layout != TOUCH_MENU || gamepad || ++gone > 20) portraits = 0;
    outfits_by_touch = portraits;
    if (gamepad) was_shown = false; else if (shown) was_shown = true;
    skips = !gamepad && layout == TOUCH_TALK && touch_skips();
    if (layout != TOUCH_TALK) skipping = 0;
    if (skipping) skipping++;
    static int steps, was_moving, was_arranging; steps++;
    int moving = fight_dpad();
    if (moving != was_moving) { was_moving = moving; if (layout == TOUCH_FIGHT) stick_home(); }
    if (getenv("MKD_PORTRAIT_AT") && steps == atoi(getenv("MKD_PORTRAIT_AT"))) portrait_choose(!portrait);       /* for tests */
    if (layout == was_layout && arranging == was_arranging) return;
    was_arranging = arranging;
    if (getenv("MKD_INPUT")) printf("touch: layout %d after %d steps\n", layout, steps);
    was_layout = layout;       /* a finger that is still down from before does nothing here */
    for (int i = 0; i < FINGERS; i++) if (fingers[i].use != ON_PAUSE) fingers[i].use = FREE;
    pointed.choose = 0; owed[0] = owed[1] = 0;
    if (layout != TOUCH_KONQUEST && layout != TOUCH_MENU && layout != TOUCH_TALK) running = false;
    stick_home();
}

unsigned int touch_buttons(void) {
    unsigned int b = tapped, now = shown || in_menu ? directions() : 0;
    tapped = 0;
    if (now & (PAD_LEFT | PAD_RIGHT)) b &= ~(PAD_LEFT | PAD_RIGHT);      /* a quick slide went over both sides since the last step: where the thumb is now counts */
    if (now & (PAD_UP | PAD_DOWN)) b &= ~(PAD_UP | PAD_DOWN);
    b |= now;
    const bool races = shown && layout == TOUCH_MOTOR && driving == MOTOR_DRIVES;
    if (races && motor_gas_itself()) b |= PAD_BLOCK;
    if (skipping % 8 >= 2 && skipping % 8 <= 4) b |= PAD_3;
    for (int i = 0; i < FINGERS; i++) {
        if (fingers[i].use == ON_BUTTONS) b |= bit_of(fingers[i].button);
        if (fingers[i].use == ON_PAUSE) b |= PAD_START;
        if (fingers[i].use == ON_COMPASS) b |= PAD_THROW;
        if (fingers[i].use == ON_CALENDAR) b |= PAD_4;
        if (races && fingers[i].use == ON_BUTTONS && fingers[i].gas) b |= PAD_BLOCK;
        if (fingers[i].use == ON_STICK && running && layout == TOUCH_KONQUEST) b |= PAD_BLOCK;
    }
    if (races && b & PAD_ITEM) b &= ~PAD_BLOCK;         /* the brake wins */
    return b;
}

/* Konquest is walked with a stick and looked round with another. The camera turns as fast as that one is pushed, so a stroke is
   turned into pushes that together lead as far. Below 0.4 the game takes a push for none. */
int touch_sticks(float left[2], float right[2]) {
    static const float WHOLE = 7;        /* points that a full push for one tick is worth */
    left[0] = left[1] = right[0] = right[1] = 0;
    if (shown && layout == TOUCH_MOTOR) {      /* the race takes less than 0.38 for none, so the stick begins there */
        static const float STILL = 5, FULL = 50, LEAST = 0.38f;       /* points: nothing yet, and as far as it goes */
        if (tilts() && driving == MOTOR_DRIVES) {
            static const float LEVEL = 2, WHOLLY = 26;        /* degrees */
            float turned = tilt_angle(), far = fabsf(turned);
            if (far > LEVEL) left[0] = copysignf(LEAST + (1 - LEAST) * SDL_min((far - LEVEL) / (WHOLLY - LEVEL), 1), turned);
            return 1;
        }
        for (int i = 0; i < FINGERS; i++) if (fingers[i].use == ON_STICK) {
            float x = fingers[i].x - stick_at[0], far = fabsf(x);
            if (far > STILL) left[0] = copysignf(LEAST + (1 - LEAST) * SDL_min((far - STILL) / (FULL - STILL), 1), x);
        }
        return 1;
    }
    if (!shown || layout != TOUCH_KONQUEST) return 0;
    for (int i = 0; i < FINGERS; i++) if (fingers[i].use == ON_STICK) {
        float x = (fingers[i].x - stick_at[0]) / STICK, y = (fingers[i].y - stick_at[1]) / STICK, far = hypotf(x, y), k = far > 1 ? 1 / far : 1;
        left[0] = x * k; left[1] = y * k;
    }
    for (int i = 0; i < 2; i++) {
        owed[i] = SDL_clamp(owed[i], -20 * WHOLE, 20 * WHOLE);
        float push = SDL_clamp(owed[i] / WHOLE, -1, 1);
        if (fabsf(push) < 0.4f) continue;
        right[i] = push; owed[i] -= push * WHOLE;
    }
    return 1;
}

int touch_menu(Pointer* mouse, float at[2]) {
    if (!pointed_any && !(pointed.choose & 1)) return 0;
    if (pointed.moved) { at[0] = pointed_at[0]; at[1] = pointed_at[1]; mouse->moved = 1; }
    mouse->finger = 1;
    mouse->choose = pointed.choose; mouse->back |= pointed.back; mouse->wheel += pointed.wheel;
    pointed.moved = pointed.back = pointed.wheel = 0; pointed.choose &= 1; pointed_any = false;
    return 1;
}

int touch_shown(void) { return shown || skips || (was_shown && (layout == TOUCH_TALK || layout == TOUCH_WATCH)); }        /* what makes room for the buttons stays where it is while they are hidden */
static void sign(TouchSign* to, int* n, int most, int which, float x, float y, float r, int pressed, float strength) {
    if (*n == most) return;
    float full = r + 2;        /* the line round it */
    TouchSign* s = &to[(*n)++];
    *s = (TouchSign){x - full, y - full, 2 * full, 2 * full, {0}, strength};
    touch_part(which, pressed, s->part);
}
/* The D-pad, and over it the lit one's arms that are pressed: one, or two for a slanted direction. */
static void dpad_signs(TouchSign* to, int* n, int most, int whole) {
    const float HALF = (DPAD_ARM / 2 + 1) * pad_r / STICK, INSIDE = DPAD_ARM / 2 * pad_r / STICK;
    unsigned int held = 0;
    for (int i = 0; i < FINGERS; i++) if (fingers[i].use == ON_STICK && fingers[i].button == SIGN_DPAD) held = directions();
    sign(to, n, most, SIGN_DPAD, pad_at[0], pad_at[1], pad_r, whole, 0.8f);
    for (int i = 0; i < 4; i++) {
        static const unsigned int bits[] = {PAD_UP, PAD_RIGHT, PAD_DOWN, PAD_LEFT};
        static const float out_x[] = {0, 1, 0, -1}, out_y[] = {-1, 0, 1, 0};
        if (!(held & bits[i]) || *n == most) continue;
        sign(to, n, most, SIGN_DPAD, pad_at[0], pad_at[1], pad_r, 1, 1);
        TouchSign* s = &to[*n - 1];
        float half = s->w / 2, from = INSIDE, x = half + (out_x[i] > 0 ? from : out_x[i] < 0 ? -half : -HALF), y = half + (out_y[i] > 0 ? from : out_y[i] < 0 ? -half : -HALF);
        float w = out_x[i] ? half - from : 2 * HALF, h = out_y[i] ? half - from : 2 * HALF;       /* this arm in the whole sign, in points */
        s->part[0] += s->part[2] * x / s->w; s->part[1] += s->part[3] * y / s->h; s->part[2] *= w / s->w; s->part[3] *= h / s->h;
        s->x += x; s->y += y; s->w = w; s->h = h;
    }
}
int touch_signs(TouchSign* to, int most) {
    Button b[BUTTONS];
    int n = 0, count = buttons_now(b);
    float at[2], knob[2] = {stick_at[0], stick_at[1]};
    if (menu_shown) { back_at(at); sign(to, &n, most, SIGN_BACK, at[0], at[1], PAUSE, 0, 0.7f); }
    if (shown || layout == TOUCH_CHESS) { float r = pause_now(at); int lit = arranging && arranged == SIGN_PAUSE; sign(to, &n, most, SIGN_PAUSE, at[0], at[1], r, lit, lit ? 1 : 0.7f); }
    const float knob_r = KNOB * stick_r / STICK;
    for (int i = 0; i < FINGERS; i++) if (fingers[i].use == ON_STICK && fingers[i].button != SIGN_DPAD) {
        float x = fingers[i].x - stick_at[0], y = fingers[i].y - stick_at[1], far = hypotf(x, y), most_far = stick_r - knob_r + 12, k = far > most_far ? most_far / far : 1;
        if (layout == TOUCH_MOTOR) { knob[0] += SDL_clamp(x, -most_far, most_far); continue; }
        knob[0] += x * k; knob[1] += y * k;
    }
    if ((shown || in_menu) && dpad()) dpad_signs(to, &n, most, arranging && arranged == SIGN_DPAD);
    if (shown && sticks()) {
        sign(to, &n, most, layout == TOUCH_MOTOR ? SIGN_STEER : SIGN_STICK, stick_at[0], stick_at[1], stick_r, 0, 0.8f);
        sign(to, &n, most, SIGN_KNOB, knob[0], knob[1], knob_r, arranging && arranged == SIGN_STICK, 0.8f);
    }
    for (int i = 0; i < count; i++) {
        int pressed = (b[i].sign == SIGN_RUN && running) || (arranging && b[i].sign == arranged);
        for (int k = 0; k < FINGERS; k++) pressed |= fingers[k].use == ON_BUTTONS && (fingers[k].button == b[i].sign || (fingers[k].gas && b[i].sign == SIGN_GAS)) && b[i].sign != SIGN_RUN;
        sign(to, &n, most, b[i].sign, b[i].x, b[i].y, b[i].r, pressed, pressed ? 1 : 0.8f);
    }
    return n;
}

/* For tests: tick:finger:x:y, one after the other with commas. The finger comes down there or moves there, in hundredths of the window
   from the top left; without x and y it is lifted. */
void tilt_pretend(const char* list, int tick) {
    pretends = true; pretended_tilt = 0;
    for (int at; list && *list; list = strchr(list, ',') ? strchr(list, ',') + 1 : 0) { float to; if (SDL_sscanf(list, "%d:%f", &at, &to) == 2 && at <= tick) pretended_tilt = to; }
}
void touch_pretend(const char* list, int tick) {
    static int done = -1;
    static bool is_down[FINGERS];
    if (tick == done) return;
    for (int from = done, at, which, n; list && *list; list = strchr(list, ',') ? strchr(list, ',') + 1 : 0) {
        float x = 0, y = 0;
        if ((n = SDL_sscanf(list, "%d:%d:%f:%f", &at, &which, &x, &y)) < 2 || at <= from || at > tick || which < 1 || which > FINGERS) continue;
        SDL_Event e = {0};
        e.type = n < 4 ? SDL_EVENT_FINGER_UP : is_down[which - 1] ? SDL_EVENT_FINGER_MOTION : SDL_EVENT_FINGER_DOWN;
        is_down[which - 1] = n == 4;
        e.tfinger.fingerID = which; e.tfinger.x = x / 100; e.tfinger.y = y / 100;
        if (n < 4) for (int i = 0; i < FINGERS; i++) if (fingers[i].id == (SDL_FingerID)which) { e.tfinger.x = fingers[i].x / width; e.tfinger.y = fingers[i].y / height; }
        touch_event(&e, SDL_GetKeyboardFocus());
    }
    done = tick;
}
