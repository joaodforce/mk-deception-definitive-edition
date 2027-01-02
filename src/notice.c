/* What the MK ONLINE page and an online match have to tell, in a box that nobody overlooks: that an invite was copied, how far the
   connecting is, why a match ended. Also the question before one press of the button that goes back ends a match for both. */
#include "words.h"
#include "game/game_info.h"
#include "platform/display_metrics.h"
#include "runtime/fonts.h"
#include "scene.h"
#include "online.h"
#include "notice.h"
#include "window.h"
#include "buttons.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern uint64_t net_ms(void);
extern int exec_tick_ctr;
extern int flow_together(void), input_look(int player), pointer_can_turn(int user);
extern void sprite_add(int which, const RwTexture* texture, int from, int to, const SpriteVertex corners[4]), menu_sound(int sound);

static const unsigned char gold[3] = {228, 186, 92}, red[3] = {236, 84, 60}, white[3] = {240, 236, 226}, black[3] = {0, 0, 0};
static void flat(float l, float t, float r, float b, const unsigned char* c, int alpha) {
    SpriteVertex v[4];
    memset(v, 0, sizeof v);
    for (int i = 0; i < 4; i++) {
        int right = i > 1, high = i == 1 || i == 2;
        v[i].pos[0] = ((right ? r : l) + (screen_width - 640) / 2) / screen_width; v[i].pos[1] = (high ? t : b) / screen_height;
        memcpy(v[i].color, c, 3); v[i].color[3] = (unsigned char)alpha;
    }
    sprite_add(1, 0, 5, 6, v);
}
/* centred, broken where it gets too wide; gives how many lines, and draws none of them with draw 0 */
static int broken(PfxFontSlot* f, const char* text, float x, float y, float wide, int draw) {
    enum { STEP = 20 };
    char line[128] = ""; int lines = 0;
    for (const char* p = SAY(text); *p;) {
        char with[128]; int n = (int)strcspn(p, " ");
        snprintf(with, sizeof with, "%s%s%.*s", line, *line ? " " : "", n, p);
        if (*line && window_width(f, with) > wide) { if (draw) window_words(f, line, x, y + lines * STEP, 1, white); lines++; snprintf(line, sizeof line, "%.*s", n, p); }
        else snprintf(line, sizeof line, "%s", with);
        p += n; while (*p == ' ') p++;
    }
    if (*line) { if (draw) window_words(f, line, x, y + lines * STEP, 1, white); lines++; }
    return lines;
}
/* part: how much of a line at the bottom is full, below 0 for no line; fresh: just now, so its frame is bright */
static void box(float x, float top, float wide, const char* title, const char* text, int bad, float part, int fresh) {
    PfxFontSlot *big = window_font(FONT_TITLE), *small = &font_table[6].slot;
    const unsigned char* c = bad ? red : gold;
    float l = x - wide / 2, r = x + wide / 2, b = top + 44 + 20 * broken(small, text, 0, 0, wide - 32, 0) + (part >= 0 ? 14 : 0), edge = fresh ? 4 : 2;
    native_menu_layer(1);
    flat(l, top, r, b, black, 215);
    flat(l, top, r, top + edge, c, 255); flat(l, b - edge, r, b, c, 255); flat(l, top, l + edge, b, c, 255); flat(r - edge, top, r, b, c, 255);
    window_words(big, title, x, top + 27, 1, c);
    broken(small, text, x, top + 52, wide - 32, 1);
    if (part >= 0) { flat(l + 16, b - 16, r - 16, b - 12, white, 60); flat(l + 16, b - 16, l + 16 + (wide - 32) * (part > 1 ? 1 : part), b - 12, c, 255); }
    native_menu_layer(0);
}

/* ---- the question ---- */
enum { ASKS = 180 };        /* ticks */
static struct { int since[2], open[2]; } ask;
/* The screen of a player who chooses a fighter is about to hear these buttons. Both computers come to the same here. */
unsigned int notice_before_leaving(unsigned int pressed, int user) {
    int p = user - 1; const char* page = pointer_select_page();
    if (!flow_together() || p < 0 || p > 1 || page == 0 || g_game_info.players[p].player_state != 1) return pressed;
    int fighters = !strcmp(page, "pf_player_select") || pointer_can_turn(user);        /* not in a window over them, as the handicap's */
    if ((pressed & pointer_usual_back()) == 0 || !fighters) { if (pressed) ask.open[p] = 0; return pressed; }
    if (ask.open[p] && exec_tick_ctr - ask.since[p] < ASKS) { ask.open[p] = 0; flow_leaves(p); return pressed; }
    ask.open[p] = 1; ask.since[p] = exec_tick_ctr;
    return pressed & ~pointer_usual_back();
}

void notice_draw(void) {
    char title[64]; int me = online_me();
    Notice n;
    if (lobby_notice(&n)) { box(388, 84, 330, n.title, n.text, n.bad, n.part, n.fresh); return; }
    if (!online_on() || !flow_together() || pointer_select_page() == 0) return;
    if (ask.open[me] && exec_tick_ctr - ask.since[me] < ASKS) box(320, 180, 380, "LEAVE THE MATCH?", input_look(0) == LOOK_TOUCH ? "Tap the sign again to leave. It ends the match for both of you" : "Press the button again to leave. It ends the match for both of you", 1, -1, 0);
    else if (online_since() < 4000) { snprintf(title, sizeof title, SAY("CONNECTED TO %s"), online_name(!me)); box(320, 8, 380, title, "Choose your fighter", 0, -1, 0); }
}
