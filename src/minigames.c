/* The page behind MINIGAMES in the main menu: Deadly Alliance's Test Your Might and Test Your Sight, for those who have its disc.
   It is a page of the main menu's own lines, as MK ONLINE's is (OnlinePage in screens.cpp), and a line leads on as src/shortcut.c does. */
#include "game/game_info.h"
#include "game/plyr.h"
#include "game/settings.h"
#include "platform/main_jump.h"
#include "runtime/mk_proc.h"
#include "runtime/mk_pdata.h"
#include "might.h"
#include "scene.h"

extern void online_page_line(int i, const char* text, const char* help, int lit), online_page_count(int n), online_page_light(int i);
extern int online_page_ready(void), *native_menu_mode(void);
extern void page_of_menu(void), look_save(int rules);

enum { BACK = 0x3FF, CHOSEN = 0x400 };
static int put, lit;

float p_minigames_page(void) { put = 0; page_of_menu(); return -1; }

/* Between ticks. 1: to the main menu, or through it to a game. */
int minigames_step(void) {
    const int original = (game_settings.extras & EXTRA_SIGHT_ORIGINAL) != 0;
    const struct { const char *text, *help, *leads; } all[] = {
        {"TEST YOUR MIGHT", "Break what is before you, as in Deadly Alliance", "might"},
        {"TEST YOUR SIGHT", "Follow the koin among the jars, as in Deadly Alliance", "sight"},
        {original ? "SIGHT LOOK: ORIGINAL" : "SIGHT LOOK: DECEPTION", original ? "Test Your Sight looks as in Deadly Alliance" : "Test Your Sight looks like the rest of this game", 0},
        {"MAIN MENU", "Back to the main menu", 0}};
    enum { DISPLAY = 2, LINES = sizeof all / sizeof *all };
    int *at = native_menu_mode(), chosen = -1;
    if (!online_page_ready()) return 0;
    if (*at >= 1 && *at <= LINES) lit = *at;
    else if (*at >= BACK) { chosen = *at == BACK ? LINES - 1 : *at - CHOSEN; *at = lit; }
    for (int i = 0; i < LINES; i++) online_page_line(i, all[i].text, all[i].help, lit == i + 1);
    if (!put) { put = 1; online_page_count(LINES); online_page_light(0); lit = *at = 1; }
    if (chosen < 0 || chosen >= LINES) return 0;
    if (chosen == DISPLAY) {
        game_settings.extras ^= EXTRA_SIGHT_ORIGINAL;
        look_save(0);
        return 0;       /* the line says so at the next tick */
    }
    if (all[chosen].leads) shortcut_take(all[chosen].leads);
    else *at = 1;       /* what the main menu lights */
    return 1;
}
