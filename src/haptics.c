/* The patterns a DualSense plays, and the three ways there are to play them. On Apple's systems the Game Controller framework takes
   them as they are (haptics_apple.m). On Windows a DualSense on a cable is also a sound card, whose third and fourth channel move
   its two actuators; without a cable only the ordinary rumble is left, which then follows the pattern's shape. Nothing here may
   hold up a picture: what can take time is done by threads of its own. */
#include "host_data.h"
#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include "haptics.h"

/* ---- the patterns ---- */

/* tap, its sharpness, the body's level and sharpness, and its length in seconds. Being hit is stronger than hitting. The lengths come from
   the original's rumble, 15, 30 or 45 ticks at full strength: these die away within that time instead. */
static const struct { float tap, tap_sharp, body, body_sharp, seconds; } shapes[FELT_KINDS][3] = {
    [FELT_BLOCKED] = {{0.15f, 0.20f, 0.10f, 0.10f, 0.03f}, {0.20f, 0.20f, 0.14f, 0.10f, 0.04f}, {0.28f, 0.20f, 0.20f, 0.08f, 0.05f}},
    [FELT_LANDED] = {{0.32f, 0.65f, 0.14f, 0.40f, 0.04f}, {0.48f, 0.60f, 0.26f, 0.32f, 0.07f}, {0.68f, 0.50f, 0.42f, 0.24f, 0.13f}},
    [FELT_BLOCK] = {{0.30f, 0.10f, 0.22f, 0.05f, 0.05f}, {0.38f, 0.10f, 0.30f, 0.05f, 0.06f}, {0.50f, 0.08f, 0.42f, 0.03f, 0.08f}},
    [FELT_HIT] = {{0.55f, 0.55f, 0.35f, 0.28f, 0.12f}, {0.80f, 0.50f, 0.62f, 0.20f, 0.24f}, {1.00f, 0.45f, 0.95f, 0.12f, 0.42f}},
    [FELT_GROUND] = {{0.40f, 0.15f, 0.45f, 0.02f, 0.14f}, {0.60f, 0.12f, 0.68f, 0.00f, 0.24f}, {0.80f, 0.10f, 0.90f, 0.00f, 0.36f}},
    [FELT_THROWN] = {{0.75f, 0.15f, 0.80f, 0.00f, 0.32f}, {0.85f, 0.15f, 0.90f, 0.00f, 0.40f}, {1.00f, 0.12f, 1.00f, 0.00f, 0.50f}},
    [FELT_FINISH] = {{0.70f, 0.45f, 0.70f, 0.12f, 0.30f}, {0.90f, 0.40f, 0.88f, 0.08f, 0.42f}, {1.00f, 0.35f, 1.00f, 0.05f, 0.60f}},
    [FELT_ARRIVE] = {{0.00f, 0.10f, 0.40f, 0.10f, 0.45f}, {0.00f, 0.10f, 0.55f, 0.08f, 0.55f}, {0.45f, 0.10f, 0.80f, 0.05f, 0.65f}},
};
static void point(HapticPattern* p, float at, float level) { p->point[p->points].at = at; p->point[p->points++].level = level; }
void haptics_pattern(const Felt* what, HapticPattern* p) {
    int kind = what->kind, level = SDL_clamp(what->level, 0, 2);
    float along = what->ticks / 60.0f;
    SDL_zerop(p);
    if (kind == FELT_PORTAL) {      /* builds up slowly and then faster */
        p->body_sharp = 0.15f;
        for (int i = 0; i < 5; i++) { float x = i / 4.0f; point(p, along * x, 0.06f + 0.54f * x * x); }
        point(p, along + 0.05f, 0);
        return;
    }
    if (kind == FELT_RUMBLE) {      /* the original's strength goes to 10 */
        float much = SDL_clamp(what->level / 10.0f, 0.2f, 1.0f);
        p->tap = much * 0.8f; p->tap_sharp = 0.3f; p->body_sharp = 0.15f;
        along = SDL_clamp(along * 0.6f, 0.08f, 0.45f);
        point(p, 0, much * 0.8f); point(p, along * 0.3f, much * 0.45f); point(p, along, 0);
        return;
    }
    float t = shapes[kind][level].seconds, body = shapes[kind][level].body;
    p->tap = shapes[kind][level].tap; p->tap_sharp = shapes[kind][level].tap_sharp; p->body_sharp = shapes[kind][level].body_sharp;
    if (what->sharp) {              /* steel: more of the tap, higher, and over sooner */
        p->tap = SDL_min(p->tap * 1.15f, 1.0f); p->tap_sharp = SDL_min(p->tap_sharp + 0.4f, 1.0f);
        p->body_sharp = SDL_min(p->body_sharp + 0.35f, 1.0f); body *= 0.85f; t *= 0.8f;
    }
    if (kind == FELT_ARRIVE) { point(p, 0, body); point(p, t * 0.4f, body * 0.5f); point(p, t, 0); return; }
    point(p, 0, body); point(p, t * 0.15f, body * 0.8f); point(p, t * 0.4f, body * 0.4f); point(p, t * 0.7f, body * 0.14f); point(p, t, 0);
}
float haptics_level(const HapticPattern* p, float at) {
    for (int i = 1; i < p->points; i++) if (at < p->point[i].at) {
        float way = (at - p->point[i - 1].at) / (p->point[i].at - p->point[i - 1].at);
        return p->point[i - 1].level + (p->point[i].level - p->point[i - 1].level) * SDL_max(way, 0);
    }
    return 0;
}

/* ---- what is being played, for the ways that need it worked out here ---- */

enum { VOICES = 4, RATE = 48000 };
#define TAP_SECONDS 0.1f
typedef struct Voice { HapticPattern p; double at; int on, portal; } Voice;
static float length_of(const HapticPattern* p) { float t = p->points ? p->point[p->points - 1].at : 0; return SDL_max(t, p->tap > 0 ? TAP_SECONDS : 0); }
static void say(Voice* v, const Felt* what) {
    Voice* to = v;
    for (int i = 0; i < VOICES; i++) { if (!v[i].on) { to = v + i; break; } if (v[i].at > to->at) to = v + i; }
    haptics_pattern(what, &to->p); to->at = 0; to->portal = what->kind == FELT_PORTAL; to->on = 1;
}
static void hush(Voice* v, int only_portal) { for (int i = 0; i < VOICES; i++) if (!only_portal || v[i].portal) v[i].on = 0; }

#if defined(_WIN32) || defined(MKD_HAPTICS_TEST)
/* The actuators follow a wave as a loudspeaker does, best between about 50 and 250 times a second. The first two channels are the gamepad's loudspeaker, which stays silent. */
static void waves(Voice* v, float* to, int frames) {
    SDL_memset(to, 0, frames * 4 * sizeof *to);
    for (int i = 0; i < VOICES; i++) if (v[i].on) {
        const HapticPattern* p = &v[i].p;
        float ends = length_of(p);
        for (int f = 0; f < frames; f++) {
            float t = (float)v[i].at, y = haptics_level(p, t) * 0.8f * sinf(t * 6.2831853f * (60 + 110 * p->body_sharp));
            if (t < TAP_SECONDS) y += p->tap * expf(-t / 0.02f) * sinf(t * 6.2831853f * (90 + 160 * p->tap_sharp));
            to[f * 4 + 2] += y; to[f * 4 + 3] += y;
            if ((v[i].at += 1.0 / RATE) >= ends) { v[i].on = 0; break; }
        }
    }
    for (int f = 0; f < frames * 4; f++) to[f] = SDL_clamp(to[f], -1.0f, 1.0f);
}
#endif

/* ---- the gamepads ---- */

enum { NONE, APPLE, SOUND, SHAPED, TOLD };
struct Haptics {
    SDL_Gamepad* pad;
    int way, waits, low, high; Uint64 sent;
    void* apple;
    Voice voice[VOICES];                    /* for SOUND only touched with the stream locked */
    SDL_AudioStream* stream; SDL_Thread* opens; SDL_AtomicInt opened, leaves;
    int tells;
};
static Haptics* all[8];
static int others(const Haptics* h) { int n = 0; for (int i = 0; i < 8; i++) n += all[i] && all[i] != h; return n; }

#ifdef _WIN32
static void SDLCALL wanted(void* user, SDL_AudioStream* to, int more, int total) {
    Haptics* h = user;
    float some[4 * 256];
    (void)total;
    for (int frames = (more + 15) / 16; frames > 0;) { int n = SDL_min(frames, 256); waves(h->voice, some, n); SDL_PutAudioStreamData(to, some, n * 16); frames -= n; }
}
/* Opening a sound card can take a while, so a thread does it. A gamepad that has just been plugged in may be there before its sound card is. */
static int SDLCALL open_sound(void* user) {
    Haptics* h = user;
    int good = 0, any = SDL_getenv("MKD_HAPTICS") != 0;
    SDL_AudioDeviceID which = 0;
    for (int tries = 0; tries < 20 && !good && !SDL_GetAtomicInt(&h->leaves); tries++) {
        int count = 0;
        if (tries) SDL_Delay(200);
        SDL_AudioDeviceID* ids = SDL_GetAudioPlaybackDevices(&count);
        for (int i = 0; ids && i < count; i++) {
            SDL_AudioSpec has;
            const char* name = SDL_GetAudioDeviceName(ids[i]);
            if (any) { which = ids[i]; good = 1; break; }
            if (name == 0 || !(SDL_strcasestr(name, "DualSense") || SDL_strcasestr(name, "Wireless Controller"))) continue;
            if (!SDL_GetAudioDeviceFormat(ids[i], &has, 0) || has.channels != 4) continue;
            which = ids[i]; good++;
        }
        SDL_free(ids);
    }
    if (good == 1) {            /* of two nobody can say which gamepad they belong to */
        static const SDL_AudioSpec spec = {SDL_AUDIO_F32, 4, RATE};
        h->stream = SDL_OpenAudioDeviceStream(which, &spec, wanted, h);
        if (h->stream && !SDL_ResumeAudioStreamDevice(h->stream)) { SDL_DestroyAudioStream(h->stream); h->stream = 0; }
    }
    SDL_SetAtomicInt(&h->opened, 1);
    return 0;
}
#endif

Haptics* haptics_open(SDL_Gamepad* pad) {
    if (SDL_GetGamepadType(pad) != SDL_GAMEPAD_TYPE_PS5) return 0;
    int at = 0;
    while (at < 8 && all[at]) at++;
    Haptics* h = at < 8 ? SDL_calloc(1, sizeof *h) : 0;
    if (h == 0) return 0;
    all[at] = h; h->pad = pad;
    const char* test = SDL_getenv("MKD_HAPTICS");       /* 1 says what would be played; shaped plays it as rumble, and on Windows sound through the first sound card there is */
    h->tells = test != 0;
    int sound = 0;
#ifdef _WIN32
    sound = test && !SDL_strcmp(test, "sound");
#endif
    if (test && !sound) h->way = SDL_strcmp(test, "shaped") ? SDL_strcmp(test, "none") ? TOLD : NONE : SHAPED;
#ifdef _WIN32
    else {
        h->way = SHAPED;
        if ((sound || SDL_GetGamepadConnectionState(pad) == SDL_JOYSTICK_CONNECTION_WIRED) && others(h) == 0 && SDL_InitSubSystem(SDL_INIT_AUDIO)) h->opens = SDL_CreateThread(open_sound, "haptics", h);
    }
#endif
    return h;
}
void haptics_close(Haptics* h) {
    if (h == 0) return;
    SDL_SetAtomicInt(&h->leaves, 1);
    if (h->opens) SDL_WaitThread(h->opens, 0);
    if (h->stream) SDL_DestroyAudioStream(h->stream);
#ifdef __APPLE__
    if (h->apple) apple_haptics_close(h->apple);
#endif
    for (int i = 0; i < 8; i++) if (all[i] == h) all[i] = 0;
    SDL_free(h);
}
int haptics_ready(Haptics* h) {
#ifdef __APPLE__
    if (h && h->way == APPLE && !apple_haptics_works(h->apple)) return 0;
#endif
    return h && h->way != NONE;
}

static const char* const names[FELT_KINDS] = {"rumble", "attack blocked", "hit landed", "block", "hit taken", "ground", "thrown", "finishing", "portal", "arrival"};
void haptics_play(Haptics* h, const Felt* what) {
    if (h->tells) printf("feels %s %d%s%s", names[what->kind], what->level, what->sharp ? " sharp" : "", what->kind == FELT_PORTAL || what->kind == FELT_RUMBLE ? "" : "\n");
    if (h->tells && (what->kind == FELT_PORTAL || what->kind == FELT_RUMBLE)) printf(" for %d ticks\n", what->ticks);
    switch (h->way) {
#ifdef __APPLE__
    case APPLE: {
        HapticPattern p; haptics_pattern(what, &p);
        apple_haptics_play(h->apple, (unsigned int)what->kind << 24 | (unsigned int)what->level << 16 | (unsigned int)!!what->sharp << 15 | (what->ticks & 0x7FFF), &p, what->kind == FELT_PORTAL);
        break;
    }
#endif
    case SOUND: SDL_LockAudioStream(h->stream); say(h->voice, what); SDL_UnlockAudioStream(h->stream); break;
    case SHAPED: say(h->voice, what); break;
    default: break;
    }
}
void haptics_stop(Haptics* h, int only_portal) {
    if (h == 0) return;
    if (h->tells) printf(only_portal ? "feels the portal stop\n" : "feels all stop\n");
#ifdef __APPLE__
    if (h->way == APPLE) apple_haptics_stop(h->apple, only_portal);
#endif
    if (h->way == SOUND) { SDL_LockAudioStream(h->stream); hush(h->voice, only_portal); SDL_UnlockAudioStream(h->stream); }
    if (h->way == SHAPED) hush(h->voice, only_portal);
}

/* The two motors that a DualSense makes believe it has: the low one is the body, the high one the tap. */
static void shaped(Haptics* h) {
    float low = 0, high = 0;
    for (int i = 0; i < VOICES; i++) if (h->voice[i].on) {
        Voice* v = &h->voice[i];
        float t = (float)v->at;
        low = SDL_max(low, haptics_level(&v->p, t)); if (t < 0.05f) high = SDL_max(high, v->p.tap * (0.4f + 0.6f * v->p.tap_sharp));
        if ((v->at += 1.0 / 60) >= length_of(&v->p)) v->on = 0;
    }
    int l = (int)(low * 255), g = (int)(high * 255);
    Uint64 now = SDL_GetTicks();
    if (l == h->low && g == h->high && (l + g == 0 || now - h->sent < 100)) return;
    h->low = l; h->high = g; h->sent = now;
    SDL_RumbleGamepad(h->pad, (Uint16)(l * 257), (Uint16)(g * 257), l + g ? 200 : 0);       /* stops by itself if the game does */
}
void haptics_step(Haptics* h) {
    if (h == 0) return;
#ifdef __APPLE__
    if (h->way == NONE && !h->tells) {
        static const SDL_GamepadButton buttons[10] = {SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH,
            SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER};
        unsigned int held = 0;
        for (int i = 0; i < 10; i++) if (SDL_GetGamepadButton(h->pad, buttons[i])) held |= 1u << i;
        int alone = others(h) == 0;
        if ((alone || held) && h->waits-- <= 0) { h->waits = alone ? 30 : 3; if ((h->apple = apple_haptics_find(held, alone))) h->way = APPLE; }
    }
#endif
    if (h->opens && SDL_GetAtomicInt(&h->opened)) {
        SDL_WaitThread(h->opens, 0); h->opens = 0;
        if (h->stream) { hush(h->voice, 0); shaped(h); h->way = SOUND; }
        if (SDL_getenv("MKD_INPUT")) fprintf(stderr, "haptics: %s\n", h->stream ? "through its sound card" : "as rumble");
    }
    if (h->way == SHAPED) shaped(h);
}
