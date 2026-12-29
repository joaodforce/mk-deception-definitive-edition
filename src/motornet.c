/* See motornet.h. The race runs on every computer, and nothing travels but what the players do: the stick and the buttons of each step.
   One computer is the host, and every other one talks only to it. The host writes down what each kart was driven with, step by step, and
   that list is the race: nobody can change it but the host, nobody waits for anybody, and all come to the same.
   - The host's race goes on at its pace whatever comes in. A press that is more than LATEST steps late no longer counts: what was held
     before it is written down instead. Whoever is gone gets PAD_GONE written, and the computer drives on.
   - Each computer keeps the race up to where the list is complete, and from there plays on to the present with what it knows and a guess
     for the rest: that they go on holding what they held. That is done anew in every tick, so a wrong guess mends itself.
   - A guest runs ahead of what it hears from the host by the way there, so that its presses come in time.
   What others see of a kart jumps when a guess was wrong. The jump is drawn as a short slide, and a sound that was heard is not heard again.
   Everything that comes from the others is checked here, and can come to no more than other buttons, or the end of the race. */
#include "host_data.h"
#include <SDL3/SDL.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "motorown.h"
#include "motornet.h"
#include "door.h"
#include "net.h"
#include "online.h"

enum { SEATS = NET_PEERS + 1, DRIVERS = 10, TRACKS = 5, NOBODY = 255 };
enum { LONGEST = 36000 /* ten minutes */, LATEST = 18, LETS_GO = 60, FURTHEST = 75, AHEAD = 64, MINE = 256, ROWS = 16, PRESSES = 32, CHECK_EVERY = 64, SILENCE = 10000, LOADS = 20000, AFTER = 1200 };
enum { ROOM = 1, RACE, BYE };                           /* kinds of packets */
enum { LEFT = 1, CLOSED, REMOVED, DRIFTED };            /* why one says goodbye */
_Static_assert(SEATS == MOTOR_KARTS, "a kart for each");

/* ---- the race's own part ---- */
extern void motor_retire(const MotorWorld* w, Kart* k);
void motor_take(const MotorWorld* w, Race* r, const MotorPress p[MOTOR_KARTS]) {
    for (int i = 0; i < r->count; i++) {
        int s = p[i].steer < -127 ? -127 : p[i].steer;
        r->pad[i].steer = s < 0 ? (float)s / 127.0f : (float)s / 128.0f; r->pad[i].held = p[i].held & 0x7F;
        if (p[i].held & PAD_GONE) { r->pad[i] = (MotorPad){ 0, 0 }; if (r->kart[i].here) motor_retire(w, &r->kart[i]); }
    }
}
static uint32_t mix(uint32_t h, const void* p, size_t n) { for (const uint8_t* c = p; n--; c++) h = (h ^ *c) * 16777619u; return h; }
uint32_t motor_sum(const Race* r) {
    uint32_t h = mix(2166136261u, &r->tick, 8);
    for (int i = 0; i < r->count; i++) {
        const Kart* k = &r->kart[i]; h = mix(h, k, offsetof(Kart, kind)); h = mix(h, &k->body, sizeof k->body); h = mix(h, &k->car, sizeof k->car); h = mix(h, &k->driver, sizeof k->driver);
        const float f[] = { k->speed, k->push, k->push_side, k->heading, k->turned, k->steer, k->top, k->rev, k->to_gate }; h = mix(h, f, sizeof f);
        const int n[] = { k->lap, k->gate, k->place, (int)k->does, (int)k->does_until }; h = mix(h, n, sizeof n);
    }
    for (int i = 0; i < r->shots && i < MOTOR_SHOTS; i++) { h = mix(h, &r->shot[i].number, 16); h = mix(h, &r->shot[i].frame.pos, 12); }
    h = mix(h, r->koin, sizeof r->koin); h = mix(h, r->heavy, sizeof r->heavy); h = mix(h, &r->roller.at, 12); return mix(h, r->column, sizeof r->column);
}

/* ---- what is known ---- */
typedef struct Far {            /* the host's, of each guest */
    uint8_t round, loaded; int racing, ack, pressed_at; uint32_t clock; uint64_t clock_at;
} Far;
static struct {
    int on, hosting, me, place, track; uint8_t round, done, driver, ready, quits; uint32_t seed;
    MotorSeat seat[SEATS]; Far far[SEATS];
    uint64_t told;              /* when the room was last told of */
    MotorLineup up; int up_round;       /* who drives, and in which round */
} m;
static struct {
    int on, begins, going, round, now, sum_at, got, shown, eased, ended; uint64_t loaded_at, sent_at;
    uint8_t gone[MOTOR_KARTS]; int known[MOTOR_KARTS];
    MotorPress mine[MINE]; const MotorWorld* w;
    double base; int has_base; float trip; uint32_t clock; uint64_t clock_at;
    struct { int backs, most, late, waits; float off, furthest; } count;
} t;
static Race sure, guess;        /* up to where all is known, and from there on to now */
static MotorPress list[LONGEST][MOTOR_KARTS];
static uint32_t sums[LONGEST / CHECK_EVERY + 1];

static void put32(uint8_t** p, uint32_t v) { for (int i = 0; i < 4; i++) *(*p)++ = (uint8_t)(v >> 8 * i); }
static uint32_t get32(const uint8_t** p) { uint32_t v = 0; for (int i = 0; i < 4; i++) v |= (uint32_t)*(*p)++ << 8 * i; return v; }
static void take_name(char to[NET_NAME], const uint8_t* from) {
    int n = 0;
    for (int i = 0; i < NET_NAME - 1 && from[i]; i++) if (from[i] < 128 && (isalnum(from[i]) || from[i] == ' ' || from[i] == '-' || from[i] == '.')) to[n++] = (char)toupper(from[i]);
    if (n == 0) { memcpy(to, "PLAYER", 6); n = 6; }
    while (n < NET_NAME) to[n++] = 0;
}

int motornet_on(void) { return m.on; }
int motornet_hosts(void) { return m.hosting; }
int motornet_me(void) { return m.me; }
int motornet_track(void) { return m.track; }
int motornet_people(void) { int n = 0; for (int i = 0; i < SEATS; i++) n += m.seat[i].there; return n; }
const MotorSeat* motornet_seat(int i) { return &m.seat[i]; }
const MotorLineup* motornet_lineup(void) { return &m.up; }
static int takes_part(void) { return m.place == MEET_RACE && m.up_round == m.round && m.up.me >= 0; }
static int still_on(void) { return m.place == MEET_RACE && m.round == t.round; }      /* the race that runs here also does for the host */
int motornet_place(void) {
    if (!m.hosting && t.on && !still_on() && m.done) return MEET_RACE;      /* the end is still to be seen here */
    return m.place == MEET_RACE && !takes_part() ? MEET_ROOM : m.place;
}
int motornet_busy(void) { return m.on && m.place == MEET_RACE && !takes_part(); }

/* ---- coming and going ---- */
static void close_race(void) { t.on = 0; }
static void end(const char* why) {
    if (getenv("MKD_MEET")) printf("meet: %s\n", why ? why : "left"), fflush(stdout);
    m.on = 0; close_race(); net_close(); door_close(); online_say(why); if (why) online_ended_room();
}
int motornet_host(const char* name) {
    online_leave(); motornet_leave(); online_say(0);
    if (!net_host_many(name, NET_PEERS, online_answer)) { online_say("Another program is using the network ports"); return 0; }
    memset(&m, 0, sizeof m); m.on = m.hosting = 1; m.up_round = -1; m.round = 1; t.on = 0;
    m.seat[0].there = 1; take_name(m.seat[0].name, (const uint8_t*)name);
    online_opened();
    return 1;
}
int motornet_answer(const uint8_t theirs[NET_HELLO], uint8_t answer[NET_HELLO], int who) {      /* theirs: the name */
    if (who < 0) return 0;
    MotorSeat* s = &m.seat[who + 1];
    memset(s, 0, sizeof *s); memset(&m.far[who + 1], 0, sizeof m.far[0]); take_name(s->name, theirs);
    answer[0] = (uint8_t)(who + 1); return 1;
}
int motornet_answered(const uint8_t a[NET_HELLO]) {
    if (a[0] < 1 || a[0] >= SEATS) return 0;
    memset(&m, 0, sizeof m); m.on = 1; m.me = a[0]; m.up_round = -1; t.on = 0;
    return 1;
}
static void bye(int peer, int why) { uint8_t p[NET_WIDE] = { BYE, (uint8_t)why }; for (int i = 0; i < 5; i++) net_send_to(peer, p, m.hosting ? NET_WIDE : NET_PLAIN); }
void motornet_leave(void) {
    if (!m.on) return;
    if (m.hosting) { for (int i = 0; i < NET_PEERS; i++) bye(i, CLOSED); } else bye(0, LEFT);
    end(0);
}
static void gives_up(int seat) { for (int k = 0; k < MOTOR_KARTS; k++) if (m.up.seat[k] == seat) { m.up.seat[k] = NOBODY; t.gone[k] = 1; } }      /* the computer drives on */
static void drop(int seat, int why) {
    if (why != LEFT) bye(seat - 1, why);
    net_drop(seat - 1); memset(&m.seat[seat], 0, sizeof m.seat[0]); memset(&m.far[seat], 0, sizeof m.far[0]);
    gives_up(seat);
}
void motornet_quit(void) { if (!m.on || m.hosting) return; m.quits = (uint8_t)m.up_round; m.up.me = -1; m.told = 0; close_race(); }
void motornet_remove(int seat) { if (m.hosting && seat > 0 && seat < SEATS && m.seat[seat].there) drop(seat, REMOVED); }

/* ---- who drives ---- */
static void line_up(void) {
    int who[SEATS], n = 0, taken = 0; uint32_t d;
    for (int i = 0; i < SEATS; i++) if (m.seat[i].there) who[n++] = i;
    m.seed = SDL_rand_bits(); if (getenv("MKD_SEED")) m.seed = (uint32_t)atoi(getenv("MKD_SEED"));
    memset(&m.up, 0, sizeof m.up); m.up.people = n; m.up.track = m.track; m.up.level = 2; m.up.seed = d = m.seed; m.up_round = m.round;
    for (int k = 0; k < n; k++) { int s = who[(k + m.round) % n]; m.up.seat[k] = (uint8_t)s; m.up.driver[k] = m.seat[s].driver; taken |= 1 << m.seat[s].driver; if (s == 0) m.up.me = k; }     /* whose turn it is to stand in front */
    for (int k = n; k < MOTOR_KARTS; k++) {
        d = d * 1103515245u + 12345u; int which = (int)(d >> 16) % DRIVERS;
        for (int i = 0; i < DRIVERS && taken >> which & 1; i++) which = (which + 1) % DRIVERS;
        m.up.driver[k] = (uint8_t)which; m.up.seat[k] = NOBODY; taken |= 1 << which;
    }
}
static void go_on_after(void);
void motornet_to(int place) {
    if (!m.on || !m.hosting || place == m.place) return;
    if (m.place == MEET_RACE) { m.done = t.on && sure.over; if (m.done) go_on_after(); else close_race(); }
    if (place == MEET_PICK) { m.round = m.round == 255 ? 1 : (uint8_t)(m.round + 1); m.seat[0].ready = 0; for (int i = 1; i < SEATS; i++) m.seat[i].ready = 0; m.ready = 0; }
    if (place == MEET_RACE) { line_up(); m.done = 0; close_race(); }
    m.place = place; m.told = 0;
}
void motornet_choose(int driver, int ready, int track) {
    if (!m.on) return;
    m.driver = (uint8_t)SDL_clamp(driver, 0, DRIVERS - 1);
    if (m.ready != (ready != 0)) { m.ready = ready != 0; m.told = 0; }
    m.seat[m.me].driver = m.driver; m.seat[m.me].ready = m.ready; if (m.hosting) m.track = SDL_clamp(track, 0, TRACKS - 1);
}

/* ---- what is told ---- */
static void tell_room(void) {
    uint8_t p[NET_WIDE] = { 0 }, *q = p;
    if (!m.hosting) {
        *q++ = ROOM; *q++ = m.round; *q++ = m.driver; *q++ = m.ready; *q++ = (uint8_t)(t.on ? t.round : 0); *q++ = m.quits;
        net_send_to(0, p, NET_PLAIN); return;
    }
    *q++ = ROOM; *q++ = m.round; *q++ = (uint8_t)m.place; *q++ = 0; *q++ = (uint8_t)m.track; *q++ = m.done; put32(&q, m.seed); *q++ = (uint8_t)m.up.level; *q++ = (uint8_t)(m.up_round == m.round ? m.up.people : 0);
    for (int k = 0; k < MOTOR_KARTS; k++) { *q++ = m.up.seat[k]; *q++ = m.up.driver[k]; }
    for (int i = 0; i < SEATS; i++) { *q++ = m.seat[i].there; *q++ = m.seat[i].driver; *q++ = m.seat[i].ready; memcpy(q, m.seat[i].name, NET_NAME); q += NET_NAME; }
    for (int i = 0; i < NET_PEERS; i++) { p[3] = (uint8_t)(i + 1); net_send_to(i, p, NET_WIDE); }
}
/* A guest is told of the host's list from where its own ends. */
static void tell_race_to(int seat) {
    Far* f = &m.far[seat]; int kart = -1, most = 0;
    for (int k = 0; k < MOTOR_KARTS; k++) { if (m.up.seat[k] == seat) kart = k; most = SDL_max(most, SDL_min(t.known[k], t.now + 1)); }
    for (int n = 0, from = f->ack; n < 4 && (n == 0 || from < most); n++, from += ROWS) {
        uint8_t p[NET_WIDE] = { 0 }, *q = p;
        *q++ = RACE; *q++ = (uint8_t)t.round; put32(&q, (uint32_t)from); put32(&q, (uint32_t)t.now); put32(&q, kart >= 0 ? (uint32_t)t.known[kart] : 0);
        put32(&q, (uint32_t)net_ms()); put32(&q, f->clock_at ? f->clock + (uint32_t)(net_ms() - f->clock_at) : 0);
        for (int k = 0; k < MOTOR_KARTS; k++) *q++ = (uint8_t)SDL_clamp(t.known[k] - from, 0, SDL_min(ROWS, LONGEST - from));
        for (int i = 0; i < ROWS; i++) for (int k = 0; k < MOTOR_KARTS; k++) { int has = from + i < LONGEST && from + i < t.known[k]; *q++ = has ? (uint8_t)list[from + i][k].steer : 0; *q++ = has ? list[from + i][k].held : 0; }
        net_send_to(seat - 1, p, NET_WIDE);
    }
}
static int all_known(void) { int n = LONGEST; for (int k = 0; k < MOTOR_KARTS; k++) n = SDL_min(n, t.known[k]); return n; }
static void tell_race(void) {
    if (m.hosting) { for (int i = 1; i < SEATS; i++) if (m.seat[i].there && m.far[i].racing) tell_race_to(i); return; }
    uint8_t p[NET_PLAIN] = { 0 }, *q = p; int from = t.got, n = SDL_clamp(t.now - from, 0, PRESSES), at = t.sum_at;
    *q++ = RACE; *q++ = (uint8_t)t.round; put32(&q, (uint32_t)all_known()); put32(&q, (uint32_t)from); *q++ = (uint8_t)n;
    put32(&q, (uint32_t)net_ms()); put32(&q, t.clock_at ? t.clock + (uint32_t)(net_ms() - t.clock_at) : 0); put32(&q, (uint32_t)at); put32(&q, sums[at / CHECK_EVERY]);
    for (int i = 0; i < n; i++) { MotorPress b = t.mine[(from + i) % MINE]; *q++ = (uint8_t)b.steer; *q++ = b.held; }
    net_send_to(0, p, NET_PLAIN);
}

/* ---- what is heard ---- */
static void measure(uint32_t echo, uint64_t now) { float ms = (float)(int32_t)((uint32_t)now - echo); if (echo && ms >= 0 && ms < 5000) t.trip = t.trip > 0 ? t.trip * 0.95f + ms * 0.05f : ms + 0.01f; }
static void hear_guest(int seat, const uint8_t* p) {
    MotorSeat* s = &m.seat[seat]; Far* f = &m.far[seat]; int kind = *p++;
    s->there = 1;
    if (kind == BYE) { drop(seat, LEFT); return; }
    int round = *p++;
    if (kind == ROOM) {
        int driver = *p++, ready = *p++, loaded = *p++, quits = *p++; f->loaded = (uint8_t)loaded;
        if (quits && m.place == MEET_RACE && quits == m.up_round) gives_up(seat);
        if (round != m.round || driver >= DRIVERS || m.place == MEET_RACE) return;
        s->driver = (uint8_t)driver; s->ready = ready == 1 && m.place == MEET_PICK;
        return;
    }
    if (kind != RACE || !t.on || round != t.round) return;
    const uint8_t* q = p; int ack = (int)get32(&q), from = (int)get32(&q), n = *q++; uint32_t clock = get32(&q); get32(&q); int at = (int)get32(&q); uint32_t sum = get32(&q);
    int kart = -1; for (int k = 0; k < MOTOR_KARTS; k++) if (m.up.seat[k] == seat) kart = k;
    if (kart < 0) return;
    f->racing = 1; f->loaded = (uint8_t)round; f->clock = clock; f->clock_at = net_ms();
    if (ack > f->ack && ack <= all_known()) f->ack = ack;
    if (n > PRESSES || from < 0 || from > LONGEST) return;
    for (int i = 0; i < n; i++, q += 2) {
        if (from + i != t.known[kart] || from + i >= SDL_min(t.now + AHEAD, LONGEST) || t.gone[kart]) continue;
        list[from + i][kart] = (MotorPress){ (int8_t)q[0] < -127 ? -127 : (int8_t)q[0], q[1] & 0x7F }; t.known[kart]++; f->pressed_at = t.now;
    }
    if (at > 0 && at % CHECK_EVERY == 0 && at <= (int)sure.tick && sums[at / CHECK_EVERY] != sum) drop(seat, DRIFTED);
}
static void hear_host(const uint8_t* p, int size) {
    int kind = *p++;
    if (size != NET_WIDE) return;
    if (kind == BYE) { end(*p == REMOVED ? "The host took you out of the race" : *p == DRIFTED ? "The two games no longer matched, so the race ended for you" : "The host closed the race"); return; }
    if (kind == ROOM) {
        int round = p[0], place = p[1], me = p[2], track = p[3], done = p[4]; const uint8_t* q = p + 5; uint32_t seed = get32(&q); int level = *q++, people = *q++; const uint8_t *karts = q, *seats = q + 2 * MOTOR_KARTS;
        if (place > MEET_RACE || me != m.me || track >= TRACKS || level > 4 || people > MOTOR_KARTS || (place == MEET_RACE && people < 1)) return;
        for (int k = 0; k < MOTOR_KARTS; k++) if (karts[2 * k + 1] >= DRIVERS || (karts[2 * k] >= SEATS && karts[2 * k] != NOBODY)) return;
        for (int i = 0; i < SEATS; i++) if (seats[i * (3 + NET_NAME) + 1] >= DRIVERS) return;
        if (round != m.round) m.ready = 0;
        m.round = (uint8_t)round; m.place = place; m.track = track; m.done = done == 1;
        for (int i = 0; i < SEATS; i++) {
            const uint8_t* s = seats + i * (3 + NET_NAME); m.seat[i].there = s[0] == 1; m.seat[i].driver = s[1]; m.seat[i].ready = s[2] == 1; take_name(m.seat[i].name, s + 3);
        }
        if (m.place == MEET_PICK) { m.seat[m.me].driver = m.driver; m.seat[m.me].ready = m.ready; }       /* one knows better oneself */
        if (place == MEET_RACE && m.up_round != round) {        /* who drives is settled once */
            m.up = (MotorLineup){ .people = people, .me = -1, .track = track, .level = level, .seed = seed }; m.up_round = round;
            for (int k = 0; k < MOTOR_KARTS; k++) { m.up.seat[k] = k < people ? karts[2 * k] : NOBODY; m.up.driver[k] = karts[2 * k + 1]; if (k < people && karts[2 * k] == m.me) m.up.me = k; }
        }
        return;
    }
    if (kind != RACE || !t.on || *p++ != t.round) return;
    int from = (int)get32(&p), now = (int)get32(&p), got = (int)get32(&p); uint32_t clock = get32(&p), echo = get32(&p); const uint8_t *have = p, *rows = p + MOTOR_KARTS;
    if (from < 0 || from > LONGEST || now < 0 || now > LONGEST || got < 0 || got > LONGEST) return;
    uint64_t ms = net_ms(); measure(echo, ms); t.clock = clock; t.clock_at = ms; if (got > t.got) t.got = got;
    if (now > 0) { double at = now - ms * 0.06; if (!t.has_base) t.base = at, t.has_base = 1; else t.base += (at - t.base) * (at > t.base ? 0.1 : 0.01); t.going = 1; }     /* what comes quickest tells the time best */
    for (int k = 0; k < MOTOR_KARTS; k++) for (int i = 0; i < SDL_min(have[k], ROWS); i++) if (from + i == t.known[k] && from + i < LONGEST) {
        const uint8_t* b = rows + 2 * (i * MOTOR_KARTS + k); list[from + i][k] = (MotorPress){ (int8_t)b[0] < -127 ? -127 : (int8_t)b[0], b[1] }; t.known[k]++;
    }
}

/* ---- what is heard and shown of it ---- */
typedef struct Heard { MotorSaid what; int tick; uint8_t met, final; } Heard;
static Heard heard[512]; static int heard_count;
static MotorSaid news[64]; static int news_count;
typedef struct Off { V3 at, turn; } Off;
static Off off[MOTOR_KARTS + 1], old[MOTOR_KARTS + 1];      /* the last is the camera's */
static Off where(const Race* r, int i) { return i < MOTOR_KARTS ? (Off){ r->kart[i].car.pos, r->kart[i].car.ang } : (Off){ r->eye[0].pos, r->eye[0].ang }; }
static float turn_by(float a, float b) { float d = a - b; while (d > PI) d -= TURN; while (d < -PI) d += TURN; return d; }

static void tell(const MotorSaid* s) { if (news_count < 64) news[news_count++] = *s; }
/* What must not turn out to be untrue is told only once it is certain. */
static int waits(int what) { return what == SAY_FINISH || what == SAY_LAP || what == SAY_LAST_LAP || what == SAY_DIES; }
static void listen(const Race* r, int final) {
    enum { SAME = 24 };
    for (int i = 0; i < r->said_count; i++) {
        const MotorSaid* s = &r->said[i]; int tick = (int)r->tick, best = -1, old_news = tick < t.now - 40;
        if (waits(s->what)) { if (final && (!old_news || s->what == SAY_LAST_LAP)) tell(s); continue; }
        for (int j = 0; j < heard_count; j++) if (!heard[j].met && heard[j].what.kart == s->kart && heard[j].what.what == s->what && heard[j].what.other == s->other && abs(heard[j].tick - tick) <= SAME
            && (best < 0 || abs(heard[j].tick - tick) < abs(heard[best].tick - tick))) best = j;
        if (best < 0) { if (old_news || heard_count == 512) continue; best = heard_count++; heard[best].what = *s; tell(s); }
        heard[best].tick = tick; heard[best].met = 1; heard[best].final = (uint8_t)final;
    }
}
static void step(Race* r, const MotorPress p[MOTOR_KARTS], int final) {
    motor_take(t.w, r, p); motor_step(t.w, r); if (r->tick == MOTORNET_GOES) motor_go(t.w, r);
    listen(r, final);
    if ((int)r->tick == t.shown) for (int i = 0; i <= MOTOR_KARTS; i++) {       /* here the last picture was made: how far off was it? */
        Off is = where(r, i), *o = &off[i]; const Off* was = &old[i]; V3 d = { was->at.x - is.at.x, was->at.y - is.at.y, was->at.z - is.at.z };
        o->at = (V3){ o->at.x + d.x, o->at.y + d.y, o->at.z + d.z }; o->turn = (V3){ o->turn.x + turn_by(was->turn.x, is.turn.x), o->turn.y + turn_by(was->turn.y, is.turn.y), o->turn.z + turn_by(was->turn.z, is.turn.z) };
        float far = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z); if (i < MOTOR_KARTS) { t.count.off += far / MOTOR_KARTS; t.count.furthest = SDL_max(t.count.furthest, far); }
        if (o->at.x * o->at.x + o->at.y * o->at.y + o->at.z * o->at.z > 36) memset(o, 0, sizeof *o);
    }
}
static MotorPress goes_on(int k) { return t.known[k] > 0 ? list[t.known[k] - 1][k] : (MotorPress){ 0, 0 }; }
static void play(void) {
    int to = SDL_min(all_known(), t.now), n = 0;
    for (int j = 0; j < heard_count; j++) { if (heard[j].final) heard[j].met = 1; else heard[j].met = 0; if (heard[j].tick >= (int)sure.tick - 60) heard[n++] = heard[j]; }
    heard_count = n;
    for (int i = 0; i <= MOTOR_KARTS; i++) { old[i] = where(&guess, i); V3 *a = &off[i].at, *b = &off[i].turn; const float f = 0.85f; *a = (V3){ a->x * f, a->y * f, a->z * f }; *b = (V3){ b->x * f, b->y * f, b->z * f }; }
    while ((int)sure.tick < to) { step(&sure, list[sure.tick], 1); if (sure.tick % CHECK_EVERY == 0) { sums[sure.tick / CHECK_EVERY] = motor_sum(&sure); t.sum_at = (int)sure.tick; } }
    guess = sure; int back = t.now - (int)sure.tick; t.count.backs += back; t.count.most = SDL_max(t.count.most, back);
    while ((int)guess.tick < t.now) {
        int i = (int)guess.tick; MotorPress p[MOTOR_KARTS];
        for (int k = 0; k < MOTOR_KARTS; k++) p[k] = i < t.known[k] ? list[i][k] : k == m.up.me && !m.hosting ? t.mine[i % MINE] : goes_on(k);
        step(&guess, p, 0);
    }
    t.shown = t.now;
}

/* ---- the race's time ---- */
static void write_down(int k, MotorPress b) { if (t.known[k] < LONGEST) list[t.known[k]++][k] = b; }
/* The host's list goes on by itself for whoever is gone, or late. */
static void go_on(void) {
    for (int k = 0; k < MOTOR_KARTS; k++) {
        int seat = m.up.seat[k];
        if (t.gone[k]) { while (t.known[k] < SDL_min(t.now + ROWS, LONGEST)) write_down(k, (MotorPress){ 0, PAD_GONE }); continue; }
        if (seat == 0) continue;
        while (t.known[k] < t.now - LATEST) { t.count.late++; write_down(k, t.now - m.far[seat].pressed_at > LETS_GO ? (MotorPress){ 0, 0 } : goes_on(k)); }
    }
}
/* The host has seen the end and goes on. The others may still be looking at it, and karts still drive about behind it. */
static void go_on_after(void) { for (int k = 0; k < MOTOR_KARTS; k++) for (int i = 0; i < AFTER; i++) write_down(k, (MotorPress){ 0, (uint8_t)(t.gone[k] ? PAD_GONE : 0) }); t.ended = 1; }

void motornet_loaded(const MotorWorld* w, const Race* start) {
    memset(&t, 0, sizeof t);
    for (int k = 0; k < MOTOR_KARTS; k++) t.gone[k] = m.up.seat[k] == NOBODY;       /* who left before it began is there no more */
    t.w = w; t.round = m.round; t.on = 1; t.loaded_at = net_ms(); t.shown = -1;
    sure = guess = *start; heard_count = news_count = 0; memset(off, 0, sizeof off);
    for (int i = 1; i < SEATS && m.hosting; i++) { m.far[i].racing = m.far[i].ack = m.far[i].pressed_at = 0; }
    m.told = 0;
}
void motornet_begin(void) { t.begins = 1; }
int motornet_started(void) { return t.on && t.now > 0; }
static int all_loaded(void) { for (int k = 0; k < MOTOR_KARTS; k++) if (m.up.seat[k] != NOBODY && m.up.seat[k] != 0 && m.far[m.up.seat[k]].loaded != t.round) return 0; return 1; }
static void race_step(void) {
    MotorPress here = motor_hands(); int steps = 1; here.held &= 0x7F;
    if (m.hosting) {
        if (t.ended) { if (t.now < all_known()) t.now++; return; }
        uint64_t waited = net_ms() - t.loaded_at;
        if (!t.going && ((!t.begins && waited < 3 * LOADS) || (!all_loaded() && waited < LOADS))) return;
        t.going = 1;
        if (t.now >= LONGEST - AFTER) { motornet_to(MEET_PICK); return; }
        list[t.now][m.up.me] = here; t.known[m.up.me] = t.now + 1; t.now++; go_on();
    } else {
        if (!t.going) return;
        double want = t.base + net_ms() * 0.06 + t.trip * 0.03 + 1, ahead = want - t.now;
        if (ahead > 30) steps = SDL_min((int)ahead, 240);
        else if (++t.eased > 8 && (ahead > 1.5 || ahead < -1)) { steps = ahead > 0 ? 2 : 0; t.eased = 0; }
        for (; steps > 0; steps--) {
            if (t.now >= LONGEST || t.now - all_known() >= FURTHEST) { t.count.waits++; break; }        /* nothing has come for a while */
            t.mine[t.now % MINE] = here; t.now++;
        }
    }
    news_count = 0;
    play();
}
int motornet_show(Race* to) {
    if (!t.on || !m.on) return 0;
    *to = guess;
    for (int i = 0; i < MOTOR_KARTS; i++) {
        Kart* k = &to->kart[i]; const Off* o = &off[i]; V3* at[] = { &k->body.pos, &k->car.pos, &k->driver.pos, &k->shadow_pos }; float* turn[] = { &k->car.ang.y, &k->driver.ang.y, &k->shadow_ang.y };
        for (int j = 0; j < 4; j++) *at[j] = (V3){ at[j]->x + o->at.x, at[j]->y + o->at.y, at[j]->z + o->at.z };
        for (int j = 0; j < 3; j++) *turn[j] += o->turn.y;
    }
    const Off* o = &off[MOTOR_KARTS]; MotorEye* e = &to->eye[0]; e->pos = (V3){ e->pos.x + o->at.x, e->pos.y + o->at.y, e->pos.z + o->at.z }; e->ang = (V3){ e->ang.x + o->turn.x, e->ang.y + o->turn.y, e->ang.z + o->turn.z };
    to->over = sure.over; to->winner = sure.winner; if (sure.over) memcpy(to->order, sure.order, sizeof to->order);
    memcpy(to->said, news, sizeof to->said); to->said_count = news_count; news_count = 0;
    return 1;
}
int motornet_won(int kind) { return t.on && m.up.me >= 0 ? sure.kart[m.up.me].won[kind] : 0; }
void motornet_finished(void) { if (m.hosting) motornet_to(MEET_PICK); else { t.ended = 1; close_race(); } }

/* ---- every tick ---- */
void motornet_step(void) {
    uint8_t p[NET_WIDE]; int size, who, most = 2000;      /* whoever sends more than that in a tick is not heard */
    if (!m.on) return;
    while (m.on && most-- && (who = net_receive_from(p, &size))) {
        if (!m.hosting) hear_host(p, size); else if (size == NET_PLAIN && who < SEATS) hear_guest(who, p);
    }
    if (!m.on) return;
    if (m.hosting) {
        int ready = m.seat[0].ready, people = 1;
        for (int i = 1; i < SEATS; i++) if (m.seat[i].there) { if (net_peer_heard(i - 1) > SILENCE) { drop(i, LEFT); continue; } people++; ready &= m.seat[i].ready; }
        if (m.place == MEET_PICK && ready && people > 1) motornet_to(MEET_RACE);
        else if (m.place == MEET_PICK && people == 1) motornet_to(MEET_ROOM);       /* all have left */
    } else if (net_heard() > SILENCE) { end("The connection was lost. Nothing came from the host for 10 seconds"); return; }
    if (!m.hosting && t.on && !still_on() && !m.done) close_race();      /* the host has ended it */
    if (t.on) race_step();
    if (!m.on) return;
    static int was; if (getenv("MKD_MEET") && was != motornet_place() + 10 * m.round) { was = motornet_place() + 10 * m.round; printf("meet: round %d, place %d, people %d, race here %d, seen to its end %d\n", m.round, motornet_place(), motornet_people(), t.on, m.done); fflush(stdout); }
    if (t.on) tell_race();
    if (m.told == 0 || net_ms() - m.told > (t.on && t.going ? 300 : 100)) { m.told = net_ms(); tell_room(); }
}
void motornet_report(void) {
    if (!t.on) return;
    int n = SDL_max(t.now, 1);
    printf("motor online: tick %d, certain up to %d, sum %08x at %d, %d ms there and back; played %.1f ticks again on average, %d at most; %d presses came too late, waited %d times; off by %.3f on average, %.1f at most; people %d\n", t.now, (int)sure.tick, sums[t.sum_at / CHECK_EVERY], t.sum_at, (int)t.trip,
           (float)t.count.backs / n, t.count.most, t.count.late, t.count.waits, t.count.off / n, t.count.furthest, motornet_people()); fflush(stdout);
}
