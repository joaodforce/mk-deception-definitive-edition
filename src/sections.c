/* Disc files and their sections: the game's interface (mk_hwfile, section.c, asset.c) over the PS2 files in data/.
   Everything is read at once, so nothing here waits. */
#include "fullmodel.h"
#include "runtime/plyr_pdata.h"
#include "runtime/section.h"
#include "runtime/asset.h"
#include "runtime/image.h"
#include "runtime/mk_fileinfo.h"
#include "runtime/mk_hwfile.h"
#include "runtime/mk_mem.h"
#include "runtime/wide.h"
#include "assets.h"
#include "files.h"
#include "datafile.h"
#include "words.h"
#include "outfits.h"
#include "deadly.h"
#include "scene.h"
#include "game/game_info.h"
#include "game/plyr_globals.h"
#include "rw/rwstream.h"
#include "rw/batextur.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- files ---- */

typedef const DiscFile File;
static struct { MkHwFileRequest request; File* file; int at; } open_files[10];
extern void* arena_block(const char* name, int* size);

char* pathname_create(const char* name, int kind) { return (char*)name; }

MkHwFileRequest* mk_hwfile_open(const char* name, const char* mode) {
    File* f = disc_file(name);
    for (int i = 0; f && i < 10; i++) if (open_files[i].file == 0) { open_files[i].file = f; open_files[i].at = 0; return &open_files[i].request; }
    return 0;
}
static int slot_of(MkHwFileRequest* r) { return r ? (int)(((char*)r - (char*)open_files) / sizeof open_files[0]) : -1; }
void mk_hwfile_close(MkHwFileRequest* r) { if (r) open_files[slot_of(r)].file = 0; }
int mk_hwfile_tell(MkHwFileRequest* r) { return r ? open_files[slot_of(r)].at : -1; }
int mk_hwfile_seek(MkHwFileRequest* r, int offset, int origin) { if (r) open_files[slot_of(r)].at = origin == 1 ? open_files[slot_of(r)].at + offset : offset; return 0; }
void* mk_hwfile_read_async(MkHwFileRequest* r, int offset, void* to, int length) {
    static int done;
    File* f = r ? open_files[slot_of(r)].file : 0;
    if (f == 0 || offset < 0 || (size_t)offset > f->size) return 0;
    if ((size_t)offset + length > f->size) length = (int)(f->size - offset);
    return disc_read(f, to, offset, length) ? &done : 0;
}
int mk_hwfile_read(MkHwFileRequest* r, void* to, int length) {
    int at = mk_hwfile_tell(r);
    if (!mk_hwfile_read_async(r, at, to, length)) return -1;
    mk_hwfile_seek(r, length, 1);
    return length;
}
int mk_hwfile_is_file_ready(MkHwFileRequest* r) { return 1; }
int mk_hwfile_link_late_open_callback(MkHwFileRequest* r, MkHwFileOpenCallback c, void* a) { return 0; }
void mk_hwfile_busywait_dowork(void) {}
void mk_hwfile_free_request(void* c) {}
void mk_hwfile_cancel(void** c) {}
void mk_hwfile_wait_for_completion(void** c) {}
void mk_hwfile_wait_for_completion_or_null_request(void** c) {}
void sec_slot_file_wait_on_ssf(const MkFileEntry* f) {}

/* ---- sections ---- */

typedef struct Section {
    MkFileInfo* info;
    unsigned char* data;
    Member* members;
    int count;
    RwTexture** textures;       /* one a member, made when first asked for */
    struct Section* next;
    int outfit;                 /* which, if it is one */
    int red;                    /* with red lightning in it */
} Section;
typedef struct Slot { int handle; Section* first; int count, taken; } Slot;
static Slot slots[64];

static Slot* get_slot(int handle) {
    for (int i = 0; i < 64; i++) {
        if (!slots[i].taken) { slots[i].taken = 1; slots[i].handle = handle; }     /* 0 is a handle too */
        if (slots[i].handle == handle) return &slots[i];
    }
    fprintf(stderr, "too many section slots\n");
    abort();
}

static Section* nth(int handle, int n) {
    Section* s = get_slot(handle)->first;
    while (s && --n > 0) s = s->next;
    return s;
}

int is_section_loading_or_loaded(int handle, MkFileInfo* info) {
    int n = 1;
    for (Section* s = get_slot(handle)->first; s; s = s->next, n++) if (s->info == info) return n;
    return 0;
}

static Section* put(Slot* slot, MkFileInfo* info, File* f, unsigned int offset, unsigned int size) {
    Section *s = calloc(1, sizeof *s), **at = &slot->first;
    s->info = info;
    s->data = game_alloc(size);
    if (!disc_read(f, s->data, offset, size)) { game_free(s->data); free(s); return 0; }
    s->members = (Member*)(s->data + 28);
    s->count = ((unsigned int*)s->data)[4];
    s->textures = calloc(s->count, sizeof *s->textures);
    while (*at) at = &(*at)->next;
    *at = s; slot->count++;
    return s;
}
static Section* add(int handle, MkFileInfo* info) {
    const MkFileEntry* e;
    Slot* slot = get_slot(handle);
    File* f;
    if (info == 0 || info->name == 0 || get_current_ssf_file() == 0) return 0;      /* no name: only on the other disc */
    for (e = get_current_ssf_file() + 1; e->info && strcmp(e->info->name, info->name); e++) {}
    f = e->info ? disc_file(get_current_ssf_file()->info->name) : 0;
    if (f == 0) { fprintf(stderr, "section %s is not in %s\n", info->name, get_current_ssf_file()->info->name); return 0; }
    return put(slot, info, f, e->offset, e->size);
}

/* An outfit of Deadly Alliance's goes over the fighter's own files, and so do the two that are files by themselves on Deception's disc. */
static MkFileInfo over[3] = {{"outfits.ssf", 0, MK_FILE_TYPE_SECTION}, {"freak.ssf", 0, MK_FILE_TYPE_SECTION}, {"liukang_ghost.ssf", 0, MK_FILE_TYPE_SECTION}};
static int is_outfit(const Section* s) { return s->info >= over && s->info < over + 3; }
int section_is_ghost(const unsigned char* data) {
    for (int i = 0; i < 64; i++) for (const Section* s = slots[i].first; s; s = s->next) if (s->data == data) return s->info == &over[2];
    return 0;
}
static int outfit_on(Slot* slot) { return slot->first && slot->count > 1 && is_outfit(nth(slot->handle, slot->count)); }
static void put_outfit_on(int handle) {
    Slot* slot = get_slot(handle);
    int n = outfit_section(handle);
    unsigned int head[4];
    int own = n >= 2 * DEADLY_OUTFITS && n < 2 * BOSS_OUTFITS, row = own ? n % 2 : n >= 2 * BOSS_OUTFITS ? 2 * DEADLY_OUTFITS + 1 + n / 2 - BOSS_OUTFITS : n;      /* the bosses' come after the pictures */
    MkFileInfo* info = &over[own ? n / 2 - DEADLY_OUTFITS + 1 : 0];
    File* f = n < 0 || slot->first == 0 ? 0 : disc_file(info->name);
    if (f && disc_read(f, head, 28 + 16 * row, 16)) { Section* s = put(slot, info, f, head[1], head[2]); if (s) s->outfit = n; }
}
/* Deadly Alliance's lightning by itself, for a Raiden who wears clothes of this game: 0 or 1 says for which player. It comes with that game's first outfit, whose trousers his are like.
   The slot it is in, or -1 without the file. */
int outfit_lightning_slot(int player) {
    int handle = 0x7D0000 + player;
    Slot* slot = get_slot(handle);
    unsigned int head[4];
    File* f = disc_file(over[0].name);
    if (slot->first) return handle;
    if (f == 0 || !disc_read(f, head, 28, 16)) return -1;
    Section* s = put(slot, &over[0], f, head[1], head[2]);
    lightning_red(2 + player, s ? s->data : 0);
    return s ? handle : -1;
}
/* One outfit by itself, for something of it: Scorpion's burning skull. The slot, or -1 */
int outfit_beside(int handle, int n) {
    Slot* slot = get_slot(handle); unsigned int head[4]; File* f = disc_file(over[0].name);
    if (slot->first) unload_section_slot(handle);
    return f && disc_read(f, head, 28 + 16 * n, 16) && put(slot, &over[0], f, head[1], head[2]) ? handle : -1;
}
/* the pictures of the character select, which come after the outfits themselves */
void outfit_load_pictures(int handle) {
    Slot* slot = get_slot(handle);
    unsigned int head[4];
    File* f = slot->first ? 0 : disc_file(over[0].name);
    if (f && disc_read(f, head, 28 + 16 * 2 * DEADLY_OUTFITS, 16)) put(slot, &over[0], f, head[1], head[2]);
}
/* One fighter's part of data/fatalities.ssf, in a slot of its own: the animations into `clips` and the camera's words. How many of those there are, or 0. */
int fatality_load(int which, AnimScript** clips, int most, const unsigned int** camera) {
    static MkFileInfo info = {"fatalities.ssf", 0, MK_FILE_TYPE_SECTION};
    Slot* slot = get_slot(FATALITY_SLOT);
    unsigned int head[3][4];
    File* f = disc_file(info.name);
    Section* s;
    unload_section_slot(FATALITY_SLOT);
    if (f == 0 || !disc_read(f, head, 28 + 16 * 3 * which, sizeof head) || (s = put(slot, &info, f, head[0][1], head[0][2])) == 0) return 0;
    for (int i = 0; i < s->count && i < most; i++) clips[i] = (AnimScript*)(s->data + s->members[i].offset);
    if ((s = put(slot, &info, f, head[1][1], head[1][2])) == 0) return 0;
    lightning_red(4, which == 0 && plyr_pdata && outfit_dark_raiden(plyr_pdata->plyr_num) ? s->data : 0);
    void* words = game_alloc(head[2][2]);
    if (!disc_read(f, words, head[2][1], head[2][2])) return 0;
    *camera = words;
    return head[2][2] / 16;
}
/* One animation of a section, beside what is loaded for a fatality */
AnimScript* clip_from(int handle, const void* files, const char* section, int which) {
    const MkFileEntry* was = get_current_ssf_file();
    unload_section_slot(handle);
    load_ssf(files);
    MkFileInfo* info = find_section_by_name(section);
    Section* s = info ? add(handle, info) : 0;
    if (was) load_ssf(was);
    return s && which < s->count ? (AnimScript*)(s->data + s->members[which].offset) : 0;
}
AnimScript* clip_load(const void* files, const char* section, int which) { return clip_from(FATALITY_SLOT, files, section, which); }
/* another of the same section */
AnimScript* clip_beside(int which) { return clip_of(FATALITY_SLOT, which); }
AnimScript* clip_of(int handle, int which) {
    Slot* slot = get_slot(handle); Section* s = slot ? slot->first : 0;
    return s && which < s->count ? (AnimScript*)(s->data + s->members[which].offset) : 0;
}
int leg_beat_load(AnimScript** clip) {          /* one of Shao Kahn's with the hammer */
    extern const MkFileEntry shaokahn_file_table[];
    return (*clip = clip_load(shaokahn_file_table, "shk_ham_anims.sec", 32)) != 0;
}
static int outfit_right(int handle) {
    int n = outfit_section(handle);
    Slot* slot = get_slot(handle);
    if (!outfit_on(slot)) return n < 0;
    Section* s = nth(handle, slot->count);
    return s->outfit == n;
}

int add_art_section_async(int handle, MkFileInfo* info) {
    int n = is_section_loading_or_loaded(handle, info);
    return n ? n : add(handle, info) ? get_slot(handle)->count : 0;
}
void add_art_section(int handle, MkFileInfo* info) { add_art_section_async(handle, info); }
int load_art_section_async(int handle, MkFileInfo* info) {
    Slot* s = get_slot(handle);
    int player = handle == 0x3000B ? 0 : handle == 0x4000B ? 1 : -1, red = player >= 0 && outfit_dark_raiden(player);        /* his moves' pictures */
    if (s->first && s->first->info == info && s->count == 1 + outfit_on(s) && outfit_right(handle) && s->first->red == red) return 1;
    unload_section_slot(handle);
    Section* new = add(handle, info);
    if (new) new->red = red;
    if (player >= 0) lightning_red(player, new && red ? new->data : 0);
    put_outfit_on(handle);
    return 1;
}
void load_art_section(int handle, MkFileInfo* info) { load_art_section_async(handle, info); }
void load_art_section_by_name(int handle, const char* name) { MkFileInfo* i = find_section_by_name(name); if (i) load_art_section(handle, i); }
void load_art_section_by_name_async(int handle, const char* name) { load_art_section_by_name(handle, name); }
void add_art_section_by_name_async(int handle, const char* name) { MkFileInfo* i = find_section_by_name(name); if (i) add_art_section(handle, i); }

static int from_gamecube(Section* s) { return ((unsigned int*)s->data)[2]; }     /* tools/gamecube.c says so in there */

int add_anim_section_async(int handle, MkFileInfo* info, AnimScript** table, int again, int clear) {
    int n = again ? 0 : is_section_loading_or_loaded(handle, info);
    Section* s;
    /* The GameCube code expects one more animation in a fighter's file, a camera for 50 Hz, before the faces. Its own files have it. */
    int faces = -1;
    if (n) return n;
    s = add(handle, info);
    if (s == 0 || table == 0) return 0;
    for (int i = 0, to = 0; i < s->count; i++) {
        AnimScript* a = s->members[i].size ? (AnimScript*)(s->data + s->members[i].offset) : 0;
        if (faces < 0 && i == 48 && !strncmp(member_name(s->data, s->members, s->count, i), "FACE_REST", 9) && !from_gamecube(s)) { faces = i; table[to++] = 0; }
        if (a) a->palette_index = to;
        table[to++] = a;
    }
    return get_slot(handle)->count;
}
void add_anim_section_by_name_async(int handle, const char* name, AnimScript** table, int again, int clear) {
    MkFileInfo* i = find_section_by_name(name);
    if (i) add_anim_section_async(handle, i, table, again, clear);
}
void add_anim_section_by_name_async_pal(int handle, const char* name, AnimScript** table, int again, int clear) { add_anim_section_by_name_async(handle, name, table, again, clear); }
void add_anim_section_async_pal(int handle, MkFileInfo* i, AnimScript** table, int again, int clear) { add_anim_section_async(handle, i, table, again, clear); }

void wait_for_slot_load(int handle) {}
int get_slot_file_count(int handle) { return get_slot(handle)->count; }

/* The console took a while to load something over what it had let go. Here that is instant, while a fighter may still be
   easing out of an animation that was in there, so it is kept for two seconds more. */
static struct { unsigned char* data; int since; } leaving[16];
static void let_go(unsigned char* data) {
    extern int exec_tick_ctr;
    int room = 0;
    lightning_gone(data);
    for (int i = 0; i < 16; i++) {
        int age = exec_tick_ctr - leaving[i].since;
        if (leaving[i].data && (age < 0 || age > 120)) { game_free(leaving[i].data); leaving[i].data = 0; }
        if (leaving[i].data == 0) room = i;
        else if (leaving[room].data && leaving[i].since < leaving[room].since) room = i;
    }
    if (leaving[room].data) game_free(leaving[room].data);
    leaving[room].data = data; leaving[room].since = exec_tick_ctr;
}
void unload_section_slot(int handle) {      /* pictures stay: models on screen may still use them */
    Slot* slot = get_slot(handle);
    for (Section *s = slot->first, *next; s; s = next) { next = s->next; let_go(s->data); free(s->textures); free(s); }
    slot->first = 0; slot->count = 0;
}
void unload_section_slot_file(int handle, int file) {      /* always the last one: file counts from 1 */
    Slot* slot = get_slot(handle);
    if (file <= 1) { unload_section_slot(handle); return; }
    for (Section** at = &slot->first; *at; at = &(*at)->next) if (--file == 0) {
        Section* s = *at;
        *at = s->next; slot->count--;
        let_go(s->data); free(s->textures); free(s);
        return;
    }
}
int get_shared_art_section_for_player(MkObj* o) { return o->oid == 0x1001 ? 0x3000B : o->oid == 0x1002 ? 0x4000B : -1; }

int get_shared_art_section_for_plyr_pdata(PlyrPdata* p) { return p->plyr_num == 0 ? 0x3000B : p->plyr_num == 1 ? 0x4000B : -1; }

/* ---- what is in them ---- */

/* An item's name, looked for from the last section added to the first, as the game does. */
static int look(int handle, const char* name, Section** in) {
    if (handle == -1) return -1;
    for (int n = get_slot(handle)->count; n > 0; n--) {
        Section* s = nth(handle, n);
        if (s->info->type != MK_FILE_TYPE_SECTION) continue;
        for (int i = 0; i < s->count; i++)
            if (!strcmp(member_name(s->data, s->members, s->count, i), name)) { *in = s; return i; }
    }
    return -1;
}

/* The number the disc gives a picture file. */
static int section_number(Section* s) { return ((unsigned int*)s->data)[3]; }
unsigned int get_artid_of_named_item_in_slot(int handle, const char* name, int unused) {
    Section* s; int i = look(handle, name, &s);
    return i < 0 ? 0 : (unsigned int)section_number(s) << 16 | (i & 0xFFFF);
}
/* An id's upper half is the file's number on the disc; without such a file here, its place in the slot, or else the last. */
static Section* by_id(int handle, unsigned int id) {
    int n = get_slot(handle)->count - outfit_on(get_slot(handle)), file = id >> 16;
    for (Section* k = get_slot(handle)->first; k; k = k->next) if (section_number(k) == file && (int)(id & 0xFFFF) < k->count) return k;
    if (g_game_info.field_200 == DEADLY_2ND) for (Section* k = get_slot(LENT_ART)->first; k; k = k->next) if (section_number(k) == file && (int)(id & 0xFFFF) < k->count) return k;      /* a borrowed fatality asks for the lender's pictures by number */
    Section* s = nth(handle, file < 1 || file > n ? n : file);
    return s && (int)(id & 0xFFFF) < s->count ? s : 0;
}

void* load_named_binary_block(int handle, const char* name, int* size) {
    Section* s; int i = look(handle, name, &s);
    if (i < 0) return handle == 0x2001E || handle == 0x8003D ? arena_block(name, size) : 0;     /* those slots are the arena's, the second one in Chess Kombat */
    if (size) *size = s->members[i].size;
    return s->data + s->members[i].offset;
}
void* load_named_bloodpath_data_from_slot(int handle, const char* name) { return load_named_binary_block(handle, name, 0); }
void* load_named_cdf_data_from_slot(int handle, const char* name) { return load_named_binary_block(handle, name, 0); }
void* load_binary_block(int handle, unsigned int id, int* size) {
    Section* s = by_id(handle, id);
    if (s == 0) return 0;
    if (size) *size = s->members[id & 0xFFFF].size;
    return s->data + s->members[id & 0xFFFF].offset;
}

void* load_named_binary_block_from_file(int handle, int file, const char* name, int* size) {     /* files count from 1 */
    Section* s = nth(handle, file);
    for (int i = 0; s && i < s->count; i++) if (!strcmp(member_name(s->data, s->members, s->count, i), name)) {
        if (size) *size = s->members[i].size;
        return s->data + s->members[i].offset;
    }
    return 0;
}

/* Words that are pictures, in the player's language: data/word_pictures.bin, which tools/word_pictures.py makes from the disc's own letters.
   'MKDP', how many there are, then for each its language, its name on the disc, its size and where its dots are. */
typedef struct WordPicture { unsigned int language; char name[32]; unsigned int wide, high, at; } WordPicture;
static RwTexture* word_picture(const Section* s, const char* name) {
    extern void* picture_room(size_t size);
    static const char* const files[] = {"konquest_common.", "kq_", "kon_nexus_1_fight.", "krypt.", "mk_chess.", "loading_images."};      /* others have different pictures of the same name */
    static unsigned char* file; static size_t size; static int tried; static RwTexture* made[64];
    const int language = game_language(); int known = 0;
    if (language == ENGLISH || name == 0) return 0;
    if (s->info->table && s->info->table[0].info) for (int i = 0; i < 6; i++) known |= !strncmp(s->info->table[0].info->name, files[i], strlen(files[i]));
    char deadly[32];        /* the buttons in Deadly Alliance's Krypt have the same names, but that game's letters */
    const char* listed = name;
    if (!known && s->info->name && !strcmp(s->info->name, "da_krypt_0")) { snprintf(deadly, sizeof deadly, "DA_%s", name); listed = deadly; known = 1; }
    if (!known) return 0;
    if (!tried) {
        tried = 1; file = data_load("data/word_pictures.bin", &size);
        if (file && (size < 8 || memcmp(file, "MKDP", 4) || size < 8 + (size_t)((unsigned int*)file)[1] * sizeof(WordPicture))) { free(file); file = 0; }
    }
    if (file == 0) return 0;
    const WordPicture* p = (const WordPicture*)(file + 8);
    for (unsigned int i = 0; i < ((unsigned int*)file)[1] && i < 64; i++) {
        if ((int)p[i].language != language || strncmp(p[i].name, listed, sizeof p[i].name)) continue;
        if (made[i]) return made[i];
        const size_t w = p[i].wide, h = p[i].high;
        if (w == 0 || h == 0 || w > 1024 || h > 1024 || p[i].at > size || w * h * 4 > size - p[i].at) return 0;
        unsigned char* dots = picture_room(w * h * 4);
        if (dots == 0) return 0;
        memcpy(dots, file + p[i].at, w * h * 4);
        RwRaster* r = RwRasterCreate((int)w, (int)h, 32, 0x504 | 0x80);
        r->unk04 = dots; r->unk18 = (int)w * 4; r->unk28 = (int)w; r->unk2C = (int)h;
        made[i] = RwTextureCreate(r); made[i]->filter_flags = 0x3302; snprintf(made[i]->name, sizeof made[i]->name, "%s", name);
        return made[i];     /* kept for good, as other pictures are */
    }
    return 0;
}

static RwTexture* picture(Section* s, int i) {
    if (s == 0 || (s->members[i].type & 0x3FFFFFFF) - 2 > 1) return 0;      /* 2 a picture, 3 a model's texture */
    RwTexture* word = word_picture(s, member_name(s->data, s->members, s->count, i));
    if (word) return word;
    if (s->textures[i] == 0) {
        RwTexture* t = s->textures[i] = read_texture(s->data, s->members, i);
        const char* name = member_name(s->data, s->members, s->count, i);
        if (t && name && t->name[0] == 0) snprintf(t->name, sizeof t->name, "%s", name);       /* sprites.c knows the pictures of buttons by it */
    }
    return s->textures[i];
}
/* A picture's id starts with its file's number on the disc, counted over all picture files. A slot rarely holds more than
   one of those, so a number beyond the slot's own count means the last one. */
RwTexture* load_tga(int handle, unsigned int id) {
    Section* s = by_id(handle, id);
    return s ? picture(s, id & 0xFFFF) : 0;
}
RwTexture* load_named_tga_from_slot(int handle, const char* name) {
    if (name && name[0] == '#') return load_tga(handle, strtoul(name + 1, 0, 16));          /* ours: a picture by its number, for those that all have one name */
    if (getenv("MKD_NAMES")) { Section* t; if (look(handle, name, &t) < 0) fprintf(stderr, "no picture %s in %x\n", name, handle); }
    Section* s; int i = look(handle, name, &s);
    return i < 0 ? 0 : picture(s, i);
}
void load_art_section_language(int handle, MkFileInfo* info) { load_art_section(handle, info); }
void add_art_section_by_name_async_language(int handle, const char* name) { add_art_section_by_name_async(handle, name); }

/* The game's own effects are not drawn yet; the picture tables are kept so its code can go through the motions. */
/* The GameCube's lightning in the portal's sky is on plain blue, without any alpha: only what is not blue is lightning. */
static int clear_blue(RwTexture* t) {
    unsigned char* p = t->raster ? t->raster->unk04 : 0; int count = p ? t->raster->unk0C * t->raster->unk10 : 0, blue = 0;
    for (int i = 0; i < count; i++) { if (p[i * 4 + 3] != 255) return 1; blue += p[i * 4] < 40 && p[i * 4 + 1] < 40 && p[i * 4 + 2] > 190; }
    if (blue * 3 < count || count == 0) return 0;
    for (int i = 0; i < count; i++) { int light = p[i * 4] > p[i * 4 + 1] ? p[i * 4] : p[i * 4 + 1]; p[i * 4 + 3] = light < 24 ? 0 : (light - 24) * 255 / 231; }
    return 1;
}
/* Some of the GameCube's moving pictures, such as the clouds of the Sky Temple, have no alpha: that of the picture they take the place of stays in use.
   Here the alpha is part of the picture, so a frame gets it when it is first shown. */
#define NO_ALPHA "without alpha"
void frame_keeps_alpha(RwTexture* t, const RwTexture* before) {
    char* marked = t ? strstr(t->mask, NO_ALPHA) : 0;
    if (!marked || !before || t == before || !t->raster || !before->raster) return;
    int w = t->raster->unk0C, h = t->raster->unk10, bw = before->raster->unk0C, bh = before->raster->unk10;
    unsigned char *to = t->raster->unk04; const unsigned char* from = before->raster->unk04;
    if (!to || !from) return;
    *marked = 0;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) to[(y * w + x) * 4 + 3] = from[((y * bh / h) * bw + x * bw / w) * 4 + 3];
    renderer_changed(to);
}
static AniTextureControl* wiff(Section* s, int i) {
    AniTextureControl* c;
    int *head, first = 0;
    if (s == 0) return 0;
    c = get_ani_texture_control();
    if (c == 0) return 0;
    head = (int*)(s->data + s->members[i].offset);
    while (first < s->count && (s->members[first].type & 0x3FFFFFFF) != 3) first++;
    first += head[1];
    set_ani_texture_framerate(c, 1.0f);
    for (int f = 0; f < head[0]; f++) {
        RwTexture* t = first < s->count ? s->textures[first] : 0;
        if (t == 0 && first < s->count) {
            t = s->textures[first] = read_texture_and_alpha(s->data, s->members, first, from_gamecube(s) && head[2]);
            if (t && from_gamecube(s) && !head[2] && !clear_blue(t) && (t->mask[0] == 0 || !strcmp(t->mask, RED_LIGHTNING))) strcat(t->mask, NO_ALPHA);      /* the dark Raiden's are marked as red already */
        }
        first++;
        if (t == 0) { destroy_ani_texture_control(c); return 0; }
        set_ani_texture_numframes(c, f + 1);
        set_ani_texture_rwtexture(c, f, t);
        if (head[2]) first++;       /* on the PS2 the alpha is part of the picture */
    }
    return c;
}
AniTextureControl* load_named_wiff_from_slot(int handle, const char* name) { Section* s; int i = look(handle, name, &s); return i < 0 ? 0 : wiff(s, i); }
AniTextureControl* get_wiff_atc_block(int handle, unsigned int id) { return wiff(by_id(handle, id), id & 0xFFFF); }

static int fighter_from_deadly(int type) {
    const PlyrInfo* p = type == 0x1001 ? &g_game_info.plyr0 : &g_game_info.plyr1; const MkFileEntry* files = p->player_index >= 0 ? global_player_data[p->player_index].model_files : 0;
    return files && files->info && files->info->name && !strncmp(files->info->name, "mkda_", 5);
}
/* Sub-Zero's body, for the flesh in its wounds: fighters from Deadly Alliance have none. */
static RpClump* wounded_body(void) {
    extern const char* const* wanted_pictures;
    static const char* const flesh[] = {"sc_stump", 0};
    const MkFileEntry* e = global_player_data[3].model_files; File* f = disc_file(e->info->name); RpClump* body = 0;
    while ((++e)->info && strcmp(e->info->name, "subzero.sec")) {}
    if (f == 0 || e->info == 0) return 0;
    unsigned char* data = game_alloc(e->size);
    if (disc_read(f, data, e->offset, e->size)) {
        Member* m = (Member*)(data + 28); unsigned int count = ((unsigned int*)data)[4];
        wanted_pictures = flesh;
        for (unsigned int i = 0; i < count && body == 0; i++) if (!strcmp(member_name(data, m, count, i), "COSTUME")) body = load_model_from(data, m, count, i);
        wanted_pictures = 0;
    }
    game_free(data); return body;
}

MkObj* load_named_model_from_slot(int handle, const char* name, int type, int see_through) {
    Section* s; int i = look(handle, name, &s);
    if (i >= 0 && (type == 0x1001 || type == 0x1002)) {     /* the fighters themselves are drawn by stage.c */
        RpClump* clump = load_model_from(s->data, s->members, s->count, i);
        if (clump && is_outfit(s)) {
            int lent = 0;
            Section* own = nth(handle, 1);
            for (int k = 0; k < own->count; k++) if (!strcmp(member_name(own->data, own->members, own->count, k), name)) {
                RpClump* first = load_model_from(own->data, own->members, own->count, k);
                if (first && !outfit_has_wounds(first)) { RpClumpDestroy(first); first = wounded_body(); lent = 1; }
                if (first) { outfit_wounds(clump, first, lent); RpClumpDestroy(first); }
                break;
            }
        }
        if (clump && !is_outfit(s) && fighter_from_deadly(type) && !outfit_has_wounds(clump)) {       /* their first clothes are in their own files */
            RpClump* body = wounded_body();
            if (body) { outfit_wounds(clump, body, 1); RpClumpDestroy(body); }
        }
        MkObj* object = clump ? get_mkobj(type, clump) : 0;
        if (object) MK_CLUMP_PLUGIN(clump)->owner = object;
        return object;
    }
    if (i >= 0) return add_scene_object(load_model_from(s->data, s->members, s->count, i), type);
    return load_arena_model(name, type);    /* the arena's file is read by arena.c */
}
/* One thing out of a model that holds many, and all that hangs on it, with the pictures it needs. */
RpClump* load_part_from_slot(int handle, const char* name, unsigned int id, const char* const* pictures) {
    extern const char* const* wanted_pictures;
    Section* s; int i = look(handle, name, &s);
    RwFrame* top = 0;
    if (i < 0) return 0;
    wanted_pictures = pictures;
    RpClump* clump = load_model_from(s->data, s->members, s->count, i);
    wanted_pictures = 0;
    if (clump == 0) return 0;
    for (RwLLLink *l = clump->atomicList.next, *next; l != &clump->atomicList; l = next) {
        RpAtomic* a = (RpAtomic*)((char*)l - offsetof(RpAtomic, inClumpLink));
        next = l->next;
        if ((MK_ATOMIC_PLUGIN(a)->flags & 0xFFF) == id && top == 0) top = a->object.parent;
    }
    for (RwLLLink *l = clump->atomicList.next, *next; l != &clump->atomicList; l = next) {
        RpAtomic* a = (RpAtomic*)((char*)l - offsetof(RpAtomic, inClumpLink));
        RwFrame* f = a->object.parent;
        next = l->next;
        while (f && f != top) f = f->object.parent;
        if (f && top) {
            if (getenv("MKD_WAYPOINTS")) { RwSphere* b = &a->geometry->morphTarget->sphere; printf("part around %.2f %.2f %.2f, %.2f wide\n", b->center.x, b->center.y, b->center.z, b->radius); }
            if (getenv("MKD_WAYPOINTS")) for (int k = 0; k < a->geometry->matList.numMaterials; k++) printf("part %x vertices %d picture %s\n", MK_ATOMIC_PLUGIN(a)->flags, a->geometry->numVertices, a->geometry->matList.materials[k]->texture ? a->geometry->matList.materials[k]->texture->name : "-");
            continue;
        }
        l->prev->next = l->next; l->next->prev = l->prev;
        RpAtomicDestroy(a);
    }
    return clump;
}
MkObj* load_named_model_for_bgnd(const char* name, int type, int see_through) { return load_arena_model(name, type); }
/* Weapons and the like: lit as the fighters are. */
MkObj* load_named_model_for_player(const char* name, PLYR_NUM player, int type, int flags) {
    extern int fighters_light;
    extern MkObj* plyr_obj;
    if (plyr_obj && IS_FULL_MODEL(plyr_obj)) return 0;      /* they carry nothing */
    int slot = player == 0 ? 0x3000A : 0x4000A;
    for (int k = 0; k < 3; k++) {
        Section* s; int i = look(k < 2 ? slot + k : g_game_info.field_200 == DEADLY_2ND ? LENT_ART : -1, name, &s);         /* a fatality can be another fighter's */
        if (i < 0) continue;
        fighters_light = 1;
        MkObj* o = add_scene_object(load_model_from(s->data, s->members, s->count, i), type);
        fighters_light = 0;
        return o;
    }
    fprintf(stderr, "the fighter's model %s was not found\n", name);
    return 0;
}
MkObj* load_model_from_slot(int handle, unsigned int id, int type) {
    Section* s = by_id(handle, id);
    return s ? add_scene_object(load_model_from(s->data, s->members, s->count, id & 0xFFFF), type) : 0;
}
MkObj* load_model_from_slot_transl(int handle, unsigned int id, int type) { return load_model_from_slot(handle, id, type); }
void* get_nav_data(int handle, unsigned int id) { return load_binary_block(handle, id, 0); }
void* get_cdf_data(int handle, unsigned int id) { return load_binary_block(handle, id, 0); }
