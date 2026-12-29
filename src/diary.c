/* The record of an online match, see diary.h. */
#include "host_data.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "agree.h"
#include "diary.h"
#include "savefile.h"

enum { KEPT = 256, MOST = 60 * 60 * 60 * 2 /* two hours */, LINE = 420 };
static Diary about;
static unsigned short (*pressed)[2]; static int count, room;
static Told told[KEPT]; static unsigned int sums[KEPT];

void diary_start(const Diary* d) { about = *d; count = 0; }
static int fits(int n) {
    if (n <= room) return 1;
    void* more = n > MOST ? 0 : realloc(pressed, (size_t)(n + 18000) * sizeof *pressed);
    if (more == 0) return 0;
    pressed = more; room = n + 18000; return 1;
}
void diary_tick(int tick, const unsigned int b[2], unsigned int sum) {
    agree_tell(&told[tick % KEPT]); sums[tick % KEPT] = sum;
    if (tick <= count && fits(tick + 1)) { pressed[tick][0] = (unsigned short)b[0]; pressed[tick][1] = (unsigned short)b[1]; count = tick + 1; }
}

static float real(int bits) { float f; memcpy(&f, &bits, 4); return f; }
static int line(char* s, size_t n, int tick) {
    const Told* t = &told[tick % KEPT]; int at = SDL_snprintf(s, n, "%d %04x %04x sum %08x: tick %d mode %d floor %d dice %d %08x eye %.9g %.9g %.9g", tick, tick < count ? pressed[tick][0] : 0, tick < count ? pressed[tick][1] : 0,
        sums[tick % KEPT], t->tick, t->mode, t->floor, t->dice, t->hands, real(t->eye[0]), real(t->eye[1]), real(t->eye[2]));
    for (int i = 0; i < 2; i++) at += SDL_snprintf(s + at, n - (size_t)at, " | %d %d state %x life %.9g at %.9g %.9g %.9g turn %.9g frame %.9g step %.9g", t->who[i].index, t->who[i].wins, (unsigned)t->who[i].state, real(t->who[i].life),
        real(t->who[i].at[0]), real(t->who[i].at[1]), real(t->who[i].at[2]), real(t->who[i].turn), real(t->who[i].frame), real(t->who[i].step));
    return at + SDL_snprintf(s + at, n - (size_t)at, "\n");
}
void diary_differs(int now, int known, int found, unsigned int mine, unsigned int theirs, int backs) {
    int runs = 0, from = SDL_max(0, now - KEPT);
    for (int i = 0; i < count; i++) runs += i == 0 || memcmp(pressed[i], pressed[i - 1], sizeof *pressed);
    size_t n = 1024 + (size_t)runs * 20 + (size_t)(now - from) * 2 * LINE, at = 0; char* s = malloc(n);
    if (s == 0) return;
#define PUT(...) at += (size_t)SDL_snprintf(s + at, n - at, __VA_ARGS__)
    PUT("Mortal Kombat Deception Definitive Edition: the two games of an online match differed. This is the game of player %d, on %s.\n", about.me + 1, SDL_GetPlatform());
    PUT("MKDIARY %d %d %d %d %u\n", about.version, about.mode, about.me, about.older, about.seed);
    for (int i = 0; i < 8; i++) PUT("%d ", about.rules[i]);
    for (int p = 0; p < 2; p++) for (int i = 0; i < 16; i++) PUT("%d ", about.keys[p][i]);
    PUT("\n%d", count);
    for (int i = 0, since = 0; i < count; i++) if (i + 1 == count || memcmp(pressed[i], pressed[i + 1], sizeof *pressed)) { PUT(" %d:%x:%x", i + 1 - since, pressed[i][0], pressed[i][1]); since = i + 1; }
    PUT("\nend\nIn tick %d, with both players' buttons known up to %d, what tick %d came to was %08x here and %08x there. It had gone back %d times.\n", now, known, found, mine, theirs, backs);
    PUT("The last ticks: number, buttons of both, sum, and what the game looked like after it. A tick from %d on may still have been a guess.\n", known + 1);
    for (int t = from; t < now; t++) at += (size_t)line(s + at, n - at, t);
#undef PUT
    if (getenv("MKD_DIARY")) { SDL_SaveFile(getenv("MKD_DIARY"), s, at); }       /* for tests */
    else save_beside_write("mismatch.txt", s, at);
    free(s);
}

void diary_say(int tick, unsigned int sum) { char s[2 * LINE]; agree_tell(&told[tick % KEPT]); sums[tick % KEPT] = sum; line(s, sizeof s, tick); printf("T %s", s); }
int diary_read(const char* file, Diary* d) {
    char *all = SDL_LoadFile(file, 0), *p = all ? strstr(all, "MKDIARY ") : 0; int n = 0, used = 0;
    if (p == 0 || sscanf(p, "MKDIARY %d %d %d %d %u%n", &d->version, &d->mode, &d->me, &d->older, &d->seed, &used) != 5) { SDL_free(all); return 0; }
    p += used;
    for (int i = 0; i < 8; i++) d->rules[i] = (uint8_t)strtol(p, &p, 10);
    for (int i = 0; i < 32; i++) d->keys[i / 16][i % 16] = (uint8_t)strtol(p, &p, 10);
    n = (int)strtol(p, &p, 10); count = 0;
    while (count < n && *p == ' ') {
        unsigned a, b; int many;
        if (sscanf(p, " %d:%x:%x%n", &many, &a, &b, &used) != 3 || many < 1 || many > n - count || !fits(count + many)) break;
        for (p += used; many--; count++) { pressed[count][0] = (unsigned short)a; pressed[count][1] = (unsigned short)b; }
    }
    SDL_free(all); return count == n;
}
int diary_buttons(int tick, unsigned int b[2]) { if (tick < 0 || tick >= count) return 0; b[0] = pressed[tick][0]; b[1] = pressed[tick][1]; return 1; }
