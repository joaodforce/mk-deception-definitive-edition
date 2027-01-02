/* The page behind MK ONLINE in the main menu: host a match, or join one. It is the main menu's own screen with other lines
   (OnlinePage in screens.cpp). The game's process only shows it; what happens is decided between ticks, by lobby_step. */
#include "words.h"
#include "game/game_info.h"
#include "game/menu.h"
#include "game/plyrprofile.h"
#include "platform/main_jump.h"
#include "runtime/mk_proc.h"
#include "runtime/outlive.h"
#include "game/attract.h"
#include "game/ending.h"
#include "game/controller.h"
#include "game/switch.h"
#include "game/plyr.h"
#include "game/konquest_save.h"
#include "game/pselect.h"
#include "game/settings.h"
#include "mw/mwScreenEngineGlue.h"
#include "platform/io.h"
#include "platform/gcio.h"
#include "platform/display_metrics.h"
#include "platform/display.h"
#include "game/game.h"
#include "game/ladder.h"
#include "platform/main.h"
#include "platform/gcutils.h"
#include "runtime/asset.h"
#include "runtime/cam.h"
#include "runtime/fonts.h"
#include "runtime/mk_fileinfo.h"
#include "runtime/mk_pdata.h"
#include "runtime/mk_cmdscript.h"
#include "runtime/section.h"
#include "runtime/sound.h"
#include "game/minigames.h"
#include "platform/disc_error.h"
#include "game/krypt.h"
#include "game/konquest.h"
#include "saves.h"
#include "online.h"
#include "notice.h"
#include "motorgame.h"
#include "motornet.h"
#include "tailnet.h"
#include "center.h"
#include <stdio.h>
#include <string.h>
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif
#ifndef TARGET_OS_TV
#define TARGET_OS_TV 0
#endif

extern void online_page_line(int i, const char* text, const char* help, int lit), online_page_count(int n), online_page_light(int i);
extern int online_page_ready(void), *native_menu_mode(void), gamepad_here(void);
extern void set_mode_of_play(int mode), push_game_state(int state), load_main_menu(void), unload_section_slot(int slot), setup_sound_banks(int which), wait_for_sound_banks_to_load(void);

enum { BACK = 0x3FF, CHOSEN = 0x400, SLOT = 0x90046, MOST = 10 };
enum { HOST, INVITED = HOST + ONLINE_MODES, NEAR, LEAVE = 100, COPY, CANCEL, TAILNET, CENTER, CENTER_BACK, HOST_RACE, START_RACE, CLOSE_ROOM, TRY_REPLY, PASTE_REPLY, COPY_REPLY, SEAT, FRIEND = SEAT + MOTOR_KARTS };
static int does[MOST], lines, was_busy, leaving, begun;
static OUTLIVES int connecting;
static int friends, wants_friends;      /* the page of Game Center's lines is shown, or will be once it is on */
static OUTLIVES int friend_mode;
static int moved;       /* somebody chose what is lit */
static char copied;
static int removes;     /* the seat of whoever goes when his line is chosen once more */
static OUTLIVES char told[128]; static OUTLIVES int told_end;      /* why the last match ended, or did not begin: stays in the box until something is chosen */
static unsigned long long copied_at;
extern uint64_t net_ms(void);
extern int flow_at_lobby(void);

/* The main menu's screen for a page of its own lines */
static void page_of_menu(void) {
    set_section_memory_scheme(4);
    set_mode_of_play(0xD);
    push_game_state(9);
    for (int i = 0; i < 2; i++) { unassign_player(&g_game_info.players[i]); set_player_state(&g_game_info.players[i], 0); init_plyr_info_struct(&g_game_info.players[i]); }
    setup_sound_banks(1); wait_for_sound_banks_to_load();
    unload_section_slot(SLOT);
    *native_menu_mode() = 1;
    load_main_menu();
    turn_camera_on(); turn_controllers_on();
    for (;;) { _mkproc_sleep_ticks = 1.0f; aproc->vtbl->sleep(); }
}
float p_online_page(void) { page_of_menu(); return -1; }

static const char* own_name(void) { return p1_profile_status == 1 && p1_profile.common.name[0] ? p1_profile.common.name : ""; }
static void line(int what, const char* text, const char* help) {
    int lit = *native_menu_mode() == lines + 1;
    if (lines == MOST) return;
    does[lines] = what; online_page_line(lines++, text, help, lit);
}
static void copy_once(void) {        /* as soon as the router has answered */
    if (!TARGET_OS_TV && !copied && (online_wants_reply() ? online_outside() != 0 : online_reach() != REACH_ASKING)) { copied = (char)online_copy_invite(); copied_at = net_ms(); }
}
static int reply;       /* what online_copy_reply told last, except that nothing changed */
static void ways_in(void) {        /* the host's lines about the invite */
    copy_once();
    if (copied) line(COPY, "COPY INVITE", "Copy the invite again");
    if (TARGET_OS_TV || lines >= MOST - 1) return;
    if (online_wants_reply()) { if (copied) line(PASTE_REPLY, "PASTE REPLY", "Copy the reply you were sent, then choose this line"); }
    else if (online_can_reply()) line(TRY_REPLY, "TRY WITHOUT ROUTER", "The other player sends you a reply code, and both games open the way at once");
}
/* The room where up to eight meet for Motor Kombat */
static void put_room(void) {
    static char about[MOTOR_KARTS][64], start[64]; int n = motornet_people(), hosts = motornet_hosts();
    if (hosts) {
        if (n > 1) { snprintf(start, sizeof start, "%d players are here. Up to 8 can race", n); line(START_RACE, "START RACE", start); }
        ways_in();
        line(CLOSE_ROOM, "CLOSE ROOM", n > 1 || copied ? "Send everybody away" : "Stop waiting");
    } else line(CLOSE_ROOM, "LEAVE ROOM", motornet_busy() ? "The others are in a race. You are in the next one" : "Wait here until the host starts the race");
    for (int i = 0; i < MOTOR_KARTS; i++) {
        const MotorSeat* s = motornet_seat(i); if (!s->there || i == motornet_me()) continue;
        if (hosts) snprintf(about[i], sizeof about[i], SAY(removes == i ? "Choose this line again to send %s away" : "%s is here"), s->name); else snprintf(about[i], sizeof about[i], SAY(i ? "%s is here" : "%s is the host"), s->name);
        line(SEAT + i, s->name, about[i]);
    }
}
static void put_lines(void) {
    static const char* const names[] = {"HOST KOMBAT", "HOST PUZZLE", "HOST CHESS"};
    static const char* const helps[] = {"Host a match of Mortal Kombat fighting", "Host a match of Puzzle Kombat", "Host a match of Chess Kombat"};
    static const char* const invites[] = {"INVITE TO KOMBAT", "INVITE TO PUZZLE", "INVITE TO CHESS"};
    static const char* const about[] = {"Invite a friend to Mortal Kombat fighting", "Invite a friend to Puzzle Kombat", "Invite a friend to Chess Kombat"};
    int before = lines, center = center_state();
    lines = 0;
    if (motornet_on()) put_room();
    else if (center_connecting() || (online_busy() && online_by_center())) line(CANCEL, "CANCEL", "Connecting to the other player");
    else if (friends && !online_busy()) {
        for (int i = 0; i < ONLINE_MODES; i++) line(FRIEND + i, invites[i], about[i]);
        line(CENTER_BACK, "BACK", "Other ways to play online");
    } else if (online_busy()) {
        int joining = online_waits_for_answer();
        if (!joining) ways_in();
        else if (online_wants_reply()) {
            int now = online_copy_reply(0);
            if (now == 1 || now == 2) { reply = now; copied_at = net_ms(); } else if (now == 0) reply = 0;
            if (reply) line(COPY_REPLY, "COPY REPLY", "Copy the reply again");
        }
        line(CANCEL, "CANCEL", joining ? "Stop connecting" : "Stop waiting");
    } else {
        for (int i = 0; i < ONLINE_MODES; i++) line(HOST + i, names[i], helps[i]);
        if (motor_there()) line(HOST_RACE, "HOST MOTOR KOMBAT", "Host a race for up to 8 players");
        if (!TARGET_OS_TV) line(INVITED, "JOIN WITH INVITE", "Copy the invite you were sent, then choose this line");
        char who[16], text[24];
        for (int i = 0, n = 0; i < ONLINE_FOUND && n < (center == CENTER_NONE ? 4 : 3) - motor_there(); i++) if (online_found(i, who)) { n++; snprintf(text, sizeof text, SAY("JOIN %s"), who[0] ? who : SAY("PLAYER")); line(NEAR + i, text, online_found_far(i) ? "Join this player on your Tailscale network" : "Join this player on your network"); }
        if (center != CENTER_NONE) line(CENTER, "GAME CENTER", center == CENTER_STARTING ? "Connecting to Game Center" : center == CENTER_ASKING ? "Sign in to Game Center to invite friends"
            : center == CENTER_FAILED ? "Game Center did not work. Choose this line to try again" : "Invite a friend with an Apple device");
        int t = tailnet_state();
        if (t != TAILNET_NONE) line(TAILNET, t == TAILNET_ON ? "TAILSCALE SIGN OUT" : "TAILSCALE SIGN IN",
            t == TAILNET_ON ? "Connected. You and players on your Tailscale network see each other here" : t == TAILNET_STARTING ? "Connecting to Tailscale" : t == TAILNET_ASKING ? "Choose this line to open the page again and copy its address"
            : t == TAILNET_FAILED ? "Tailscale did not work. Choose this line to try again" : "Play over the internet without opening a port. Opens your browser");
        line(LEAVE, "MAIN MENU", "Back to the main menu");
    }
    if (lines != before) online_page_count(lines);
}
static void tell(const char* what) { snprintf(told, sizeof told, "%s", what); told_end = 0; }
/* The address of Tailscale's page, for a browser that does not open. It is the player's own to use, so the screen does not show it. */
static char page_copied[512];
static uint64_t page_at;
static void copy_page(void) { if (online_copy_text(tailnet_page_address())) { snprintf(page_copied, sizeof page_copied, "%s", tailnet_page_address()); page_at = net_ms(); } }
static int page_notice(Notice* n) {
    int have = tailnet_page_address()[0] && !strcmp(page_copied, tailnet_page_address());
    if (tailnet_state() != TAILNET_ASKING) return 0;
    if (have) { n->title = "ADDRESS COPIED"; n->text = "If your browser did not open, paste the address into any browser to sign in"; n->fresh = net_ms() - page_at < 700; }
    else if (tailnet_page_refused()) { n->title = "BROWSER NOT OPENED"; n->text = "Choose TAILSCALE SIGN IN again to copy the address, and paste it into any browser"; n->bad = 1; }
    else { n->title = "SIGN IN IN YOUR BROWSER"; n->text = "If no page opened, choose TAILSCALE SIGN IN again. It also copies the address"; }
    return 1;
}
static void choose(int what) {
    told[0] = 0; online_quiet();
    if (what >= SEAT && what < SEAT + MOTOR_KARTS) { int i = what - SEAT; if (motornet_hosts() && removes == i) { motornet_remove(i); removes = 0; } else removes = i; return; }
    removes = 0;
    if (what == START_RACE) { motornet_to(MEET_PICK); return; }
    if (what == CLOSE_ROOM) { motornet_leave(); online_quiet(); return; }
    if (what == LEAVE) { leaving = 1; return; }
    if (what == TAILNET) { int t = tailnet_state(); if (t == TAILNET_ON) tailnet_sign_out(); else if (t == TAILNET_ASKING) { tailnet_page(); copy_page(); } else if (t != TAILNET_STARTING) tailnet_start(1); return; }
    if (what == CANCEL) { online_leave(); center_leave(); online_quiet(); return; }
    if (what == CENTER) { if (center_state() == CENTER_ON) friends = 1; else { wants_friends = 1; center_start(1); } return; }
    if (what == CENTER_BACK) { friends = 0; return; }
    if (what == COPY) { if (online_copy_invite()) copied_at = net_ms(); return; }
    if (what == TRY_REPLY) { online_by_reply(); copied = 0; moved = 0; return; }
    if (what == COPY_REPLY) { if (online_copy_reply(1)) copied_at = net_ms(); return; }
    if (what == PASTE_REPLY) { const char* wrong = online_paste_reply(); if (wrong) tell(wrong); return; }
    if (!gamepad_here()) { tell("A gamepad is required"); return; }
    copied = 0;
    if (what == HOST_RACE) { motornet_host(own_name()); return; }
    if (what >= FRIEND) { friend_mode = what - FRIEND; if (!center_invite()) tell("Game Center does not allow this now"); return; }
    if (what < HOST + ONLINE_MODES) online_host(what - HOST, own_name());
    else if (what == INVITED) online_join_copied(own_name());
    else online_join_found(what - NEAR, own_name());
}

int lobby_left(void) { int l = leaving; leaving = 0; if (l) { connecting = 0; online_leave(); motornet_leave(); online_quiet(); tailnet_end(); told[0] = 0; *native_menu_mode() = 5; } return l; }
void lobby_step(void) {
    int* at = native_menu_mode();
    static int lit;
    if (!online_page_ready()) return;
    if (!begun) { begun = 1; lines = 0; lit = *at; }
    if (!connecting) { connecting = 1; tailnet_start(0); }      /* if this computer has signed in before */
    tailnet_step();
    if (*at >= 1 && *at <= MOST && *at != lit) { lit = *at; removes = 0; moved = 1; online_quiet(); }        /* read, once another line is lit */
    if (*at >= BACK) {
        int chosen = *at;
        *at = lit;
        if (chosen == BACK) choose(motornet_on() ? CLOSE_ROOM : online_busy() || center_connecting() ? CANCEL : friends ? CENTER_BACK : LEAVE); else if (chosen - CHOSEN < lines) choose(does[chosen - CHOSEN]);
        if (leaving) return;
    }
    if (wants_friends && center_state() == CENTER_ON) { wants_friends = 0; friends = 1; }
    if (!online_busy() && !motornet_on() && !center_connecting() && center_invited()) { told[0] = 0; center_accept(); }
    switch (center_found()) {
    case CENTER_HOST: online_host_center(friend_mode, own_name()); break;
    case CENTER_GUEST: online_join_center(own_name()); break;
    }
    if (online_said() && !online_busy() && !motornet_on()) { tell(online_said()); told_end = online_ended(); }
    if (!online_busy() && !motornet_on()) online_look();
    int had = lines, on = lit >= 1 && lit <= lines ? does[lit - 1] : -1, to = 1;
    put_lines();
    int busy = motornet_on() ? 3 : online_busy() || center_connecting() ? 1 : friends ? 2 : 0;
    if (busy != was_busy) moved = 0;
    if (busy == was_busy && had && !(was_busy == 1 && lines != had) && !(busy == 3 && !moved && lines != had)) {         /* players come and go in the list: what was lit stays lit, or else the line above it */
        if ((on < 0 && lit <= lines) || (on >= 0 && lit <= lines && does[lit - 1] == on)) return;
        to = on < 0 ? 1 : lit - 1 > lines ? lines : lit > 1 ? lit - 1 : 1;        /* on < 0: a line that was chosen by mouse and is gone now was lit once more */
        for (int i = 0; i < lines; i++) if (does[i] == on) to = i + 1;
    }
    was_busy = busy;
    online_page_light(to - 1); lit = *at = to; put_lines();
}

/* ---- the box beside the lines: what is going on, or what came of it ---- */
int lobby_notice(Notice* n) {
    static char text[160];
    if (!flow_at_lobby() || !online_page_ready()) return 0;
    *n = (Notice){.part = -1};
    int room = motornet_on(), hosts = room ? motornet_hosts() : online_busy() && !online_waits_for_answer(), trying = online_trying();
    if (!room && trying >= 0) {
        snprintf(text, sizeof text, "Looking for the host. %d of 10 seconds", trying);
        n->title = "CONNECTING"; n->text = text; n->part = trying / 10.0f; return 1;
    }
    if (center_connecting() || (online_busy() && online_by_center())) return 0;
    if (room && !hosts) { n->title = "CONNECTED"; n->text = motornet_busy() ? "The others are in a race. You are in the next one" : "Wait here until the host starts the race"; return 1; }
    if (!room && online_busy() && online_waits_for_answer() && online_wants_reply()) {
        int bad = online_outside() == 2;
        n->fresh = net_ms() - copied_at < 700;
        if (reply == 0) { n->title = "PLEASE WAIT"; n->text = "Finding out how your network looks from outside"; n->fresh = 0; }
        else { n->title = reply == 2 ? "A NEW REPLY IS COPIED" : "REPLY COPIED"; n->text = reply == 2 ? "Your network changed. Send this reply to the host and wait here" : bad ? "Send it to the host and wait here. Your network makes this hard, so it may not work" : "Send it to the host and wait here. The match begins once the host has pasted it"; }
        return 1;
    }
    if (hosts && online_wants_reply() && !(room && motornet_people() > 1 && online_knocking() < 0 && told[0] == 0)) {
        int knocking = online_knocking();
        if (told[0]) { n->title = "NOT CONNECTED"; n->text = told; n->bad = 1; }
        else if (knocking >= 30) { n->title = "NOT CONNECTED"; n->text = "One of the two networks does not allow this. Use Tailscale, or forward UDP port 26004 in your router"; n->bad = 1; }
        else if (knocking >= 0) { snprintf(text, sizeof text, "Opening the way to the other player. %d of 30 seconds", knocking); n->title = "CONNECTING"; n->text = text; n->part = knocking / 30.0f; }
        else if (!copied) { n->title = "PLEASE WAIT"; n->text = "Finding out how your network looks from outside"; }
        else { n->title = "INVITE COPIED"; n->fresh = net_ms() - copied_at < 700; n->text = online_outside() < 0 ? "Your game could not find out its address on the internet, so this will hardly work"
            : online_outside() == 2 ? "Send it to the other player. They send you a reply: copy it and choose PASTE REPLY. Your network makes this hard, so it may not work" : "Send it to the other player. They send you a reply: copy it and choose PASTE REPLY"; }
        return 1;
    }
    if (hosts) {
        int reach = online_reach();
        if (reach == REACH_ASKING) { n->title = "PLEASE WAIT"; n->text = "Asking your router to let the other player in"; return 1; }
        if (room && motornet_people() > 1) { snprintf(text, sizeof text, "%d players are here. Start the race when all have come", motornet_people()); n->title = "THE ROOM IS OPEN"; n->text = text; return 1; }
        if (!copied) { n->title = "WAITING"; n->text = tailnet_state() == TAILNET_ON ? "Players on your own and your Tailscale network can see you in their list" : "Players on your network can see you in their list"; return 1; }
        n->title = "INVITE COPIED"; n->fresh = net_ms() - copied_at < 700; n->text = reach == REACH_ALL ? "Send it to the other player and wait here. It works over the internet"
            : reach == REACH_TAILNET ? "Send it to the other player and wait here. It works on your Tailscale network"
            : reach == REACH_NEAR ? "Send it to the other player and wait here. It works only on your own network"
            : "Send it to the other player and wait here. Your router did not open the way: over the internet, choose TRY WITHOUT ROUTER or forward UDP port 26004";
        return 1;
    }
    if (told[0] == 0) return page_notice(n);
    n->title = told_end == 2 ? "YOU ARE OUT OF THE ROOM" : told_end ? "THE MATCH IS OVER" : "NOT CONNECTED"; n->text = told; n->bad = 1;
    return 1;
}
