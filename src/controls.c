/* The controls page: what each button does, for the gamepad that is used and for the keyboard, shown with the gamepad's own pictures.
   It takes the place of the original's page for the controller, on that page's own background, and also comes up over a paused fight.
   While it is up, the game gets no buttons. input.c keeps what is chosen here. */
#include "libmkparticle/pfxfont.h"
#include "platform/display_metrics.h"
#include "runtime/fonts.h"
#include "input.h"
#include "scene.h"
#include "window.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const char* const does[KEY_DOES] = {"ATTACK 1", "ATTACK 2", "ATTACK 3", "ATTACK 4", "BLOCK", "CHANGE STYLE", "THROW", "PICK UP WEAPON",
    "UP", "DOWN", "LEFT", "RIGHT", "LOOK UP", "LOOK DOWN", "LOOK LEFT", "LOOK RIGHT"};
static const char* const in_konquest[KEY_DOES] = {"PUNCH", "ITEMS", "INTERACT", 0, "RUN"};
static const char* const tabs[] = {"CONTROLLER", "KEYBOARD", "TOUCH"};
enum { SET_TOUCH = SETS };       /* only on a phone or tablet. It has no buttons to choose, but two lines: what moves the fighter, and the page to arrange them */
enum { LEFT = 60, RIGHT = 580, GAP = 20, ROW = 28, TOP = 146, TAB_TOP = 66, FOOT = 438, PATIENCE = 600 };
enum { PAD_LEFT_EDGE = 130, PAD_RIGHT_EDGE = 510, WAITS_LEFT = 150, WAITS_RIGHT = 490, WAITS_TOP = 165, WAITS_BOTTOM = 330, NO_LEFT = 260, NO_RIGHT = 380, NO_TOP = 280, NO_BOTTOM = 314, BACK_LEFT = 60, BACK_RIGHT = 160, BACK_TOP = 18, BACK_BOTTOM = 52 };
enum { SHUT, SHOWN, LISTENS, ARRANGES };
enum { MOVERS, ARRANGE, TOUCH_LINES, TOUCH_TOP = 150, TOUCH_ROW = 44 };
enum { FRAME_LEFT = 215, FRAME_RIGHT = 425, FRAME_TOP = 140, FRAME_BOTTOM = 296, SIZE_TOP = 190, USUAL_TOP = 224, DONE_TOP = 258, LINE = 30 };      /* in the middle, where no button usually is */
static int state, set, at, over_game, before, closing, own, behind, who, waits;      /* who: opened it, player one or two; at: a line, first the buttons, then the vibration, the haptics and the light if there are any, and the reset; waits: ticks left for a button */

static int tab_count(void) { return SETS + by_touch(); }
static int buttons(void) { return set == SET_TOUCH ? 0 : set == SET_KEYS ? KEY_DOES : PAD_DOES; }
static int vibrates(void) { return set == SET_PAD; }
static int shines(void) { return vibrates() && input_has_light(); }
static int feels(void) { return vibrates() && input_has_haptics(); }
static int lines(void) { return set == SET_TOUCH ? TOUCH_LINES : buttons() + vibrates() + feels() + shines() + 1; }
static int is_reset(int i) { return set != SET_TOUCH && i == lines() - 1; }
static int is_haptics(int i) { return feels() && i == buttons() + 1; }
static int is_light(int i) { return shines() && i == buttons() + 1 + feels(); }
static int across(void) { return set == SET_KEYS ? 2 : 1; }        /* a gamepad's buttons stand in one column, beside what they do in Konquest */
static int half(void) { return buttons() / across(); }
static int below(void) { return vibrates() + feels() + shines(); }       /* before the reset, two in a row; of an odd number, the reset takes the place beside the last */
static int rows(void) { return half() + 1 + below() / 2; }
static int by_touching(void) { return input_look(who) == LOOK_TOUCH; }
static void arrange(int on) { touch_arrange(on); state = on ? ARRANGES : SHOWN; before = ~0; }

int controls_shown(void) { return state != SHUT; }
void controls_gone(void) { if (state == ARRANGES) touch_arrange(0); state = SHUT; behind = 0; }      /* the original's page is gone, for whatever reason */
/* What of the original's page stays: its background. */
int controls_hides(const char* picture) { return behind && !own && strncmp(picture, "CONTROLLERLBACK", 15) != 0; }
void controls_open(int in_game) {
    if (state != SHUT) return;
    state = SHOWN; over_game = in_game; behind = !in_game; before = ~0; closing = 0; at = 0;
    who = flow_signs_for(); set = input_look(who) == LOOK_KEYS ? SET_KEYS : by_touching() ? SET_TOUCH : SET_PAD; input_page(who);
}

/* Where a line is, for the picture and the mouse alike. */
static void place(int i, float* l, float* t, float* r, float* b) {
    if (set == SET_TOUCH) { *l = PAD_LEFT_EDGE; *r = PAD_RIGHT_EDGE; *t = TOUCH_TOP + i * TOUCH_ROW; *b = *t + TOUCH_ROW - 6; return; }
    float middle = (LEFT + RIGHT) / 2.0f, from = across() == 1 ? PAD_LEFT_EDGE : LEFT, to = across() == 1 ? PAD_RIGHT_EDGE : RIGHT;
    if (i < buttons()) {
        *l = i < half() ? from : middle + GAP / 2; *r = across() == 1 || i >= half() ? to : middle - GAP / 2; *t = TOP + (i % half()) * ROW; *b = *t + ROW - 3;
        return;
    }
    *t = TOP + half() * ROW + 6; *b = *t + 25; from = LEFT; to = RIGHT;
    if (!vibrates()) { *l = from; *r = to; return; }
    i -= buttons(); *t += i / 2 * ROW; *b += i / 2 * ROW;
    if (i == below() && i % 2 == 0) { *l = from; *r = to; return; }
    *l = i % 2 ? middle + 2 : from; *r = i % 2 ? to : middle - 2;
}
static void tab_place(int i, float* l, float* r) { float each = (RIGHT - LEFT - 80) / (float)tab_count(); *l = LEFT + 40 + i * each; *r = *l + each - 6; }

static void turn(int way) { set = (set + tab_count() + way) % tab_count(); at = 0; }
static void choose(void) {
    if (set == SET_TOUCH) { if (at == MOVERS) fight_choose_dpad((fight_dpad() + 1) % 3); else arrange(1); return; }
    if (at < buttons()) {
        if (set == SET_PAD && !input_pad_name()) return;        /* nothing could answer */
        state = LISTENS; waits = PATIENCE; input_listen(set);
    }
    else if (is_reset(at)) input_reset(set);
    else if (is_haptics(at)) input_set_haptics(!input_haptics());
    else if (is_light(at)) input_set_light(!input_light());
    else input_set_vibration(!input_vibration());
}

/* Every tick: takes the buttons while the page is up. */
unsigned int controls_step(unsigned int held) {
    if (closing) {          /* until the button is let go; then the original's page behind is told to go, too */
        if (held) return 0;
        closing = 0;
        return behind ? pointer_usual_back() : 0;
    }
    if (state == SHUT) return held;
    unsigned int pressed = held & ~before;
    float x, y, l, t, r, b;
    int click, back, moved = pointer_page(&x, &y, &click, &back);
    before = held;
    if (state == LISTENS) {
        int heard = input_heard();
        if (click && ((x >= NO_LEFT && x <= NO_RIGHT && y >= NO_TOP && y <= NO_BOTTOM) || x < WAITS_LEFT || x > WAITS_RIGHT || y < WAITS_TOP || y > WAITS_BOTTOM)) back = 1;
        if (--waits <= 0 || (set == SET_PAD && !input_pad_name())) back = 1;
        if (back && heard == HEARD_NOTHING) { input_listen(-1); heard = HEARD_CANCEL; }
        if (heard == HEARD_NOTHING) return 0;
        if (heard != HEARD_CANCEL) input_bind(set, at, heard);
        state = SHOWN; before = ~0;
        return 0;
    }
    if (state == ARRANGES) {
        if (click && x >= FRAME_LEFT && x <= FRAME_RIGHT) {
            if (y >= SIZE_TOP && y < SIZE_TOP + LINE) { if (x < FRAME_LEFT + 50) touch_place_size(-1); else if (x > FRAME_RIGHT - 50) touch_place_size(1); }
            else if (y >= USUAL_TOP && y < USUAL_TOP + LINE) touch_usual_places();
            else if (y >= DONE_TOP && y < DONE_TOP + LINE) back = 1;
        }
        if (back || pressed & (PAD_3 | PAD_START | pointer_usual_back())) arrange(0);
        return 0;
    }
    if (at >= lines()) at = lines() - 1;       /* the gamepad with the light is gone */
    int hit = -1, column = at < buttons() ? at / half() : (at - buttons()) % 2, row = at < buttons() ? at % half() : half() + (at - buttons()) / 2;
    for (int i = 0; i < lines(); i++) { place(i, &l, &t, &r, &b); if (x >= l && x <= r && y >= t && y <= b) hit = i; }
    if ((moved || click) && hit >= 0) at = hit;
    if (click && hit >= 0) { choose(); return 0; }
    if (click) for (int i = 0; i < tab_count(); i++) { tab_place(i, &l, &r); if (x >= l && x <= r && y >= TAB_TOP - 6 && y <= TAB_TOP + 24) { set = i; at = 0; return 0; } }
    if (click && y >= FOOT - 8 && x > (LEFT + RIGHT) / 2) back = 1;
    if (click && by_touching() && x <= BACK_RIGHT + 10 && y <= BACK_BOTTOM + 8) back = 1;

    if (set == SET_TOUCH) { if (pressed & (PAD_UP | PAD_DOWN)) at = !at; if (at == MOVERS && pressed & (PAD_LEFT | PAD_RIGHT)) fight_choose_dpad((fight_dpad() + (pressed & PAD_LEFT ? 2 : 1)) % 3); pressed &= ~(PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT); }
    if (pressed & (PAD_UP | PAD_DOWN)) row = (row + (pressed & PAD_UP ? rows() - 1 : 1)) % rows();
    if (pressed & (PAD_LEFT | PAD_RIGHT)) column = !column;
    if (pressed & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT)) { at = row < half() ? (column < across() ? column : 0) * half() + row : buttons() + (row - half()) * 2 + column; if (at >= lines()) at = lines() - 1; }
    if (pressed & PAD_STYLE) turn(-1);
    else if (pressed & PAD_THROW) turn(1);
    else if (back || pressed & pointer_usual_back()) {
        state = SHUT; closing = 1;
    }
    else if (pressed & PAD_3) choose();
    return 0;
}

/* ---- the picture ---- */
#define sign page_sign
#define words page_words

static void corner(SpriteVertex* v, float x, float y, float u, float w, const unsigned char c[4]) {
    memset(v, 0, sizeof *v);
    v->pos[0] = (x + (screen_width - 640) / 2) / screen_width; v->pos[1] = y / screen_height; v->uv[0] = u; v->uv[1] = w;
    v->box[2] = v->box[3] = 1;
    memcpy(v->color, c, 4);
}
static void box(float l, float t, float r, float b, int lit, int solid) {        /* lit as the sky behind the tower; 2 is white */
    unsigned char c[4] = {lit == 2 ? 255 : lit ? 38 : 0, lit == 2 ? 255 : lit ? 112 : 0, lit == 2 ? 255 : lit ? 92 : 0, (unsigned char)solid};
    SpriteVertex v[4];
    corner(&v[0], l, b, 0, 1, c); corner(&v[1], l, t, 0, 0, c); corner(&v[2], r, t, 1, 0, c); corner(&v[3], r, b, 1, 1, c);
    sprite_pixels(1, 0, 0, 0, 0x3300, 5, 6, v);
}
void page_shade(float l, float t, float r, float b, int solid) { box(l, t, r, b, 0, solid); }
void page_sign(const unsigned char* picture, float x, float y, float size) {       /* its middle */
    static const unsigned char white[4] = {255, 255, 255, 255};
    SpriteVertex v[4];
    float h = size / 2;
    if (picture == 0) return;
    corner(&v[0], x - h, y + h, 0, 1, white); corner(&v[1], x - h, y - h, 0, 0, white); corner(&v[2], x + h, y - h, 1, 0, white); corner(&v[3], x + h, y + h, 1, 1, white);
    sprite_pixels(1, picture, BUTTON_SIDE, BUTTON_SIDE, 0x3300, 5, 6, v);
}
enum { LETTER = 11, PAUSE_LETTER = 5 };      /* half as high as a capital, in the menus' font and in the pause menu's smaller one */
/* side: 0 begins at x, 1 around x, 2 ends at x; y is the middle of the line. Gives the width. */
extern PfxFontSlot* pause_font(int which);
float page_words(const char* text, float x, float y, float size, int side, int shade) {
    static const int liked[] = {6, 5, 4, 3, 2, 1, 0, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17};
    static PfxFontString s;
    PfxFontSlot* font = over_game ? pause_font(3) : 0;
    int letter = font ? PAUSE_LETTER : LETTER;
    if (font) size *= 1.35f;
    for (size_t i = 0; i < sizeof liked / sizeof *liked && font == 0; i++) if (font_table[liked[i]].slot.face && font_table[liked[i]].slot.metrics) font = &font_table[liked[i]].slot;
    if (font == 0) return 0;
    pfxfont_string_init(&s); pfxfont_string_set(&s, font, text, 0, 0);
    float (*m)[4] = (float (*)[4])s.transform->elements, wide = s.width * size;
    m[0][0] = m[1][1] = size;
    for (PfxFontInstance* i = &s.instance0; i; i = i->next) i->rgba[0] = i->rgba[1] = i->rgba[2] = (unsigned char)shade;
    pfxfont_begin_render(); pfxfont_string_render(&s, x - wide * side / 2, screen_height - (y + letter * size)); pfxfont_end_render();
    pfxfont_string_cleanup(&s);
    return wide;
}
/* A gamepad's name comes from its maker: in capitals, without what the font lacks, and not longer than the page. */
static void tidy(char* to, size_t room, const char* from) {
    size_t n = 0;
    for (; *from && n + 1 < room; from++) if (*from >= ' ' && *from < 127 && !strchr("[]{}|<>=+", *from)) to[n++] = *from >= 'a' && *from <= 'z' ? *from - 32 : *from;
    to[n] = 0;
}

/* What a line below the buttons says. */
static void option_line(int i, float l, float r, float y, int shade) {
    const char *name = is_haptics(i) ? "HAPTICS" : is_light(i) ? "LIGHT" : "VIBRATION", *now = is_haptics(i) ? input_haptics() ? "DUALSENSE" : "ORIGINAL" : (is_light(i) ? input_light() : input_vibration()) ? "ON" : "OFF";
    if (is_reset(i)) { words("RESET TO DEFAULTS", (l + r) / 2, y, 0.8f, 1, shade == 255 ? 255 : input_usual(set) ? 90 : 170); return; }
    words(name, l + 12, y, 0.8f, 0, shade); words(now, r - 12, y, 0.8f, 2, shade);
}
static void button_line(int i, float l, float r, float y, int shade) {
    const unsigned char* picture = input_picture(set, input_bound(set, i));
    if (set == SET_KEYS) {
        float wide = words(does[i], l + 12, y, 0.8f, 0, shade);
        if (in_konquest[i]) words(in_konquest[i], l + 24 + wide, y, 0.62f, 0, shade * 5 / 9);
        sign(picture, r - 22, y, 24);
        return;
    }
    sign(picture, l + 32, y, 27);
    words(does[i], l + 74, y, 0.8f, 0, shade);
    if (in_konquest[i]) words(in_konquest[i], l + 250, y, 0.72f, 0, shade * 3 / 4);
}
static void touch_line(int i, float l, float r, float y, int shade) {
    static const char* const movers[] = {"STICK", "D-PAD", "BOTH"};
    if (i == ARRANGE) { words("ARRANGE THE FIGHT BUTTONS", (l + r) / 2, y, 0.9f, 1, shade); return; }
    words("MOVE IN FIGHTS WITH", l + 16, y, 0.9f, 0, shade); words(movers[fight_dpad() % 3], r - 16, y, 0.9f, 2, shade);
}
/* A minus or a plus: the letters have a button in place of + */
static void bars(float x, float y, int plus) { box(x - 6, y - 1, x + 6, y + 1, 2, 255); if (plus) box(x - 1, y - 6, x + 1, y + 6, 2, 255); }
static void frame_draw(void) {
    static const unsigned char gold[3] = {190, 140, 30}, white[3] = {255, 255, 255}, grey[3] = {150, 165, 160};
    char said[32];
    const int middle = (FRAME_LEFT + FRAME_RIGHT) / 2;
    PfxFontSlot* font = window_font(FONT_LINE);
    if (over_game) { sprites_clear(1); }
    box(-400, 0, 1040, 480, 0, over_game ? 90 : 150);
    window_frame(FRAME_LEFT, FRAME_TOP, FRAME_RIGHT, FRAME_BOTTOM);
    window_words(window_font(FONT_TITLE), "FIGHT BUTTONS", middle, FRAME_TOP + WINDOW_TITLE, 1, gold);
    snprintf(said, sizeof said, touch_place_one() ? "SIZE %d%%" : "ALL SIZES %d%%", touch_place_size(0) * 10);
    window_row(FRAME_LEFT + 4, FRAME_RIGHT - 4, SIZE_TOP, SIZE_TOP + LINE - 4, 1);
    window_words(font, said, middle, SIZE_TOP + 18, 1, white); bars(FRAME_LEFT + 24, SIZE_TOP + 13, 0); bars(FRAME_RIGHT - 24, SIZE_TOP + 13, 1);
    window_words(font, "RESET", middle, USUAL_TOP + 18, 1, grey); window_words(font, "DONE", middle, DONE_TOP + 18, 1, white);
    words("DRAG A BUTTON TO MOVE IT. TOUCH IT TO CHANGE ITS SIZE", 320, FRAME_TOP - 34, 0.62f, 1, 255);
}
void controls_draw(void) {
    float l, t, r, b;
    char name[48];
    if (state == SHUT) return;
    own = 1;
    native_menu_layer(1);
    if (state == ARRANGES) { frame_draw(); native_menu_layer(0); own = 0; return; }
    const char* pad = input_pad_name();
    int touch = by_touching();
    if (over_game) { sprites_clear(1); box(-400, 0, 1040, 480, 0, 225); }
    words("CONTROLS", 320, 36, 1.3f, 1, 255);
    if (!touch) { sign(input_sign(who, PAD_STYLE, 0), LEFT + 14, TAB_TOP + 9, 34); sign(input_sign(who, PAD_THROW, 0), RIGHT - 14, TAB_TOP + 9, 34); }
    for (int i = 0; i < tab_count(); i++) {
        tab_place(i, &l, &r);
        box(l, TAB_TOP - 6, r, TAB_TOP + 24, i == set, i == set ? 190 : 120);
        words(tabs[i], (l + r) / 2, TAB_TOP + 9, 0.9f, 1, i == set ? 255 : 130);
    }
    if (set == SET_PAD) {
        if (pad) tidy(name, sizeof name, pad);
        words(pad ? name : "NO CONTROLLER CONNECTED", 320, 101, 0.72f, 1, 200);
        if (pad) words(input_own() ? "SAVED FOR THIS CONTROLLER" : "SHARED BY ALL CONTROLLERS", 320, 115, 0.55f, 1, 120);
        words("IN FIGHTS", PAD_LEFT_EDGE + 74, 136, 0.58f, 0, 190); words("IN KONQUEST", PAD_LEFT_EDGE + 250, 136, 0.58f, 0, 190);
    } else if (set == SET_TOUCH) words("KONQUEST, PUZZLE KOMBAT AND MOTOR KOMBAT KEEP THEIR OWN BUTTONS", 320, 116, 0.6f, 1, 130);
    else words("THE SMALL WORDS ARE FOR KONQUEST", 320, 116, 0.6f, 1, 130);
    for (int i = 0; i < lines(); i++) {
        int lit = i == at, shade = lit ? 255 : 170;
        place(i, &l, &t, &r, &b);
        box(l, t, r, b, lit, lit ? 190 : 130);
        if (set == SET_TOUCH) touch_line(i, l, r, (t + b) / 2, shade); else if (i < buttons()) button_line(i, l, r, (t + b) / 2, set == SET_PAD && !pad ? shade / 2 : shade); else option_line(i, l, r, (t + b) / 2, shade);
    }
    if (touch) { box(BACK_LEFT, BACK_TOP, BACK_RIGHT, BACK_BOTTOM, 1, 210); words("BACK", (BACK_LEFT + BACK_RIGHT) / 2, (BACK_TOP + BACK_BOTTOM) / 2, 0.95f, 1, 255); }
    else if (state != LISTENS) {
        sign(input_sign(who, PAD_3, 0), 190, FOOT + 8, 26); words("CHANGE", 210, FOOT + 8, 0.85f, 0, 200);
        sign(input_sign(who, pointer_usual_back(), 0), 380, FOOT + 8, 26); words("BACK", 400, FOOT + 8, 0.85f, 0, 200);
    }
    if (state == LISTENS) {
        box(-400, 0, 1040, 480, 0, 170);
        box(WAITS_LEFT - 2, WAITS_TOP - 2, WAITS_RIGHT + 2, WAITS_BOTTOM + 2, 1, 255); box(WAITS_LEFT, WAITS_TOP, WAITS_RIGHT, WAITS_BOTTOM, 0, 235);
        words(does[at], 320, WAITS_TOP + 26, 1.1f, 1, 255);
        words(set == SET_KEYS ? "PRESS THE NEW KEY" : "PRESS THE NEW BUTTON", 320, WAITS_TOP + 58, 0.9f, 1, 225);
        words("IF IT IS IN USE, THE TWO TRADE PLACES", 320, WAITS_TOP + 82, 0.58f, 1, 140);
        box(NO_LEFT, NO_TOP, NO_RIGHT, NO_BOTTOM, 1, 200);
        const unsigned char* no = touch ? 0 : input_look(who) == LOOK_KEYS ? input_sign(who, pointer_usual_back(), 0) : set == SET_KEYS ? input_sign(who, pointer_usual_back(), 0) : input_picture(SET_PAD, CONTROL_START);
        sign(no, NO_LEFT + 18, (NO_TOP + NO_BOTTOM) / 2, 24); words("CANCEL", no ? 330 : 320, (NO_TOP + NO_BOTTOM) / 2, 0.85f, 1, 255);
    }
    native_menu_layer(0);
    own = 0;
}
