/* Android. The app carries the disc's files inside itself, not packed, so they are read where they lie: a piece of one large file.
   A folder named data in the app's own folder on the shared storage comes before them, which spares sending
   all of them again after each change of the program (docs/ANDROID.md). */
#define _GNU_SOURCE
#include <SDL3/SDL.h>
#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>
#include <errno.h>
#include <jni.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "host_data.h"
#include "android_host.h"

static AAssetManager* inside;

/* android/main.c looks for this one, as the only thing it can see of the whole program */
extern int SDL_main(int argc, char** argv);
__attribute__((visibility("default"))) int game_main(int argc, char** argv) { return SDL_main(argc, argv); }

void android_start(void) {
    const char* outside = SDL_GetAndroidExternalStoragePath();
    char file[1024];
    if (outside) {
        SDL_snprintf(file, sizeof file, "%s/data/gameart.ssf", outside);
        if (access(file, R_OK) == 0 && chdir(outside) == 0) return;
    }
    JNIEnv* env = SDL_GetAndroidJNIEnv();
    jobject activity = SDL_GetAndroidActivity();
    jobject assets = (*env)->CallObjectMethod(env, activity, (*env)->GetMethodID(env, (*env)->GetObjectClass(env, activity), "getAssets", "()Landroid/content/res/AssetManager;"));
    inside = AAssetManager_fromJava(env, (*env)->NewGlobalRef(env, assets));        /* never let go */
}
int android_inside(void) { return inside != 0; }

typedef struct Piece { int fd; off64_t from, size, at; } Piece;
static int piece_read(void* user, char* to, int n) {
    Piece* p = user;
    if (n > p->size - p->at) n = (int)(p->size - p->at);
    if (n <= 0) return 0;
    ssize_t got = pread64(p->fd, to, n, p->from + p->at);
    if (got > 0) p->at += got;
    return (int)got;
}
static off64_t piece_seek(void* user, off64_t to, int how) {
    Piece* p = user;
    to += how == SEEK_CUR ? p->at : how == SEEK_END ? p->size : 0;
    if (to < 0) { errno = EINVAL; return -1; }
    return p->at = to;
}
static int piece_close(void* user) { Piece* p = user; close(p->fd); free(p); return 0; }

FILE* android_open(const char* path) {
    AAsset* a = AAssetManager_open(inside, path, AASSET_MODE_UNKNOWN);
    Piece* p = a ? calloc(1, sizeof *p) : 0;
    FILE* f = 0;
    if (p && (p->fd = AAsset_openFileDescriptor64(a, &p->from, &p->size)) >= 0) {
        f = funopen64(p, piece_read, 0, piece_seek, piece_close);
        if (f) setvbuf(f, 0, _IOFBF, 65536); else close(p->fd);
    }
    if (f == 0) free(p);
    if (a) AAsset_close(a);
    return f;
}

int android_list(void (*each)(void* user, const char* name, uint64_t size), void* user) {
    AAssetDir* d = AAssetManager_openDir(inside, "data");
    char path[512]; int any = 0;
    if (d == 0) return 0;
    for (const char* name; (name = AAssetDir_getNextFileName(d)) != 0;) {
        SDL_snprintf(path, sizeof path, "data/%s", name);
        AAsset* a = AAssetManager_open(inside, path, AASSET_MODE_UNKNOWN);
        if (a) { each(user, name, AAsset_getLength64(a)); AAsset_close(a); any = 1; }
    }
    AAssetDir_close(d);
    return any;
}

int android_left(void) {
    FILE* f = fopen("/proc/meminfo", "r");
    char line[128]; long kb = 0;
    while (f && fgets(line, sizeof line, f)) if (SDL_sscanf(line, "MemAvailable: %ld", &kb) == 1) break;
    if (f) fclose(f);
    return (int)(kb >> 10);
}

/* The screen's beat: Android tells a thread of ours when each refresh begins. */
#include <android/choreographer.h>
#include <android/looper.h>
#include <android/native_window.h>
#include <dlfcn.h>
#include <pthread.h>
#include <time.h>
static pthread_mutex_t beat_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t beat_came;
static int64_t beat_at;
static void beat(int64_t at, void* choreographer) {
    AChoreographer_postFrameCallback64(choreographer, beat, choreographer);
    pthread_mutex_lock(&beat_lock); beat_at = at; pthread_cond_signal(&beat_came); pthread_mutex_unlock(&beat_lock);
}
static void* beats(void* unused) {
    SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_HIGH);
    ALooper_prepare(0);
    AChoreographer* c = AChoreographer_getInstance();
    if (c) AChoreographer_postFrameCallback64(c, beat, c);
    while (c && ALooper_pollOnce(-1, 0, 0, 0) != ALOOPER_POLL_ERROR) ;
    return unused;
}
/* Waits for the next one and says how many nanoseconds after the last it came. Where the screen is off or slow to answer, the clock goes on without it. */
uint64_t android_beat(void) {
    static int64_t last; static int started;
    if (!started) {
        pthread_condattr_t how; pthread_t thread;
        pthread_condattr_init(&how); pthread_condattr_setclock(&how, CLOCK_MONOTONIC); pthread_cond_init(&beat_came, &how);
        SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_HIGH);     /* this is the one that plays and draws the game */
        started = 1; if (pthread_create(&thread, 0, beats, 0) == 0) pthread_detach(thread);
    }
    struct timespec until; clock_gettime(CLOCK_MONOTONIC, &until);
    int64_t now = until.tv_sec * 1000000000ll + until.tv_nsec, to = now + 50000000;
    if (last == 0) last = now;
    until.tv_sec = to / 1000000000; until.tv_nsec = to % 1000000000;
    pthread_mutex_lock(&beat_lock);
    int late = 0;
    while (beat_at <= last && !late) late = pthread_cond_timedwait(&beat_came, &beat_lock, &until) != 0;
    int64_t at = beat_at > last ? beat_at : SDL_max(to, last);
    pthread_mutex_unlock(&beat_lock);
    int64_t passed = at - last;
    last = at;
    return passed;
}
/* A screen that can do 90 or 120 is asked for a number of pictures that 60 goes into. */
void android_sixty(void* window) {
    int32_t (*ask)(ANativeWindow*, float, int8_t) = (void*)dlsym(RTLD_DEFAULT, "ANativeWindow_setFrameRate");       /* from Android 11 on */
    if (ask && window) ask(window, 60, 0);
}
