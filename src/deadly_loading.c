/* The pictures Deadly Alliance shows while it loads, for its arcade ladder. They come from the PS2 disc (tools/deadly_loading.py), in the original's
   order, and the game's own code shows them (p_load_screen in game/src/game/game.c). Its counter says which is next, so they go on after a restart. */
#include "runtime/mk_fileinfo.h"
#include "files.h"
#include "ladders.h"
#include <stdio.h>

enum { PICTURES = 41, FLAT = 6, SECTIONS = 1 + PICTURES, NUMBER = 0xD00 };      /* as in the tool */
struct LoadingScreenEntry { MkFileInfo* section; unsigned int left_image, right_image; };       /* as in game.c */
static MkFileInfo file_info = {"da_loading.ssf", 0, 0}, info[SECTIONS];
static MkFileEntry files[SECTIONS + 2];
static struct LoadingScreenEntry pictures[PICTURES + 1];

static int read_table(void) {
    static char names[SECTIONS][20];
    unsigned int head[7 + 4 * SECTIONS];
    const DiscFile* f = disc_file(file_info.name);
    if (files[0].info) return 1;
    if (f == 0 || !disc_read(f, head, 0, sizeof head) || head[4] != SECTIONS) return 0;
    for (int i = 0; i < SECTIONS; i++) {
        snprintf(names[i], sizeof names[i], i ? "da_loading_%d" : "loading_common.sec", i);     /* the first as Deception's is called */
        info[i] = (MkFileInfo){names[i], 0, MK_FILE_TYPE_SECTION};
        files[i + 1].info = &info[i]; files[i + 1].offset = head[7 + 4 * i + 1]; files[i + 1].size = head[7 + 4 * i + 2];
        if (i) pictures[i - 1] = (struct LoadingScreenEntry){&info[i], (unsigned)(NUMBER + i) << 16, i <= FLAT ? 0xFFFFFFFFu : (unsigned)(NUMBER + i) << 16 | 1};
    }
    pictures[PICTURES] = (struct LoadingScreenEntry){(MkFileInfo*)-1, 0xFFFFFFFFu, 0xFFFFFFFFu};
    files[0].info = &file_info;
    return 1;
}
struct LoadingScreenEntry* deadly_loading_table(void) { return deadly_ladder() && read_table() ? pictures : 0; }
const MkFileEntry* deadly_loading_files(void) { return files; }
