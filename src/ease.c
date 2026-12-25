/* An Apple TV draws most places in 4K, but not all of them with every option on. Where pictures keep coming late, the picture gets
   fewer lines, a step at a time. What a place needed is remembered until the game is closed. */
#include "scene.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const float steps[] = {1, 5 / 6.0f, 3 / 4.0f, 2 / 3.0f};       /* of 2160 lines: 2160, 1800, 1620, 1440 */
enum { STEPS = sizeof steps / sizeof *steps, PLACES = 128, WINDOW = 120, TOO_MANY = 4, SETTLE = 60 };
static struct { unsigned int place; int step; } known[PLACES];
static int place_count, now_at = -1, step, since, late, calm;

static void go_to(int s) { step = s; since = late = 0; calm = SETTLE; renderer_part(steps[s]); }

/* Before each picture. place: which one this is. picture_ms: since the last picture; ours_ms: what the game itself took of that,
   as fewer lines are no help when it was loading. */
void ease_step(unsigned int place, float picture_ms, float ours_ms) {
    static float limit; if (limit == 0) limit = getenv("MKD_EASE") ? atof(getenv("MKD_EASE")) : 25;     /* for tests: from how many ms on a picture is late */
    if (now_at < 0 || known[now_at].place != place) {
        for (now_at = 0; now_at < place_count && known[now_at].place != place; now_at++) ;
        if (now_at == place_count) { if (place_count == PLACES) now_at = PLACES - 1; else place_count++; known[now_at].place = place; known[now_at].step = 0; }
        go_to(known[now_at].step);
        return;
    }
    if (calm > 0) { calm--; return; }       /* the first pictures of a place, and of a size, are always slow */
    if (picture_ms > limit && ours_ms < 8) late++;
    if (late >= TOO_MANY && step + 1 < STEPS) {
        known[now_at].step = step + 1; go_to(step + 1);
        printf("too many late pictures: now %dx%d\n", renderer_width(), renderer_height());
    } else if (++since == WINDOW) since = late = 0;
}
