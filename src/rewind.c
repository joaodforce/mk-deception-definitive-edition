/* Going back a few ticks. Before each tick the game's state is compared with a copy of it as it was a tick earlier. What changed,
   a megabyte or two of about fifty, goes to the copy, and what was there before is put on a list. Going back takes the lists in turn. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include "windows_host.h"
#elif defined(__ANDROID__)
extern unsigned char game_data_from[], game_data_to[], game_bss_from[], game_bss_to[], __start_mkd_keep[], __stop_mkd_keep[];       /* android/game.ld, and the linker by itself */
#else
#include <mach-o/getsect.h>
#include <mach-o/ldsyms.h>
#endif
#include "host_data.h"
#include <SDL3/SDL.h>
#include "rewind.h"

enum { PIECE = 4096, PARTS = 4 };
typedef struct Part { unsigned char *live, *copy; size_t size, room; int noted; } Part;     /* noted: the system notes what is written to */
typedef struct Before { uint32_t part, piece; } Before;
typedef struct Step { Before* where; unsigned char* what; int count, room; } Step;
static Part part[PARTS];
static Step step[REWIND_MOST];
static int newest, marks;       /* the list last made, and how many there are */

void game_heap(void** from, size_t* size);
size_t game_heap_room(void);

static void find_keep(void** at, size_t* size) {
#ifdef _WIN32
    *at = windows_section(".keep", size);
#elif defined(__ANDROID__)
    *at = __start_mkd_keep; *size = __stop_mkd_keep - __start_mkd_keep;
#else
    unsigned long n; *at = getsegmentdata(&_mh_execute_header, "__KEEP", &n); *size = n;
#endif
}
static void* room_for(size_t n) { void* p = calloc(1, n); if (p == 0) { fprintf(stderr, "no memory to go back in time with\n"); abort(); } return p; }

static void grow(Part* p, void* live, size_t size) {
    size = (size + PIECE - 1) / PIECE * PIECE;
    p->live = live;
    if (size > p->room) {
        size_t room = size + (p == &part[3] ? (size_t)8 << 20 : 0);
        unsigned char* more = room_for(room);
        if (p->copy) memcpy(more, p->copy, p->size);
        free(p->copy); p->copy = more; p->room = room;
    }
    if (size > p->size) p->size = size;     /* and never less: going back can need what lies beyond the present end */
}
/* the last piece of the program's own variables may reach past their end */
static size_t length(const Part* p, size_t piece, const size_t* real) { size_t from = piece * PIECE, end = real[p - part]; return end <= from ? 0 : end - from < PIECE ? end - from : PIECE; }
static size_t real[PARTS];

static void find(void) {
    void* at; size_t size;
#ifdef _WIN32
    at = windows_section(".data", &size); grow(&part[0], at, size); real[0] = size;
    at = windows_section(".bss", &size); if (at) grow(&part[1], at, size); real[1] = at ? size : 0;
#elif defined(__ANDROID__)
    size = game_data_to - game_data_from; grow(&part[0], game_data_from, size); real[0] = size;
    size = game_bss_to - game_bss_from; grow(&part[1], game_bss_from, size); real[1] = size;
#else
    extern void* snapshot_variables(size_t* size);
    at = snapshot_variables(&size); grow(&part[0], at, size); real[0] = size;
#endif
    find_keep(&at, &size); grow(&part[2], at, size); real[2] = size;
    game_heap(&at, &size); if (size > game_heap_room()) size = game_heap_room();
    grow(&part[3], at, size); real[3] = part[3].size;
}

#ifdef _WIN32
static void** pages; static size_t page_room;
#endif
static int differs(const Part* p, size_t i) { size_t n = length(p, i, real); return n && memcmp(p->live + i * PIECE, p->copy + i * PIECE, n); }

/* Comparing fifty megabytes takes one processor core 5 ms, a third of a tick, and going back does it more than once. So a few cores share it: each
   takes the next stretch until there is none left, and notes which pieces differ. Only that is shared; what follows from it, one does alone. */
enum { STRETCH = 256, HELPERS = 3 };
static struct { const Part* p; size_t pieces; SDL_AtomicInt next; unsigned char* found; size_t room; SDL_Semaphore *go, *done; int helpers; } look;
static void look_through(void) {
    for (size_t from; (from = (size_t)SDL_AddAtomicInt(&look.next, 1) * STRETCH) < look.pieces;)
        for (size_t i = from; i < from + STRETCH && i < look.pieces; i++) look.found[i] = differs(look.p, i) != 0;
}
static int SDLCALL help(void* unused) {
    (void)unused; SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_HIGH);
    for (;;) { SDL_WaitSemaphore(look.go); look_through(); SDL_SignalSemaphore(look.done); }
}
static void find_differences(const Part* p) {
    static int begun;
    if (!begun) {
        int cores = getenv("MKD_CORES") ? atoi(getenv("MKD_CORES")) : SDL_GetNumLogicalCPUCores();
        begun = 1; look.go = SDL_CreateSemaphore(0); look.done = SDL_CreateSemaphore(0);
        for (int i = 0; look.go && look.done && i < SDL_min(HELPERS, cores - 1); i++) { SDL_Thread* t = SDL_CreateThread(help, "rewind", 0); if (t) { SDL_DetachThread(t); look.helpers++; } }
    }
    look.p = p; look.pieces = p->size / PIECE;
    if (look.pieces > look.room) { free(look.found); look.found = room_for(look.room = p->room / PIECE); }
    SDL_SetAtomicInt(&look.next, 0);
    int with = look.pieces > 2 * STRETCH ? look.helpers : 0;
    for (int i = 0; i < with; i++) SDL_SignalSemaphore(look.go);
    look_through();
    for (int i = 0; i < with; i++) SDL_WaitSemaphore(look.done);
}
/* Calls what for each piece that may have changed since the last time. */
static void changed(void (*what)(Part*, size_t)) {
    for (Part* p = part; p < part + PARTS; p++) {
#ifdef _WIN32
        if (p == &part[3]) {
            size_t n = p->size / PIECE;
            if (n > page_room) { page_room = n; pages = realloc(pages, n * sizeof *pages); }
            if (windows_written(p->live, p->size, pages, &n)) { for (size_t i = 0; i < n; i++) what(p, ((unsigned char*)pages[i] - p->live) / PIECE); continue; }
        }
#endif
        if (p->size == 0) continue;
        find_differences(p);
        for (size_t i = 0; i < look.pieces; i++) if (look.found[i]) what(p, i);
    }
}
static void put_on_list(Part* p, size_t i) {
    Step* s = &step[newest];
    if (!differs(p, i)) return;
    if (s->count == s->room) { s->room = s->room ? s->room * 2 : 512; s->where = realloc(s->where, s->room * sizeof *s->where); s->what = realloc(s->what, (size_t)s->room * PIECE); }
    s->where[s->count] = (Before){p - part, i};
    memcpy(s->what + (size_t)s->count++ * PIECE, p->copy + i * PIECE, PIECE);
    memcpy(p->copy + i * PIECE, p->live + i * PIECE, length(p, i, real));
}
static void take_copy(Part* p, size_t i) { if (differs(p, i)) memcpy(p->copy + i * PIECE, p->live + i * PIECE, length(p, i, real)); }
static unsigned int* went; static size_t went_room; static unsigned int time_back = 1;      /* when each piece of the game's memory last went back */
static void note(const Part* p, size_t i) {
    if (p != &part[3]) return;
    if (i >= went_room) { size_t more = p->room / PIECE; went = realloc(went, more * sizeof *went); memset(went + went_room, 0, (more - went_room) * sizeof *went); went_room = more; }
    went[i] = time_back;
}
int rewind_touched(const void* from, size_t size) {
    size_t at = (const unsigned char*)from - part[3].live;
    if ((const unsigned char*)from < part[3].live || at >= part[3].size || size == 0) return 0;
    for (size_t i = at / PIECE; i <= (at + size - 1) / PIECE && i < went_room; i++) if (went[i] == time_back) return 1;
    return 0;
}
static void take_back(Part* p, size_t i) { if (differs(p, i)) { memcpy(p->live + i * PIECE, p->copy + i * PIECE, length(p, i, real)); note(p, i); } }
static void nothing(Part* p, size_t i) { (void)p; (void)i; }

void rewind_start(void) {
    find(); changed(nothing);
    for (Part* p = part; p < part + PARTS; p++) for (size_t i = 0; i < p->size / PIECE; i++) take_copy(p, i);
    marks = 0;
}

void rewind_mark(void) {
    find();
    newest = (newest + 1) % REWIND_MOST; step[newest].count = 0;
    if (marks < REWIND_MOST) marks++;
    changed(put_on_list);
}

int rewind_back(int n) {
    if (n < 1 || n > marks) return 0;
    time_back++;
    find();             /* the memory may have grown since; the new part goes back to zeros */
    changed(take_back);
    for (; n > 1; n--) {
        Step* s = &step[newest];
        for (int i = 0; i < s->count; i++) {
            Part* p = &part[s->where[i].part]; size_t at = s->where[i].piece;
            memcpy(p->copy + at * PIECE, s->what + (size_t)i * PIECE, PIECE);
            memcpy(p->live + at * PIECE, s->what + (size_t)i * PIECE, length(p, at, real));
            note(p, at);
        }
        newest = (newest + REWIND_MOST - 1) % REWIND_MOST; marks--;
    }
    return 1;
}

static struct { void* what; size_t size; } aside[KEEPS];
void keep_aside(int which) { void* at; size_t n; find_keep(&at, &n); if (aside[which].what == 0) aside[which].what = room_for(n); aside[which].size = n; memcpy(aside[which].what, at, n); }
int keep_back(int which) { void* at; size_t n; if (aside[which].what == 0) return 0; find_keep(&at, &n); memcpy(at, aside[which].what, n); return 1; }
