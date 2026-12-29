/* Loads the game. Its scripts keep addresses in 32 bits, so the program, its memory and its stack must lie in one window of 4 GB, the
   same as on a Mac (compat/runtime/wide.h). Android puts libraries wherever it likes; only this small one, which asks for a place for the
   real one, can be anywhere. The window is far below everything the system uses. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <android/dlext.h>
#include <android/log.h>
#include <dlfcn.h>
#include <errno.h>
#include <jni.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define PROGRAM ((void*)0x100000000)
#define STACK ((void*)0x110000000)          /* below the game's memory, where its processes have stacks of their own: Java takes a call from below its thread's stack for an overflow */
enum { PROGRAM_ROOM = 256 << 20, STACK_ROOM = 16 << 20 };

static int argc_; static char** argv_; static int answer;
static int fail(const char* what, const char* why) {
    __android_log_print(ANDROID_LOG_ERROR, "MKDeception", "%s: %s", what, why);
    fprintf(stderr, "%s: %s\n", what, why);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "MK Deception", what, 0);
    return 1;
}
static void* place(void* at, size_t size, int may) {
    void* p = mmap(at, size, may, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == at) return p;
    if (p != MAP_FAILED) munmap(p, size);
    return 0;
}
static void* run(void* game) { answer = ((int (*)(int, char**))game)(argc_, argv_); return 0; }

int main(int argc, char** argv) {
    /* there is nowhere to see what the game says, so it goes to a file that the player can send */
    const char* folder = SDL_GetAndroidExternalStoragePath();
    if (folder) {
        char log[1024]; SDL_snprintf(log, sizeof log, "%s/log.txt", folder);
        remove(log);
        if (freopen(log, "a", stderr)) { setvbuf(stderr, 0, _IONBF, 0); freopen(log, "a", stdout); setvbuf(stdout, 0, _IOLBF, 0); }
    }
    /* what looks like NAME=value is for the environment, and the rest are options */
    int kept = 1;
    for (int i = 1; i < argc; i++) {
        char* is = strncmp(argv[i], "--", 2) ? strchr(argv[i], '=') : 0;
        if (is) { *is = 0; setenv(argv[i], is + 1, 1); } else argv[kept++] = argv[i];
    }
    argv[kept] = 0; argc_ = kept; argv_ = argv;

    void *stack = place(STACK, STACK_ROOM, PROT_READ | PROT_WRITE), *room = place(PROGRAM, PROGRAM_ROOM, PROT_NONE);
    if (!stack || !room) return fail("This device has no room where the game needs it", strerror(errno));
    android_dlextinfo how = {.flags = ANDROID_DLEXT_RESERVED_ADDRESS, .reserved_addr = room, .reserved_size = PROGRAM_ROOM};
    void *library = android_dlopen_ext("libmkd.so", RTLD_NOW | RTLD_LOCAL, &how), *game = library ? dlsym(library, "game_main") : 0;
    if (!game) return fail("The game cannot be loaded", dlerror());
    pthread_attr_t with; pthread_t thread;
    pthread_attr_init(&with); pthread_attr_setstack(&with, stack, STACK_ROOM);
    int bad = pthread_create(&thread, &with, run, game);
    if (bad) return fail("The game cannot be started", strerror(bad));
    pthread_join(thread, 0);
    /* The next start needs a process of its own, as the game's memory is as it left it. */
    JNIEnv* env = SDL_GetAndroidJNIEnv(); jobject activity = SDL_GetAndroidActivity();
    if (env && activity) (*env)->CallVoidMethod(env, activity, (*env)->GetMethodID(env, (*env)->GetObjectClass(env, activity), "finishAndRemoveTask", "()V"));
    _exit(answer);
}
