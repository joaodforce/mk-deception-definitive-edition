/* Online play. Both computers run the whole game and send each other nothing but buttons. A tick needs both players' buttons, and the
   other's are late by as long as the line is. In a fight the game does not wait for them: it goes on as if the other still held what
   they held last. When that turns out wrong, it goes back to where it went wrong and plays those ticks again, all before the next
   picture. What a player presses here takes effect a little later on both sides (DELAY), which hides most of that.
   In menus, where a tick can load a whole arena, it waits instead, and the delay grows with the line.
   Now and then the two compare what they came to. If that differs, the match ends: it could only get stranger. */
#include "host_data.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "agree.h"
#include "diary.h"
#include "door.h"
#include "motornet.h"
#include "msl.h"
#include "net.h"
#include "tailnet.h"
#include "online.h"
#include "rewind.h"
#include "scene.h"
#include "stagepick.h"
#include "monocypher/monocypher.h"

enum { VERSION = 57 /* higher whenever a tick can come out differently */, DELAY = 2, FURTHEST = 7, RING = 256, SENT_MOST = 24, SILENCE = 10000, REPLY_WAIT = 600000, CHECK_EVERY = 8 };
enum { PLAY = 1, LEFT, DRIFTED, YOU_LEFT /* the one who hears it did */ };
enum { FINE, OTHER_VERSION, OTHER_FILES, OTHER_TRACKS, FULL };

static int hosting, on, mode, searching, me;
_Static_assert(ONLINE_FOUND == NET_FOUND, "the same list");
_Static_assert(2 + sizeof(OnlineRules) + 4 + NET_NAME + ONLINE_KEYS <= NET_HELLO, "room for the answer");
static OnlineRules rules;
static uint8_t keys[2][ONLINE_KEYS];     /* each player's own button configuration, which works for them online too */
static unsigned int seed;
static char name[NET_NAME], names[2][16];       /* names: the two players', as shown in the match */
static const char* said;
static int again;               /* a match from the diary is played once more */
static int in_words(void) { static int is = -1; if (is < 0) is = getenv("MKD_TELL") != 0; return is; }       /* for tests: every tick in words */

static unsigned short mine[RING], theirs[RING], used[RING];     /* used: what the other's buttons were taken to be */
static unsigned int sums[RING];
static int now, last, planned, has_mine, wrong, marking, held_back;       /* last: the other's buttons are known up to this tick; planned: ours are up to before this one */
static int check_at, their_now; static unsigned int check; static int check_waits;
static unsigned int waiting_buttons;
static int waiting_place = -1;
static unsigned short telling[32]; static int to_tell, told;       /* words of a secret: they go before any buttons */
static uint8_t secret[SECRET];
static uint64_t their_clock, their_clock_at, sent_at, now_at;
static float trip, lead;                /* ms there and back; ticks we are ahead */
static struct { int backs, ticks, furthest, waits, eased, checks; float back_ms, back_most; } count;

/* ---- numbers in a packet ---- */
static void put32(uint8_t** p, uint32_t v) { for (int i = 0; i < 4; i++) *(*p)++ = (uint8_t)(v >> 8 * i); }
static uint32_t get32(const uint8_t** p) { uint32_t v = 0; for (int i = 0; i < 4; i++) v |= (uint32_t)*(*p)++ << 8 * i; return v; }

/* ---- before a match ---- */
/* The names and sizes of the files that a fight is made of: both need the same ones. Motor Kombat's, motor*.ssf, are not among them,
   so those who have Armageddon's disc and those who do not can fight each other. For a race only those count: Deception's own may be another disc's. */
static SDL_EnumerationResult SDLCALL add_file(void* to, const char* folder, const char* file) {
    size_t n = strlen(file); SDL_PathInfo info; char path[1536]; uint32_t h = 2166136261u;
    if (n < 4 || (strcmp(file + n - 4, ".ssf") && strcmp(file + n - 4, ".SSF"))) return SDL_ENUM_CONTINUE;
    SDL_snprintf(path, sizeof path, "%s/%s", folder, file);
    if (*file == '.') return SDL_ENUM_CONTINUE;      /* what a Mac leaves next to files it copies elsewhere, as ._outfits.ssf */
    int motor = !SDL_strncasecmp(file, "motor", 5);
    if (motor && !SDL_strncasecmp(file, "motor_screens", 13)) return SDL_ENUM_CONTINUE;       /* only pictures */
    if (!SDL_GetPathInfo(path, &info)) return SDL_ENUM_CONTINUE;
    for (const char* c = file; *c; c++) h = (h ^ (uint8_t)SDL_tolower(*c)) * 16777619u;
    ((uint32_t*)to)[motor] += (h ^ (uint32_t)info.size) * 16777619u;        /* in any order */
    return SDL_ENUM_CONTINUE;
}
static uint32_t files(int motor) {      /* 0: the fights', 1: Motor Kombat's, which is 0 without it */
    static uint32_t sum[2];
    if (sum[0]) return sum[motor];
    /* the whole path: on an iPhone and an Apple TV, SDL looks for a short one among the app's documents and not where the program is */
    char* here = SDL_GetCurrentDirectory(); char folder[1024];
    SDL_snprintf(folder, sizeof folder, "%sdata", here ? here : ""); SDL_free(here);
    if (!SDL_EnumerateDirectory(folder, add_file, sum) || sum[0] == 0) fprintf(stderr, "online: cannot list the game's files: %s\n", SDL_GetError());
    return sum[motor];
}

/* The two fatalities from Mortal Kombat 4 need the player's disc of it. Who has it can play who has not, and then they are left out. */
extern unsigned int older_sum(void);
static int with_older;
int online_leaves_older(void) { return on && !with_older; }

static int ended; static uint64_t began_at; static unsigned int from_before;       /* buttons still down from the menu do nothing in the match until they were up */
static void begin(void) {
    memset(mine, 0, sizeof mine); memset(theirs, 0, sizeof theirs); memset(&count, 0, sizeof count);
    now = 0; planned = DELAY; last = DELAY - 1; has_mine = -1; wrong = -1; marking = held_back = 0; check_at = -1; check_waits = 0; waiting_buttons = 0; waiting_place = -1; to_tell = told = 0;
    trip = lead = 0; their_now = 0; their_clock = 0;
    me = hosting ? 0 : 1; on = 1; searching = 0; said = 0; began_at = net_ms(); from_before = ~0u;
    if (getenv("MKD_AGREE")) printf("online: the fatalities from Mortal Kombat 4 are %s\n", with_older ? "in" : "left out");
    Diary d = {VERSION, mode, me, with_older, seed, {0}, {{0}}}; _Static_assert(sizeof d.rules == sizeof rules && sizeof d.keys == sizeof keys, "all of it");
    memcpy(d.rules, &rules, sizeof rules); memcpy(d.keys, keys, sizeof keys); if (!again) diary_start(&d);
    save_shut(1);
    flow_online(mode, &rules, seed, keys);
    sound_by_ticks(1);
}
/* Why it ended, in words for the player here: `who` is the other one's name */
static const char* about(const char* before, const char* after) {
    static char text[96];
    const char* who = online_name(!me);
    SDL_snprintf(text, sizeof text, "%s%s%s", before, *who ? who : "The other player", after);
    return text;
}
static const char* who_left(void) { int w = flow_online_left() - 1; return w == me ? "You left the match" : w == !me ? about("", " left the match") : "The match was left"; }
int online_ended(void) { return ended; }
unsigned long long online_since(void) { return net_ms() - began_at; }
static int known_to(void);
static void over(const char* why) {
    if (getenv("MKD_AGREE")) printf("online: over in tick %d, %s\n", now, why);
    int was = on; if (was && !again && getenv("MKD_DIARY_ALWAYS")) diary_differs(now, known_to(), 0, 0, 0, count.backs);      /* for tests: keeps a match that went well */
    on = searching = 0; said = why; ended = was;
    net_close(); door_close();
    if (was) { sound_by_ticks(0); flow_online_over(); save_shut(0); }
}

static void take_keys(uint8_t to[ONLINE_KEYS], const uint8_t* from) { for (int i = 0; i < ONLINE_KEYS; i++) to[i] = from[i] <= 16 ? from[i] : 0; }
static void put_greeting(void) {
    uint8_t g[NET_HELLO] = {0}, *p = g;
    put32(&p, VERSION); put32(&p, files(0)); memcpy(p, name, NET_NAME - 1);
    flow_keys(keys[1]); memcpy(p + NET_NAME, keys[1], ONLINE_KEYS);
    p += NET_NAME + ONLINE_KEYS; put32(&p, files(1)); put32(&p, older_sum());
    net_greeting(g);
}
/* The other's comes from a stranger's program: only letters, digits and a few signs get through, and no more than a profile's name can have. */
static void show_name(int player, const char* from) {
    int n = 0;
    for (int i = 0; i < NET_NAME - 1 && from[i] && n < 10; i++) if ((unsigned char)from[i] < 128 && (SDL_isalnum(from[i]) || from[i] == ' ' || from[i] == '-' || from[i] == '.')) names[player][n++] = (char)SDL_toupper(from[i]);
    names[player][n] = 0;
    int seen = 0; for (int i = 0; i < n; i++) seen |= names[player][i] != ' ';
    if (!seen) SDL_snprintf(names[player], sizeof names[player], "PLAYER %d", player + 1);
}
const char* online_name(int player) { return names[player]; }

int online_answer(const uint8_t t[NET_HELLO], uint8_t a[NET_HELLO], int who) {
    const uint8_t* p = t; uint32_t version = get32(&p), sum = get32(&p);
    if (motornet_hosts()) {
        const uint8_t* q = p + NET_NAME + ONLINE_KEYS;
        a[0] = version != VERSION ? OTHER_VERSION : get32(&q) != files(1) ? OTHER_TRACKS : FINE; a[1] = ONLINE_RACE;
        if (a[0] == FINE && !motornet_answer(p, a + 2, who)) a[0] = FULL;
        return a[0] == FINE;
    }
    a[0] = version != VERSION ? OTHER_VERSION : sum != files(0) ? OTHER_FILES : FINE; a[1] = (uint8_t)mode;
    memcpy(a + 2, &rules, sizeof rules);
    uint8_t* q = a + 2 + sizeof rules; put32(&q, seed); memcpy(q, name, NET_NAME - 1); memcpy(q + NET_NAME, keys[0], ONLINE_KEYS);
    const uint8_t* o = p + NET_NAME + ONLINE_KEYS + 4; with_older = older_sum() != 0 && get32(&o) == older_sum(); q[NET_NAME + ONLINE_KEYS] = (uint8_t)with_older;
    _Static_assert(2 + sizeof rules + 4 + NET_NAME + ONLINE_KEYS + 1 <= NET_HELLO && 8 + NET_NAME + ONLINE_KEYS + 8 <= NET_HELLO, "it has to fit");
    take_keys(keys[1], p + NET_NAME); show_name(0, name); show_name(1, (const char*)p);
    return 1;
}
void online_answered(const uint8_t a[NET_HELLO]) {
    if (a[0] == OTHER_VERSION) { over("The other player has another version of the game"); return; }
    if (a[0] == OTHER_FILES) { over("The other player's game was made from other discs"); return; }
    if (a[0] == OTHER_TRACKS) { over(files(1) ? "The host's Motor Kombat was made from another disc" : "For this race you need the disc of Mortal Kombat Armageddon"); return; }
    if (a[0] == FULL) { over("There is no place left in that race"); return; }
    if (a[0] == FINE && a[1] == ONLINE_RACE && files(1) && motornet_answered(a + 2)) { said = 0; return; }
    if (a[0] != FINE || a[1] >= ONLINE_MODES) { over("The other player's game answered nonsense"); return; }
    mode = a[1]; memcpy(&rules, a + 2, sizeof rules);
    if (!flow_rules_good(&rules)) { over("The other player's game answered nonsense"); return; }
    const uint8_t* p = a + 2 + sizeof rules; seed = get32(&p); take_keys(keys[0], p + NET_NAME); show_name(0, (const char*)p); show_name(1, name);
    with_older = p[NET_NAME + ONLINE_KEYS] == 1 && older_sum() != 0;
}

static void take_name(const char* n) { SDL_strlcpy(name, n ? n : "", sizeof name); }
static uint64_t hosted_at;
int online_host(int m, const char* n) {
    online_leave(); said = 0;
    take_name(n); mode = m; hosting = 1; flow_rules(&rules); flow_keys(keys[0]); seed = SDL_rand_bits();
    if (net_host(name)) { online_opened(); return 1; }
    said = "Another program is using the network ports";
    return 0;
}
int online_join(const char* invite, const char* n) {
    online_leave(); said = 0;
    take_name(n); hosting = 0; put_greeting();
    if (invite == 0) { searching = 1; return 1; }
    if (net_join(invite)) return 1;
    said = "That is not an invite, or part of it is missing";
    return 0;
}
int online_host_center(int m, const char* n) {
    online_leave(); said = 0;
    take_name(n); mode = m; hosting = 1; flow_rules(&rules); flow_keys(keys[0]); seed = SDL_rand_bits();
    return net_host_center(name);
}
int online_join_center(const char* n) { online_leave(); said = 0; take_name(n); hosting = 0; put_greeting(); return net_join_center(); }
int online_by_center(void) { return net_by_center(); }
void online_look(void) {
    static uint64_t asked; uint8_t packet[NET_PLAIN];
    if (online_busy()) return;
    if (net_ms() - asked > 500) { asked = net_ms(); net_look(); }
    while (net_receive(packet)) {}
}
int online_found(int i, char who[16]) { return net_found(i, who); }
int online_found_far(int i) { return net_found_far(i); }
int online_join_found(int i, const char* n) {
    said = 0; take_name(n); hosting = 0; put_greeting();
    if (net_join_found(i)) return 1;
    said = "That player is no longer there";
    return 0;
}
/* For tests, MKD_CLIPBOARD=file stands for the clipboard, so that the player's own is left alone. */
static char* copied_text(void) { const char* f = getenv("MKD_CLIPBOARD"); return f ? (char*)SDL_LoadFile(f, 0) : SDL_GetClipboardText(); }
static int copy_text(const char* t) { const char* f = getenv("MKD_CLIPBOARD"); return f ? SDL_SaveFile(f, t, SDL_strlen(t)) : SDL_SetClipboardText(t); }
int online_join_copied(const char* n) {
    char* text = copied_text();
    int ok = online_join(text ? text : "", n), empty = text == 0 || *text == 0, part = !empty && SDL_strcasestr(text, "MKD-") != 0;
    SDL_free(text);
    if (!ok) said = empty ? "Nothing is copied. Copy the invite you were sent, then choose JOIN WITH INVITE again" : part ? "Part of the invite is missing. Copy all of it" : "What you copied is not an invite";
    return ok;
}
int online_invite(char code[NET_CODE]) {
    char ways[NET_WAYS][16] = {{0}};
    if (!door_address(ways[0])) ways[0][0] = 0;
    if (!tailnet_address(ways[1]) && !net_tailscale_address(ways[1])) ways[1][0] = 0;
    if (!net_own_address(ways[2])) ways[2][0] = 0;
    return net_invite((const char(*)[16])ways, code);
}
int online_copy_invite(void) { char code[NET_CODE]; return online_invite(code) && copy_text(code); }
int online_can_reply(void) { int d = door_state(); return net_state() == NET_HOSTING && !net_by_center() && !net_wants_reply() && (d == DOOR_NO || d == DOOR_SHARED); }
void online_by_reply(void) { net_by_reply(); }
int online_wants_reply(void) { return net_wants_reply(); }
int online_outside(void) { return net_outside(); }
int online_knocking(void) { return net_knocking(); }
int online_copy_reply(int again) {
    static char last[NET_REPLY]; char code[NET_REPLY];
    if (!net_reply(code)) { if (net_outside() == 0 && net_heard() < 4000) last[0] = 0; return 0; }
    int same = strcmp(code, last) == 0, first = last[0] == 0;
    if ((!same || again) && !copy_text(code)) return 0;
    memcpy(last, code, sizeof last);
    return same ? 3 : first ? 1 : 2;
}
const char* online_paste_reply(void) {
    char* text = copied_text(); int empty = text == 0 || *text == 0, ok = net_take_reply(text ? text : "");
    SDL_free(text);
    return ok == 1 ? 0 : ok < 0 ? "This reply answers another invite. Send the other player the new one" : empty ? "Nothing is copied. Copy the reply you were sent, then choose PASTE REPLY again" : "What you copied is not a reply. It begins with MKR";
}
int online_reach(void) {
    int d = door_state(), t = tailnet_state();
    if (t == TAILNET_STARTING && d != DOOR_OPEN && SDL_GetTicks() - hosted_at < 8000) return REACH_ASKING;
    if (t == TAILNET_ON && (d == DOOR_NO || d == DOOR_SHARED)) return REACH_TAILNET;
    return d == DOOR_ASKING ? REACH_ASKING : d == DOOR_OPEN ? REACH_ALL : d == DOOR_SHARED ? REACH_NEAR : REACH_BY_HAND;
}
void online_end(void) { online_leave(); motornet_leave(); door_wait(); tailnet_end(); }
int online_waits_for_answer(void) { return !hosting; }
void online_quiet(void) { said = 0; ended = 0; }
int online_on(void) { return on; }
int online_busy(void) { return on || searching || (net_state() != NET_OFF && !motornet_on()); }
const char* online_said(void) { return said; }
void online_say(const char* what) { said = what; ended = 0; }
void online_ended_room(void) { ended = 2; }
void online_opened(void) { hosted_at = SDL_GetTicks(); door_open(net_port()); }

/* ---- packets ---- */
static int known_to(void) { return SDL_min(last, now - 1); }        /* both players' buttons are known up to this tick, and it was played with them */
static void tell(int what) {
    uint8_t packet[NET_PLAIN] = {0}, *p = packet;
    int from = has_mine + 1, n = SDL_clamp(planned - from, 0, SENT_MOST), c = known_to() / CHECK_EVERY * CHECK_EVERY;
    if (now - c >= RING / 2 || known_to() < 0 || wrong >= 0) c = -1;
    *p++ = (uint8_t)what; *p++ = (uint8_t)n;
    put32(&p, now); put32(&p, last); put32(&p, from); put32(&p, c); put32(&p, c >= 0 ? sums[c % RING] : 0);
    put32(&p, (uint32_t)net_ms()); put32(&p, their_clock_at ? (uint32_t)(their_clock + (net_ms() - their_clock_at)) : 0);
    for (int i = 0; i < n; i++) { unsigned short b = mine[(from + i) % RING]; *p++ = (uint8_t)b; *p++ = (uint8_t)(b >> 8); }
    net_send(packet); sent_at = net_ms();
}
/* Whatever the other program sends, this can only come to other buttons, a wait, or the end of the match. */
static void hear(const uint8_t packet[NET_PLAIN]) {
    const uint8_t* p = packet;
    int what = *p++, n = *p++, at = (int)get32(&p), has = (int)get32(&p), from = (int)get32(&p), c = (int)get32(&p);
    unsigned int sum = get32(&p); uint32_t clock = get32(&p), echo = get32(&p);
    if (what == LEFT) { over(about("", " left the match")); return; }
    if (what == YOU_LEFT) { over("You left the match"); return; }
    if (what == DRIFTED) { diary_differs(now, known_to(), c, c >= 0 ? sums[c % RING] : 0, sum, count.backs); over("The two games no longer matched, so the match had to end"); return; }
    if (what != PLAY || n > SENT_MOST || at < 0 || at > now + RING / 4 || from < 0 || from > last + 1 || has < has_mine || has >= planned) return;
    has_mine = has;
    their_clock = clock; their_clock_at = net_ms();
    if (echo) { float t = (float)(int32_t)((uint32_t)net_ms() - echo); if (t >= 0 && t < 5000) trip = trip ? trip * 0.95f + t * 0.05f : t; }
    if (at >= their_now) { their_now = at; now_at = net_ms(); }
    for (int i = 0; i < n; i++, p += 2) {
        int t = from + i;
        if (t != last + 1 || t >= now + RING / 2) continue;
        theirs[t % RING] = (unsigned short)(p[0] | p[1] << 8); last = t;
        if (t < now && wrong < 0 && theirs[t % RING] != used[t % RING]) wrong = t;
    }
    if (c >= 0 && c > check_at) { check_at = c; check = sum; check_waits = 1; }
}
static int compare(void) {
    if (!check_waits || check_at > known_to() || wrong >= 0) return 1;
    check_waits = 0; count.checks++; if (getenv("MKD_DIARY")) printf("R %d %08x\n", check_at, sums[check_at % RING]);
    return now - check_at >= RING / 2 || sums[check_at % RING] == check;
}

/* ---- ticks ---- */

static void one_tick(void) {
    int t = now % RING;
    unsigned int b[2], a[3];
    used[t] = now <= last ? theirs[t] : last >= 0 ? theirs[last % RING] : 0;
    b[me] = mine[t]; b[!me] = used[t];
    online_tick(b);
    sound_ticked(); agree(a); sums[t] = a[0] ^ a[1] * 31; if (!again) diary_tick(now, b, sums[t]); if (in_words()) diary_say(now, sums[t]);
    now++;
}
/* Noting how everything is before a tick costs far more than playing one, which takes a fifth of a millisecond. So it is done only where it may be needed, that is before a tick with a guess in
   it, and then not before each: going back goes to the last note that has only known ticks before it, and plays a few ticks more from there. */
enum { NOTE_EVERY = 8 };
static int noted[REWIND_MOST], notes;
static void note_tick(void) {
    if (!marking || now <= last || (notes && now - noted[notes - 1] < NOTE_EVERY)) return;
    rewind_mark();
    if (notes == REWIND_MOST) memmove(noted, noted + 1, --notes * sizeof *noted);
    noted[notes++] = now;
}
static void note_ticks(int on_now) { if (on_now && !marking) { rewind_start(); notes = 0; } marking = on_now; }
static int replaying;
int online_replays(void) { return replaying; }
static void go_back(void) {
    int from = wrong, to = now; Uint64 begun = SDL_GetTicksNS();
    if (from < 0) return;
    wrong = -1;
    int n = 1; while (n <= notes && noted[notes - n] > from) n++;
    if (!marking || n > notes || !rewind_back(n)) { over("The two games no longer matched, so the match had to end"); return; }
    sound_back(); renderer_went_back();
    replaying = 1;
    notes -= n - 1; from = noted[notes - 1];
    for (now = from; now < to;) { note_tick(); one_tick(); }
    replaying = 0;
    sound_settled();
    float ms = (SDL_GetTicksNS() - begun) / 1e6f; count.back_ms += ms; count.back_most = SDL_max(count.back_most, ms);
    count.backs++; count.ticks += to - from; count.furthest = SDL_max(count.furthest, to - from);
}

/* An invite is good for one time of hosting, and tells neither that it is old nor which of its addresses should have worked */
static const char* nobody(void) {
    char own[16];
    if (net_needs_tailscale() && !tailnet_address(own) && !net_tailscale_address(own)) return "No answer. The host may only be reachable over Tailscale, which is off here";
    return "No answer. Is the host still waiting? Each time someone hosts, the invite is a new one";
}
int online_trying(void) { return net_state() == NET_JOINING && !net_wants_reply() ? (int)(net_heard() / 1000) : -1; }
void online_wait(void) {
    uint8_t packet[NET_PLAIN];
    static uint64_t asked;
    if (searching && net_state() == NET_OFF) {
        if (net_ms() - asked > 500) { asked = net_ms(); net_look(); }
        while (net_receive(packet)) {}
        for (int i = 0; i < NET_FOUND && searching; i++) if (net_join_found(i)) searching = 0;
        return;
    }
    int heard = 0;
    while (net_receive(packet)) heard = 1;
    if (motornet_on()) return;      /* it was the host of a race who answered */
    if (net_state() == NET_JOINING && net_wants_reply()) {      /* the codes travel by hand */
        if (net_outside() < 0 && net_heard() > SILENCE) over("The host's invite needs a reply, but your game could not find out its address on the internet");
        else if (net_heard() > REPLY_WAIT) over("No answer in 10 minutes. Ask the host for a new invite");
        return;
    }
    if (net_state() == NET_JOINING && net_heard() > SILENCE) { over(net_by_center() ? "The connection was lost" : nobody()); return; }
    if (net_state() == NET_HOSTING && net_by_center() && net_heard() > 2 * SILENCE) { over("The connection was lost"); return; }
    if (net_state() == NET_TOGETHER) { (void)heard; begin(); }
}

/* For tests: a match as the diary has it, without anybody else. */
int online_again(const char* file) {
    Diary d;
    if (!diary_read(file, &d)) return 0;
    mode = d.mode; hosting = d.me == 0; with_older = d.older; seed = d.seed; memcpy(&rules, d.rules, sizeof rules); memcpy(keys, d.keys, sizeof keys);
    if (d.mode < 0 || d.mode >= ONLINE_MODES || !flow_rules_good(&rules)) return 0;
    show_name(0, ""); show_name(1, ""); again = 1; begin();
    return 1;
}
/* MKD_REPLAY_BACK=n: as if the other's buttons came 0 to n ticks late, now sooner and now later. MKD_REPLAY_BACK=0: never late. */
static int step_again(void) {
    static int far = -1, told_up_to; static unsigned int dice = 1; unsigned int b[2];
    if (far < 0) far = getenv("MKD_REPLAY_BACK") ? SDL_clamp(atoi(getenv("MKD_REPLAY_BACK")), 0, FURTHEST) : 0;
    if (now == 0) last = told_up_to = -1;
    int there = diary_buttons(now, b), guess = far && there && flow_can_guess() && !flow_moving();
    if (there) { mine[now % RING] = (unsigned short)b[me]; theirs[now % RING] = (unsigned short)b[!me]; }
    dice = dice * 1103515245 + 12345;
    for (int to = guess ? now - (int)(dice >> 16) % (far + 1) : there ? now : now - 1; last < to;) { last++; if (last < now && wrong < 0 && theirs[last % RING] != used[last % RING]) wrong = last; }
    go_back();
    for (; on && told_up_to < SDL_min(last, now - 1);) { told_up_to++; printf("R %d %08x\n", told_up_to, sums[told_up_to % RING]); }
    if (!on) return 0;
    if (!there) { online_report(); over("The match from the diary is over"); return 0; }
    note_ticks(guess);
    note_tick();
    one_tick();
    return 1;
}

int online_step(unsigned int buttons) {
    if (again) return step_again();
    uint8_t packet[NET_PLAIN];
    static int eased;
    if ((buttons & ONLINE_PLACE) == ONLINE_PLACE) buttons &= ~ONLINE_PLACE;       /* no thumb does that */
    from_before &= buttons; buttons &= ~from_before;
    waiting_buttons |= buttons;
    while (on && net_receive(packet)) hear(packet);
    if (!on) return 0;
    if (net_heard() > SILENCE) { over(about("The connection was lost. Nothing came from ", " for 10 seconds")); return 0; }
    go_back();
    if (!on) return 0;
    if (!compare()) { diary_differs(now, known_to(), check_at, sums[check_at % RING], check, count.backs); for (int i = 0; i < 5; i++) tell(DRIFTED); over("The two games no longer matched, so the match had to end"); return 0; }
    if (known_to() == now - 1 && flow_online_left()) { for (int i = 0; i < 5; i++) tell(flow_online_left() - 1 == !me ? YOU_LEFT : LEFT); over(who_left()); return 0; }

    int guess = flow_can_guess() && !flow_moving(), line = (int)SDL_ceilf(trip / 2 / (1000 / 60.0f)), delay = guess ? DELAY : SDL_clamp(line + 1, DELAY, 14);
    /* the one who is ahead has to guess more: let the other catch up, a tick now and then */
    float ahead = now - (their_now + (net_ms() - now_at + trip / 2) * 0.06f);
    lead = lead * 0.95f + SDL_clamp(ahead, -20, 20) * 0.05f;
    int wait = guess ? now - last > FURTHEST : now > last;
    if (!wait && guess && lead > 0.75f && ++eased > 12) { eased = 0; count.eased++; lead -= 0.5f; wait = 1; }
    if (planned <= now) delay = SDL_max(delay, 0);
    while (planned <= now + delay && planned - has_mine < RING / 2) {
        if (told < to_tell) { mine[planned++ % RING] = telling[told++]; continue; }
        mine[planned++ % RING] = (unsigned short)(waiting_place >= 0 ? ONLINE_PLACE | waiting_place : waiting_buttons); held_back = 1;
        waiting_place = -1;
    }
    if (held_back) waiting_buttons = held_back = 0;
    if (!wait || net_ms() - sent_at > 15) tell(PLAY);
    if (wait) { count.waits++; return 0; }
    note_ticks(guess);
    note_tick();
    one_tick();
    return 1;
}

/* ---- a draw that neither can steer: see stagepick.c ---- */
static void print_of(int player, const uint8_t s[SECRET], uint8_t out[SECRET_PRINT]) {
    uint8_t all[1 + SECRET]; all[0] = (uint8_t)player; memcpy(all + 1, s, SECRET);     /* with whose it is, so that nobody can hand back the other's */
    crypto_blake2b(out, SECRET_PRINT, all, sizeof all);
}
static void tell_bytes(const uint8_t* b, int n) {
    if (told == to_tell) told = to_tell = 0;
    for (int bit = 0; bit < n * 8 && to_tell < (int)SDL_arraysize(telling); bit += 11) {
        int w = 0; for (int i = 0; i < 11 && bit + i < n * 8; i++) w |= (b[(bit + i) / 8] >> ((bit + i) % 8) & 1) << i;
        telling[to_tell++] = (unsigned short)(ONLINE_PLACE | SECRET_WORD | w);
    }
}
void online_secret(void) {
    uint8_t p[SECRET_PRINT];
    if (!on || replaying) return;
    net_random(secret, SECRET);
    print_of(me, secret, p); tell_bytes(p, SECRET_PRINT);
}
void online_secret_open(void) { if (on && !replaying) tell_bytes(secret, SECRET); }
int online_secret_fits(int player, const uint8_t print[SECRET_PRINT], const uint8_t s[SECRET]) { uint8_t p[SECRET_PRINT]; print_of(player, s, p); return memcmp(p, print, SECRET_PRINT) == 0; }
unsigned int online_secret_sum(const uint8_t one[SECRET], const uint8_t two[SECRET]) {
    uint8_t both[2 * SECRET], h[4]; memcpy(both, one, SECRET); memcpy(both + SECRET, two, SECRET);
    crypto_blake2b(h, 4, both, sizeof both);
    const uint8_t* q = h; return get32(&q);
}

void online_point(int place) { waiting_place = place & 0xFFF; }
int online_me(void) { return me; }
void online_leave(void) {
    if (on) for (int i = 0; i < 5; i++) tell(LEFT);
    if (online_busy()) over(on ? "You left the match" : 0);
}
void online_report(void) {
    printf("online: %d ticks, %d ms there and back; went back %d times, %.1f ticks on average, %d at most, %.1f ms on average, %.1f at most; waited %d times, eased off %d times; ahead by %.1f; compared %d times\n", now, (int)trip, count.backs, count.backs ? (float)count.ticks / count.backs : 0,
           count.furthest, count.backs ? count.back_ms / count.backs : 0, count.back_most, count.waits, count.eased, lead, count.checks);
}
