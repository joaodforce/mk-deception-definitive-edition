/* Remembers the whole state of the game, its variables and its memory, and puts it back: a rematch starts from the same
   untouched arena without loading anything. The window, the renderer and SDL keep their own variables in another segment
   (host_data.h) and in the system's memory. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#ifdef _WIN32
#include "windows_host.h"
#else
#ifdef __ANDROID__
extern unsigned char game_data_from[], game_data_to[], game_bss_from[], game_bss_to[];       /* android/game.ld */
#else
#include <mach-o/getsect.h>
#include <mach-o/ldsyms.h>
#endif
#include <sys/mman.h>
#endif
#include "host_data.h"
#include "snapshot.h"
#if __has_feature(address_sanitizer)
#include <sanitizer/asan_interface.h>
#endif

size_t game_heap_room(void);
enum { PARTS = 3 };         /* the game's variables, on Windows and Android in two pieces, and its memory */
static struct { uint64_t* kept; size_t size[PARTS], room; } all[SNAPSHOTS];
static struct { uint64_t* from; size_t size; } part[PARTS];

__attribute__((no_sanitize("address", "undefined"), noinline)) static void copy(uint64_t* to, const uint64_t* from, size_t bytes) {
    for (volatile const uint64_t* f = from; (const uint64_t*)f < from + bytes / 8; f++) *to++ = *f;
}

/* The same for the game's memory, noting which pieces were different. Beyond its end then, everything counts as different. */
enum { PIECE = 4096 };
static unsigned char* differs; static size_t pieces;
static const unsigned char* memory;
__attribute__((no_sanitize("address", "undefined"))) static void copy_changed(uint64_t* to, const uint64_t* from, size_t bytes) {
    size_t n = bytes / PIECE;       /* the last, broken piece counts as beyond */
    if (n > pieces || differs == 0) differs = realloc(differs, n + 1);
    pieces = n; memory = (const unsigned char*)to;
    for (size_t i = 0; i < n; i++, to += PIECE / 8, from += PIECE / 8) if ((differs[i] = memcmp(to, from, PIECE) != 0)) memcpy(to, from, PIECE);
    copy(to, from, bytes % PIECE);
}
int snapshot_touched(const void* from, size_t size) {
    size_t room = game_heap_room(), at = (const unsigned char*)from - memory;
    if (memory == 0 || (const unsigned char*)from < memory || at >= room || size == 0) return 0;
    for (size_t i = at / PIECE; i <= (at + size - 1) / PIECE; i++) if (i >= pieces || differs[i]) return 1;
    return 0;
}

static uint64_t* host_room(size_t size) {
#ifdef _WIN32
    return calloc(1, size);
#else
    void* p = mmap(0, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    return p == MAP_FAILED ? 0 : p;
#endif
}
static void no_host_room(void* p, size_t size) {
#ifdef _WIN32
    free(p);
#else
    munmap(p, size);
#endif
}

static void find_parts(void) {
    void game_heap(void** from, size_t* size);
    void* at; size_t size;
#ifdef _WIN32
    part[0].from = windows_section(".data", &part[0].size); part[1].from = windows_section(".bss", &part[1].size);     /* some linkers make one of the two */
#elif defined(__ANDROID__)
    part[0].from = (uint64_t*)game_data_from; part[0].size = game_data_to - game_data_from; part[1].from = (uint64_t*)game_bss_from; part[1].size = game_bss_to - game_bss_from;
#else
    unsigned long data;
    part[0].from = (uint64_t*)getsegmentdata(&_mh_execute_header, "__DATA", &data); part[0].size = data;
#endif
    game_heap(&at, &size); part[2].from = at; part[2].size = size;
}

#ifdef __APPLE__
void* snapshot_variables(size_t* size) { unsigned long n; void* at = getsegmentdata(&_mh_execute_header, "__DATA", &n); *size = n; return at; }       /* for rewind.c */
#endif

void snapshot_take(int which) {
    uint64_t* kept = all[which].kept;
    size_t need = 0, room = all[which].room;
    find_parts();
    for (int i = 0; i < PARTS; i++) need += part[i].size;
    if (need > room) {
        if (kept) no_host_room(kept, room);
        room = need; kept = host_room(room);
        if (kept == 0) { fprintf(stderr, "no room to remember the match\n"); all[which].kept = 0; all[which].room = 0; return; }
    }
    all[which].kept = kept; all[which].room = room;
    for (int i = 0; i < PARTS; kept += part[i].size / 8, i++) { all[which].size[i] = part[i].size; copy(kept, part[i].from, part[i].size); }
}

int snapshot_restore(int which) {
    uint64_t* kept = all[which].kept;
    if (kept == 0) return 0;
#if __has_feature(address_sanitizer)
    { void game_heap(void** from, size_t* size); void* at; size_t size; game_heap(&at, &size); __asan_unpoison_memory_region(at, size); }       /* less is caught from here on, but nothing falsely */
#endif
    for (int i = 0; i < PARTS; kept += all[which].size[i] / 8, i++) if (i < PARTS - 1 || which < SNAPSHOT_PRACTICE) copy(part[i].from, kept, all[which].size[i]); else copy_changed(part[i].from, kept, all[which].size[i]);
    return 1;
}

void snapshot_drop(int which) { if (all[which].kept) no_host_room(all[which].kept, all[which].room); all[which].kept = 0; all[which].room = 0; }
