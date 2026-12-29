/* See datafile.h. */
#include <SDL3/SDL.h>
#include <stdlib.h>
#include "host_data.h"
#include "datafile.h"
#ifdef __ANDROID__
#include "android_host.h"
#endif

FILE* data_open(const char* path) {
#ifdef __ANDROID__
    if (android_inside()) return android_open(path);
#endif
    return fopen(path, "rb");
}
int data_there(const char* path) { FILE* f = data_open(path); if (f) fclose(f); return f != 0; }

void* data_load(const char* path, size_t* size) {
    FILE* f = data_open(path);
    void* all = 0; long n;
    *size = 0;
    if (f == 0) return 0;
    if (fseek(f, 0, SEEK_END) == 0 && (n = ftell(f)) > 0 && fseek(f, 0, SEEK_SET) == 0 && (all = malloc(n)) != 0) {
        if (fread(all, 1, n, f) == (size_t)n) *size = n; else { free(all); all = 0; }
    }
    fclose(f);
    return all;
}

typedef struct Asked { void (*each)(void*, const char*, uint64_t); void* user; } Asked;
static SDL_EnumerationResult SDLCALL found(void* to, const char* folder, const char* name) {
    const Asked* a = to; SDL_PathInfo info; char path[1536];
    SDL_snprintf(path, sizeof path, "%s/%s", folder, name);
    if (SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE) a->each(a->user, name, info.size);
    return SDL_ENUM_CONTINUE;
}
int data_list(void (*each)(void* user, const char* name, uint64_t size), void* user) {
    Asked a = {each, user};
#ifdef __ANDROID__
    if (android_inside()) return android_list(each, user);
#endif
    /* the whole path: on phones and an Apple TV, SDL looks for a short one among the app's documents and not where the program is */
    char* here = SDL_GetCurrentDirectory(); char folder[1024];
    SDL_snprintf(folder, sizeof folder, "%sdata", here ? here : ""); SDL_free(here);
    return SDL_EnumerateDirectory(folder, found, &a);
}
