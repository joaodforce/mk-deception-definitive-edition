/* The endings of Deadly Alliance's fighters, from that game's PS2 disc: its pictures, its texts at their times and the speech (tools/deadly_ladder.py).
   Moloch never had one: on the disc his place holds Scorpion's pictures again and no word. */
#include "game/ending.h"
#include "game/game_info.h"
#include "game/settings.h"
#include "platform/display_metrics.h"
#include "runtime/image.h"
#include "runtime/mk_pdata.h"
#include "runtime/mk_proc.h"
#include "runtime/mk_struct.h"
#include "runtime/section.h"
#include "endings.h"
#include "files.h"
#include "ladders.h"
#include <stdio.h>
#include <string.h>

extern void set_process_as_scriptable(MkProc* p), sound_of_setting(int which, float share), mslBankLoadAsync(void* system, unsigned int flags, char* file, void* r);
extern unsigned int mslBankPlayVolPanPitch(void* bank, int id, int track, int priority, float volume, float pan, float pitch, unsigned int flags);
extern ScreenObjLatch ending_image_2a_item, ending_image_2b_item;
extern void pfx_2d_obj_set_alpha(ScreenObj* object, unsigned char alpha);
extern void ending_show_words(char* text, int ticks);           /* game/src/game/ending.c */

/* ---- the file, as the disc's own are listed: a section for each ending, one with the champion's pictures and one with the small ones ---- */
enum { MOST = 23, CHAMPION = MOST, THUMBS, SECTIONS };
typedef struct Row { unsigned int theirs, ours, first, count; } Row;            /* data/da_endings.bin */
static const struct { const Row* row; const EndingStep* steps; const char* texts; int count; } *said(void) {
    static struct { const Row* row; const EndingStep* steps; const char* texts; int count; } s;
    static int asked;
    if (!asked) {
        const DiscFile* f = disc_file("da_endings.bin"); const unsigned int* head = f ? (const unsigned int*)f->data : 0;
        asked = 1;
        if (head && f->size > 16 && !memcmp(head, "DAEN\1\0\0", 8) && head[2] == MOST && disc_file("da_endings.ssf")) {
            s.row = (const Row*)(head + 4); s.steps = (const EndingStep*)(s.row + MOST); s.texts = (const char*)(s.steps + head[3]); s.count = MOST;
        }
    }
    return (void*)&s;
}
static MkFileInfo file_info = {"da_endings.ssf", 0, 0}, info[SECTIONS];
static MkFileEntry table[SECTIONS + 2];
static int read_table(void) {
    static char names[SECTIONS][16];
    unsigned int head[7 + 4 * SECTIONS];
    const DiscFile* f = disc_file(file_info.name);
    if (table[0].info) return 1;
    if (f == 0 || !disc_read(f, head, 0, sizeof head) || head[4] != SECTIONS) return 0;
    for (int i = 0; i < SECTIONS; i++) {
        snprintf(names[i], sizeof names[i], "da_ending_%d", i);
        info[i] = (MkFileInfo){names[i], 0, MK_FILE_TYPE_SECTION};
        table[i + 1].info = &info[i]; table[i + 1].offset = head[7 + 4 * i + 1]; table[i + 1].size = head[7 + 4 * i + 2];
    }
    table[0].info = &file_info;
    return 1;
}

const NativeEnding* native_ending(int fighter) {
    static const char* const banks[24] = {"scorpion", "jax", "shang", "kunglao", "limei", "kenshi", "cyrax", "hsuhao", 0, "sonya", "raiden", "frost", "quanchi", "mavado", "cage", "kitana", "reptile", "nitara", "drahmin", "subzero", "boraicho", "kano", "blaze", "mokap"};
    static NativeEnding e; static char bank[32], thumbnail[16];
    enum { CAGE = 14 };
    for (int i = 0; i < said()->count; i++) {
        const Row* r = &said()->row[i];
        if ((int)r->ours != fighter || r->theirs >= 24 || banks[r->theirs] == 0 || !read_table()) continue;
        snprintf(bank, sizeof bank, "da_ending_%s.msb", banks[r->theirs]); snprintf(thumbnail, sizeof thumbnail, "THUMB_%d", fighter);
        e = (NativeEnding){fighter, table, &info[i], {"PICTURE_0", "PICTURE_1", "PICTURE_2", "PICTURE_3"}, thumbnail, bank, 0, 0x2A, r->theirs == CAGE ? 0 : 0x2A, said()->steps + r->first, (int)r->count, said()->texts};
        return &e;
    }
    return 0;
}
void native_ending_thumbs(int slot) {
    if (said()->count == 0 || !read_table()) return;
    const MkFileEntry* was = get_current_ssf_file();
    load_ssf(table); add_art_section(slot, &info[THUMBS]); load_ssf(was);
}

/* ---- as it runs ---- */
static NativeEnding now;
static void rest(int ticks) { if (ticks > 0) { _mkproc_sleep_ticks = ticks; aproc->vtbl->sleep(); } }
static void picture_away(int ticks) {
    for (int i = ticks; i >= 0; i--) {
        ScreenObj *a = MK_LIVE(ending_image_2a_item.object, ending_image_2a_item.instance), *b = MK_LIVE(ending_image_2b_item.object, ending_image_2b_item.instance);
        if (a) pfx_2d_obj_set_alpha(a, 255 * i / ticks);
        if (b) pfx_2d_obj_set_alpha(b, 255 * i / ticks);
        rest(1);
    }
}
static float p_steps(void) {
    for (int i = 0; i < now.count; i++) {
        const EndingStep* s = &now.steps[i];
        switch (s->what) {
        case ENDING_SLEEP: rest(s->a); break;
        case ENDING_IMAGE: if (s->a == 3) picture_away(180); else ending_show_image(s->a); break;
        case ENDING_TEXT: ending_show_words((char*)now.texts + s->a, (int)s->ticks - 64); rest(s->ticks); break;       /* the window takes 30 to come and 30 to go */
        }
    }
    return -1;
}
unsigned int native_ending_begins(const NativeEnding* e) {
    struct { void (*callback)(void*); int status; void* result; } response = {0};
    unsigned int speech = 0;
    now = *e;
    mslBankLoadAsync(0, 0, (char*)e->bank, &response);
    if (response.status == 0) { sound_of_setting(0, 1); speech = mslBankPlayVolPanPitch(response.result, 0, -1, 0x40, game_settings.volume[0], 0, 1, 0); }
    MkProc* p = _create_mkproc_generic_bigstack(0x20A0, 0x1F, p_steps, 0, 0);
    if (p) set_process_as_scriptable(p);
    return speech;
}
int deadly_champion_picture(int fighter, const char** left, const char** right) {
    /* those who do evil see the alliance and its army, the others see it dead: that game's list, in our numbers for those who are in it */
    static const unsigned char evil[] = {35, 40, 48, 49, 45, 43, 47, 39};       /* Quan Chi, Shang Tsung, Mavado, Hsu Hao, Kano, Drahmin, Reptile, Nitara */
    if (!deadly_ladder() || said()->count == 0 || !read_table()) return 0;
    int bad = fighter == 29;        /* and Onaga, as after the tower */
    for (size_t i = 0; i < sizeof evil; i++) bad |= fighter == evil[i];
    load_ssf(table); load_art_section(0x140064, &info[CHAMPION]);
    *left = bad ? "PICTURE_2" : "PICTURE_0"; *right = bad ? "PICTURE_3" : "PICTURE_1";
    return 1;
}
