/* The builder's window: pick the discs, pick what to make, press Build. All the work is done by build.py in the kit, which this starts
   and listens to: lines with "@" at the start are for us, the rest goes to the log. The same window is meant for a Mac and for Windows. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "../third_party/stb/stb_truetype.h"
#include "../src/version.h"

enum { W = 860, H = 750, DISCS = 6, KINDS = 4, ROW = 56 };
typedef struct { Uint8 r, g, b, a; } Color;
static const Color GOLD = {238, 190, 92, 255}, CREAM = {243, 230, 208, 255}, DIM = {190, 160, 140, 255}, RED = {255, 128, 104, 255}, GREEN = {160, 214, 130, 255};
static const struct { const char *key, *name, *adds; } discs[DISCS] = {
    {"gamecube", "Deception, GameCube", "Required"},
    {"ps2", "Deception, PlayStation 2", "Optional: sharper pictures, clearer music and voices"},
    {"deadly-alliance", "Deadly Alliance, PlayStation 2", "Optional: Test Your Might and Sight, arenas, outfits and fatalities"},
    {"deadly-alliance-gamecube", "Deadly Alliance, GameCube", "Optional, with the one above: fifteen more fighters"},
    {"armageddon", "Armageddon, PlayStation 2", "Optional: Motor Kombat"},
    {"mortal-kombat-4", "Mortal Kombat 4, PlayStation", "Optional, with the fighters: two more fatalities"}};
static const struct { const char *key, *name, *about; } kinds[KINDS] = {
#ifdef SDL_PLATFORM_WINDOWS
    {"windows", "Windows game", "Ready to play"}, {"android", "Android app", "Copy it to your phone"}
#else
    {"mac", "Mac", "Ready to play"}, {"ios", "iPhone and iPad", "An .ipa file"}, {"appletv", "Apple TV", "An .ipa file"}, {"android", "Android", "Copy it to your phone"}
#endif
};
static struct { char* file; char note[400]; int bad; } slot[DISCS];
static int wanted[KINDS] = {1}, there[KINDS];
static enum { CHOOSE, WORKING, DONE, FAILED } state;
static char folder[1024], kit[1024], work[1024], message[1200], doing[400], detail[400], made[KINDS][1024];
static int step, steps, mades, looking = -1, asked_for = 255;        /* which row the file being looked at is for; 255 when it was dropped */
static Uint64 began;
static SDL_Window* window;
static SDL_Renderer* renderer;
static SDL_Process* process;
static SDL_IOStream* journal;
static char line[4096]; static size_t line_at;
static float mx = -1, my = -1, scale = 1, big = 1; static int clicked, hand;
static char* waiting[16]; static int waits;       /* dropped files still to be looked at */
static Uint32 CHOSEN;

/* ---- letters ---- */
typedef struct { unsigned char* data; stbtt_fontinfo info; } Font;
static Font body, title;
static int load(Font* f, const char* const* files) {
    for (; *files; files++) {
        size_t n; f->data = SDL_LoadFile(*files, &n);
        if (f->data && stbtt_InitFont(&f->info, f->data, stbtt_GetFontOffsetForIndex(f->data, 0))) return 1;
        SDL_free(f->data); f->data = 0;
    }
    return 0;
}
static struct Cached { char* s; Font* f; float size, w; SDL_Texture* t; int tw, th; Uint32 used; } cache[160];
static Uint32 now;
static struct Cached* drawn(Font* f, float size, const char* s) {
    struct Cached* c = 0; float px = size * scale, k, x = 0; int up, down, gap, w = 0, h, before = 0; const char* p; Uint8* dots; SDL_Surface* a;
    for (int i = 0; i < 160; i++) if (cache[i].s && cache[i].f == f && cache[i].size == px && !strcmp(cache[i].s, s)) { cache[i].used = now; return &cache[i]; }
    for (int i = 0; i < 160; i++) if (!c || cache[i].used < c->used) c = &cache[i];
    SDL_free(c->s); SDL_DestroyTexture(c->t); memset(c, 0, sizeof *c);
    if (!f->data) return c;
    k = stbtt_ScaleForPixelHeight(&f->info, px); stbtt_GetFontVMetrics(&f->info, &up, &down, &gap);
    for (p = s; *p;) { int cp = SDL_StepUTF8(&p, 0), wide, left; stbtt_GetCodepointHMetrics(&f->info, cp, &wide, &left); x += (wide + (before ? stbtt_GetCodepointKernAdvance(&f->info, before, cp) : 0)) * k; before = cp; }
    w = (int)x + 4; h = (int)px + 4; dots = SDL_calloc(w, h); before = 0; x = 0;
    for (p = s; *p;) {
        int cp = SDL_StepUTF8(&p, 0), wide, left, x0, y0, x1, y1; float at;
        stbtt_GetCodepointHMetrics(&f->info, cp, &wide, &left);
        if (before) x += stbtt_GetCodepointKernAdvance(&f->info, before, cp) * k;
        at = x - SDL_floorf(x); stbtt_GetCodepointBitmapBoxSubpixel(&f->info, cp, k, k, at, 0, &x0, &y0, &x1, &y1);
        if (x1 > x0) {
            int gw = x1 - x0, gh = y1 - y0; Uint8* g = SDL_malloc(gw * gh);
            stbtt_MakeCodepointBitmapSubpixel(&f->info, g, gw, gh, gw, k, k, at, 0, cp);
            for (int j = 0; j < gh; j++) for (int i = 0; i < gw; i++) {
                int X = (int)x + x0 + i, Y = (int)(up * k) + y0 + j;
                if (X >= 0 && X < w && Y >= 0 && Y < h && g[j * gw + i] > dots[Y * w + X]) dots[Y * w + X] = g[j * gw + i];
            }
            SDL_free(g);
        }
        x += wide * k; before = cp;
    }
    a = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { Uint8* q = (Uint8*)a->pixels + j * a->pitch + i * 4; q[0] = q[1] = q[2] = 255; q[3] = dots[j * w + i]; }
    c->t = SDL_CreateTextureFromSurface(renderer, a); SDL_SetTextureBlendMode(c->t, SDL_BLENDMODE_BLEND);
    SDL_DestroySurface(a); SDL_free(dots); c->s = SDL_strdup(s); c->f = f; c->size = px; c->w = x / scale; c->tw = w; c->th = h; c->used = now;
    return c;
}
static float text(Font* f, float x, float y, float size, Color c, int align, const char* s) {        /* align: 0 left, 1 middle, 2 right */
    struct Cached* d = drawn(f, size, s); SDL_FRect r;
    if (!d->t) return 0;
    r.x = SDL_roundf((x - align * d->w / 2) * scale) / scale; r.y = SDL_roundf(y * scale) / scale; r.w = d->tw / scale; r.h = d->th / scale;
    SDL_SetTextureColorMod(d->t, c.r, c.g, c.b); SDL_SetTextureAlphaMod(d->t, c.a); SDL_RenderTexture(renderer, d->t, 0, &r); return d->w;
}
static int step_back(const char* s, int n) { do n--; while (n > 0 && (s[n] & 0xC0) == 0x80); return n; }
/* a file's name that is too long loses its middle */
static void fitted(Font* f, float x, float y, float size, Color c, int align, float most, const char* s) {
    char b[1024]; int n = (int)strlen(s), keep;
    if (n > 900) n = 900;
    if (drawn(f, size, s)->w <= most) { text(f, x, y, size, c, align, s); return; }
    for (keep = n / 2; keep > 3; keep--) {
        int a = keep, e = n - keep; while (a > 0 && (s[a] & 0xC0) == 0x80) a--; while (e < n && (s[e] & 0xC0) == 0x80) e++;
        snprintf(b, sizeof b, "%.*s\xE2\x80\xA6%s", a, s, s + e);
        if (n > 120 && keep > 60) continue;
        if (drawn(f, size, b)->w <= most) break;
    }
    text(f, x, y, size, c, align, b);
}
static float wrapped(Font* f, float x, float y, float size, Color c, float most, int lines, const char* s) {
    char b[1200]; int n = 0, fits = 0; const char* p = s;
    while (*p && lines--) {
        for (n = 0, fits = 0;; n++) {
            if (p[n] == ' ' || !p[n]) { snprintf(b, sizeof b, "%.*s", n, p); if (drawn(f, size, b)->w > most) break; fits = n; }
            if (!p[n] || n > 1000) break;
        }
        if (!fits) { for (fits = n; fits > 1; fits = step_back(p, fits)) { snprintf(b, sizeof b, "%.*s", fits, p); if (drawn(f, size, b)->w <= most) break; } }
        snprintf(b, sizeof b, "%.*s%s", fits, p, !lines && p[fits] ? "\xE2\x80\xA6" : ""); text(f, x, y, size, c, 0, b); y += size * 1.3f; p += fits; while (*p == ' ') p++;
    }
    return y;
}

/* ---- boxes and buttons ---- */
static void box(float x, float y, float w, float h, Color c) { SDL_FRect r = {x, y, w, h}; SDL_SetRenderDrawColor(renderer, c.r, c.g, c.b, c.a); SDL_RenderFillRect(renderer, &r); }
static void edge(float x, float y, float w, float h, Color c) { box(x, y, w, 1, c); box(x, y + h - 1, w, 1, c); box(x, y + 1, 1, h - 2, c); box(x + w - 1, y + 1, 1, h - 2, c); }
static int over(float x, float y, float w, float h) { return mx >= x && mx < x + w && my >= y && my < y + h; }
static int button(float x, float y, float w, float h, const char* s, int strong, int on) {
    int hot = on && over(x, y, w, h); Color ground = strong ? (Color){150, 22, 18, 255} : (Color){70, 18, 16, 255}, line_ = GOLD, letters = strong ? CREAM : GOLD;
    if (hot) { ground.r += 30; ground.g += 12; ground.b += 8; hand = 1; }
    if (!on) { ground = (Color){52, 24, 22, 255}; line_ = letters = (Color){120, 92, 80, 255}; } else if (!strong) line_.a = 110;
    box(x, y, w, h, ground); edge(x, y, w, h, line_); text(strong ? &title : &body, x + w / 2, y + h / 2 - (strong ? 11 : 9), strong ? 22 : 16, letters, 1, s);
    return hot && clicked;
}
static void cross(float x, float y, Color c) { text(&body, x + 5, y - 9, 26, c, 1, "\xC3\x97"); }

/* ---- the work ---- */
static const char* last_part(const char* f) { const char* b = f; for (const char* p = f; *p; p++) if ((*p == '/' || *p == '\\') && p[1]) b = p + 1; return b; }
static int start(const char* const* args) {
    SDL_PropertiesID p = SDL_CreateProperties();
    SDL_SetPointerProperty(p, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void*)args);
    SDL_SetNumberProperty(p, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP); SDL_SetBooleanProperty(p, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
    process = SDL_CreateProcessWithProperties(p); SDL_DestroyProperties(p); line_at = 0; return process != 0;
}
static const char* python(void) {
    static char f[1100]; const char* own = SDL_getenv("MKD_PYTHON");      /* for trying things out */
    if (own) return own;
#ifdef SDL_PLATFORM_WINDOWS
    snprintf(f, sizeof f, "%spython/pythonw.exe", kit);
#else
    snprintf(f, sizeof f, "%spython/bin/python3", kit);
#endif
    return f;
}
static void look_next(void) {
    static char script[1100]; const char* a[] = {0, "-u", script, "--look", 0, 0};
    if (process || !waits || state == WORKING) return;
    snprintf(script, sizeof script, "%sbuild.py", kit); a[0] = python(); a[4] = waiting[0]; looking = asked_for; message[0] = 0;
    if (!start(a)) { snprintf(message, sizeof message, "The builder is not complete. Download it again."); SDL_free(waiting[0]); waits = 0; looking = -1; }
}

/* ---- what was chosen the last time ---- */
/* choices.txt in the work folder, which every version of the builder uses: a line for each choice, "to FOLDER", "make KIND" or a game's key and its file. */
static void keep_choices(void) {
    char f[1100]; SDL_IOStream* o; snprintf(f, sizeof f, "%schoices.txt", work);
    if (!(o = SDL_IOFromFile(f, "w"))) return;
    SDL_IOprintf(o, "to %s\n", folder);
    for (int i = 0; i < KINDS; i++) if (kinds[i].key && wanted[i] && there[i]) SDL_IOprintf(o, "make %s\n", kinds[i].key);
    for (int i = 0; i < DISCS; i++) if (slot[i].file) SDL_IOprintf(o, "%s %s\n", discs[i].key, slot[i].file);
    SDL_CloseIO(o);
}
static void still_there(void) { for (int i = 0; i < DISCS; i++) slot[i].bad = slot[i].file && !SDL_GetPathInfo(slot[i].file, 0); }        /* a drive may have been taken out or put in */
static int four(const char* s) { int v = 0; for (int i = 0; i < 4; i++) { int c = s[i], d = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; if (d < 0) return -1; v = v * 16 + d; } return v; }
/* The builders up to 1.0.3 kept no choices, but build.py notes in read.json which files it read: "gamecube": ["the file", ... */
static void from_before(void) {
    char f[1100], *all; snprintf(f, sizeof f, "%sread.json", work);
    if (!(all = SDL_LoadFile(f, 0))) return;
    for (int i = 0; i < DISCS; i++) {
        char key[60], *o, *start, *p; int n = snprintf(key, sizeof key, "\"%s\": [\"", discs[i].key);
        if (!(p = strstr(all, key))) continue;
        for (p += n, o = start = SDL_malloc(strlen(p) + 1); *p && *p != '"'; p++) {
            Uint32 c; if (*p != '\\') { *o++ = *p; continue; }
            if (*++p != 'u') { if (!*p) break; *o++ = *p; continue; }
            if ((int)(c = four(p + 1)) < 0) break;
            p += 4; if (c >= 0xD800 && c < 0xDC00 && p[1] == '\\' && p[2] == 'u') { int low = four(p + 3); if (low < 0) break; c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00); p += 6; }
            o = SDL_UCS4ToUTF8(c, o);
        }
        *o = 0; if (*p == '"') { SDL_free(slot[i].file); slot[i].file = start; } else SDL_free(start);
    }
    SDL_free(all);
}
/* Whoever names files on the command line has said it all, so then only the folder is remembered. Without files, --make alone keeps the games. */
static void remember(int games, int what) {
    char f[1100], *all, *l, *next; int any = 0, make[KINDS] = {0}; snprintf(f, sizeof f, "%schoices.txt", work);
    if (!(all = SDL_LoadFile(f, 0))) { if (games) { from_before(); still_there(); } return; }
    for (l = all; *l; l = next) {
        size_t n = strcspn(l, "\r\n"); char* value; next = l + n; while (*next == '\r' || *next == '\n') next++; l[n] = 0;
        if (!(value = strchr(l, ' ')) || !value[1]) continue;
        *value++ = 0;
        if (!strcmp(l, "to")) { if (!folder[0]) snprintf(folder, sizeof folder, "%s", value); }
        else if (!strcmp(l, "make")) { for (int i = 0; i < KINDS; i++) if (kinds[i].key && !strcmp(kinds[i].key, value)) any |= make[i] = there[i]; }
        else if (games) for (int i = 0; i < DISCS; i++) if (!strcmp(discs[i].key, l)) { SDL_free(slot[i].file); slot[i].file = SDL_strdup(value); }
    }
    if (what && any) for (int i = 0; i < KINDS; i++) wanted[i] = make[i];
    SDL_free(all); still_there();
}
static void take(const char* file) { if (waits < 16) waiting[waits++] = SDL_strdup(file); }
static void build(void) {
    static char script[1100], makes[KINDS][1100]; const char* a[40]; int n = 0; char log_[1100];
    snprintf(script, sizeof script, "%sbuild.py", kit); a[n++] = python(); a[n++] = "-u"; a[n++] = script; a[n++] = "--work"; a[n++] = work;
    static const char* const keys[DISCS] = {"--gamecube", "--ps2", "--deadly-alliance", "--deadly-alliance-gamecube", "--armageddon", "--mortal-kombat-4"};
    for (int i = 0; i < DISCS; i++) if (slot[i].file && !slot[i].bad) { a[n++] = keys[i]; a[n++] = slot[i].file; }
    for (int i = 0; i < KINDS; i++) if (wanted[i] && there[i]) { snprintf(makes[i], sizeof makes[i], "%s=%s", kinds[i].key, folder); a[n++] = "--make"; a[n++] = makes[i]; }
    a[n] = 0; SDL_CreateDirectory(work); keep_choices(); snprintf(log_, sizeof log_, "%slog.txt", work); if (journal) SDL_CloseIO(journal); journal = SDL_IOFromFile(log_, "w");
    step = 0; steps = 4; mades = 0; doing[0] = detail[0] = message[0] = 0; began = SDL_GetTicks(); state = WORKING;
    if (!start(a)) { state = FAILED; snprintf(message, sizeof message, "The builder is not complete. Download it again."); }
}
static void heard(const char* s) {
    int kind;
    if (state != WORKING) {        /* what a file is */
        if (!strncmp(s, "@? ", 3)) {
            char key[40] = ""; const char* rest = strchr(s + 3, ' ');
            snprintf(key, sizeof key, "%.*s", rest ? (int)(rest - s - 3) : 39, s + 3);
            for (kind = 0; kind < DISCS && strcmp(discs[kind].key, key); kind++) ;
            if (kind == DISCS && looking < DISCS && looking >= 0) kind = looking;        /* an archive: the row that was clicked */
            if (kind == DISCS) { snprintf(message, sizeof message, "%s has to be unpacked to see which game it is. Press Choose file on its row instead.", last_part(waiting[0])); return; }
            SDL_free(slot[kind].file); slot[kind].file = SDL_strdup(waiting[0]); slot[kind].bad = 0; slot[kind].note[0] = 0;
            if (looking >= 0 && looking < DISCS && looking != kind) snprintf(message, sizeof message, "That was %s, so it went to its own row.", discs[kind].name);
        } else if (!strncmp(s, "@! ", 3)) snprintf(message, sizeof message, "%s", s + 3);
        return;
    }
    if (journal) { SDL_WriteIO(journal, s, strlen(s)); SDL_WriteIO(journal, "\n", 1); }
    if (!strncmp(s, "@. ", 3)) snprintf(detail, sizeof detail, "%s", s + 3);
    else if (!strncmp(s, "@! ", 3)) snprintf(message, sizeof message, "%s", s + 3);
    else if (!strncmp(s, "@= ", 3)) { if (mades < KINDS) snprintf(made[mades++], sizeof made[0], "%s", s + 3); }
    else if (!strncmp(s, "@ ", 2) && sscanf(s + 2, "%d/%d", &step, &steps) == 2) { const char* t = strchr(s + 2, ' '); snprintf(doing, sizeof doing, "%s", t ? t + 1 : ""); detail[0] = 0; }
}
static void listen(void) {
    char b[4096]; size_t n; int code, over_ = 0; SDL_IOStream* out;
    if (!process) return;
    out = SDL_GetProcessOutput(process); over_ = SDL_WaitProcess(process, false, &code);
    while (out && (n = SDL_ReadIO(out, b, sizeof b)) > 0)
        for (size_t i = 0; i < n; i++) if (b[i] == '\n' || line_at == sizeof line - 1) { line[line_at] = 0; if (line_at && line[line_at - 1] == '\r') line[line_at - 1] = 0; heard(line); line_at = 0; } else line[line_at++] = b[i];
    if (!over_) return;
    SDL_DestroyProcess(process); process = 0;
    if (state == WORKING) {
        state = code ? FAILED : DONE; if (journal) { SDL_CloseIO(journal); journal = 0; }
        if (code && !message[0]) snprintf(message, sizeof message, "Something unexpected went wrong. The log says more.");
        SDL_FlashWindow(window, SDL_FLASH_UNTIL_FOCUSED);
    } else { SDL_free(waiting[0]); memmove(waiting, waiting + 1, sizeof waiting[0] * --waits); looking = -1; asked_for = 255; }
}
static void SDLCALL chosen(void* what, const char* const* files, int filter) {        /* may come from another thread */
    SDL_Event e; (void)filter;
    if (!files || !files[0]) return;
    SDL_zero(e); e.type = CHOSEN; e.user.code = (int)(intptr_t)what; e.user.data1 = SDL_strdup(files[0]); SDL_PushEvent(&e);
}
static void show(const char* file) {        /* in the Finder or Explorer */
#ifdef SDL_PLATFORM_WINDOWS
    /* Explorer wants the quotes around the file alone. SDL would put them round it all where there is a space, and then another folder opens. */
    char b[1200]; snprintf(b, sizeof b, "explorer.exe /select,\"%s\"", file); for (char* p = b + 21; *p; p++) if (*p == '/') *p = '\\';
    SDL_PropertiesID how = SDL_CreateProperties(); SDL_SetStringProperty(how, SDL_PROP_PROCESS_CREATE_CMDLINE_STRING, b);
    const char* a[] = {"explorer.exe", 0}; SDL_SetPointerProperty(how, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void*)a);
    SDL_Process* p = SDL_CreateProcessWithProperties(how); SDL_DestroyProperties(how);
#else
    const char* a[] = {"/usr/bin/open", "-R", file, 0}; SDL_Process* p = SDL_CreateProcess(a, false);
#endif
    if (p) SDL_DestroyProcess(p);
}
static void read_out(const char* file) {        /* Wine's and Proton's Explorer cannot point at a file, so there the log itself is opened */
#ifdef SDL_PLATFORM_WINDOWS
    SDL_SharedObject* system = SDL_LoadObject("ntdll.dll"); int wine = system && SDL_LoadFunction(system, "wine_get_version") != 0; SDL_UnloadObject(system); SDL_ClearError();
    if (wine) { const char* a[] = {"notepad.exe", file, 0}; SDL_Process* p = SDL_CreateProcess(a, false); if (p) { SDL_DestroyProcess(p); return; } }
#endif
    show(file);
}

/* ---- the pages ---- */
static void ground(void) {
    SDL_FColor a = {0.13f, 0.03f, 0.035f, 1}, b = {0.33f, 0.045f, 0.045f, 1}, c = {0.09f, 0.02f, 0.025f, 1}; int i[] = {0, 1, 2, 1, 3, 2, 2, 3, 4, 3, 5, 4};
    SDL_Vertex v[6] = {{{0, 0}, a, {0, 0}}, {{W, 0}, a, {0, 0}}, {{0, 150}, b, {0, 0}}, {{W, 150}, b, {0, 0}}, {{0, H}, c, {0, 0}}, {{W, H}, c, {0, 0}}}; SDL_RenderGeometry(renderer, 0, v, 6, i, 12);
    text(&title, W / 2, 26, 40, GOLD, 1, "MK DECEPTION"); text(&title, W / 2, 68, 19, CREAM, 1, "DEFINITIVE EDITION BUILDER");
    text(&body, W - 20, 14, 14, DIM, 2, "Version " MKD_VERSION);
}
static void choose(void) {
    float y = 148; int any = 0, needs = 0, gone = 0, busy = looking >= 0;
    text(&body, 40, 116, 16, DIM, 0, "Drop your games here, as disc images, archives or folders, or choose them one by one.");
    for (int i = 0; i < DISCS; i++, y += ROW) {
        int has = slot[i].file != 0, lost = has && slot[i].bad; gone |= lost;
        box(40, y, W - 80, ROW - 6, (Color){20, 8, 9, 200}); edge(40, y, W - 80, ROW - 6, has ? (Color){238, 190, 92, 150} : (Color){238, 190, 92, 45});
        text(&body, 58, y + 6, 18, has ? GOLD : CREAM, 0, discs[i].name);
        if (lost) { char b[1100]; snprintf(b, sizeof b, "Not found: %s", slot[i].file); fitted(&body, 58, y + 28, 15, RED, 0, 690, b); }
        else if (has) fitted(&body, 58, y + 28, 15, GREEN, 0, 480, last_part(slot[i].file)); else text(&body, 58, y + 28, 15, i ? DIM : RED, 0, discs[i].adds);
        if (has) { if (over(W - 86, y + 11, 28, 28)) hand = 1; cross(W - 77, y + 21, over(W - 86, y + 11, 28, 28) ? CREAM : DIM); if (clicked && over(W - 86, y + 11, 28, 28)) { SDL_free(slot[i].file); slot[i].file = 0; slot[i].bad = 0; } }
        else {
            static const SDL_DialogFileFilter games[] = {{"Disc images and archives", "iso;ciso;gcm;rvz;cue;bin;img;mdf;7z;zip"}};
            if (button(W - 278, y + 9, 108, 32, "Choose file", 0, !busy)) SDL_ShowOpenFileDialog(chosen, (void*)(intptr_t)i, window, games, 1, 0, false);
            if (button(W - 162, y + 9, 108, 32, "Folder", 0, !busy)) SDL_ShowOpenFolderDialog(chosen, (void*)(intptr_t)i, window, 0, false);
        }
    }
    y += 10; text(&title, 40, y, 19, GOLD, 0, "MAKE"); y += 28;
    for (int i = 0, n = 0; i < KINDS; i++) {
        float x = 40 + n * 196;
        if (!kinds[i].key || !there[i]) continue;
        n++;
        if (over(x, y, 190, 56)) { hand = 1; if (clicked) wanted[i] = !wanted[i]; }
        box(x, y + 3, 20, 20, (Color){20, 8, 9, 255}); edge(x, y + 3, 20, 20, GOLD); if (wanted[i]) box(x + 5, y + 8, 10, 10, GOLD);
        text(&body, x + 30, y + 3, 18, CREAM, 0, kinds[i].name); text(&body, x + 30, y + 27, 14, DIM, 0, kinds[i].about); any |= wanted[i];
    }
    y += 62; text(&body, 40, y + 6, 16, DIM, 0, "Put it in"); fitted(&body, 112, y + 6, 16, CREAM, 0, 480, folder);
    if (button(W - 162, y, 122, 32, "Change", 0, 1)) SDL_ShowOpenFolderDialog(chosen, (void*)(intptr_t)DISCS, window, folder, false);
    needs = !slot[0].file;
    if (busy) text(&body, 40, H - 58, 16, DIM, 0, "Looking at your game..."); else if (message[0]) wrapped(&body, 40, H - 72, 15, RED, 520, 3, message);
    else if (gone) wrapped(&body, 40, H - 72, 15, RED, 520, 3, "A disc is not where it was the last time. Connect its drive, or take it out with the \xC3\x97 and choose it again.");
    else if (needs) text(&body, 40, H - 58, 16, DIM, 0, "The GameCube disc is needed to begin.");
    if (button(W - 240, H - 78, 200, 50, "BUILD", 1, !needs && !gone && any && !busy && !waits)) build();
}
static void working(void) {
    float part = steps ? (float)(step > 0 ? step - 1 : 0) / steps : 0; Uint64 s = (SDL_GetTicks() - began) / 1000; char b[80];
    text(&title, W / 2, 250, 26, CREAM, 1, doing[0] ? doing : "Starting"); fitted(&body, W / 2, 292, 17, DIM, 1, 700, detail);
    box(130, 340, 600, 14, (Color){20, 8, 9, 255}); box(132, 342, 596 * part, 10, GOLD); edge(130, 340, 600, 14, GOLD);
    { float at = SDL_fmodf(SDL_GetTicks() / 1400.0f, 1), x = 132 + 596 * part, w = 596.0f / (steps ? steps : 1); box(x + (w - 40) * at, 342, 40, 10, (Color){238, 190, 92, 120}); }
    snprintf(b, sizeof b, "Step %d of %d, %d:%02d", step ? step : 1, steps, (int)(s / 60), (int)(s % 60)); text(&body, W / 2, 368, 16, DIM, 1, b);
    if (button(W / 2 - 60, 430, 120, 34, "Stop", 0, 1) && process) { SDL_KillProcess(process, false); snprintf(message, sizeof message, "Stopped. Press Build to go on."); }
}
static void finished(void) {
    if (state == DONE) {
        float y = 240; char key[1100]; text(&title, W / 2, 190, 30, GOLD, 1, "READY");
        for (int i = 0; i < mades; i++, y += 46) { fitted(&body, 60, y + 7, 17, CREAM, 0, 560, made[i]); if (button(W - 180, y, 120, 34, "Show", 0, 1)) show(made[i]); }
        int apple = 0, android = 0; for (int i = 0; i < KINDS; i++) if (kinds[i].key && wanted[i] && there[i]) { apple |= !strcmp(kinds[i].key, "ios") || !strcmp(kinds[i].key, "appletv"); android |= !strcmp(kinds[i].key, "android"); }
        if (android) { y = wrapped(&body, 60, y + 14, 15, DIM, 740, 3, "Copy the Android app to your phone and open it there. A newer one from this computer goes over the old one and keeps your profiles. For that, keep this file:"); snprintf(key, sizeof key, "%sandroid-key.json", work); fitted(&body, 60, y + 2, 15, CREAM, 0, 560, key); if (button(W - 180, y - 4, 120, 30, "Show", 0, 1)) show(key); y += 24; }
        if (apple || android) wrapped(&body, 60, y + 14, 15, DIM, 740, 2, "These apps hold files from your discs, so keep them to yourself.");
    } else {
        char b[1100]; text(&title, W / 2, 190, 30, RED, 1, "THAT DID NOT WORK"); wrapped(&body, 90, 250, 18, CREAM, 680, 8, message); snprintf(b, sizeof b, "%slog.txt", work);
        if (button(W / 2 - 75, 470, 150, 34, "Show the log", 0, 1)) read_out(b);
        fitted(&body, W / 2, 516, 14, DIM, 1, 760, b);
    }
    if (button(W / 2 - 100, H - 78, 200, 50, "BACK", 1, 1)) { state = CHOOSE; message[0] = 0; }
}
static void frame(void) {
    int pw, ph; SDL_GetCurrentRenderOutputSize(renderer, &pw, &ph); scale = SDL_min(pw / (float)W, ph / (float)H); SDL_SetRenderScale(renderer, scale, scale); now++; hand = 0;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND); ground(); if (state == CHOOSE) choose(); else if (state == WORKING) working(); else finished();
    clicked = 0; SDL_SetCursor(SDL_GetDefaultCursor()); if (hand) { static SDL_Cursor* c; if (!c) c = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER); SDL_SetCursor(c); }
}

int main(int argc, char** argv) {
    static const char* const words[] = {"/System/Library/Fonts/HelveticaNeue.ttc", "/System/Library/Fonts/Helvetica.ttc", "C:/Windows/Fonts/segoeui.ttf", "C:/Windows/Fonts/arial.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 0};
    static const char* const heads[] = {"/System/Library/Fonts/Supplemental/Copperplate.ttc", "C:/Windows/Fonts/COPRGTB.TTF", "C:/Windows/Fonts/georgiab.ttf", "/System/Library/Fonts/HelveticaNeue.ttc", "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 0};
    const char *shot = 0, *home, *own = SDL_getenv("MKD_KIT_FOLDER"); int run = 1, press = 0, making = 0;
    for (int i = 1; i < argc; i++) {        /* for tests: take these files, make these kinds too, press Build, and leave a picture of the end */
        if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot = argv[++i]; else if (!strcmp(argv[i], "--build")) press = 1;
        else if (!strcmp(argv[i], "--to") && i + 1 < argc) snprintf(folder, sizeof folder, "%s", argv[++i]); else if (!strcmp(argv[i], "--work") && i + 1 < argc) snprintf(work, sizeof work, "%s/", argv[++i]); else if (!strcmp(argv[i], "--make") && i + 1 < argc) { i++; making = 1; for (int k = 0; k < KINDS; k++) if (kinds[k].key && !strcmp(kinds[k].key, argv[i])) wanted[k] = 1; }
        else if (argv[i][0] != '-') take(argv[i]);
    }
    SDL_SetAppMetadata("MK Deception Builder", MKD_VERSION, "local.mkdeception.builder");
    if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
    CHOSEN = SDL_RegisterEvents(1);
    SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "PYTHONDONTWRITEBYTECODE", "1", true); SDL_setenv_unsafe("PYTHONDONTWRITEBYTECODE", "1", 1);       /* nothing may be written into the signed app */
    if (own) snprintf(kit, sizeof kit, "%s/", own); else snprintf(kit, sizeof kit, "%skit/", SDL_GetBasePath());
#ifdef SDL_PLATFORM_WINDOWS
    SDL_setenv_unsafe("PYTHONUTF8", "1", 1);
    if (!work[0] && SDL_getenv("LOCALAPPDATA")) snprintf(work, sizeof work, "%s/MK Deception Builder/", SDL_getenv("LOCALAPPDATA"));       /* the other place for apps may be copied over a network */
#endif
    if (!work[0]) { char* p = SDL_GetPrefPath(0, "MK Deception Builder"); snprintf(work, sizeof work, "%s", p ? p : ""); SDL_free(p); }
    for (int i = 0; i < KINDS; i++) if (kinds[i].key) { char f[1200]; snprintf(f, sizeof f, "%stargets/%s", kit, kinds[i].key); there[i] = SDL_GetPathInfo(f, 0); }
    remember(!waits, !waits && !making);
    home = SDL_GetUserFolder(SDL_FOLDER_HOME);
#ifdef SDL_PLATFORM_WINDOWS
    if (!folder[0]) snprintf(folder, sizeof folder, "%sGames", home ? home : "");
#else
    if (!folder[0]) snprintf(folder, sizeof folder, "%sApplications", home ? home : "");
#endif
    {   /* Windows leaves it to us to be larger on a dense screen; a Mac does that itself */
        SDL_DisplayID d = SDL_GetPrimaryDisplay(); SDL_Rect room; big = SDL_max(SDL_GetDisplayContentScale(d), 1);
#ifdef SDL_PLATFORM_MACOS
        big = 1;
#endif
        if (SDL_GetDisplayUsableBounds(d, &room)) big = SDL_min(big, SDL_max((room.h - 48) / (float)H, 0.7f));
    }
    if (!SDL_CreateWindowAndRenderer("MK Deception Builder", (int)(W * big), (int)(H * big), SDL_WINDOW_HIGH_PIXEL_DENSITY | (shot ? SDL_WINDOW_HIDDEN : 0), &window, &renderer)) return 1;
    SDL_SetRenderVSync(renderer, 1); load(&body, words); load(&title, heads);
    while (run) {
        SDL_Event e;
        if (!shot) SDL_WaitEventTimeout(0, process || waits ? 33 : 100);
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) run = 0;
            else if (e.type == SDL_EVENT_MOUSE_MOTION) { mx = e.motion.x / big; my = e.motion.y / big; }
            else if (e.type == SDL_EVENT_WINDOW_FOCUS_GAINED) still_there();
            else if (e.type == SDL_EVENT_WINDOW_MOUSE_LEAVE) mx = my = -1;
            else if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.button == 1) { mx = e.button.x / big; my = e.button.y / big; clicked = 1; }
            else if (e.type == SDL_EVENT_DROP_FILE && state == CHOOSE) take(e.drop.data);
            else if (e.type == CHOSEN) { if (e.user.code == DISCS) snprintf(folder, sizeof folder, "%s", (char*)e.user.data1); else if (!waits) { asked_for = e.user.code; take(e.user.data1); } SDL_free(e.user.data1); }
        }
        listen(); look_next(); frame();
        if (press && !waits && !process && state == CHOOSE) { int all = slot[0].file != 0; for (int i = 0; i < DISCS; i++) all &= !slot[i].bad; if (all && !message[0]) build(); press = 0; }
        else if (shot && !waits && !process && !press && now > 2) {
            SDL_Surface* s; frame(); s = SDL_RenderReadPixels(renderer, 0); if (s) SDL_SavePNG(s, shot); SDL_DestroySurface(s); run = 0;
        }
        SDL_RenderPresent(renderer); if (shot) SDL_Delay(5);
    }
    if (process) { SDL_KillProcess(process, false); SDL_WaitProcess(process, true, 0); SDL_DestroyProcess(process); }
    SDL_Quit(); return state == FAILED;
}
