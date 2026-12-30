/* The lists beside the portraits where fighters are chosen: what each player's buttons do there now, with the pictures of what that player
   holds. Only what works at that moment is listed. On a narrow screen they are a line at the bottom. By touch there are buttons to touch
   instead (touch.c). */
#include "game/game_info.h"
#include "platform/display_metrics.h"
#include "input.h"
#include "online.h"
#include "outfits.h"
#include "scene.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int mode_of_play, menu_player, native_may_leave(int user);
enum { MOST = 8 };
typedef struct Line { const unsigned char* sign; const char* says; } Line;
typedef struct List { int n; Line line[MOST]; } List;
static void add(List* l, int device, unsigned int bit, const char* says) {
    const unsigned char* sign = input_sign(device, bit, 0);
    if (sign && l->n < MOST) l->line[l->n++] = (Line){sign, says};
}

/* user: 1 or 2, whose list; device: which player's, as input.c has it. */
static void gather(List* l, const char* page, int user, int device) {
    int puzzle = !strcmp(page, "pf_player_select"), two = !strcmp(page, "p_select"), practice = !strcmp(page, "p_practice"), chess = !strcmp(page, "bg_player_select") || puzzle;       /* these have no page for the handicap */
    unsigned int does = pointer_select_does(user), back = pointer_usual_back();
    int choices = outfits_choices(user);
    if (input_look(device) == LOOK_TOUCH) return;
    if (two || practice || chess) {
        if (does & PAD_3) add(l, device, PAD_3, "CHOOSE");
        if (choices & 2) add(l, device, pointer_outfit_button(), "OUTFIT");
        if (choices & 4) add(l, device, PAD_SELECT, "VERSION");
        if (does & PAD_THROW && (!chess || puzzle) && !online_on()) add(l, device, PAD_THROW, "ARENA");
        if (does & PAD_ITEM && two && g_game_info.players[0].player_state && g_game_info.players[1].player_state) add(l, device, PAD_ITEM, "HANDICAP");
        if (does & back) add(l, device, back, (two || practice) && !pointer_on_fighters(user) ? "DONE" : native_may_leave(user) ? "LEAVE" : "BACK");      /* DONE: in the handicap */
    }
    else if ((!strcmp(page, "p_arena") || !strcmp(page, "pf_arena")) && does & PAD_3) { add(l, device, PAD_3, "CHOOSE"); if (does & back) add(l, device, back, "BACK"); }
}

static float words(const char* says, float x, float y, float size, int shade) {
    x += (screen_width - 640) / 2;
    page_words(says, x + 1.2f, y + 1.2f, size, 0, 0);
    return page_words(says, x, y, size, 0, shade);
}
static void column(int right, const char* title, const List* l) {
    enum { WIDE = 128, TOP = 292, HEAD = 26 };
    float half = (screen_width - 640) / 2, x = right ? 640 + half - WIDE - 6 : 6 - half, step = l->n > 6 ? 21 : 24;
    page_shade(x, TOP, x + WIDE, TOP + HEAD + l->n * step + 6, 130);
    words(title, x + 9, TOP + 15, 0.7f, 150);
    for (int i = 0; i < l->n; i++) { float y = TOP + HEAD + (i + 0.5f) * step; page_sign(l->line[i].sign, x + 19, y, 21); words(l->line[i].says, x + 35, y, 0.66f, 235); }
}
static void row(int right, const char* title, const List* l) {
    float half = (screen_width - 640) / 2, room = 320 + half - 16, wide = 0, size = 0.58f, y = 468;
    (void)title;
    for (int i = 0; i < l->n; i++) wide += 30 + 9.5f * strlen(l->line[i].says);
    float part = wide > room ? room / wide : 1, x = right ? 640 + half - 8 - wide * part : 8 - half;
    for (int i = 0; i < l->n; i++) { page_sign(l->line[i].sign, x + 9 * part, y, 19 * part); x += 21 * part; x += words(l->line[i].says, x, y, size * part, 225) + 9 * part; }
}

extern int stage_page_up(void);
void select_list_draw(void) {
    const char* page = pointer_select_page();
    static char was[40]; static unsigned int did[2];
    if (getenv("MKD_INPUT")) for (int u = 1; u <= 2; u++) { unsigned int d = pointer_select_does(u); if (d != did[u - 1] || strcmp(was, page ? page : "")) fprintf(stderr, "step page %s player %d does %x\n", page ? page : "none", u, d); did[u - 1] = d; }
    snprintf(was, sizeof was, "%s", page ? page : "");
    if (page == 0 || stage_page_up()) return;
    int narrow = (screen_width - 640) / 2 < 96;
    static const char* const titles[2] = {"PLAYER 1", "PLAYER 2"};
    for (int user = 1; user <= 2; user++) {
        List l = {0};
        int alone = mode_of_play == 4, device = online_on() ? 0 : alone ? menu_player : user - 1;       /* in practice one player chooses for both */
        if (online_on() ? user == online_me() + 1 && g_game_info.players[user - 1].player_state == 1 : alone ? user == menu_player + 1 : g_game_info.players[user - 1].player_state == 1) gather(&l, page, user, device);
        else if (user == 2 && !online_on() && flow_second() == SECOND_MAY && !input_second() && (!strcmp(page, "p_select") || !strcmp(page, "p_practice"))) {
            if (input_joins() & JOIN_PAD) add(&l, 1, PAD_START, "JOIN");
            if (input_joins() & JOIN_KEYS) l.line[l.n++] = (Line){button_picture(LOOK_KEYS, 0, input_key_name(40)), "JOIN"};       /* Enter */
        }
        if (l.n) (narrow || !strncmp(page, "pf_", 3) ? row : column)(user == 2, titles[user - 1], &l);
    }
}
