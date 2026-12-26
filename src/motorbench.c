/* For tests: MKD_MOTOR_BENCH=ticks has eight made-up people race each other as fast as the computer can, without a picture. It tells
   - what the race came to, to compare with another computer's, and whether it comes to the same whoever is watched;
   - what a step, a copy and going back cost;
   - how far off the others are when their buttons come late and the race goes on without them. */
#include "motorown.h"
#include "motornet.h"
#include <stdio.h>
#include <stdlib.h>

unsigned long long SDL_GetTicksNS(void);

/* Somebody who follows the gates, not very well: sees a moment late, steers in jerks, and lunges, slides and fires now and then. */
typedef struct Person { uint32_t dice; int until, off, does; } Person;
static uint32_t throw(Person* p) { p->dice = p->dice * 1103515245u + 12345u; return p->dice >> 16 & 0x7FFF; }
static MotorPress person(const MotorTrack* t, const Kart* k, Person* p, int tick) {
    const MotorGate* to = &t->gate[k->gate < 0 ? 0 : (k->gate + 1) % t->gates]; MotorPress out = { 0, PAD_GAS };
    float off = motor_atan(to->on.x - k->body.pos.x, to->on.z - k->body.pos.z) - k->heading;
    /* motor_atan gives angles as the race's own drivers get them */
    while (off > PI) off -= TURN;
    while (off < -PI) off += TURN;
    if (tick >= p->until) { p->until = tick + 8 + (int)throw(p) % 25; p->off = (int)(throw(p) % 61) - 30; int n = throw(p) % 100; p->does = n < 8 ? PAD_RAM_LEFT : n < 16 ? PAD_RAM_RIGHT : n < 24 ? PAD_FIRE : n < 27 ? PAD_BRAKE : 0; }
    int steer = (int)(-off * 2.5f * 127) + p->off; if (abs(steer) < 40) steer = 0;
    out.steer = (int8_t)(steer > 127 ? 127 : steer < -127 ? -127 : steer);
    if (off > 0.5f || off < -0.5f) out.held |= PAD_SLIDE;
    out.held |= (uint8_t)p->does; if (p->does == PAD_BRAKE) out.held &= ~PAD_GAS;
    return out;
}

static const MotorWorld* w;
static void play(Race* r, const MotorPress p[MOTOR_KARTS]) { motor_take(w, r, p); motor_step(w, r); }
static int by_size(const void* a, const void* b) { float x = *(const float*)a, y = *(const float*)b; return (x > y) - (x < y); }
static float ms(unsigned long long ns) { return (float)ns / 1e6f; }

void motor_bench(const MotorWorld* world, const Race* start, int ticks) {
    static Race kept[4096], r, other; static MotorPress all[4096][MOTOR_KARTS]; static float far[4096 * MOTOR_KARTS], jump[4096 * MOTOR_KARTS];
    Person who[MOTOR_KARTS]; w = world; if (ticks > 4095) ticks = 4095;
    r = *start; r.views = 1; r.together = 1; for (int i = 0; i < r.count; i++) { r.kart[i].here = 1; who[i] = (Person){ .dice = 77u + 1000u * (uint32_t)i }; }
    motor_go(w, &r); other = r; other.eye[0].kart = 5;
    unsigned long long t = SDL_GetTicksNS(), steps = 0, copies = 0, most_step = 0;
    int end = 0;
    for (int i = 0; i < ticks; i++) {
        for (int k = 0; k < r.count; k++) all[i][k] = person(w->track, &r.kart[k], &who[k], i);
        t = SDL_GetTicksNS(); kept[i] = r; copies += SDL_GetTicksNS() - t;
        t = SDL_GetTicksNS(); play(&r, all[i]); t = SDL_GetTicksNS() - t; steps += t; if (t > most_step) most_step = t;
        play(&other, all[i]);
        if (motor_sum(&r) != motor_sum(&other)) {
            printf("bench: DIFFERENT with another view, step %d, seeds %08x %08x\n", i, r.seed, other.seed);
            const uint8_t *a = (const uint8_t*)&r, *b = (const uint8_t*)&other;
            for (size_t n = 0; n < sizeof r; n += 4) if (memcmp(a + n, b + n, 4) && !(n >= offsetof(Race, eye) && n < offsetof(Race, shot))) {
                if (n >= offsetof(Race, kart) && n < offsetof(Race, eye)) { size_t k = n - offsetof(Race, kart); printf("  kart %d at %d", (int)(k / sizeof(Kart)), (int)(k % sizeof(Kart))); } else printf("  race at %d", (int)n);
                float x, y; memcpy(&x, a + n, 4); memcpy(&y, b + n, 4); printf(": %g %g\n", x, y);
            }
            for (int k = 0; k < r.count; k++) printf("  kart %d does %d and %d, before %d\n", k, r.kart[k].does, other.kart[k].does, kept[i].kart[k].does);
            return;
        }
        if (i % 60 == 59) printf("sum %d %08x\n", i + 1, motor_sum(&r));
        end = i; if (r.over) break;
    }
    printf("bench: track %d, %d steps, over %d, laps", w->track->id, end + 1, r.over); for (int i = 0; i < r.count; i++) printf(" %d", r.kart[i].lap); printf("\n");
    printf("bench: %d bytes; a step %.4f ms (most %.3f), a copy %.4f ms\n", (int)sizeof r, ms(steps) / (float)(end + 1), ms(most_step), ms(copies) / (float)(end + 1));
    static const int late[] = { 3, 6, 9, 12, 18, 24 };
    for (int l = 0; l < 6; l++) {
        int n = 0, m = 0; V3 last[MOTOR_KARTS]; unsigned long long back = 0, worst = 0; int turns = 0;
        for (int i = 120; i <= end - 1; i += 1) {
            int from = i - late[l]; MotorPress p[MOTOR_KARTS];
            t = SDL_GetTicksNS(); other = kept[from];
            for (int j = from; j < i; j++) {
                for (int k = 1; k < other.count; k++) { p[k] = all[from - 1][k]; }
                p[0] = all[j][0]; play(&other, p);
            }
            t = SDL_GetTicksNS() - t; back += t; if (t > worst) worst = t; turns++;
            for (int k = 1; k < other.count; k++) {
                V3 a = other.kart[k].body.pos, b = kept[i].kart[k].body.pos, d = { a.x - b.x, a.y - b.y, a.z - b.z };
                far[n++] = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
                if (i > 120) { float x = d.x - last[k].x, y = d.y - last[k].y, z = d.z - last[k].z; jump[m++] = sqrtf(x * x + y * y + z * z); }
                last[k] = d;
            }
        }
        if (n == 0) continue;
        qsort(far, n, 4, by_size); qsort(jump, m, 4, by_size);
        const MotorKind* d = w->kinds[1];
        printf("late by %2d (%3.0f ms): off by %.2f, 95 of 100 %.2f, 99 of 100 %.2f, most %.1f; jumps %.3f, 95 %.2f, 99 %.2f, most %.1f; back and again %.3f ms (most %.2f); a car is %.2f long\n", late[l], (float)late[l] / 0.06f,  far[n / 2], far[n * 95 / 100], far[n * 99 / 100], far[n - 1],
            jump[m / 2], jump[m * 95 / 100], jump[m * 99 / 100], jump[m - 1], ms(back) / (float)turns, ms(worst), d->front + d->back);
    }
}
