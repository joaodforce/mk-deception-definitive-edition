/* With HDR on, light around weapons that are made of light or ice. The game's own model is drawn as ever; a soft shape as long as its blade, turned to the camera, adds light over it. One small picture and
   three quads a weapon, so it costs next to nothing. */
#include "assets.h"
#include "scene.h"
#include <math.h>
#include <string.h>

enum { SIDE = 64 };
/* Along the model's z from the handle to the point; how far the light reaches; its colour; how much of the light sits in the blade itself, and how wide that is there. */
static const struct { const char* name; float from, to, reach, color[3], core, thin, around; } all[] = {
    {"light_saber", 0.36f, 1.27f, 0.30f, {0.45f, 0.25f, 1}, 1, 0.13f, 0.62f},       /* Cyrax's Pulse Blade */
    {"ice_sword", 0.2f, 1.12f, 0.27f, {0.30f, 0.68f, 1}, 0.12f, 0.3f, 0.30f},      /* Sub-Zero's Kori Blade */
    {"ice_dagger", 0.12f, 0.64f, 0.17f, {0.30f, 0.68f, 1}, 0.12f, 0.3f, 0.32f}};    /* Frost's */
enum { KINDS = sizeof all / sizeof *all };
static unsigned char glow[KINDS][SIDE * SIDE * 4];

int weapon_glow(const char* name) { for (int i = 0; i < KINDS; i++) if (!strcmp(name, all[i].name)) return i + 1; return 0; }

static void make_picture(int k) {
    for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) {
        float dx = (x + 0.5f) / SIDE * 2 - 1, dy = (y + 0.5f) / SIDE * 2 - 1, r = sqrtf(dx * dx + dy * dy), left = r < 1 ? 1 - r : 0;
        float core = all[k].core * expf(-r * r / (all[k].thin * all[k].thin)), around = all[k].around * left * left * left, much = fminf(core + around, 1);
        unsigned char* p = &glow[k][(y * SIDE + x) * 4];
        for (int c = 0; c < 3; c++) p[c] = 255 * (all[k].color[c] + (1 - all[k].color[c]) * 0.8f * core);       /* nearly white in the middle */
        p[3] = 255 * much + 0.5f;
    }
}

void weapon_glows_draw(const float eye[3]) {
    int n; SceneModel* list = arena_parts(&n);
    if (!renderer_glows()) return;
    for (int i = 0; i < n; i++) {
        const SceneModel* m = &list[i];
        int k = m->material_count ? m->materials[0].glow - 1 : -1;
        if (k < 0 || m->hidden || m->materials[0].color[3] <= 0) continue;
        if (!glow[k][(SIDE / 2 * SIDE + SIDE / 2) * 4 + 3]) make_picture(k);
        float end[2][3], along[3], sight[3], side[3], long_, size = 0;
        for (int e = 0; e < 2; e++) {
            float p[3] = {0, 0, e ? all[k].to : all[k].from}, q[3];
            const float (*b)[4] = m->bones && m->bone_count ? (const float (*)[4])m->bones[0] : 0;
            for (int c = 0; c < 3; c++) q[c] = b ? b[2][c] * p[2] + b[3][c] : p[c];
            for (int c = 0; c < 3; c++) end[e][c] = m->world[0][c] * q[0] + m->world[1][c] * q[1] + m->world[2][c] * q[2] + m->world[3][c];
        }
        for (int c = 0; c < 3; c++) { along[c] = end[1][c] - end[0][c]; size += along[c] * along[c]; }
        size = sqrtf(size); if (size < 0.01f) continue;
        float reach = all[k].reach * size / (all[k].to - all[k].from);        /* it can grow out of the hand */
        long_ = 0; for (int c = 0; c < 3; c++) { sight[c] = eye[c] - (end[0][c] + end[1][c]) / 2; long_ += sight[c] * sight[c]; }
        long_ = sqrtf(long_); if (long_ < 0.3f) continue;
        for (int c = 0; c < 3; c++) { sight[c] /= long_; for (int e = 0; e < 2; e++) end[e][c] += sight[c] * 0.1f; }       /* before the blade, not in it */
        side[0] = along[1] * sight[2] - along[2] * sight[1]; side[1] = along[2] * sight[0] - along[0] * sight[2]; side[2] = along[0] * sight[1] - along[1] * sight[0];
        long_ = sqrtf(side[0] * side[0] + side[1] * side[1] + side[2] * side[2]);
        if (long_ < 1e-4f) continue;        /* straight at the camera, for one picture */
        for (int c = 0; c < 3; c++) side[c] /= long_;
        float on[3] = {sight[1] * side[2] - sight[2] * side[1], sight[2] * side[0] - sight[0] * side[2], sight[0] * side[1] - sight[1] * side[0]};       /* along the blade as the camera sees it */
        float row[4][3]; static const float v[4] = {0, 0.5f, 0.5f, 1};
        for (int c = 0; c < 3; c++) { row[0][c] = end[0][c] - on[c] * reach; row[1][c] = end[0][c]; row[2][c] = end[1][c]; row[3][c] = end[1][c] + on[c] * reach; }
        for (int part = 0; part < 3; part++) {
            SpriteVertex q[4]; memset(q, 0, sizeof q);
            for (int j = 0; j < 4; j++) {
                int far = j == 1 || j == 2, right = j >= 2;
                for (int c = 0; c < 3; c++) q[j].pos[c] = row[part + far][c] + side[c] * (right ? reach : -reach);
                q[j].uv[0] = right; q[j].uv[1] = v[part + far];
                q[j].color[0] = q[j].color[1] = q[j].color[2] = 255; q[j].color[3] = 255 * fminf(m->materials[0].color[3], 1);
            }
            sprite_pixels(0, glow[k], SIDE, SIDE, 0x3300, 5, 2, q);
        }
    }
}
