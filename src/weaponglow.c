/* With HDR on, light around weapons that are made of light or ice. The game's own model is drawn as ever; a soft shape as long as its blade, turned to the camera, adds light over it. One small picture and
   a few quads a weapon, so it costs next to nothing. */
#include "assets.h"
#include "scene.h"
#include <math.h>
#include <string.h>

enum { SIDE = 64 };
/* Where the light's outline is, from the handle to the point: along the model's z, and how far to the sides; its colour; how much of the light sits in the blade itself, and how wide that is there; and how much is around it. */
static const struct { const char* name; int rows, steps; float outline[6][2], color[3], core, thin, around; } all[] = {
    {"light_saber", 5, 4, {{0.31f, 0.10f}, {0.452f, 0.205f}, {0.605f, 0.155f}, {1.195f, 0.095f}, {1.305f, 0.05f}}, {0.45f, 0.25f, 1}, 0.22f, 0.22f, 0.24f},      /* Cyrax's Pulse Blade: round, widest over the handle, pointed. Its edge is at 0.36 of the picture all the way */
    {"ice_sword", 2, 1, {{0.2f, 0.27f}, {1.12f, 0.27f}}, {0.30f, 0.68f, 1}, 0.12f, 0.3f, 0.30f},        /* Sub-Zero's Kori Blade */
    {"ice_dagger", 2, 1, {{0.12f, 0.17f}, {0.64f, 0.17f}}, {0.30f, 0.68f, 1}, 0.12f, 0.3f, 0.32f}};     /* Frost's */
enum { KINDS = sizeof all / sizeof *all };
static unsigned char glow[KINDS][SIDE * SIDE * 4];

int weapon_glow(const char* name) { for (int i = 0; i < KINDS; i++) if (!strcmp(name, all[i].name)) return i + 1; return 0; }

static float smooth(float from, float to, float x) { x = (x - from) / (to - from); x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
static void make_picture(int k) {
    for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) {
        float dx = (x + 0.5f) / SIDE * 2 - 1, dy = (y + 0.5f) / SIDE * 2 - 1, r = sqrtf(dx * dx + dy * dy), left = r < 1 ? 1 - r : 0;
        float core = all[k].core * expf(-r * r / (all[k].thin * all[k].thin)), around = all[k].around * left * left * left + (k ? 0 : 0.1f * (1 - smooth(0.34f, 0.56f, r))), much = fminf(core + around, 1);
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
        int last = all[k].rows - 1; float from = all[k].outline[0][0], length = all[k].outline[last][0] - from;
        float end[2][3], along[3], sight[3], side[3], long_, size = 0;
        for (int e = 0; e < 2; e++) {
            float p[3] = {0, 0, all[k].outline[e ? last : 0][0]}, q[3];
            const float (*b)[4] = m->bones && m->bone_count ? (const float (*)[4])m->bones[0] : 0;
            for (int c = 0; c < 3; c++) q[c] = b ? b[2][c] * p[2] + b[3][c] : p[c];
            for (int c = 0; c < 3; c++) end[e][c] = m->world[0][c] * q[0] + m->world[1][c] * q[1] + m->world[2][c] * q[2] + m->world[3][c];
        }
        for (int c = 0; c < 3; c++) { along[c] = end[1][c] - end[0][c]; size += along[c] * along[c]; }
        size = sqrtf(size); if (size < 0.01f) continue;
        size /= length;        /* it can grow out of the hand */
        long_ = 0; for (int c = 0; c < 3; c++) { sight[c] = eye[c] - (end[0][c] + end[1][c]) / 2; long_ += sight[c] * sight[c]; }
        long_ = sqrtf(long_); if (long_ < 0.3f) continue;
        for (int c = 0; c < 3; c++) { sight[c] /= long_; for (int e = 0; e < 2; e++) end[e][c] += sight[c] * 0.1f; }       /* before the blade, not in it */
        side[0] = along[1] * sight[2] - along[2] * sight[1]; side[1] = along[2] * sight[0] - along[0] * sight[2]; side[2] = along[0] * sight[1] - along[1] * sight[0];
        long_ = sqrtf(side[0] * side[0] + side[1] * side[1] + side[2] * side[2]);
        if (long_ < 1e-4f) continue;        /* straight at the camera, for one picture */
        for (int c = 0; c < 3; c++) side[c] /= long_;
        float on[3] = {sight[1] * side[2] - sight[2] * side[1], sight[2] * side[0] - sight[0] * side[2], sight[0] * side[1] - sight[1] * side[0]};       /* along the blade as the camera sees it */
        float before[3], wide = 0, v = 0;        /* the row before this one: its middle, how far to the sides, and where in the picture */
        for (int r = -1; r <= last * all[k].steps + 1; r++) {        /* a row on each side of the ends rounds them off */
            int at = r < 0 ? 0 : r > last * all[k].steps ? last * all[k].steps : r, of = at / all[k].steps; if (of == last) of--;
            float t = at / (float)all[k].steps - of, z = all[k].outline[of][0] + (all[k].outline[of + 1][0] - all[k].outline[of][0]) * t;
            float w = (all[k].outline[of][1] + (all[k].outline[of + 1][1] - all[k].outline[of][1]) * t) * size, past = r == at ? 0 : r < 0 ? -w : w, here[3], v2 = r == at ? 0.5f : r < 0 ? 0 : 1;
            for (int c = 0; c < 3; c++) here[c] = end[0][c] + along[c] * (z - from) / length + on[c] * past;
            for (int half = 0; r >= 0 && half < 2; half++) {        /* in two halves, so that both sides are the same where it narrows */
                SpriteVertex q[4]; memset(q, 0, sizeof q);
                for (int j = 0; j < 4; j++) {
                    int far = j == 1 || j == 2, u = half + (j >= 2);        /* 0, 1 in the middle, 2 */
                    for (int c = 0; c < 3; c++) q[j].pos[c] = (far ? here : before)[c] + side[c] * (far ? w : wide) * (u - 1);
                    q[j].uv[0] = u * 0.5f; q[j].uv[1] = far ? v2 : v;
                    q[j].color[0] = q[j].color[1] = q[j].color[2] = 255; q[j].color[3] = 255 * fminf(m->materials[0].color[3], 1);
                }
                sprite_pixels(0, glow[k], SIDE, SIDE, 0x3300, 5, 2, q);
            }
            memcpy(before, here, sizeof before); wide = w; v = v2;
        }
    }
}

/* Ermac's eyes: the game has a faint green spark on each, and wherever it draws one, a strong green light goes over it. */
void ermac_eye(const SpriteVertex spark[4], const float right[3], const float up[3], const float eye[3]) {
    static unsigned char light[SIDE * SIDE * 4];
    if (!renderer_glows()) return;
    if (!light[(SIDE / 2 * SIDE + SIDE / 2) * 4 + 3]) for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) {
        float dx = (x + 0.5f) / SIDE * 2 - 1, dy = (y + 0.5f) / SIDE * 2 - 1, r = sqrtf(dx * dx + dy * dy), left = r < 1 ? 1 - r : 0, core = expf(-r * r / 0.011f);
        unsigned char* p = &light[(y * SIDE + x) * 4];
        p[0] = 255 * (0.08f + 0.5f * core); p[1] = 255; p[2] = 255 * (0.36f + 0.4f * core); p[3] = 255 * fminf(core + 0.27f * left * left, 1) + 0.5f;
    }
    float middle[3], out[3], far = 0, size = 0; SpriteVertex q[4]; memset(q, 0, sizeof q);
    for (int c = 0; c < 3; c++) { middle[c] = (spark[0].pos[c] + spark[2].pos[c]) / 2; out[c] = eye[c] - middle[c]; far += out[c] * out[c]; float d = spark[3].pos[c] - spark[0].pos[c]; size += d * d; }
    far = sqrtf(far); size = sqrtf(size); if (far < 0.3f) return;        /* the spark is 0.1 wide on a fighter of full size */
    for (int j = 0; j < 4; j++) {
        float x = j < 2 ? -1 : 1, y = j == 0 || j == 3 ? 1 : -1;
        for (int c = 0; c < 3; c++) q[j].pos[c] = middle[c] + (right[c] * x * 1.3f + up[c] * y * 0.95f + out[c] / far * 0.5f) * size;
        q[j].uv[0] = (x + 1) / 2; q[j].uv[1] = (1 - y) / 2; q[j].color[0] = q[j].color[1] = q[j].color[2] = q[j].color[3] = 255;
    }
    sprite_pixels(0, light, SIDE, SIDE, 0x3300, 5, 2, q);
}
