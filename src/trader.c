/* The koin trader of Konquest: takes koins of one colour for koins of another. Ours, there is none in the original. He lives in a house
   that was empty. A platinum koin hangs over his door and his house is marked on the map, the same way in every realm that has one. */
#include "words.h"
#include "game/collision.h"
#include "game/game_info.h"
#include "game/konquest.h"
#include "game/konquest_items.h"
#include "game/konquest_npc.h"
#include "game/konquest_pdata.h"
#include "game/konquest_region.h"
#include "game/settings.h"
#include "platform/display_metrics.h"
#include "platform/io.h"
#include "runtime/asset.h"
#include "runtime/image.h"
#include "runtime/fonts.h"
#include "runtime/mk_obj.h"
#include "runtime/mk_pebble.h"
#include "rw/rpworld_types.h"
#include "scene.h"
#include "homes.h"
#include "quests.h"
#include "window.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { KOINS = 6, PILE = 5, NOTE_TEXT = 0x9F12, FEE = 20 /* of each hundred */, STEP = 10 };
#define SIGN_OUT 0.1f        /* how far the koin is from the wall */
static const char* const names[KOINS] = {"Platinum", "Onyx", "Sapphire", "Jade", "Ruby", "Gold"};       /* in the profile's order */
static const unsigned char tint[KOINS][3] = {{225, 228, 235}, {62, 62, 70}, {50, 90, 225}, {40, 165, 70}, {200, 35, 30}, {235, 175, 50}};
/* where the sign hangs on the wall and looks to, and the house on the map */
static const struct Shop { int region, building; float x, y, z, turn; } shops[] = {{1, 2661, 13.8f, 2.8f, 128.08f, 3.1416f}};

extern void sprite_add(int which, const RwTexture* texture, int from, int to, const SpriteVertex corners[4]);
extern void menu_sound(int sound), npc_lip_synch(int sound_id, LipSyncKeyframe* keyframes);
extern void obj_set_color_for_all_materials(MkObj* obj, const RwRGBA* color);
extern MkObj* load_named_model_from_slot(int slot, const char* name, int type, int see_through);
extern MkObj* konquest_hero(void);
extern int get_konquest_game_mode(void), get_game_state(void), exec_tick_ctr, mode_of_play;
extern RwTexture* load_tga(int handle, unsigned int id);
extern float quest_width(const char* text);

static struct { MkObj* object; unsigned int instance; } koin[KOINS];      /* the first also hangs outside */
static KonquestNpcData* trader;
static Vec stall;
static int tried, near_now, open, closing, row, give, get, amount, repeat, done_left, done_give, done_get;
static unsigned int before;

int trader_on(void) { return !(game_settings.more & MORE_NO_TRADER); }
static const struct Shop* here(void) { for (unsigned i = 0; i < sizeof shops / sizeof *shops; i++) if (konquest_pdata && shops[i].region == konquest_pdata->region_index) return &shops[i]; return 0; }
int trader_lives(int building) { const struct Shop* s = here(); return s && s->building == building && trader_on(); }
/* His house was one of an old lady's, locked without her key. */
int trader_door(const char* key) {
    const struct Shop* s = here();
    MkObj* hero = konquest_hero();
    return s && s->region == 1 && trader_on() && hero && key && !strcmp(key, "old_lady_key") && hypotf(hero->pos.value.x - s->x, hero->pos.value.z - s->z) < 3;
}
int trader_place(int region, float* x, float* z) {
    for (unsigned i = 0; i < sizeof shops / sizeof *shops; i++) if (shops[i].region == region && trader_on()) { *x = shops[i].x; *z = shops[i].z; return 1; }
    return 0;
}

/* ---- the koins one sees ---- */
static MkObj* alive(int i) { return koin[i].object && koin[i].object->hdr.instance == koin[i].instance ? koin[i].object : 0; }
void trader_load(void) { challenge_load(); memset(koin, 0, sizeof koin); trader = 0; tried = near_now = open = closing = 0; }
static int have(int c);
static void load(void) {
    tried = 1;
    for (int i = 0; i < KOINS; i++) {
        MkObj* o = load_named_model_from_slot(0x60025, "KOIN_DRAGON", 0x1004, 0);
        if (o == 0) return;
        RwRGBA c = {tint[i][0], tint[i][1], tint[i][2], 255};
        o->light_flags = 1;
        insert_fgnd_mkobj(o); obj_create_sobjs(o);
        obj_set_color_for_all_materials(o, &c);
        for (MkPtr* p = o->sobj_list; p; p = p->next) { PebbleData* d = create_pebble_userdata((MkSobj*)p->hdr, PILE + 1, 0); if (d) d->count = 0; }
        koin[i].object = o; koin[i].instance = o->hdr.instance;
    }
    if (getenv("MKD_TRADER")) printf("trader: koins loaded, he has %d %d %d %d %d %d\n", have(0), have(1), have(2), have(3), have(4), have(5));
}
/* flat: it lies on its face. The model stands a metre up, over a shadow painted on a plate; ours has its middle where it is put, and no such plate. */
static void put(MkObj* o, int n, const Vec* at, float turn, float size, int flat) {
    float c = cosf(turn) * size, s = sinf(turn) * size;
    for (MkPtr* p = o->sobj_list; p; p = p->next) {
        MkSobj* part = (MkSobj*)p->hdr;
        PebbleData* d = MK_HDR_LIVE((PebbleData*)part->bound_hdr, part->bound_instance);
        if (d == 0 || part->frame->modelling.pos.y < 0.5f) continue;
        d->count = n + (at != 0);
        if (at == 0) continue;
        RwMatrix* m = &d->pebbles[n].matrix;
        RwMatrixSetIdentityMacro(m);
        m->right.x = c; m->right.y = 0; m->right.z = -s;
        if (flat) { m->up.x = s; m->up.y = 0; m->up.z = c; m->at.x = 0; m->at.y = -size; m->at.z = 0; }
        else { m->up.y = size; m->at.x = s; m->at.z = c; }
        float high = part->frame->modelling.pos.y;
        m->pos.x = at->x - m->up.x * high; m->pos.y = at->y - m->up.y * high; m->pos.z = at->z - m->up.z * high;
    }
}

/* A sign: the koin of that colour on a board, still, flat against the wall at x, y, z; way: where it looks */
static void hang(int colour, int n, float x, float y, float z, float way) {
    Vec back = {x + sinf(way) * 0.05f, y, z + cosf(way) * 0.05f}, at = {x + sinf(way) * SIGN_OUT, y, z + cosf(way) * SIGN_OUT};
    homes_board(n, &back, way, 0.95f);
    put(alive(colour), 0, &at, way, 1.05f, 0);
}

void trader_enter(KonquestNpcData* who, const Vec* table) { trader = who; stall = *table; near_now = 0; }
void trader_leave(void) { trader = 0; open = 0; if (near_now) { del_string_obj_by_id(NOTE_TEXT); near_now = 0; } }

static int before_him(void) {
    MkObj* hero = konquest_hero();
    return trader && hero && !open && !closing && get_konquest_game_mode() == 0 && !g_game_info.flag_bits.controllers_disabled && hypotf(hero->pos.value.x - trader->position.x, hero->pos.value.z - trader->position.z) < 2.7f;
}

/* Each tick, indoors and out */
void trader_tick(void) {
    const struct Shop* s = here();
    if (s == 0) return;
    if (!tried) load();
    int inside = get_game_state() == 0x14;
    if (done_left) done_left--;
    for (int i = 0; i < KOINS; i++) if (alive(i)) {
        put(alive(i), 0, 0, 0, 0, 0);
        if (inside && trader) for (int n = 0; n < 2 + (i * 5 + 3) % 4; n++) {     /* piles on his table, none of them quite straight */
            Vec at = {stall.x + (i % 2 ? 0.17f : -0.17f) + 0.012f * sinf(n * 2.4f + i), stall.y + 0.02f + n * 0.028f, stall.z + (i / 2 - 1) * 0.42f + 0.012f * cosf(n * 3.1f + i)};
            put(alive(i), n, &at, i * 1.3f + n, 0.42f, 1);
        }
    }
    homes_board(-1, 0, 0, 0);
    int signs = 0;
    if (!inside && trader_on() && alive(0)) hang(0, signs++, s->x, s->y, s->z, s->turn);
    float x, z; int colour;
    for (int n = 0; !inside && challenge_sign(konquest_pdata->region_index, n, &x, &z, &colour); n++) if (colour >= 0 && alive(colour)) { const float* at = challenge_wall(n); hang(colour, signs++, at[0], at[1], at[2], challenge_way(n)); }       /* the other doors' signs */
    challenge_tick();
    int now = before_him();
    if (now == near_now) return;
    near_now = now;
    del_string_obj_by_id(NOTE_TEXT);
#ifdef MKD_PS2
    if (now) string_center_xy(NOTE_TEXT, 6, "{  Trade koins", screen_width / 2, 0x48, 0xB);
#else
    if (now) string_center_xy(NOTE_TEXT, 6, "+  Trade koins", screen_width / 2, 0x48, 0xB);
#endif
}

/* The sign sheds some light by night */
void trader_light(struct SceneLights* l) {
    extern float konquest_hour(void);
    const struct Shop* s = here();
    if (mode_of_play != 7) return;
    float hour = konquest_hour(), day = (hour < 12 ? hour - 5.5f : 18.5f - hour) / 2;
    day = day < 0 ? 0 : day > 1 ? 1 : day;
    if (!s || !trader_on() || day > 0.95f || get_game_state() == 0x14 || l->lantern_count >= 128) return;
    float* to = l->lantern[l->lantern_count]; float* c = l->lantern_color[l->lantern_count++];
    to[0] = s->x; to[1] = s->y - 0.2f; to[2] = s->z - 1.3f; to[3] = 5;
    c[0] = 0.95f * (1 - day); c[1] = 0.68f * (1 - day); c[2] = 0.28f * (1 - day);
}

/* ---- the trade ---- */
/* Each day he takes one colour without a fee, in the same order every week and a half */
static int free_today(void) { const KonquestTime* t = &konquest_pdata->current_time; return (t->day_of_month * 5 + t->month * 3) % KOINS; }
static int have(int c) { return get_konq_profile_value(7 + c, 0); }
static int most(void) { return have(give) / STEP * STEP; }
static int worth(void) { return give == free_today() ? amount : amount * (100 - FEE) / 100; }
static void fit(void) { if (amount > most()) amount = most(); if (amount < STEP) amount = most() ? STEP : 0; }

/* The button that talks. 1: it was for him */
int trader_press(void) {
    if (!before_him()) return 0;
    KonquestNpc* n = find_npc_by_data(trader);
    struct KonquestDialogDefinition* said = AT(konquest_pdata->region_table->dialog_definitions);
    if (n && said && konquest_pdata->region_index == 1) {       /* "Hello there young man. Would you like to buy anything?" */
        KonquestNpc* was = g_active_npc;
        g_active_npc = n; npc_lip_synch(said[79].sound_id, AT(said[79].keyframes)); g_active_npc = was;
    }
    open = 1; closing = 0; before = ~0u; row = repeat = done_left = 0;
    give = 0; for (int i = 1; i < KOINS; i++) if (have(i) > have(give)) give = i;
    get = 0; for (int i = 1; i < KOINS; i++) if (have(i) < have(get)) get = i;
    if (get == give) get = (give + 1) % KOINS;
    amount = 100; fit();
    hero_stop_moving();
    trader_tick();
    return 1;
}
int trader_up(void) { return open; }
static void change(int way) {
    if (row == 2) { int was = amount; amount += way * STEP * (repeat > 90 ? 10 : 1); fit(); if (amount == was) return; }
    else { int* c = row ? &get : &give; do *c = (*c + KOINS + way) % KOINS; while (get == give); amount = amount ? amount : 100; fit(); }
    menu_sound(0);
}
static void trade(void) {
    if (amount == 0) return;
    int got = worth();
    set_konq_profile_value(7 + give, 0, have(give) - amount);
    set_konq_profile_value(7 + get, 0, have(get) + got);
    if (getenv("MKD_TRADER")) printf("traded %d of %d for %d of %d: now %d and %d\n", amount, give, got, get, have(give), have(get));
    done_give = amount; done_get = got; done_left = 150; fit();
    menu_sound(2);
}
/* Every tick: takes the buttons while the page is up, and until the one that closed it is let go. */
void trader_step(unsigned int held[2]) {
    unsigned int now = held[0] | held[1], pressed = now & ~before;
    if (closing && !now) closing = 0;
    if (!open && !closing) return;
    before = now; held[0] = held[1] = 0;
    if (!open) return;
    repeat = now & (PAD_LEFT | PAD_RIGHT) ? repeat + 1 : 0;
    if (row == 2 && repeat > 24 && repeat % 4 == 0) pressed |= now & (PAD_LEFT | PAD_RIGHT);
    if (pressed & PAD_UP) { row = (row + 2) % 3; menu_sound(0); }
    else if (pressed & PAD_DOWN) { row = (row + 1) % 3; menu_sound(0); }
    else if (pressed & PAD_LEFT) change(-1);
    else if (pressed & PAD_RIGHT) change(1);
    else if (pressed & PAD_3) trade();
    else if (pressed & (PAD_1 | PAD_2 | PAD_4 | PAD_START)) { open = 0; closing = 1; menu_sound(0); }
}

enum { LEFT = 110, RIGHT = 530, TOP = 60, BOTTOM = 420, PURSE = 156, LINES = 212, HIGH = 34 };
/* The mouse, a finger or the wheel */
unsigned int trader_point(const Pointer* p) {
    float x = p->x * screen_width - (screen_width - 640) / 2, y = p->y * 480;
    if (p->back & 2) return PAD_2;
    if (p->wheel) { change(p->wheel > 0 ? 1 : -1); return 0; }
    if (!(p->choose & 2)) return 0;
    if (x < LEFT || x > RIGHT || y < TOP || y > BOTTOM) return PAD_2;
    if (y > BOTTOM - 30) return x > (LEFT + RIGHT) / 2 ? PAD_3 : PAD_2;
    if (y >= LINES && y < LINES + 3 * HIGH) { row = (y - LINES) / HIGH; return x > 370 ? PAD_RIGHT : x > 220 ? PAD_LEFT : 0; }
    return 0;
}
static void icon(int c, float x, float y, float size, int bright) {
    const RwTexture* t = load_tga(0x60030, 0x0A8C0024 + c);
    SpriteVertex v[4];
    if (t == 0) return;
    memset(v, 0, sizeof v);
    for (int i = 0; i < 4; i++) {
        v[i].pos[0] = (x + (i < 2 ? 0 : size) + (screen_width - 640) / 2) / screen_width; v[i].pos[1] = (y + (i == 0 || i == 3 ? size : 0)) / screen_height;
        v[i].uv[0] = i >= 2; v[i].uv[1] = i == 0 || i == 3;
        v[i].color[0] = v[i].color[1] = v[i].color[2] = bright; v[i].color[3] = 255;
    }
    sprite_add(1, t, 5, 6, v);
}
void trader_draw(void) {
    static const unsigned char gold[3] = {190, 140, 30}, white[3] = {235, 235, 230}, grey[3] = {140, 150, 146}, dim[3] = {70, 74, 70};
    static const char* const lines[3] = {"YOU GIVE", "YOU GET", "HOW MANY"};
    char text[96];
    float middle = (LEFT + RIGHT) / 2;
    if (!open) return;
    PfxFontSlot *line = window_font(FONT_LINE), *small = &font_table[6].slot;
    native_menu_layer(1);
    window_frame(LEFT, TOP, RIGHT, BOTTOM);
    window_words(window_font(FONT_TITLE), "KOIN TRADER", middle, TOP + WINDOW_TITLE, 1, gold);
    for (int i = 0; i < KOINS; i++) {       /* what he has */
        float x = LEFT + 44 + i * 66.4f;
        icon(i, x - 16, PURSE - 24, 32, i == give || i == get ? 255 : 150);
        snprintf(text, sizeof text, "%d", have(i));
        window_words(small, text, x, PURSE + 24, 1, i == give || i == get ? white : grey);
    }
    window_line(LEFT + 6, RIGHT - 6, PURSE + 40, 60);
    for (int i = 0; i < 3; i++) {
        float y = LINES + i * HIGH;
        const unsigned char* c = i == row ? white : grey;
        window_row(LEFT + 10, RIGHT - 10, y, y + HIGH - 4, i == row);
        window_words(line, lines[i], LEFT + 26, y + 20, 0, c);
        if (i == 2) snprintf(text, sizeof text, "%d", amount); else snprintf(text, sizeof text, "%s", names[i ? get : give]);
        window_words(line, text, 370, y + 20, 1, c);
        if (i == row) { window_arrow(284, y + 15, 8, 7, gold); window_arrow(456, y + 15, -8, 7, gold); }
        if (i < 2) icon(i ? get : give, 478, y + 3, 24, 255);
    }
    float y = LINES + 3 * HIGH + 22;
    if (done_left) snprintf(text, sizeof text, "Done. You gave %d and got %d.", done_give, done_get);
    else if (amount == 0) snprintf(text, sizeof text, SAY("You have no %s koins to give."), SAY(names[give]));
    else snprintf(text, sizeof text, SAY("%d %s for %d %s"), amount, SAY(names[give]), worth(), SAY(names[get]));
    window_words(small, text, middle, y, 1, done_left ? gold : white);
    snprintf(text, sizeof text, "He keeps %d of each 100.", FEE);
    window_words(small, text, middle, y + 24, 1, grey);
    snprintf(text, sizeof text, SAY("No fee for %s today."), SAY(names[free_today()]));
    window_words(small, text, middle, y + 44, 1, give == free_today() ? gold : grey);
    window_line(LEFT + 6, RIGHT - 6, BOTTOM - 28, 60);
#ifdef MKD_PS2
    const char go = '{', back = pointer_usual_back() == PAD_1 ? '}' : pointer_usual_back() == PAD_4 ? '=' : '+';
#else
    const char go = '+', back = pointer_usual_back() == PAD_1 ? '=' : pointer_usual_back() == PAD_4 ? '{' : '}';
#endif
    snprintf(text, sizeof text, "%c  Back", back); window_words(small, text, LEFT + 20, BOTTOM - 8, 0, grey);
    snprintf(text, sizeof text, "%c  Trade", go); window_words(small, text, RIGHT - 22 - quest_width(text), BOTTOM - 8, 0, amount ? white : dim);
    native_menu_layer(0);
}
