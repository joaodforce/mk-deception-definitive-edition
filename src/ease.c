/* An Apple TV draws most places in 4K, but not all of them with every option on. Where pictures keep coming late, the picture gets
   fewer lines, a step at a time. After twenty calm seconds it gets a step back, as something else may have been in the way for a moment. Where that
   does not last, the next try waits twice as long. What a place needed is remembered until the game is closed. */
#include "scene.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const float steps[] = {1, 5 / 6.0f, 3 / 4.0f, 2 / 3.0f};       /* of 2160 lines: 2160, 1800, 1620, 1440; of 750: 750, 625, 562, 500 */
enum { STEPS = sizeof steps / sizeof *steps, PLACES = 128, WINDOW = 120, TOO_MANY = 4, HICCUPS = 10, SETTLE = 60, CALM = 10, LONGEST = 5, HOPELESS = 15 };
static struct { unsigned int place; int step, failed, climbed; } known[PLACES];        /* climbed: this step is a try. failed: how many of those did not last */
static int hopeless;       /* windows that were late with the fewest lines, less those that were not */
static int place_count, now_at = -1, step, since, late, calm, quiet;       /* quiet: windows on end with hardly a late picture */

static void go_to(int s) { step = s; since = late = quiet = 0; calm = SETTLE; renderer_part(steps[s]); }

/* Before each picture. place: which one this is. picture_ms: since the last picture; ours_ms: what the game itself took of that,
   as fewer lines are no help when it was loading. */
extern int own_clock;      /* on Android things that are drawn for the first time hold up a few pictures, which fewer lines would not help */
void ease_step(unsigned int place, float picture_ms, float ours_ms) {
    const int many = own_clock ? HICCUPS : TOO_MANY;
    static float limit; if (limit == 0) limit = getenv("MKD_EASE") ? atof(getenv("MKD_EASE")) : 25;     /* for tests: from how many ms on a picture is late */
    if (now_at < 0 || known[now_at].place != place) {
        for (now_at = 0; now_at < place_count && known[now_at].place != place; now_at++) ;
        if (now_at == place_count) { if (place_count == PLACES) now_at = PLACES - 1; else place_count++; known[now_at].place = place; known[now_at].step = known[now_at].failed = known[now_at].climbed = 0; }
        go_to(known[now_at].step);
        return;
    }
    if (calm > 0) { calm--; return; }       /* the first pictures of a place, and of a size, are always slow */
    if (picture_ms > limit && ours_ms < 8) late++;
    if (late >= many && step + 1 < STEPS) {
        if (known[now_at].climbed && known[now_at].failed < LONGEST) known[now_at].failed++;
        known[now_at].climbed = 0; known[now_at].step = step + 1; go_to(step + 1);
        printf("too many late pictures: now %dx%d\n", renderer_width(), renderer_height());
    } else if (late >= many) {        /* and nothing left to take away */
        since = late = quiet = 0;
        if (++hopeless == HOPELESS) device_too_slow();
    } else if (++since == WINDOW) {
        if (hopeless > 0 && hopeless < HOPELESS) hopeless--;
        quiet = late <= 1 ? quiet + 1 : 0; since = late = 0;
        if (quiet >= CALM) known[now_at].climbed = 0;       /* it lasted */
        if (step == 0 || quiet < CALM << known[now_at].failed) return;
        known[now_at].climbed = 1; known[now_at].step = step - 1; go_to(step - 1);
        printf("calm again: now %dx%d\n", renderer_width(), renderer_height());
    }
}
