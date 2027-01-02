/* The quests of Konquest, by realm: what people have asked of Shujinko, who it was, and what of it is done. The page opens from the pause
   menu and from the map. One quest can be marked: the map then shows who asked for it (marks.c). Below them is what treasure there is. The game has no such list, but its scripts mark every quest they give as started and as done, and it has a line of
   text for nearly all of them. Both are read here and none of it is written, so quests from before this page existed are on it too. */
#include "words.h"
#include "game/game_info.h"
#include "game/konquest_items.h"
#include "game/konquest_pdata.h"
#include "game/konquest_save.h"
#include "game/nbc.h"
#include "platform/display_metrics.h"
#include "runtime/fonts.h"
#include "runtime/mk_cmdscript.h"
#include "scene.h"
#include "quests.h"
#include "marks.h"
#include "waypoints.h"
#include "window.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void sprite_add(int which, const RwTexture* texture, int from, int to, const SpriteVertex corners[4]);
extern void menu_sound(int sound);
extern int get_num_puis(void);

enum { EARTH, NETHER, CHAOS, OUTWORLD, ORDER, EDENIA, REALMS, YOUNG };       /* YOUNG: the Earthrealm of his youth, which he leaves for good */
enum { CLERIC = 114, CLERIC_CHEST = 621 };      /* the scripts call this one done when it is given; it is done when its chest is open */
enum { TEXTS = 0x40000, TEXT_FONT = 6 };
enum { STARTED = 2, DONE = 4 };         /* kinds of marks: get_konq_profile_value */
static const struct Quest { int realm, number, text; const char* ours; } quests[] = {
#include "quests.inc"
};
enum { QUESTS = sizeof quests / sizeof *quests, LINES = QUESTS * 5 + 80, LETTERS = 64 };
static const char* const names[REALMS] = {"EARTHREALM", "NETHERREALM", "CHAOSREALM", "OUTWORLD", "ORDERREALM", "EDENIA"};

/* The page, from the left and the top of the middle 640 */
enum { LEFT = 50, RIGHT = 590, TOP = 26, LIST = 126, END = 418, BOTTOM = 446, ROW = 19, APART = 7 };
enum { TITLE, WORDS, MORE, WHO };        /* MORE, WHO: a quest's further lines, and who asked */
/* the letters that stand for the button that goes back: sprites.c */
#ifdef MKD_PS2
#define GO_SIGN '{'
#define BACK_SIGN (pointer_usual_back() == PAD_1 ? '}' : pointer_usual_back() == PAD_4 ? '=' : '+')
#else
#define GO_SIGN '+'
#define BACK_SIGN (pointer_usual_back() == PAD_1 ? '=' : pointer_usual_back() == PAD_4 ? '{' : '}')
#endif
static struct Line { int kind, state, quest; char text[LETTERS + 32]; } lines[LINES];
static int open, over_map, closing, realm, first, at, count, found, whole, repeat;      /* at: the line chosen, the first of a quest or a hint */
static unsigned int before;

/* For tests: MKD_QUESTS=1 prints each page, 2 also makes up a state for every quest and leaves the save alone, 3 with no treasure found. */
static int made_up(const struct Quest* q) { const char* t = getenv("MKD_QUESTS"); return t && *t >= '2' ? 1 + (q->number * 7 + q->text) % 4 : 0; }
static int done(const struct Quest* q) {
    if (made_up(q)) return made_up(q) == 2;
    if (!get_konq_profile_value(DONE, q->number)) return 0;
    return q->number != CLERIC || get_u8_bit(p1_profile_konquest->inventory_bits, get_num_puis(), CLERIC_CHEST);
}
static int met(const struct Quest* q) { return made_up(q) ? made_up(q) < 4 : get_konq_profile_value(STARTED, q->number) || get_konq_profile_value(DONE, q->number); }
static int away(const struct Quest* q) { return q->realm == YOUNG && konquest_pdata->region_index != 1; }
static int in(const struct Quest* q, int r) { return q->realm == r || (q->realm == YOUNG && r == EARTH); }

static void add(int kind, int state, const char* text, int length) {
    if (count == LINES) return;
    lines[count].kind = kind; lines[count].state = state; lines[count].quest = 0;
    snprintf(lines[count++].text, sizeof lines->text, "%.*s", length, text);
}
float quest_width(const char* text) {
    static PfxFontString s;
    PfxFontSlot* font = &font_table[TEXT_FONT].slot;
    if (font->face == 0) return 0;
    pfxfont_string_init(&s); pfxfont_string_set(&s, font, text, 0, 0);
    float w = s.width;
    pfxfont_string_cleanup(&s);
    return w;
}
/* one quest or who asked for it, over as many lines as it takes */
static void add_text(int kind, int more, int state, const char* text, float wide) {
    char line[LETTERS + 32];
    text = SAY(text);
    for (; *text; kind = more) {
        int fits = 0, i = 1;
        for (; i < LETTERS && text[i - 1]; i++) {
            if (text[i] != ' ' && text[i] != 0) continue;
            snprintf(line, sizeof line, "%.*s", i, text);
            if (fits && quest_width(line) > wide) break;
            fits = i;
        }
        if (fits == 0) fits = i;
        add(kind, state, text, fits);
        for (text += fits; *text == ' '; text++) {}
    }
}
static void add_quest(int state, const char* text) { add_text(WORDS, MORE, state, text, RIGHT - LEFT - 74); }
#define ON_MAP "On the map"
static int marked(int quest) { return quest && quest == quest_marked(); }
static float on_map(void) { return RIGHT - 28 - quest_width(ON_MAP); }       /* where it begins, beside who asked for the marked one */
/* what a line shows beside it, and the title of its group */
enum { GOING = 1, GONE, FINISHED, HINT };
static void add_treasure(int region, const char* title) {
    char text[160];
    int so_far, all;
    treasure_count(region, &so_far, &all);
    snprintf(text, sizeof text, SAY("%s: %d OF %d"), SAY(title), so_far, all);
    add(TITLE, HINT, text, LETTERS);
    for (int i = 0; treasure_hint(region, i, text, sizeof text); i++) add_quest(HINT, text);
}
static void show(int r) {
    const char* titles[] = {"", "ACTIVE", gate_on() ? "ACTIVE, IN THE VILLAGE OF HIS YOUTH" : "LEFT BEHIND IN YOUTH", "FINISHED"};
    realm = r; first = at = count = found = whole = 0;
    for (int i = 0; i < QUESTS; i++) if (in(&quests[i], r)) { whole++; found += met(&quests[i]); }
    for (int state = GOING; state <= FINISHED; state++) {
        int any = 0;
        for (int i = 0; i < QUESTS; i++) {
            const struct Quest* q = &quests[i];
            if (!in(q, r) || !met(q) || (done(q) ? FINISHED : away(q) ? GONE : GOING) != state) continue;
            if (!any++) { add(TITLE, state, titles[state], LETTERS); }
            const char* text = q->ours ? q->ours : get_string_by_id(TEXTS | q->text);
            int from = count;
            add_quest(state, text ? text : "?");
            const Giver* g = giver_of(q->number);
            char who[80];
            snprintf(who, sizeof who, SAY("Asked by %s"), SAY(g ? g->who : "somebody"));
            add_text(WHO, WHO, state, who, (marked(q->number) ? on_map() - 14 : RIGHT - 28) - (LEFT + 40));       /* the marked one leaves room for ON_MAP */
            for (int k = from; k < count; k++) lines[k].quest = q->number;
        }
    }
    if (treasure_on()) {
        static const int regions[REALMS] = {2, 3, 4, 5, 6, 7};
        if (r == EARTH && konquest_pdata->region_index == 1) add_treasure(1, "TREASURE IN THE VILLAGE");
        else add_treasure(regions[r], "TREASURE");
        if (r == EARTH && konquest_pdata->region_index != 1) add_treasure(1, "TREASURE IN THE VILLAGE OF HIS YOUTH");
    }
    while (at < count && lines[at].kind != WORDS) at++;
    if (getenv("MKD_QUESTS")) {
        printf("quests %s %d of %d\n", names[r], found, whole);
        for (int i = 0; i < count; i++) printf("  %d %s\n", lines[i].state, lines[i].text);
    }
}

static int realm_of(int region) { static const int r[] = {EARTH, EARTH, EARTH, NETHER, CHAOS, OUTWORLD, ORDER, EDENIA, EARTH}; return r[region < 0 || region > 8 ? 0 : region]; }
int quest_region(int number) {
    static const int regions[] = {2, 3, 4, 5, 6, 7, 0, 1};
    for (int i = 0; i < QUESTS; i++) if (quests[i].number == number) return met(&quests[i]) && !done(&quests[i]) ? regions[quests[i].realm] : 0;
    return 0;
}
int quests_up(void) { return open; }
void quests_shut(void) { open = 0; }
void quests_open(int region, int on_map) {
    if (region < 0) region = konquest_pdata->region_index;
    open = 1; over_map = on_map; closing = 0; before = ~0u; repeat = 0;
    show(realm_of(region));
}

static float above(int i) { return i == 0 ? 0 : lines[i].kind == TITLE ? 16 : lines[i].kind == WORDS ? APART : lines[i].kind == WHO ? -2 : 0; }
static float tall(int from, int to) { float t = 0; for (int i = from; i < to; i++) t += (i > from ? above(i) : 0) + ROW; return t; }
/* The list moves by whole quests. The last place it goes to is the first from where all the rest is seen. */
static int next(int i, int way) { do i += way; while (i > 0 && i < count && lines[i].kind >= MORE); return i; }
static int most(void) { int i = 0; while (i < count && tall(i, count) > END - LIST) i = next(i, 1); return i; }
static void follow(void) {      /* so that the chosen one is seen, and its heading if it is the first below it */
    int top = at > 0 && lines[at - 1].kind == TITLE ? at - 1 : at;
    if (first > top) first = top;
    while (first < top && tall(first, next(at, 1)) > END - LIST) first = next(first, 1);
}
static void choose(int to) { if (to != at) { at = to; menu_sound(0); } follow(); }
static void scroll(int way) {
    int to = at;
    for (int step = way < 0 ? -1 : 1; way; way -= step) {
        int i = to;
        do i = next(i, step); while (i > 0 && i < count && lines[i].kind == TITLE);
        if (i <= 0 && (count == 0 || lines[0].kind == TITLE)) { first = 0; break; }
        if (i >= count) { first = most() > first ? most() : first; break; }
        to = i;
    }
    if (to != at) choose(to);
}
/* The chosen quest: marks it, or takes the mark away. From the map, it is shown there at once. */
static int can_mark(void) { return at < count && lines[at].quest && lines[at].state != FINISHED && (lines[at].state != GONE || gate_on()); }
static int act(void) {
    if (!can_mark()) return 0;
    int q = lines[at].quest, on = quest_marked() != q;
    quest_mark(on ? q : 0);
    int before_it = at - first;         /* the marked one may take a line more: the list again, with the same place in it */
    show(realm);
    for (at = 0; at < count - 1 && (lines[at].kind != WORDS || lines[at].quest != q); at++) {}
    first = at > before_it ? at - before_it : 0;
    while (first > 0 && lines[first].kind >= MORE) first--;
    follow();
    menu_sound(2);
    if (!on || !over_map) return 0;
    int r = quest_region(q);
    waypoints_show(r == 1 && konquest_pdata->region_index != 1 ? 2 : r);
    return 1;
}
static void turn(int way) { show((realm + REALMS + way) % REALMS); menu_sound(0); }

/* Every tick: takes the buttons while the page is up, and until the one that closed it is let go. */
void quests_step(unsigned int held[2]) {
    unsigned int now = held[0] | held[1], pressed = now & ~before;
    if (closing && !now) closing = 0;
    if (!open && !closing) return;
    before = now; held[0] = held[1] = 0;
    if (!open) return;
    if (!over_map && find_mkproc_pid(0x902B) == 0) { open = 0; return; }       /* the pause menu is gone */
    repeat = now & (PAD_UP | PAD_DOWN) ? repeat + 1 : 0;
    if (repeat > 24 && repeat % 5 == 0) pressed |= now & (PAD_UP | PAD_DOWN);
    if (pressed & (PAD_LEFT | PAD_STYLE)) turn(-1);
    else if (pressed & (PAD_RIGHT | PAD_THROW)) turn(1);
    else if (pressed & PAD_UP) scroll(-1);
    else if (pressed & PAD_DOWN) scroll(1);
    else if (pressed & PAD_3) { if (act()) { open = 0; closing = 1; } }
    else if (pressed & (PAD_1 | PAD_2 | PAD_4 | PAD_START | PAD_ITEM)) { open = 0; closing = 1; menu_sound(0); }
}

/* The mouse, a finger or the wheel */
unsigned int quests_point(const Pointer* p) {
    float x = p->x * screen_width - (screen_width - 640) / 2, y = p->y * 480;
    if (p->back & 2) return PAD_2;
    if (p->wheel) scroll(p->wheel > 0 ? -2 : 2);
    if (!(p->choose & 2)) return 0;
    if (x < LEFT || x > RIGHT || y < TOP || y > BOTTOM) return PAD_2;
    if (y > END + 6) return x > (LEFT + RIGHT) / 2 + 40 && can_mark() ? PAD_3 : PAD_2;
    if (y < LIST - 8) return x < (LEFT + RIGHT) / 2 ? PAD_LEFT : PAD_RIGHT;
    if (x > RIGHT - 40 && most()) { scroll(y < (LIST + END) / 2 ? -5 : 5); return 0; }
    float top = LIST - 5;       /* the chosen one's frame, from quests_draw */
    for (int i = first; i < count && top < END; i = next(i, 1)) {
        float high = tall(i, next(i, 1));
        if (i > first) top += above(i);
        if (y < top + high && lines[i].kind == WORDS) { choose(i); return can_mark() ? PAD_3 : 0; }
        top += high;
    }
    return 0;
}

static void shape(const float at[4][2], const unsigned char* c) {
    SpriteVertex v[4];
    memset(v, 0, sizeof v);
    for (int i = 0; i < 4; i++) {
        v[i].pos[0] = (at[i][0] + (screen_width - 640) / 2) / screen_width; v[i].pos[1] = at[i][1] / screen_height;
        memcpy(v[i].color, c, 3); v[i].color[3] = 255;
    }
    sprite_add(1, 0, 5, 6, v);
}
static void box(float l, float t, float r, float b, const unsigned char* c) { const float at[4][2] = {{l, b}, {l, t}, {r, t}, {r, b}}; shape(at, c); }
/* its point, and how far its back is from it */
static void arrow(float x, float y, float wide, float high, const unsigned char* c) { const float at[4][2] = {{x, y}, {x, y}, {x + wide, y + high}, {x + wide, y - high}}; shape(at, c); }
static void words(const char* text, float x, float y, int middle, const unsigned char* colour) { window_words(&font_table[TEXT_FONT].slot, text, x, y, middle, colour); }
void quests_draw(void) {
    static const unsigned char ground[3] = {30, 15, 13};
    static const unsigned char gold[3] = {190, 140, 30}, white[3] = {235, 235, 230}, grey[3] = {140, 150, 146}, dim[3] = {70, 74, 70}, who[3] = {150, 132, 96};
    char text[64];
    float middle = (LEFT + RIGHT) / 2;
    if (!open || controls_shown()) return;
    native_menu_layer(1);
    PfxFontSlot* line = window_font(FONT_LINE);
    window_frame(LEFT, TOP, RIGHT, BOTTOM);
    window_words(window_font(FONT_TITLE), "QUESTS", middle, TOP + WINDOW_TITLE, 1, gold);
    window_words(window_font(FONT_TITLE), names[realm], middle, TOP + 65, 1, white);
    arrow(middle - 118, TOP + 57, 9, 8, gold); arrow(middle + 118, TOP + 57, -9, 8, gold);
    snprintf(text, sizeof text, "%d of %d found", found, whole);
    words(text, middle, TOP + 89, 1, grey);
    if (count == 0) words("Nobody here has asked you for anything yet.", middle, LIST + 120, 1, grey);
    float y = LIST;
    for (int i = first; i < count; i++) {
        const struct Line* l = &lines[i];
        int on = marked(l->quest);
        const unsigned char* c = l->state == GOING ? white : grey;
        if (i > first) y += above(i);
        if (l->kind < MORE && y + tall(i, next(l->kind == TITLE && next(i, 1) < count && lines[next(i, 1)].kind != TITLE ? next(i, 1) : i, 1)) > END) break;       /* never half a quest, nor a heading alone */
        if (i == at) window_row(LEFT + 12, RIGHT - 20, y - 7, y + tall(i, next(i, 1)) - 3, 1);       /* as far above the capitals as below the last line: they stand 3 above their row */
        if (l->kind == TITLE) window_words(line, l->text, LEFT + 18, y + 11, 0, l->state == GOING || l->state == HINT ? gold : grey);
        else words(l->text, LEFT + 40, y + 15, 0, l->kind == WHO ? on ? gold : who : c);
        if (l->kind == WHO && on && lines[i - 1].kind != WHO) words(ON_MAP, on_map(), y + 15, 0, gold);
        if (l->kind == WORDS && l->state == HINT) box(LEFT + 23, y + 2, LEFT + 27, y + 6, grey);
        else if (l->kind == WORDS) {      /* a square, filled once it is done */
            float x = LEFT + 20, t = y - 1;
            box(x, t, x + 10, t + 10, l->state == GOING || on ? gold : l->state == FINISHED ? grey : dim);
            if (l->state != FINISHED) box(x + 2, t + 2, x + 8, t + 8, ground);
        }
        y += ROW;
    }
    if (most()) {
        float all = tall(0, count), high = END - LIST, part = high * high / all, at = LIST + (high - part) * first / most();
        box(RIGHT - 14, LIST, RIGHT - 10, END, dim); box(RIGHT - 14, at, RIGHT - 10, at + part, gold);
    }
    window_line(LEFT + 6, RIGHT - 6, END + 5, 60);
    snprintf(text, sizeof text, "%c  Back", BACK_SIGN);
    words(text, LEFT + 20, BOTTOM - 1, 0, grey);
    if (can_mark()) {
        snprintf(text, sizeof text, "%c  %s", GO_SIGN, lines[at].quest == quest_marked() ? "Remove the mark" : over_map ? "Show on the map" : "Mark on the map");
        words(text, RIGHT - 22 - quest_width(text), BOTTOM - 1, 0, grey);
    }
    native_menu_layer(0);
}
