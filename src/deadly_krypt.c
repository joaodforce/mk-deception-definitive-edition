/* Deadly Alliance's Krypt: 676 koffins in 26 rows, bought with the koins that Deception has too. The room, the pictures and the list of koffins
   come from the PS2 disc (tools/deadly_krypt.py); the places, the times and the lamps are what the original's program has. */
#include "game/game_info.h"
#include "game/krypt.h"
#include "game/menu.h"
#include "game/plyr.h"
#include "game/plyr_globals.h"
#include "game/plyrprofile.h"
#include "game/settings.h"
#include "libmkparticle/fields.h"
#include "libmkparticle/particle.h"
#include "libmkparticle/texture_anim.h"
#include "platform/display_metrics.h"
#include "platform/io.h"
#include "platform/main_jump.h"
#include "runtime/cam.h"
#include "runtime/cam_shake.h"
#include "runtime/fonts.h"
#include "runtime/image.h"
#include "runtime/light.h"
#include "runtime/mk_fileinfo.h"
#include "runtime/mk_fileinfo_sections.h"
#include "runtime/mk_obj.h"
#include "runtime/mk_particle.h"
#include "runtime/mk_pdata.h"
#include "runtime/mk_pebble.h"
#include "runtime/mk_proc.h"
#include "runtime/section.h"
#include "runtime/sound.h"
#define random game_random
#include "runtime/utils.h"
#undef random
#include "deadly_krypt.h"
#include "files.h"
#include "scene.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

extern void sound_of_setting(int which, float share), mslBankLoadAsync(void* system, unsigned int flags, char* file, void* r), arena_deadly_krypt(SceneLights* lights);
extern void fade_from_black(int frames, int flag), fade_to_black(int frames, int flag), turn_controllers_on(void), gamelogic_jump(int mode, MainProcEntryFn entry);
extern MkObj* load_named_model_from_slot(int slot, const char* name, int type, int see_through);
extern unsigned int mslBankPlayVolPanPitch(void* bank, int id, int track, int priority, float volume, float pan, float pitch, unsigned int flags);
extern void native_button(int x, int y, int w, int h, int id), native_asks(int how);
extern void set_section_memory_scheme(int scheme), set_mode_of_play(int mode), push_game_state(int state), add_camera_offsets(void);
extern float p_main_menu(void), p_atm_loop(void);
extern void set_process_as_scriptable(MkProc* p);
extern int menu_player;
extern MkPtr* bgnd_light_list;

/* ---- the files ---- */
enum { ROOM, THUMBS, LARGE, SECTIONS = LARGE + DEADLY_PICTURES, NUMBER = 0xA00 };
static MkFileInfo file_info = {"da_krypt.ssf", 0, 0}, info[SECTIONS];
static MkFileEntry table[SECTIONS + 2];
static CoffinEntry koffins[DEADLY_KOFFINS];
int deadly_krypt_there(void) {
    static char names[SECTIONS][16];
    static unsigned int head[7 + 4 * SECTIONS];
    typedef struct { unsigned int coffin_type, cost, prize_kind, gallery_art, kontent_type, blurb; int award_sound_index; unsigned int movie_kind; int unlock_or_movie; unsigned int long_description; } Listed;
    struct { char kind[4]; unsigned int version, koffins, pictures; } said;
    static int missing;
    if (getenv("MKD_NO_DEADLY")) return 0;        /* for tests: as without that disc */
    if (table[0].info) return 1;
    if (missing) return 0;
    missing = 1;
    const DiscFile *f = disc_file(file_info.name), *list = f ? disc_file("da_krypt.bin") : 0;
    if (list == 0 || list->data == 0 || list->size < sizeof said + DEADLY_KOFFINS * sizeof(Listed) || !disc_read(f, head, 0, sizeof head) || head[4] != SECTIONS) return 0;
    memcpy(&said, list->data, sizeof said);
    if (memcmp(said.kind, "DAKR", 4) || said.version != 1 || said.koffins != DEADLY_KOFFINS || said.pictures != DEADLY_PICTURES) return 0;
    char* words = (char*)list->data + sizeof said + DEADLY_KOFFINS * sizeof(Listed);
    for (int i = 0; i < DEADLY_KOFFINS; i++) {
        Listed l; memcpy(&l, list->data + sizeof said + i * sizeof l, sizeof l);
        koffins[i] = (CoffinEntry){l.coffin_type, l.cost, l.prize_kind, l.gallery_art, l.kontent_type, words + l.blurb, l.award_sound_index, l.movie_kind, l.unlock_or_movie, words + l.long_description};
    }
    for (int i = 0; i < SECTIONS; i++) {
        snprintf(names[i], sizeof names[i], "da_krypt_%d", i);
        info[i] = (MkFileInfo){names[i], 0, MK_FILE_TYPE_SECTION};
        table[i + 1].info = &info[i]; table[i + 1].offset = head[7 + 4 * i + 1]; table[i + 1].size = head[7 + 4 * i + 2];
    }
    table[0].info = &file_info;
    return 1;
}
static void load(int slot, int section, int more) {
    const MkFileEntry* was = get_current_ssf_file();
    load_ssf(table);
    if (more) add_art_section(slot, &info[section]); else { if (!is_section_loading_or_loaded(slot, &info[section])) unload_section_slot(slot); load_art_section(slot, &info[section]); }
    load_ssf(was);
}
const CoffinEntry* deadly_koffin(int which) { return deadly_krypt_there() && which >= 0 && which < DEADLY_KOFFINS ? &koffins[which] : 0; }
int deadly_koffin_kind(int which) {
    enum { PEOPLE, ARENAS, SKETCHES = 3, FILMS, EXTRAS };       /* Kontent's pages; 2 is the endings. Koins, hints and empty koffins have nothing to look at */
    static const signed char ours[13] = {PEOPLE, PEOPLE, ARENAS, SKETCHES, EXTRAS, -1, FILMS, EXTRAS, -1, -1, -1, EXTRAS, ARENAS};
    const CoffinEntry* c = deadly_koffin(which);
    return c && c->kontent_type < 13 ? ours[c->kontent_type] : -1;
}
int deadly_koffin_open(const PlayerProfile* of, int which) { return get_coffin_bit(of->deadly_coffin_bits, which) != 0; }
const char* deadly_koffin_film(int which) {
    /* by the numbers in the list, as tools/deadly_krypt.py copies them */
    static const char *const films[] = {"DA_ADEMAE3.PSS", "DA_BARAKA.PSS", "DA_BIRDBAT.PSS", "DA_BLADE1.PSS", "DA_CANVASTE.PSS", "DA_COOKING.PSS", "DA_DRAGONFL.PSS", "DA_GREENCAV.PSS", "DA_ICEPALAC.PSS",
        "DA_PROMOFMV.PSS", "DA_REPTILE1.PSS", "DA_SCORPCLO.PSS", "DA_SCORPHEL.PSS", "DA_SOEGTEST.PSS", "DA_TEMPLERU.PSS", "DA_TENTAL.PSS", "DA_TIME.PSS"};
    const CoffinEntry* c = deadly_koffin(which);
    return c && c->movie_kind == 4 && c->unlock_or_movie >= 1 && c->unlock_or_movie <= 17 ? films[c->unlock_or_movie - 1] : 0;
}
unsigned int deadly_koffin_picture(int slot, int which) {
    const CoffinEntry* c = deadly_koffin(which);
    if (c == 0) return 0;
    load(slot, LARGE + c->gallery_art, 0);
    return (unsigned int)(NUMBER + LARGE + c->gallery_art) << 16 | 1;
}
void deadly_koffin_thumbs(int slot) { if (deadly_krypt_there()) load(slot, THUMBS, 1); }
unsigned int deadly_koffin_thumb(int which) { const CoffinEntry* c = deadly_koffin(which); return c ? (unsigned int)(NUMBER + THUMBS) << 16 | c->gallery_art : 0; }

/* ---- what is heard: the numbers in data/sound/da_krypt.bank ---- */
enum { TUNE, LID_OPENS, LID_LIES, FOUND = 3, LID_COMES = 6, LID_SHUTS, STEP = 10, ASKS = 13, PAID, TOO_FEW, COUNTS = 17, AFAR, AFARS = 28 };
static void heard(int which, float pan) {
    struct { void (*callback)(void*); int status; void* result; } r = {0};
    int setting = which == TUNE ? 0 : 3;
    float loud = which == STEP ? 0.8f : 1;
    mslBankLoadAsync(0, 0, "da_krypt.msb", &r);
    if (r.status) return;
    sound_of_setting(setting, loud);
    mslBankPlayVolPanPitch(r.result, which, which == TUNE ? 0 : -1, 0x40, loud * game_settings.volume[setting], pan, 1, 0);
}

/* ---- the room ---- */
enum { FIND_FONT = 0, TITLE_FONT = 3 };
enum { PID = 0x8320, PRIORITY = 0x1B, SIGNS = 0x8300, NAME = 0x8302, KOINS = 0x8301, PRIZE = 0x8307, TITLE = 0x8305,
       ART = 0x140064, PICTURE = 0x150067, BUY = 6, BACK = 4, UP = 0xC, RIGHT, DOWN, LEFT,
       ACROSS = 26, BLOCK_ROWS = 5, BLOCK_COLS = 9, MORE = 5, COLS = BLOCK_COLS + 2 * MORE, SHOWN = BLOCK_ROWS * COLS, FAR_ROWS = 21, MIST = 18, FOG = 3000 * MIST / 10 };      /* MORE: columns beside those that a television shows; MIST: as far to the sides, 10 in the original with 3000 puffs */
enum { P_TITLE = 3, P_KOINS = 6, P_DIGITS, P_LETTERS, P_FOG, P_EXIT = 11, P_OK, P_BUY, P_NAME_L, P_NAME_R, P_WALLET_L, P_WALLET_R, P_ASK_L, P_ASK_R, P_IS_EXIT, P_IS_BUY, P_DARK, P_WARN_L, P_WARN_R, P_WARN_TOP };
static struct {
    int port, column, row, shown_column, shown_row, moved, hide_labels, titles, wallet_hidden, held, held_for, came;
    PlayerProfile* profile;
    MkObj *back, *block, *lids;
    PebbleData *near_by[BLOCK_ROWS][BLOCK_COLS], *far_rows;
    PebbleData* far_row[2];             /* two of them have models of their own, each for every tenth */
    MkSobj* gold;
    MkObjLatch lamp;
    MkPfx *koin, *letter, *digit, *fog;
    ScreenObj *exit, *buy, *wallet[2], *name[2], *title[2];
    StringObj *koins[6], *player;
    int naming;
    struct { Vec at, speed, push; } mist[FOG]; const PfxVm* mist_drawn;
    Vec burst; int bursts;
} k;
static const Vec entrance = {-37.5f, 4.4f, 67}, look_down = {0.42f, 3.14159f, 0};
static float across(int column) { return 3.0f * column - 37.5f; }
static float along(int row) { return 62.5f - 5.0f * row; }
static int most(int a, int b) { return a > b ? b : a < 0 ? 0 : a; }
static int here(void) { return k.row * ACROSS + k.column; }
static void rest(float ticks) { _mkproc_sleep_ticks = ticks; aproc->vtbl->sleep(); }
static ScreenObj* sign(int oid, int picture, int x, int y, int priority) { return load_2d_pfxobj_xy(ART, oid, NUMBER << 16 | picture, 0, x, y, priority); }
static void gone(ScreenObj* o) { if (o && o->instance) o->typed_vtbl->destroy(o); }
static void let_go(ScreenObj** o) { gone(*o); *o = 0; }
static void show(ScreenObj* o, int on) { if (o == 0) return; if (on) unhide_screen_obj(o); else hide_screen_obj(o); }
static void click(ScreenObj* o, int bit) { if (o) native_button(o->x, o->y, o->pfx2d->tex_w, o->pfx2d->tex_h, bit); }

/* Each part of the block stands for every ninth koffin of its row, so that a wide screen has some at its sides too. */
static void place_block(void) {
    k.shown_row = most(k.row - 1, ACROSS - BLOCK_ROWS); k.shown_column = most(k.column - 4, ACROSS - BLOCK_COLS);
    for (int r = 0; r < BLOCK_ROWS; r++) for (int c = 0; c < BLOCK_COLS; c++) {
        PebbleData* p = k.near_by[r][c];
        if (p == 0) continue;
        p->count = 0;
        for (int side = -1; side <= 1; side++) {
            int column = k.shown_column + c + side * BLOCK_COLS;
            if (column < 0 || column >= ACROSS || koffins[(k.shown_row + r) * ACROSS + column].coffin_type) continue;
            if (k.hide_labels && k.shown_row + r == k.row && column == k.column) continue;
            p->pebbles[p->count].matrix.pos.x = 3.0f * (column - c); p->pebbles[p->count].matrix.pos.y = 0; p->pebbles[p->count++].matrix.pos.z = -5.0f * k.shown_row;
        }
    }
    /* and behind them simpler ones, a whole row each */
    PebbleData* rows[3] = {k.far_row[0], k.far_row[1], k.far_rows};
    for (int i = 0; i < 3; i++) if (rows[i]) rows[i]->count = 0;
    for (int i = k.shown_row; i < FAR_ROWS; i++) {
        int which = i % 10 == 0 ? 0 : i % 10 == 5 ? 1 : 2;
        PebbleData* p = rows[which];
        if (p) { RwV3d* at = &p->pebbles[p->count++].matrix.pos; at->x = at->y = 0; at->z = -5.0f * (i - (which == 0 ? 0 : which == 1 ? 5 : 1)); }
    }
}

/* ---- letters, prices and koins on the koffins ---- */
static void lit(PfxVm* v, int count, float size, int picture, int wide, int cell_wide, int cell_high, int cells, int tilted) {
    v->particles.capacity = v->particles.cursor = count;
    v->flag150_40 = v->flag150_80 = v->flag150_10 = v->flag150_08 = 1;
    v->billboard_size = size;
    v->geometry_axis0.x = 1; v->geometry_axis0.y = v->geometry_axis0.z = 0;
    v->geometry_axis1.x = 0; v->geometry_axis1.y = tilted ? cosf(0.41f) : 1; v->geometry_axis1.z = tilted ? -sinf(0.41f) : 0;
    pfx_native_set_rgba(&v->color1B4, 0, 0, 0, 255);
    v->light_attenuation[0] = 1; v->light_attenuation[1] = 0; v->light_attenuation[2] = 0.008f;
    pfx_native_set_rgba(&v->light_color, 122, 122, 122, 0);        /* 255 in the program, which on a PS2 comes out half as bright; measured there */
    set_pfx_texture(v, ART, NUMBER << 16 | picture);
    pfx_texture_animate(v, wide, cell_wide, cell_high, cells, 1); v->texture_anim.mode = 0;
}
static void init_koins(void* v) { lit(v, SHOWN, 0.4f, P_KOINS, 0x80, 0x2A, 0x2C, 6, 0); }
static void init_letters(void* v) { lit(v, 2 * SHOWN, 0.3f, P_LETTERS, 0x100, 0x20, 0x20, 0x40, 1); }
static void init_digits(void* v) { lit(v, 4 * SHOWN, 0.18f, P_DIGITS, 0x80, 0x20, 0x2A, 10, 1); }
/* on the lid that opens no lamp of theirs reaches them */
static void own(PfxVm* v) { v->flag150_08 = 0; pfx_native_set_rgba(&v->color1B4, 122, 122, 122, 255); }
static void init_lid_koins(void* v) { lit(v, 1, 0.4f, P_KOINS, 0x80, 0x2A, 0x2C, 6, 0); own(v); }
static void init_lid_letters(void* v) { lit(v, 2, 0.3f, P_LETTERS, 0x100, 0x20, 0x20, 0x40, 1); own(v); }
static void init_lid_digits(void* v) { lit(v, 4, 0.18f, P_DIGITS, 0x80, 0x20, 0x2A, 10, 1); own(v); }

typedef struct Put { PfxVm* vm; char *at, *frame; int at_step, frame_step, n; } Put;
static Put putting(PfxVm* v) { return (Put){v, pfx_get_field(v, -2, 0x100), pfx_get_field(v, -2, 0x301), pfx_get_struct_size(v, 0x100), pfx_get_struct_size(v, 0x301), 0}; }
static void put(Put* p, float x, float y, float z, int frame) {
    if (p->at == 0 || p->frame == 0 || p->n >= p->vm->particles.cursor) return;
    *(Vec*)(p->at + p->n * p->at_step) = (Vec){x, y, z}; *(float*)(p->frame + p->n++ * p->frame_step) = frame;
}
enum { L_KOIN, L_LETTER, L_DIGIT };
static void label(Put* p, int what, int koffin, float x, float z) {
    const CoffinEntry* c = &koffins[koffin];
    if (what == L_KOIN) put(p, x, 1.66f, z + 0.45f, c->prize_kind);
    else if (what == L_LETTER) {
        int dark = deadly_koffin_open(k.profile, koffin) ? 0x20 : 0;
        put(p, x - 0.14f, 2.38f, z + 0.241f, dark + koffin / ACROSS); put(p, x + 0.14f, 2.38f, z + 0.241f, dark + koffin % ACROSS);
    } else {
        char digits[12]; int n = snprintf(digits, sizeof digits, "%u", c->cost);
        for (int i = 0; i < n && n <= 4; i++) put(p, x + 0.15f * (i - 0.5f * (n - 1)), 2.07f, z + 0.38f, digits[i] - '0');
    }
}
static float labels(int what) {
    Put p = putting(&apfx->vm);
    for (int r = 0; r < BLOCK_ROWS; r++) for (int c = -MORE; c < BLOCK_COLS + MORE; c++) {
        int row = k.shown_row + r, column = k.shown_column + c;
        if (column < 0 || column >= ACROSS || (k.hide_labels && row == k.row && column == k.column)) continue;
        label(&p, what, row * ACROSS + column, across(column), along(row));
    }
    while (p.n < p.vm->particles.cursor && p.at) put(&p, 0, -50, 0, 0);
    return 1;
}
static float lid_labels(int what) { Put p = putting(&apfx->vm); label(&p, what, here(), 0, -0.147f); while (p.n < p.vm->particles.cursor && p.at) put(&p, 0, -50, 0, 0); return 1; }
static float p_koins(void) { return labels(L_KOIN); }
static float p_letters(void) { return labels(L_LETTER); }
static float p_digits(void) { return labels(L_DIGIT); }
static float p_lid_koins(void) { return lid_labels(L_KOIN); }
static float p_lid_letters(void) { return lid_labels(L_LETTER); }
static float p_lid_digits(void) { return lid_labels(L_DIGIT); }

/* ---- the mist on the ground, which an opening lid drives away ---- */
static void init_fog(void* pfx) {
    PfxVm* v = pfx;
    v->particles.capacity = v->particles.cursor = 1;
    v->flag150_40 = v->flag150_80 = v->flag150_08 = 1;
    v->billboard_size = 1;
    pfx_native_set_rgba(&v->color1B4, 0, 0, 0, 28);
    v->light_attenuation[0] = 1; v->light_attenuation[1] = 0; v->light_attenuation[2] = 0.03f;
    pfx_native_set_rgba(&v->light_color, 128, 128, 128, 128);      /* it is thicker near the lamp too */
    set_pfx_texture(v, ART, NUMBER << 16 | P_FOG);
    MkObj* eye = MK_HDR_LIVE(camera_item.obj, camera_item.instance);
    for (int i = 0; i < FOG; i++) {
        float a = frand(3.14159f), b = frand(3.14159f);
        k.mist[i].at = (Vec){(eye ? eye->pos.value.x : 0) + sfrand(MIST), 0.5f, (eye ? eye->pos.value.z : 0) - 15 + frand(16)};
        k.mist[i].speed = (Vec){-0.005f * cosf(a) * (1 + sfrand(0.5f)), 0, (0.005f * sinf(b) - 0.005f) * (1 + sfrand(0.5f))};
        k.mist[i].push = (Vec){0, 0, 0};
    }
}
static float p_fog(void) {
    MkObj* eye = MK_HDR_LIVE(camera_item.obj, camera_item.instance);
    PfxVm* v = k.mist_drawn = &apfx->vm;
    Vec* at = pfx_get_field(v, -2, 0x100);
    if (at) *at = k.mist[0].at;
    if (eye == 0) return 1;
    const float x = eye->pos.value.x, z = eye->pos.value.z, wide = MIST;
    for (int i = 0; i < FOG; i++) {
        Vec *p = &k.mist[i].at, *push = &k.mist[i].push;
        if (k.bursts) {
            float dx = p->x - k.burst.x, dz = p->z - k.burst.z, far = fmaxf(dx * dx + dz * dz, 0.01f);
            if (far <= 25) { float share = fminf(0.4f / far, 0.2f), near = 1 / sqrtf(far); push->x = dx * near * share; push->z = dz * near * share; }
        } else { push->x *= 0.96f; push->z *= 0.96f; }
        p->x += k.mist[i].speed.x + push->x; p->z += k.mist[i].speed.z + push->z;
        if (p->x > x + wide) p->x -= 2 * wide; else if (p->x < x - wide) p->x += 2 * wide;
        if (p->z < z - 15) p->z += 16; else if (p->z > z + 1) p->z -= 16;
    }
    k.bursts = 0;
    return 1;
}

/* For particles.c: the puffs are too many for the memory that all particles share, so they are drawn from here. */
int deadly_krypt_mist(const PfxVm* v, const char** place, int* step) {
    if (v == 0 || v != k.mist_drawn) return 0;
    *place = (const char*)&k.mist[0].at; *step = sizeof k.mist[0];
    return FOG;
}

static const struct LightDefPoint lamp = {{2, 0, 3, {0.5f, 0.39f, 0.22f, 1}}, 20, {0, 8, 0}};
static float p_follow(void) {
    MkObj *eye = MK_HDR_LIVE(camera_item.obj, camera_item.instance), *light = MK_HDR_LIVE((MkObj*)k.lamp.obj, k.lamp.obj_instance);
    if (eye == 0) return 1;
    const float x = eye->pos.value.x, z = eye->pos.value.z;
    if (light) { light->pos.value.x = x; light->pos.value.y = 8; light->pos.value.z = z; update_mkobj(light); }
    MkPfx* all[] = {k.koin, k.letter, k.digit, k.fog};
    for (int i = 0; i < 4; i++) if (all[i]) { all[i]->vm.light_position.x = x; all[i]->vm.light_position.y = i == 3 ? 0.5f : 2; all[i]->vm.light_position.z = z - 3; }
    return 1;
}

static float p_afar(void) {
    static unsigned char order[AFARS]; static int left;
    if (left == 0) for (; left < AFARS; left++) order[left] = left;
    int which = randu0(left); unsigned char it = order[which];
    order[which] = order[--left];
    heard(AFAR + it, sfrand(1));
    return 480 + randu0(180);
}

/* ---- the camera ---- */
static void camera_to(const Vec* at, const Vec* turned) { set_camera_position((Vec*)at); set_camera_angle((Vec*)turned); }
static float p_camera(void) {
    CameraPdata* c = camera_info.pdata;
    const Vec below = {-25.5f, 1.3f, 56}, above = {-25.5f, 6, 56};       /* it rises out of the mist, then flies over the koffins to the first one */
    float from = 0, to = 0;
    if (c == 0) return -1;
    c->speed = 1;
    camera_to(k.came ? &entrance : &below, &look_down);
    if (!k.came) {
        rest(30); while (!k.came && !move_to_end_point(&above, &from, &to, 0, 4)) rest(1);
        for (int i = 0; i < 30 && !k.came; i++) rest(1);
        while (!k.came && !move_to_end_point(&entrance, &from, &to, 0, 4)) rest(1);
        if (k.came) move_to_end_point(&entrance, &from, &to, 1, 0);
        k.came = 1;
    }
    camera_to(&entrance, &look_down);
    c->target_pos = entrance; c->target_ang = look_down;
    for (;;) {
        MkObj* eye = MK_HDR_LIVE(camera_item.obj, camera_item.instance);
        if (eye) {
            Vec d = {c->target_pos.x - eye->pos.value.x, c->target_pos.y - eye->pos.value.y, c->target_pos.z - eye->pos.value.z}, a = {remainderf(c->target_ang.x - eye->ang.x, 2 * 3.14159265f), remainderf(c->target_ang.y - eye->ang.y, 2 * 3.14159265f), 0};     /* the engine keeps angles within half a turn */
            float share = 0.1f * c->speed;
            c->flags.pos_done = d.x * d.x + d.y * d.y + d.z * d.z < 0.0001f;
            if (c->flags.pos_done) { eye->pos.value.x = c->target_pos.x; eye->pos.value.y = c->target_pos.y; eye->pos.value.z = c->target_pos.z; share = 0; }
            eye->pos.value.x += d.x * share; eye->pos.value.y += d.y * share; eye->pos.value.z += d.z * share;
            eye->ang.x += a.x * 0.1f * c->speed; eye->ang.y += a.y * 0.1f * c->speed;
        }
        add_camera_offsets();
        rest(1);
    }
}

/* ---- what lies over the picture ---- */
static float p_title(void) {
    k.title[0] = sign(TITLE, P_DARK, -50, -50, 0x4C); k.title[1] = sign(TITLE, P_TITLE, screen_width / 2 - 256, screen_height / 4, 0x4B);
    if (k.title[0]) { k.title[0]->scale_x = 50 * screen_width / 640.0f; k.title[0]->scale_y = 40; }
    for (int a = 255; a > 2; a -= 2) { if (k.title[0]) pfx_2d_obj_set_alpha(k.title[0], a); rest(1); }
    let_go(&k.title[0]);
    rest(60);
    for (int a = 255; a > 4; a -= 4) { if (k.title[1]) pfx_2d_obj_set_alpha(k.title[1], a); rest(1); }
    let_go(&k.title[1]);
    return -1;
}
static void name_away(void) {
    if (!k.naming) return;
    k.naming = 0;
    let_go(&k.name[0]); let_go(&k.name[1]); del_string_obj_by_id(NAME); k.player = 0;
}
static float p_name(void) {
    rest(120);
    for (int a = 255; a > 2 && k.naming; a -= 2) {
        for (int i = 0; i < 2; i++) if (k.name[i]) pfx_2d_obj_set_alpha(k.name[i], a);
        if (k.player) set_string_obj_alpha(k.player, a);
        rest(1);
    }
    name_away();
    return -1;
}
static void signs_shown(int buttons, int wallet) {
    show(k.exit, buttons); show(k.buy, buttons);
    for (int i = 0; i < 2; i++) show(k.wallet[i], wallet);
    for (int i = 0; i < 6; i++) if (k.koins[i]) { if (wallet) unhide_string_obj(k.koins[i]); else hide_string_obj(k.koins[i]); }
}
static void set_signs(void) {
    static const short at[6] = {546, 178, 86, 270, 362, 454};
    const int off = (screen_width - 640) / 2;
    char value[16];
    k.buy = sign(SIGNS, P_BUY, screen_width - 0xB2, screen_height - 0x52, 0x4C);
    k.exit = sign(SIGNS, P_EXIT, 0x32, screen_height - 0x52, 0x4C);
    k.wallet[0] = sign(SIGNS, P_WALLET_L, off + 10, 0, 0x4C); k.wallet[1] = sign(SIGNS, P_WALLET_R, off + 522, 0, 0x4C);
    for (int i = 0; i < 6; i++) { format_value_to_display(value, k.profile->common.koins[i]); k.koins[i] = string_center_xy(KOINS, 0, value, off + at[i], 34, 0x4B); }
    k.name[0] = sign(NAME, P_NAME_L, screen_width / 2 - 0xC0, screen_height - 0xB2, 0x4C); k.name[1] = sign(NAME, P_NAME_R, screen_width / 2 + 0x40, screen_height - 0xB2, 0x4C);
    k.player = string_center_xy(NAME, TITLE_FONT, k.profile->common.name, screen_width / 2, screen_height - 0xB2 + 0x33, 0x4B);
    k.naming = 1;
}

/* 1: yes */
static int asked(int picture) {
    const int x = screen_width / 2 - 0xC0, y = screen_height / 2 + 0x32;
    ScreenObj *all[3] = {sign(SIGNS, P_ASK_L, x, y, 0x4B), sign(SIGNS, P_ASK_R, x + 0x100, y, 0x4B), sign(SIGNS, picture, x + 0x33, y + 0x46, 0x4A)};
    int answer = -1;
    signs_shown(0, 1);
    heard(ASKS, 0);
    rest(1);
    while (answer < 0) {
        native_asks(2);
        native_button(x + 0x40, y + 0x20, 0x60, 0x28, BACK); native_button(x + 0xD0, y + 0x20, 0x60, 0x28, BUY);
        if (check_switch_edge(k.port, BUY)) answer = 1; else if (check_switch_edge(k.port, BACK)) answer = 0; else rest(1);
    }
    for (int i = 0; i < 3; i++) gone(all[i]);
    rest(1);
    return answer;
}
static void too_few(void) {
    const int x = screen_width / 2 - 0x110, y = screen_height / 2;
    ScreenObj* all[3] = {sign(SIGNS, P_WARN_L, x, y, 0x4B), sign(SIGNS, P_WARN_R, x + 0x200, y, 0x4B), sign(SIGNS, P_WARN_TOP, screen_width / 2 - 0x40, y + 0x80, 0x4B)};
    StringObj* said[2] = {string_center_xy(PRIZE, TITLE_FONT, "YOU CANNOT AFFORD", screen_width / 2, y + 0x41, 0x4A), string_center_xy(PRIZE, TITLE_FONT, "THIS KOFFIN", screen_width / 2, y + 0x23, 0x4A)};
    heard(TOO_FEW, 0);
    rest(1);
    for (int i = 0; i < 240; i++) { native_asks(0); if (check_switch_edge(k.port, BUY) || check_switch_edge(k.port, BACK)) break; rest(1); }
    for (int i = 0; i < 3; i++) gone(all[i]);
    if (said[0] || said[1]) del_string_obj_by_id(PRIZE);
    rest(1);
}

/* ---- koins ---- */
static int pressed(void) { native_asks(0); return check_switch_edge(k.port, BUY); }
/* waits; 1: the button was pressed, which ends the waiting */
static int paused(int ticks) { for (; ticks > 0; ticks--) { rest(1); if (pressed()) return 1; } return 0; }
static float p_counts(void) { heard(COUNTS, 0); return 6; }
/* As display_numerical_change, which the original uses, but twice as quick to get faster: a dear koffin took almost three seconds. */
static void count(int kind, int from, int by) {
    MkHdr* none = 0;
    char value[16];
    _create_mkproc_generic_tinystack(PID + 5, PRIORITY, p_counts, sizeof *none, &none);
    for (int done = 0, step = 1, tick = 1, all = by < 0 ? -by : by; done < all; tick++) {
        int quick = paused(1);
        done = quick || all - done <= step ? all : done + step;
        if (tick % 10 == 0) step *= 2;
        format_value_to_display(value, by < 0 ? from - done : from + done);
        if (k.koins[kind]) update_string_obj(k.koins[kind], 0, value);
    }
    destroy_mkprocs_pid(PID + 5);
    paused(10);
}
/* The original's outfits and arenas, which are open here from the start, come with half the price in the next kind of koin. */
static int koins_with(const CoffinEntry* it, int* kind) {
    if (it->movie_kind >= 100 && it->movie_kind < 106) { *kind = it->movie_kind - 100; return it->unlock_or_movie; }
    *kind = (it->prize_kind + 1) % 6;
    return it->kontent_type == 1 || it->kontent_type == 2 ? it->cost / 2 : 0;
}
/* Pays for a koffin. What is paid, the opened koffin and the koins in it go into one save, before anything of it is seen: a game that is closed
   meanwhile loses nothing. 0: it could not be saved, so nothing changed */
static int bought(const CoffinEntry* it, int koffin) {
    ProfileCommon* p = &k.profile->common; const ProfileCommon was = *p;
    int kind, more = koins_with(it, &kind);
    p->koins[it->prize_kind] -= it->cost; p->spent_koins[it->prize_kind] += it->cost;
    if (more) { p->koins[kind] += more; p->lifetime_koins[kind] += more; }
    set_coffin_bit(k.profile->deadly_coffin_bits, koffin, 1);
    if (!save_profile(menu_player, 2)) {
        memcpy(p->koins, was.koins, sizeof p->koins); memcpy(p->spent_koins, was.spent_koins, sizeof p->spent_koins); memcpy(p->lifetime_koins, was.lifetime_koins, sizeof p->lifetime_koins);
        set_coffin_bit(k.profile->deadly_coffin_bits, koffin, 0);
        rest(1);
        return 0;
    }
    count(it->prize_kind, was.koins[it->prize_kind], -(int)it->cost);
    return 1;
}

/* ---- walking and opening ---- */
static float p_walk(void);
static void hide_lids(void) { for (int i = 1; i <= 5; i++) { MkSobj* s = obj_find_sobj_by_id(k.lids, i); if (s) hide_sobj(s); } }
static MkPfx* on_lid(int count, void (*init)(void*), int pid, float (*each)(void), MkSobj* lid) {
    MkPfx* p = 0;
    pfx_create_raw_userdata(0, 0, count, 0x202, 2, init, pid, each, (void**)&p);
    if (p) { p->flag_bits.visible = 1; pfx_bind_render_to_sobj(p, lid, 0); }
    return p;
}
static int first_time;
static float p_open(void) {
    CameraPdata* c = get_pdata_of_camera();
    const CoffinEntry* it = &koffins[here()];
    const Vec at = {across(k.column), 0, along(k.row)};
    MkSobj *lid = k.lids ? obj_find_sobj_by_id(k.lids, it->coffin_type ? 3 : 1) : 0, *base = k.lids ? obj_find_sobj_by_id(k.lids, it->coffin_type ? 4 : 2) : 0;
    if (c == 0) return -1;
    signs_shown(0, 0);
    k.hide_labels = 1; place_block();
    if (it->coffin_type && k.gold) hide_sobj(k.gold);
    if (k.lids) { k.lids->pos.value.x = at.x; k.lids->pos.value.y = 0; k.lids->pos.value.z = at.z; k.lids->flags.bit08_7 = 1; update_mkobj(k.lids); }
    if (lid) { unhide_sobj(lid); on_lid(1, init_lid_koins, PID + 6, p_lid_koins, lid); on_lid(2, init_lid_letters, PID + 7, p_lid_letters, lid); on_lid(4, init_lid_digits, PID + 8, p_lid_digits, lid); }
    if (base) unhide_sobj(base);
    c->speed = 0.5f; c->flags.pos_done = 0;
    c->target_pos = (Vec){at.x + 0.8f, 0.7f, at.z + 4}; c->target_ang = (Vec){-0.1f, 3.4416f, 0};
    rest(1);
    /* The original waits until the camera stands still, and half a second more. Its last steps are too small to see, so the lid moves during them. */
    for (MkObj* eye; (eye = MK_HDR_LIVE(camera_item.obj, camera_item.instance)) && !c->flags.pos_done; rest(1)) {
        float x = c->target_pos.x - eye->pos.value.x, y = c->target_pos.y - eye->pos.value.y, z = c->target_pos.z - eye->pos.value.z;
        if (x * x + y * y + z * z < 0.02f) break;
        if (pressed()) { camera_to(&c->target_pos, &c->target_ang); break; }
    }
    paused(8);
    if (lid) {
        heard(LID_OPENS, 0);
        for (lid->ang.x = lid->ang_vel.x = 0; lid->ang.x < 1.55f; rest(1)) lid->ang_vel.x += 0.001f;
        heard(LID_LIES, 0); shake_camera(2, 0.01f);
        lid->ang.x = 1.55f; lid->ang_vel.x = 0;
    }
    k.burst = (Vec){at.x, -0.2f, at.z + 1}; k.bursts = 1;
    paused(30);       /* 60 there */

    static const unsigned char finds[5] = {0, 5, 1, 2, 6};       /* from FOUND on, for the five in the list */
    load(PICTURE, LARGE + it->gallery_art, 0);
    ScreenObj* picture = load_2d_pfxobj_xy(PICTURE, SIGNS, (unsigned int)(NUMBER + LARGE + it->gallery_art) << 16, 0, screen_width / 2 - 0x80, screen_height / 2 - 0x40, 0x4C);
    string_center_xy(PRIZE, FIND_FONT, it->blurb, screen_width / 2, screen_height / 2 - 0x68, 0x4A);
    static const char *const called[6] = {"PLATINUM", "ONYX", "SAPPHIRE", "JADE", "RUBY", "GOLD"};
    int kind, koins = first_time ? koins_with(it, &kind) : 0, more = koins && it->movie_kind != 100 + kind;
    char also[40];
    if (more) { sprintf(also, "AND %d %s KOINS", koins, called[kind]); string_center_xy(PRIZE + 1, FIND_FONT, also, screen_width / 2, screen_height / 2 - 0x80, 0x4A); }
    heard(FOUND + finds[it->award_sound_index > 4 ? 0 : it->award_sound_index], 0);
    ScreenObj* ok = sign(SIGNS, P_OK, screen_width - 0xB2, screen_height - 0x52, 0x4C);
    do { native_asks(0); click(ok, BUY); rest(1); } while (!check_switch_edge(k.port, BUY));
    rest(1);
    gone(ok); gone(picture); del_string_obj_by_id(PRIZE); if (more) del_string_obj_by_id(PRIZE + 1);

    if (lid) {
        heard(LID_COMES, 0);
        for (lid->ang_vel.x = 0; lid->ang.x > 0 && lid->ang.x < 3; rest(1)) lid->ang_vel.x -= 0.001f;      /* below 0 it goes on from the other end */
        heard(LID_SHUTS, 0);
        lid->ang.x = lid->ang_vel.x = 0;
    }
    rest(30);
    c->target_pos = (Vec){at.x, 4.4f, at.z + 4.5f}; c->target_ang = look_down; c->speed = 1;
    hide_lids();
    for (int i = 6; i <= 8; i++) destroy_mkprocs_pid(PID + i);
    if (it->coffin_type && k.gold) unhide_sobj(k.gold);
    k.hide_labels = 0; place_block();
    signs_shown(1, 1);
    if (koins) count(kind, k.profile->common.koins[kind] - koins, koins);
    aproc->vtbl->jump_sleep(p_walk, 0);
    return 0;
}

static void walk(int way) {
    CameraPdata* c = get_pdata_of_camera();
    int column = k.column + (way == RIGHT) - (way == LEFT), row = k.row + (way == UP) - (way == DOWN);
    if (c == 0 || column < 0 || column >= ACROSS || row < 0 || row >= ACROSS) return;
    k.column = column; k.row = row;
    c->target_pos = (Vec){across(column), 4.4f, along(row) + 4.5f};
    heard(STEP, 0);
    place_block();
}
static float p_walk(void) {
    native_asks(1); click(k.buy, BUY); click(k.exit, BACK);
    if (k.held) {
        if (!check_switch(k.port, k.held)) k.held = k.held_for = 0;
        else if (++k.held_for > 30) { k.held_for = 25; walk(k.held); }
    }
    for (int way = UP; way <= LEFT; way++) if (check_switch_edge(k.port, way)) { k.held = way; k.held_for = 0; walk(way); return 1; }
    if (check_switch_edge(k.port, BUY)) {
        const CoffinEntry* it = &koffins[here()];
        name_away();
        first_time = !deadly_koffin_open(k.profile, here());
        if (!first_time) { heard(PAID, 0); aproc->vtbl->jump_sleep(p_open, 0); return 0; }       /* it was paid for: one may look again (there one paid once more) */
        if (k.profile->common.koins[it->prize_kind] < it->cost) { signs_shown(0, 1); too_few(); }
        else if (asked(P_IS_BUY) && bought(it, here())) { heard(PAID, 0); aproc->vtbl->jump_sleep(p_open, 0); return 0; }
        signs_shown(1, 1);
    } else if (check_switch_edge(k.port, BACK)) {
        name_away();
        if (asked(P_IS_EXIT)) { fade_to_black(10, 1); gamelogic_jump(6, p_main_menu); return 1000; }
        signs_shown(1, 1);
    }
    return 1;
}

/* ---- the beginning ---- */
static MkObj* model(const char* name) {
    MkObj* o = load_named_model_from_slot(ART, name, 0x1004, 0);
    if (o == 0) return 0;
    obj_create_sobjs(o); o->light_flags = 0x1009; unhide_obj(o); insert_fgnd_mkobj(o); update_mkobj(o);
    return o;
}
static MkSobj* part(MkObj* o, int id) { return o ? obj_find_sobj_by_id(o, id) : 0; }
static void particles(int count, void (*init)(void*), int pid, float (*each)(void), MkPfx** p) {
    pfx_create_raw_userdata(0, 0, count, 0x202, 2, init, pid, each, (void**)p);
    if (*p) (*p)->flag_bits.visible = 1;
}
static float p_begin(void) {
    MkHdr* none = 0;
    k.profile = menu_player == 0 ? &p1_profile : &p2_profile;
    k.port = menu_player == 0 ? g_game_info.plyr0.pad_index : g_game_info.plyr1.pad_index;
    set_player_state(menu_player == 0 ? &g_game_info.plyr0 : &g_game_info.plyr1, 2);
    if (menu_player) move_profile_p1_to_p2();
    set_mode_of_play(0xB); push_game_state(0xB);
    load(ART, ROOM, 0);
    load_font(TITLE_FONT); load_font(FIND_FONT);
    arena_deadly_krypt(stage_lights());

    k.back = model("MODEL_0"); k.block = model("MODEL_1"); k.lids = model("MODEL_2");
    static const unsigned char row_part[3] = {6, 0xB, 7};
    PebbleData** rows[3] = {&k.far_row[0], &k.far_row[1], &k.far_rows};
    MkSobj* s;
    for (int i = 0; i < 3; i++) if ((s = part(k.back, row_part[i]))) *rows[i] = create_pebble_userdata(s, FAR_ROWS, 0);
    k.gold = part(k.back, 0x1B);
    if ((s = part(k.back, 0x1C))) s->flags.bit09_7 = 1;       /* the beams of light must not hide the letters, koins and mist that are drawn after them */
    for (int i = 0; i < BLOCK_ROWS * BLOCK_COLS; i++) if ((s = part(k.block, i + 1))) k.near_by[i / BLOCK_COLS][i % BLOCK_COLS] = create_pebble_userdata(s, 3, 0);
    if ((s = part(k.block, 0x2F))) hide_sobj(s);
    if (k.lids) hide_lids();
    for (int i = 1; i <= 3; i += 2) if ((s = part(k.lids, i))) s->flags.ang_enabled = s->flags.angular_velocity_enabled = 1;
    place_block();

    MkObj* light = load_light((LightDef*)&lamp.def, &bgnd_light_list, 0);
    if (light) { light->flags.airborne = 1; k.lamp.obj = &light->hdr; k.lamp.obj_instance = light->hdr.instance; }
    xfer_camera(p_camera, 1);
    rest(2);
    particles(SHOWN, init_koins, PID + 1, p_koins, &k.koin);
    particles(2 * SHOWN, init_letters, PID + 2, p_letters, &k.letter);
    particles(4 * SHOWN, init_digits, PID + 3, p_digits, &k.digit);
    particles(1, init_fog, PID + 4, p_fog, &k.fog);
    _create_mkproc_generic_tinystack(PID + 9, 0x22, p_follow, sizeof *none, &none);
    _create_mkproc_generic_bigstack(PID + 10, PRIORITY, p_title, 0, 0);
    heard(TUNE, 0);
    rest(1);
    turn_camera_on();
    fade_from_black(255, 0);          /* p_title does it more slowly */
    turn_controllers_on();
    while (!k.came) {
        native_asks(0);
        if (check_switch_edge(k.port, BUY) || check_switch_edge(k.port, BACK)) { destroy_mkprocs_pid(PID + 10); let_go(&k.title[0]); let_go(&k.title[1]); k.came = 1; }
        rest(1);
    }
    set_signs();
    _create_mkproc_generic_bigstack(PID + 11, PRIORITY, p_name, 0, 0);
    _create_mkproc_generic_tinystack(PID + 12, PRIORITY, p_afar, sizeof *none, &none);
    aproc->vtbl->jump_sleep(p_walk, 0);
    return 0;
}
float p_deadly_krypt(void) {
    MkProc* p;
    memset(&k, 0, sizeof k);
    set_section_memory_scheme(7);
    if (deadly_krypt_there() && (p = _create_mkproc_generic_bigstack(PID, 0x23, p_begin, 0, 0))) { set_process_as_scriptable(p); return -1; }
    gamelogic_jump(0, p_main_menu);
    return -1;
}
