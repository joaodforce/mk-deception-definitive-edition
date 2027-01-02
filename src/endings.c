/* The endings of Deadly Alliance's fighters, from that game's PS2 disc: its pictures, its texts at their times and the speech (tools/deadly_ladder.py).
   Onaga's is Deception's own (his_ending). Moloch never had one: on the disc his place holds Scorpion's pictures again and no word. */
#include "game/ending.h"
#include "game/game_info.h"
#include "game/settings.h"
#include "platform/display_metrics.h"
#include "runtime/image.h"
#include "runtime/mk_pdata.h"
#include "runtime/mk_proc.h"
#include "runtime/mk_struct.h"
#include "runtime/section.h"
#include "runtime/section_types.h"
#include "runtime/sound.h"
#include "runtime/mk_fileinfo_sections.h"
#include "endings.h"
#include "files.h"
#include "ladders.h"
#include <stdio.h>
#include <string.h>

extern void set_process_as_scriptable(MkProc* p), sound_of_setting(int which, float share), mslBankLoadAsync(void* system, unsigned int flags, char* file, void* r);
extern unsigned int mslBankPlayVolPanPitch(void* bank, int id, int track, int priority, float volume, float pan, float pitch, unsigned int flags);
extern ScreenObjLatch ending_image_1a_item, ending_image_1b_item, ending_image_2a_item, ending_image_2b_item;
extern MkFileInfo sec_sk_pk_dragonking_end1, sec_sk_pk_dragonking_end2;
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

/* ---- Onaga's, which Deception has but never plays: a speech without a use, and two pictures in the Krypt whose captions hold its words. All of it is read from the disc. ---- */
enum { ONAGA = 29, HIS_SPEECH = 0x1A98, LINES = 7 };
static MkFileInfo* const his_art[2] = {&sec_sk_pk_dragonking_end1, &sec_sk_pk_dragonking_end2};
static const char* const NO_NAME = "-";         /* all pictures of the Krypt have the same name: they are taken by their numbers */
/* as the Krypt counts its pictures; the small ones stand in the same order */
static int krypt_number(const MkFileInfo* info) {
    for (int i = 1; krypt_art_file_table[i].info != 0; i++) if (krypt_art_file_table[i].info == info) return i - 1;
    return 0;
}
/* the words of a caption that are his: behind the two quotation marks */
static char* caption(const DiscFile* f, const char* title, char* to, int most) {
    size_t n = strlen(title) + 1;
    for (size_t i = 0; f && f->data && i + n < f->size; i++) {
        if (memcmp(f->data + i, title, n)) continue;
        const char *c = (const char*)f->data + i + n, *end = (const char*)f->data + f->size;
        while (c + 1 < end && *c && !(c[0] == '\'' && c[1] == '\'')) c++;
        if (c + 2 >= end || *c == 0) return to;
        for (c += 2; most > 1 && c < end && *c && !(c[0] == '\'' && c[1] == '\''); most--) *to++ = *c++;
        *to = 0;
        return to;
    }
    return to;
}
static int his_words(char* text, int most, int* at) {           /* sentence by sentence; one is only spoken, and stands here */
    static const char spoken[] = "The Elder Gods were helpless, and I used their own power against them.";
    const DiscFile* f = disc_file("krypt.ssf"); char parts[2][400] = {"", ""}; int n = 0, used = 0;
    caption(f, "DRAGON KING ENDING PART 1", parts[0], sizeof parts[0]); caption(f, "DRAGON KING ENDING PART 2", parts[1], sizeof parts[1]);
    for (int p = 0; p < 2; p++) {
        for (const char* c = parts[p]; *c && n < LINES;) {
            const char* end = c;
            while (*end && !(end[0] == '.' && end[1] != '.' && (end == c || end[-1] != '.'))) end++;
            if (*end) end++;
            if (used + (end - c) + 1 > most) return n;
            memcpy(text + used, c, end - c); text[used + (end - c)] = 0; at[n++] = used; used += (int)(end - c) + 1;
            for (c = end; *c == ' ' || *c == '\n';) c++;
        }
        if (p == 0 && n < LINES && used + (int)sizeof spoken <= most) { memcpy(text + used, spoken, sizeof spoken); at[n++] = used; used += sizeof spoken; }
    }
    return n;
}
static const NativeEnding* his_ending(void) {
    static char texts[1000]; static EndingStep steps[24]; static int count, asked; static NativeEnding e;
    static char thumbnail[16];
    if (!asked) {
        static const struct { int from, to; } said[LINES] = {{80, 500}, {510, 900}, {915, 1320}, {1370, 1840}, {1850, 2015}, {2025, 2130}, {2145, 2470}};      /* ticks, by ear */
        int at[LINES], n = his_words(texts, sizeof texts, at), now = 0;
        asked = 1; snprintf(thumbnail, sizeof thumbnail, "#%x", 0x03E90000 | krypt_number(his_art[0]));
        steps[count++] = (EndingStep){ENDING_IMAGE, 1, 0};
        for (int i = 0; i < LINES; i++) {
            if (i == 3) { steps[count++] = (EndingStep){ENDING_SLEEP, 1345 - now, 0}; steps[count++] = (EndingStep){ENDING_IMAGE, 2, 0}; now = 1345; }
            if (n != LINES) continue;               /* other words than expected: rather none than at the wrong times */
            steps[count++] = (EndingStep){ENDING_SLEEP, said[i].from - now, 0};
            steps[count++] = (EndingStep){ENDING_TEXT, at[i], said[i].to - said[i].from}; now = said[i].to;
        }
        steps[count++] = (EndingStep){ENDING_SLEEP, 2660 - now, 0}; steps[count++] = (EndingStep){ENDING_IMAGE, 3, 0};
        e = (NativeEnding){ONAGA, krypt_art_file_table, his_art[0], {NO_NAME, NO_NAME, NO_NAME, NO_NAME}, thumbnail, 0, 0, 0x2A, 0x2A, steps, count, texts};
    }
    return disc_file("krypt_art.ssf") ? &e : 0;
}
static void his_pictures(const NativeEnding* e) {       /* a section for each: two halves of a small one, then the two halves that fill the screen */
    ScreenObjLatch* const halves[4] = {&ending_image_1a_item, &ending_image_1b_item, &ending_image_2a_item, &ending_image_2b_item};
    add_art_section(0x2001E, his_art[1]);
    for (int i = 0; i < 4; i++) {
        ScreenObj* o = load_2d_pfxobj_xy(0x2001E, 0x4002 + i, (unsigned)(krypt_number(his_art[i / 2]) + 0x3EA) << 16 | (2 + i % 2), 0, (screen_width - 0x280) / 2 + e->left + (i & 1) * 0x200, e->up, 0x1E);
        if (o == 0) continue;
        o->flag_bits.hidden = 1; halves[i]->object = o; halves[i]->instance = o->instance;
    }
}

const NativeEnding* native_ending(int fighter) {
    static const char* const banks[24] = {"scorpion", "jax", "shang", "kunglao", "limei", "kenshi", "cyrax", "hsuhao", 0, "sonya", "raiden", "frost", "quanchi", "mavado", "cage", "kitana", "reptile", "nitara", "drahmin", "subzero", "boraicho", "kano", "blaze", "mokap"};
    static NativeEnding e; static char bank[32], thumbnail[16];
    enum { CAGE = 14 };
    if (fighter == ONAGA) return his_ending();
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
    add_art_section(slot, &sec_krypt_thumbs);             /* Onaga's is the Krypt's small picture */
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
    if (e->fighter == ONAGA) { his_pictures(e); speech = snd_req(HIS_SPEECH); }
    else mslBankLoadAsync(0, 0, (char*)e->bank, &response);
    if (e->bank && response.status == 0) { sound_of_setting(0, 1); speech = mslBankPlayVolPanPitch(response.result, 0, -1, 0x40, game_settings.volume[0], 0, 1, 0); }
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
