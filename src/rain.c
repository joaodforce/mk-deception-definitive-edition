/* How wet the ground of Konquest is. It gets wet while the game lets it rain, within half a minute, and takes two
   minutes to dry; both go by the clock of the game, so meditating dries it too. What that looks like is
   in renderer.c (the world upside down, seen small) and shaders.glsl (puddles, and rings where drops fall). */
#include "game/game_info.h"
#include "game/konquest_pdata.h"
#include "runtime/outlive.h"
#include "scene.h"
#include <stdio.h>
#include <stdlib.h>

extern float game_speed;          /* 1, and up to 32 while he meditates */
extern int exec_tick_ctr, native_wet_ground(void), fight_paused(void), native_in_a_room(void);

extern unsigned int fx_by_owner(const char* name, unsigned int owner); extern void fx_hide(unsigned int handle, int hidden);

float ground_wet(void) {        /* where he is */
    static OUTLIVES int before; static OUTLIVES float wet; static OUTLIVES const void* where;
    static int forced = -1; if (forced < 0) forced = getenv("MKD_WET") ? atoi(getenv("MKD_WET")) : 0;
    int gone = exec_tick_ctr - before, rains = forced || (konquest_pdata && konquest_pdata->weather_type == 1);
    before = exec_tick_ctr;
    if (forced || !konquest_pdata || where != g_game_info.section || gone < 0 || gone > 300) { where = g_game_info.section; wet = rains; }      /* as it has been for a while */
    else if (!fight_paused()) wet += game_speed * (rains ? gone / 1500.0f : -gone / 7200.0f);
    wet = wet < 0 ? 0 : wet > 1 ? 1 : wet;
    return konquest_pdata && native_in_a_room() ? 0 : wet;       /* no rain falls into a house; outside it stays as wet as it was */
}
void rain_look(SceneLights* s) {
    static OUTLIVES int before; static OUTLIVES float t, falls;
    int gone = exec_tick_ctr - before, rains = getenv("MKD_WET") || (konquest_pdata && konquest_pdata->weather_type == 1); before = exec_tick_ctr;
    float wet = ground_wet();
    if (konquest_pdata) { unsigned int snow = fx_by_owner("snow", 4); if (snow) fx_hide(snow, native_in_a_room()); }        /* the snow round the Lin Kuei's temple is no weather to the game, which let it fall in their houses */
    if (gone < 0 || gone > 300) { gone = 0; falls = rains; }
    if (!fight_paused()) { t += gone / 60.0f; falls += (rains ? gone : -gone) / 300.0f; falls = falls < 0 ? 0 : falls > 1 ? 1 : falls; }
    if (t > 600) t = 0;
    if (getenv("MKD_AIR_SAY")) printf("rain: weather %d, wet %.2f, falls %.2f\n", konquest_pdata ? konquest_pdata->weather_type : -9, wet, falls);
    s->wet = native_wet_ground() ? wet : 0; s->drops = falls; s->rain_clock = t;
}
