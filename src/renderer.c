/* Draws a scene with SDL3's GPU interface (Metal here, Direct3D or Vulkan on
   Windows, Vulkan on Android). The look follows the game's own skin shading: light is worked out
   at each vertex, and the highlight is a round spot looked up from the
   direction halfway between the light and the camera, masked by the gloss
   map stored in the texture's alpha. */
#include <SDL3/SDL.h>
#ifdef __ANDROID__
#include "android_host.h"
#endif
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host_data.h"
#include "savefile.h"
#include "scene.h"
#include "rewind.h"
#include "snapshot.h"
#include "movies.h"
#include "touch.h"
#include "version.h"
#include "shaders/built.h"
#ifdef _WIN32
#include "windows_host.h"
#endif

typedef struct VertexFrame {
    float view_projection[4][4], world[4][4];
    float light_dir[2][4], light_color[2][4];
    float half_right[4], half_up[4], ambient[4], point_at[2][4], point_color[2][4], eye[4];
} VertexFrame;

typedef struct SceneryFrame { float view_projection[4][4], world[4][4], color[4], ambient[4], slide[4], fog[4], fog_range[4], point_at[2][4], point_color[2][4], lamp_dir[4], lamp_color[4], half_right[4], half_up[4], shine[4], opening[4], seen_from[4]; float second[4], lamp2_dir[4], lamp2_color[4], lantern[6][4], lantern_color[6][4], pane[4], window[4], wet[4], eye[4], lava[4]; } SceneryFrame;

typedef struct Surface { float color[4], ambient[4], shine[4], mirrors[4], eyes[4], gaze[4], glare[4], slide[4], around[4], face[4], lamp_at[2][4], lamp_shade[2][4], burn[4]; } Surface;

typedef struct Box { float low[3], high[3]; } Box;
typedef struct ModelBuffers { Box *boxes, *level; /* round each piece, and round its parts that lie flat enough for puddles; as long as nothing was resent */ SDL_GPUBuffer *vertices, *indices; int *textures, *shadows; /* places in known */ const unsigned char **pictures, **shadow_pictures; const NativeMesh* of; const void* made_from; Uint64 print; size_t bytes; int materials; char stale, resent /* since it was made */, *full, *full_pictures, *lies; float chin; /* print: what it is made of; pieces painted at full strength, and materials whose picture has no hole; pieces that lie flat; how high a fighter's head begins, before any bone moves it */ } ModelBuffers;

static SDL_GPUTexture* make_texture(const unsigned char* pixels, int w, int h);
static SDL_GPUTexture* make_low(void);
static SDL_Window* window;
static SDL_GPUDevice* gpu;
static int hdr;             /* the picture has room for light brighter than white, see shaders.glsl; each kind of picture has its own pipelines */
int renderer_glows(void) { return hdr; }
static SDL_GPUGraphicsPipeline *skin_pipelines[2], *burn_pipelines[2];
static SDL_GPUTexture *target, *resolved, *depth;
static SDL_GPUTexture *mirror_target, *mirrored, *mirror_depth, *dull, *rings, *nothing, *low_ground;       /* what wet ground reflects; the last: for ground that is dry */
static void forget_mirror(void);
static int upside_down;         /* while that is drawn */
static SDL_GPUTexture *lava_map, *heat;       /* the last: how much each part of the picture shimmers in the hot air over it */
static float air[4];        /* whether any does, and how: see shaken() in shaders.glsl */
static SDL_GPUSampleCount smoothing = SDL_GPU_SAMPLECOUNT_4;        /* of edges */
static float slanted = 8;       /* how carefully pictures on slanted ground are looked up */
void renderer_light(void) { smoothing = SDL_GPU_SAMPLECOUNT_2; slanted = 2; }
#define FINE (hdr ? SDL_GPU_TEXTUREFORMAT_R16G16B16A16_UNORM : SDL_GPU_TEXTUREFORMAT_R10G10B10A2_UNORM)     /* with 8 bits, a dark arena shows coloured bands; the screen gets it with the last step mixed */
static SDL_GPUSampler *sampler, *mirror_sampler;
static SDL_GPUSampler* samplers[16];    /* by wrap mode */
static SDL_GPUGraphicsPipeline* glow_pipelines[2];
static SDL_GPUGraphicsPipeline* clear_pipelines[2][2][2];     /* see-through models lit like fighters: added or mixed, hiding what is behind or not */
static SDL_GPUShader *scenery_vertex, *scenery_fragments[2][5], *solid_fragments[2][5];       /* without and with HDR; and how much they can do */
enum { PLAIN, LIT, WET, HOT, ALL, SIZES };       /* see shaders.glsl */
static float baked = 1;      /* for tests: how much of the painted light to keep */
static float part_asked = 1;
static int width, height, asked_w, asked_h;      /* the picture's size, and the one it was asked for at 16:9 */

#ifdef _WIN32
#define SHADERS (SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXBC)
#elif defined(__ANDROID__)
#define SHADERS SDL_GPU_SHADERFORMAT_SPIRV
#else
#define SHADERS SDL_GPU_SHADERFORMAT_MSL
#endif

/* The system can take the graphics card away from a program: its driver starts again, or its memory is full. Nothing can be drawn from then
   on and SDL hands out no more memory to write to, so the game says what happened and closes. */
static int lost_before_vulkan(void);
static void say_lost(void) {
    char why[600], text[1200]; const char* log = 0;
    SDL_strlcpy(why, SDL_GetError(), sizeof why);
    fprintf(stderr, "the graphics card is gone: %s\n", why); fflush(stderr);
#ifdef _WIN32
    log = windows_log();
#endif
    const int other = lost_before_vulkan();
    SDL_snprintf(text, sizeof text, "The graphics card stopped working, so the game has to close. Your last save is safe.\n\n"
        "This can happen when the card's memory is full or when its driver starts again. Close other programs that use the graphics card, update its driver and try again.%s%s%s%s\n\n%s",
        other ? "\n\nThe next start uses Vulkan, another way to reach the card. You can change that in Game Options, Video." : "",
        log ? "\n\nIf it keeps happening, please send us the file " : "", log ? log : "", log ? " from the game's folder." : "", SDL_strstr(why, "(0x") ? SDL_strstr(why, "(0x") : why);      /* only the number: Windows writes the rest in its own language and letters */
    SDL_QuitSubSystem(SDL_INIT_AUDIO);      /* or the last sounds go on behind the message */
    if (window && !(SDL_GetWindowFlags(window) & SDL_WINDOW_HIDDEN)) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Mortal Kombat: Deception", text, window);
}
static void card_lost(void) { say_lost(); exit(1); }
static int is_lost(void) {      /* by the last error: removed, hung, reset or a fault inside the driver */
    static const char* const signs[] = {"887A0005", "887A0006", "887A0007", "887A0020", "VK_ERROR_DEVICE_LOST"};
    for (size_t i = 0; i < SDL_arraysize(signs); i++) if (SDL_strcasestr(SDL_GetError(), signs[i])) return 1;
    return 0;
}
/* SDL itself stops at an address of 0 when the card goes away in the middle of a picture. Then the program's last act is to say so. */
void renderer_stopped(void) { if (is_lost()) say_lost(); }
static int fail(const char* what) { fprintf(stderr, "%s: %s\n", what, SDL_GetError()); if (is_lost()) card_lost(); return 0; }
static SDL_GPUCommandBuffer* commands(void) { SDL_GPUCommandBuffer* c = SDL_AcquireGPUCommandBuffer(gpu); if (c == 0) card_lost(); return c; }
static void submit(SDL_GPUCommandBuffer* c) { if (!SDL_SubmitGPUCommandBuffer(c) && is_lost()) card_lost(); }
static void* to_write(SDL_GPUTransferBuffer* b, bool cycle) { void* p = SDL_MapGPUTransferBuffer(gpu, b, cycle); if (p == 0) card_lost(); return p; }

/* shaders/shaders.glsl has them all; tools/shaders.py writes built.h from it. */
static SDL_GPUShader* shader(const char* name, SDL_GPUShaderStage stage, int uniforms, int samplers) {
    SDL_GPUShaderCreateInfo info = {0};
    SDL_GPUShader* made;
    void* compiled = 0;
    int i = 0;
    while (strcmp(built_shaders[i].name, name)) i++;
    info.stage = stage; info.num_uniform_buffers = uniforms; info.num_samplers = samplers;
#ifdef _WIN32
    if (SDL_GetGPUShaderFormats(gpu) & SDL_GPU_SHADERFORMAT_SPIRV) {
        info.format = SDL_GPU_SHADERFORMAT_SPIRV; info.entrypoint = "main";
        info.code = (const Uint8*)built_shaders[i].spirv; info.code_size = built_shaders[i].spirv_size;
    } else {
        info.format = SDL_GPU_SHADERFORMAT_DXBC; info.entrypoint = "main";
        info.code = compiled = windows_compile(built_shaders[i].text, built_shaders[i].text_size - 1, name, stage == SDL_GPU_SHADERSTAGE_VERTEX ? "vs_5_1" : "ps_5_1", &info.code_size);
        if (compiled == 0) return 0;
    }
#elif defined(__ANDROID__)
    info.format = SDL_GPU_SHADERFORMAT_SPIRV; info.entrypoint = "main";
    info.code = (const Uint8*)built_shaders[i].spirv; info.code_size = built_shaders[i].spirv_size;
#else
    info.format = SDL_GPU_SHADERFORMAT_MSL; info.entrypoint = "main0";
    info.code = (const Uint8*)built_shaders[i].text; info.code_size = built_shaders[i].text_size;
#endif
    made = SDL_CreateGPUShader(gpu, &info);
    free(compiled);
    return made;
}

/* What lies nearer or farther than the picture reaches is cut away. The backdrop, and what covers all, must not be. Most chips can
   leave the cutting out; those in Android devices often cannot, so there the depth is made to fit instead. */
#ifdef __ANDROID__
enum { UNCUT = 0 };
static void fit_depth(float vp[4][4], float depth) { for (int i = 0; i < 4; i++) vp[i][2] = vp[i][3] * depth; }
#else
enum { UNCUT = 1 };
#define fit_depth(vp, depth) ((void)0)
#endif

/* The engine's blend codes, 1 zero to 10 inverse destination colour. */
static SDL_GPUBlendFactor blend_factor(int code) {
    static const SDL_GPUBlendFactor f[] = {SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDFACTOR_ZERO, SDL_GPU_BLENDFACTOR_ONE,
        SDL_GPU_BLENDFACTOR_SRC_COLOR, SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR, SDL_GPU_BLENDFACTOR_SRC_ALPHA,
        SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_GPU_BLENDFACTOR_DST_ALPHA, SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_ALPHA,
        SDL_GPU_BLENDFACTOR_DST_COLOR, SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_COLOR};
    return f[code > 0 && code < 11 ? code : 0];
}

enum { SOLID, MIXED, ADDED, ADDED_WHOLE };
static int blend_kind(int from, int to) { return to == 2 && from == 5 ? ADDED : to == 2 && from == 2 ? ADDED_WHOLE : MIXED; }
/* How a picture's alpha is kept: with HDR it is light, which comes with what is added and goes behind what covers it. The
   shaders for added things have done the multiplying already. */
static void set_blend(SDL_GPUColorTargetBlendState* b, int from, int to) {
    int kind = blend_kind(from, to);
    b->enable_blend = true; b->color_blend_op = b->alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    b->src_color_blendfactor = blend_factor(from); b->dst_color_blendfactor = blend_factor(to);
    b->src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO; b->dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    if (hdr && kind == MIXED && to == 6) { b->src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_CONSTANT_COLOR; b->dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA; }     /* glare() */
    if (hdr && kind != MIXED) b->src_color_blendfactor = b->src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
}

/* What is mixed with what is behind it gives no light, unless it is a flame. Its alpha is needed for the mixing, so the light goes here. */
static void glare(SDL_GPURenderPass* pass, float much) { SDL_SetGPUBlendConstants(pass, (SDL_FColor){0, 0, 0, much / 16}); }

/* One pipeline for each combination of settings the scenery uses, made when first needed. */
static int soft_turn;       /* only the soft edges of leaves and the like, which hide nothing: see cut_picture() */
static SDL_GPUGraphicsPipeline* scenery_pipeline(const SceneModel* m, int solid, int does) {
    static struct { int key; SDL_GPUGraphicsPipeline* pipeline; } made[256];
    static int count;
    int from = m->blend_from ? m->blend_from : 5, to = m->blend_to ? m->blend_to : 6;
    int both = m->two_sided || upside_down;       /* roofs have nothing below, and one must not see through them in a puddle */
    int key = from | to << 4 | both << 8 | (m->no_depth_test != 0) << 9 | (m->no_depth_write != 0) << 10 | solid << 11 | (m->sky == 2) << 12 | hdr << 13 | soft_turn << 14 | does << 15;
    SDL_GPUGraphicsPipelineCreateInfo p = {0};
    SDL_GPUColorTargetDescription color = {0};
    SDL_GPUVertexBufferDescription buffer = {0, sizeof(NativeVertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
    SDL_GPUVertexAttribute attributes[] = {
        {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(NativeVertex, pos)},
        {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(NativeVertex, uv)},
        {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(NativeVertex, uv2)},
        {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(NativeVertex, color)},
        {4, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(NativeVertex, normal)},
    };
    for (int i = 0; i < count; i++) if (made[i].key == key) return made[i].pipeline;
    if (count == 256) return made[0].pipeline;
    p.vertex_shader = scenery_vertex; p.fragment_shader = solid ? solid_fragments[hdr][does] : scenery_fragments[hdr && blend_kind(from, to) != MIXED][does];
    p.vertex_input_state.vertex_buffer_descriptions = &buffer;
    p.vertex_input_state.num_vertex_buffers = 1;
    p.vertex_input_state.vertex_attributes = attributes;
    p.vertex_input_state.num_vertex_attributes = 5;
    p.multisample_state.sample_count = smoothing;
    p.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    p.depth_stencil_state.enable_depth_test = !m->no_depth_test;
    p.depth_stencil_state.enable_depth_write = !m->no_depth_write && !soft_turn;
    p.rasterizer_state.enable_depth_clip = !UNCUT || m->sky != 2;
    p.rasterizer_state.cull_mode = both ? SDL_GPU_CULLMODE_NONE : SDL_GPU_CULLMODE_BACK;
    p.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
    color.format = FINE;
    set_blend(&color.blend_state, from, to); color.blend_state.enable_blend = !solid;
    p.target_info.color_target_descriptions = &color;
    p.target_info.num_color_targets = 1;
    p.target_info.depth_stencil_format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
    p.target_info.has_depth_stencil_target = true;
    made[count].key = key;
    made[count].pipeline = SDL_CreateGPUGraphicsPipeline(gpu, &p);
    if (made[count].pipeline == 0) fail("scenery pipeline");
    return made[count++].pipeline;
}

/* The same pieces for their depth alone. */
static SDL_GPUGraphicsPipeline* depth_pipeline(int both) {
    static SDL_GPUGraphicsPipeline* made[2][2];
    if (made[hdr][both]) return made[hdr][both];
    SDL_GPUGraphicsPipelineCreateInfo p = {0}; SDL_GPUColorTargetDescription color = {0};
    SDL_GPUVertexBufferDescription buffer = {0, sizeof(NativeVertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
    SDL_GPUVertexAttribute attributes[] = {
        {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(NativeVertex, pos)}, {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(NativeVertex, uv)},
        {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(NativeVertex, uv2)}, {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(NativeVertex, color)},
        {4, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(NativeVertex, normal)},
    };
    p.vertex_shader = scenery_vertex; p.fragment_shader = shader("outline_fragment", SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 0);
    p.vertex_input_state.vertex_buffer_descriptions = &buffer; p.vertex_input_state.num_vertex_buffers = 1;
    p.vertex_input_state.vertex_attributes = attributes; p.vertex_input_state.num_vertex_attributes = 5;
    p.multisample_state.sample_count = smoothing;
    p.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL; p.depth_stencil_state.enable_depth_test = p.depth_stencil_state.enable_depth_write = true;
    p.rasterizer_state.enable_depth_clip = true; p.rasterizer_state.cull_mode = both ? SDL_GPU_CULLMODE_NONE : SDL_GPU_CULLMODE_BACK; p.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
    color.format = FINE; color.blend_state.enable_color_write_mask = true;       /* and no colour at all */
    p.target_info.color_target_descriptions = &color; p.target_info.num_color_targets = 1;
    p.target_info.depth_stencil_format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT; p.target_info.has_depth_stencil_target = true;
    made[hdr][both] = SDL_CreateGPUGraphicsPipeline(gpu, &p);
    if (made[hdr][both] == 0) fail("depth pipeline");
    SDL_ReleaseGPUShader(gpu, p.fragment_shader);
    return made[hdr][both];
}

/* Wrap modes sit in the texture's flags: 1 repeat, 2 mirror, 3 clamp, for each direction. */
static SDL_GPUSampler* sampler_for(int flags) {
    int u = (flags >> 8) & 3, v = (flags >> 12) & 3;
    static const SDL_GPUSamplerAddressMode mode[4] = {SDL_GPU_SAMPLERADDRESSMODE_REPEAT, SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
        SDL_GPU_SAMPLERADDRESSMODE_MIRRORED_REPEAT, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE};
    SDL_GPUSampler** s = &samplers[u | v << 2];
    if (*s == 0) {
        SDL_GPUSamplerCreateInfo info = {0};
        info.min_filter = info.mag_filter = SDL_GPU_FILTER_LINEAR;
        info.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
        info.max_lod = 16; info.enable_anisotropy = true; info.max_anisotropy = slanted;
        info.address_mode_u = mode[u]; info.address_mode_v = mode[v];
        *s = SDL_CreateGPUSampler(gpu, &info);
    }
    return *s;
}

/* ---- the fighters' shadows ---- */

#define OUTLINE 256                 /* as large as the original draws it; it halves it then */
#define SOFT 256                    /* soft_fragment counts on both being 256 */
#define SHADOW_REACH 1.7f           /* how far around the fighter's middle the lamp looks */
#define SHADOW_ORDER 0xC            /* after the ground, before the rest of the scenery */
static SDL_GPUGraphicsPipeline *outline_pipeline, *soft_pipeline, *floor_pipelines[2];
static SDL_GPUTexture *outline_target, *outline, *softened, *shadow_maps[STAGE_FIGHTERS];

static int start_shadows(const SDL_GPUGraphicsPipelineCreateInfo* fighter) {
    SDL_GPUGraphicsPipelineCreateInfo p = *fighter;     /* the same vertices as the fighters */
    SDL_GPUColorTargetDescription color = {0};
    SDL_GPUTextureCreateInfo t = {0};
    t.format = color.format = SDL_GPU_TEXTUREFORMAT_R8_UNORM;
    t.width = t.height = OUTLINE; t.layer_count_or_depth = 1; t.num_levels = 1;
    t.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET; t.sample_count = smoothing;
    outline_target = SDL_CreateGPUTexture(gpu, &t);
    t.usage |= SDL_GPU_TEXTUREUSAGE_SAMPLER; t.sample_count = SDL_GPU_SAMPLECOUNT_1;
    outline = SDL_CreateGPUTexture(gpu, &t);
    t.width = t.height = SOFT; softened = SDL_CreateGPUTexture(gpu, &t);
    for (int i = 0; i < STAGE_FIGHTERS; i++) if ((shadow_maps[i] = SDL_CreateGPUTexture(gpu, &t)) == 0) return 0;

    p.vertex_shader = shader("outline_vertex", SDL_GPU_SHADERSTAGE_VERTEX, 4, 0);
    p.fragment_shader = shader("outline_fragment", SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 0);
    if (!p.vertex_shader || !p.fragment_shader) return 0;
    p.depth_stencil_state.enable_depth_test = p.depth_stencil_state.enable_depth_write = false;
    p.rasterizer_state.enable_depth_clip = !UNCUT;
    p.target_info.color_target_descriptions = &color;
    p.target_info.has_depth_stencil_target = false;
    outline_pipeline = SDL_CreateGPUGraphicsPipeline(gpu, &p);

    p.vertex_input_state = (SDL_GPUVertexInputState){0};
    p.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
    p.vertex_shader = shader("soft_vertex", SDL_GPU_SHADERSTAGE_VERTEX, 0, 0);
    p.fragment_shader = shader("soft_fragment", SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 1);
    if (!p.vertex_shader || !p.fragment_shader) return 0;
    soft_pipeline = SDL_CreateGPUGraphicsPipeline(gpu, &p);

    return outline_pipeline && soft_pipeline && outline_target && outline && softened;
}

static void middle(SDL_GPURenderPass* pass);
/* ---- the shadows of Konquest's townspeople: flat copies of them on the ground, the same darkness where parts overlap ---- */

static SDL_GPUTexture *surface(SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, int samples), *marks_target, *marks, *marks_blurred;
static SDL_GPUGraphicsPipeline *marks_pipeline, *ground_pipelines[2], *blur_pipeline;
static SDL_GPUGraphicsPipelineCreateInfo like_fighter;
static SDL_GPUVertexBufferDescription fighter_buffer;
static SDL_GPUVertexAttribute fighter_attributes[8];

static float marks_part = 1; static int marks_soft;     /* how large the picture of the shadows is next to the whole one */
static void middle_part(SDL_GPURenderPass* pass, float part);
static int start_marks(void) {
    SDL_GPUGraphicsPipelineCreateInfo p = like_fighter;
    SDL_GPUColorTargetDescription color = {SDL_GPU_TEXTUREFORMAT_R8_UNORM};
    if (marks_pipeline && marks) return 1;
    if (marks_pipeline) goto surfaces;
    p.vertex_input_state.vertex_buffer_descriptions = &fighter_buffer; p.vertex_input_state.vertex_attributes = fighter_attributes;
    p.vertex_shader = shader("outline_vertex", SDL_GPU_SHADERSTAGE_VERTEX, 4, 0);
    p.fragment_shader = shader("outline_fragment", SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 0);
    if (!p.vertex_shader || !p.fragment_shader) return 0;
    p.depth_stencil_state.enable_depth_test = p.depth_stencil_state.enable_depth_write = false;
    p.rasterizer_state.enable_depth_clip = !UNCUT;
    color.blend_state.enable_blend = true;  color.blend_state.color_blend_op = color.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    color.blend_state.src_color_blendfactor = color.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_CONSTANT_COLOR;
    color.blend_state.dst_color_blendfactor = color.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    p.target_info.color_target_descriptions = &color; p.target_info.has_depth_stencil_target = false;
    marks_pipeline = SDL_CreateGPUGraphicsPipeline(gpu, &p);

surfaces:
    /* Soft shadows on a large picture need half its lines; hard ones need them all. */
    marks_part = marks_soft && height > 1200 ? 0.5f : 1;
    int w = width, h = height; width = (int)ceilf(w * marks_part); height = (int)ceilf(h * marks_part);
    marks_target = surface(SDL_GPU_TEXTUREFORMAT_R8_UNORM, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, 4);
    marks = surface(SDL_GPU_TEXTUREFORMAT_R8_UNORM, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, 1);
    marks_blurred = marks_soft ? surface(SDL_GPU_TEXTUREFORMAT_R8_UNORM, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, 1) : 0;
    width = w; height = h;
    return marks_pipeline && marks_target && marks && (!marks_soft || marks_blurred);
}

static SDL_GPUTexture* surface(SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, int samples) {
    SDL_GPUTextureCreateInfo info = {0};
    info.format = format; info.usage = usage;
    info.width = width; info.height = height;
    info.layer_count_or_depth = 1; info.num_levels = 1;
    info.sample_count = samples == 4 ? smoothing : SDL_GPU_SAMPLECOUNT_1;
    return SDL_CreateGPUTexture(gpu, &info);
}

/* The surfaces of the picture and what draws the fighters into them, for a picture with or without HDR. */
static int start_picture(void) {
    SDL_GPUGraphicsPipelineCreateInfo p = like_fighter;
    SDL_GPUColorTargetDescription color = {0};
    forget_mirror();       /* its colours are the picture's */
    if (heat) SDL_ReleaseGPUTexture(gpu, heat);
    heat = 0;
    if (target) SDL_ReleaseGPUTexture(gpu, target);
    if (resolved) SDL_ReleaseGPUTexture(gpu, resolved);
    target = surface(FINE, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, 4);
    resolved = surface(FINE, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, 1);
    if (!target || !resolved) return fail("render surfaces");
    if (skin_pipelines[hdr]) return 1;
    p.vertex_input_state.vertex_buffer_descriptions = &fighter_buffer; p.vertex_input_state.vertex_attributes = fighter_attributes;
    p.target_info.color_target_descriptions = &color;
    color.format = FINE;
    SDL_GPUShader* skin = shader("skin_vertex", SDL_GPU_SHADERSTAGE_VERTEX, 4, 0);
    SDL_GPUShader* plain = shader(hdr ? "skin_over_fragment" : "skin_fragment", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 2);
    SDL_GPUShader* glow = shader(hdr ? "skin_glow_fragment" : "skin_fragment", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 2);
    SDL_GPUShader* clear[2] = {shader(hdr ? "clear_glow_fragment" : "clear_fragment", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 2), shader("clear_fragment", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 2)};
    SDL_GPUShader* burn = shader(hdr ? "skin_over_burn_fragment" : "skin_burn_fragment", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 2);
    if (!skin || !plain || !glow || !burn || !clear[0] || !clear[1]) return fail("shaders");
    p.vertex_shader = skin; p.fragment_shader = plain;
    if ((skin_pipelines[hdr] = SDL_CreateGPUGraphicsPipeline(gpu, &p)) == 0) return fail("pipeline");
    p.fragment_shader = burn;
    if ((burn_pipelines[hdr] = SDL_CreateGPUGraphicsPipeline(gpu, &p)) == 0) return fail("burning pipeline");
    /* sword trails: added to what is behind them */
    p.depth_stencil_state.enable_depth_write = false; p.fragment_shader = glow;
    set_blend(&color.blend_state, 2, 2);
    if ((glow_pipelines[hdr] = SDL_CreateGPUGraphicsPipeline(gpu, &p)) == 0) return fail("glow pipeline");
    for (int mixed = 0; mixed < 2; mixed++) for (int hides = 0; hides < 2; hides++) {
        set_blend(&color.blend_state, 5, mixed ? 6 : 2);
        p.fragment_shader = clear[mixed]; p.depth_stencil_state.enable_depth_write = hides;
        if ((clear_pipelines[hdr][mixed][hides] = SDL_CreateGPUGraphicsPipeline(gpu, &p)) == 0) return fail("see-through pipeline");
    }
    SDL_ReleaseGPUShader(gpu, skin); SDL_ReleaseGPUShader(gpu, plain); SDL_ReleaseGPUShader(gpu, burn); SDL_ReleaseGPUShader(gpu, glow); SDL_ReleaseGPUShader(gpu, clear[0]); SDL_ReleaseGPUShader(gpu, clear[1]);

    /* shadows: a square with a picture of one on it, and those of Konquest's townspeople */
    p = like_fighter;
    p.vertex_input_state = (SDL_GPUVertexInputState){0};
    p.vertex_shader = shader("floor_vertex", SDL_GPU_SHADERSTAGE_VERTEX, 1, 0);
    p.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP;
    p.depth_stencil_state.enable_depth_write = false;
    p.target_info.color_target_descriptions = &color;
    set_blend(&color.blend_state, 1, 6);
    p.fragment_shader = shader("floor_fragment", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1);
    if (!p.vertex_shader || !p.fragment_shader) return fail("shaders");
    floor_pipelines[hdr] = SDL_CreateGPUGraphicsPipeline(gpu, &p);
    p.vertex_shader = shader("marks_vertex", SDL_GPU_SHADERSTAGE_VERTEX, 1, 0);
    p.fragment_shader = shader("marks_fragment", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1);
    if (!p.vertex_shader || !p.fragment_shader) return fail("shaders");
    ground_pipelines[hdr] = SDL_CreateGPUGraphicsPipeline(gpu, &p);
    SDL_GPUColorTargetDescription blurred = {SDL_GPU_TEXTUREFORMAT_R8_UNORM};
    p.target_info.color_target_descriptions = &blurred; p.target_info.has_depth_stencil_target = false; p.depth_stencil_state.enable_depth_test = false;
    p.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
    if (!blur_pipeline && !(blur_pipeline = SDL_CreateGPUGraphicsPipeline(gpu, &p))) return fail("soft shadows");
    return floor_pipelines[hdr] && ground_pipelines[hdr] ? 1 : fail("shadows");
}

#ifdef MKD_PHONE
static const SDL_WindowFlags WHOLE_SCREEN = SDL_WINDOW_FULLSCREEN;       /* without the clock and the battery on top */
#else
static const SDL_WindowFlags WHOLE_SCREEN = 0;
#endif
#if defined(MKD_PHONE) || defined(SDL_PLATFORM_TVOS)
enum { HAS_WINDOW = 0 };      /* these always have the whole screen */
#else
enum { HAS_WINDOW = 1 };
#endif
/* Full screen is always a window as large as the desktop, without a frame: SDL does that for a window that was given no
   screen mode of its own, so the screen never changes its mode. It belongs to this computer's screen and not to a profile, so it is kept in a
   file of its own, which is not shared with other devices, and an online match leaves it alone. */
static int whole;
static void whole_keep(int on) { if (whole != on) { whole = on; save_beside_write("window", &whole, sizeof whole); } }
int renderer_can_whole(void) { return HAS_WINDOW; }
int renderer_is_whole(void) { return whole; }
void renderer_whole(int on) {
    on = on != 0;
    if (!HAS_WINDOW || !window || on == whole) return;
    SDL_SetWindowFullscreenMode(window, 0);
    if (SDL_SetWindowFullscreen(window, on)) { whole_keep(on); fprintf(stderr, "full screen %s\n", on ? "on" : "off"); } else fprintf(stderr, "full screen: %s\n", SDL_GetError());
}
/* Alt and Enter, or F11; also when the player holds them longer. The Mac's green button and its menu do it without us, and count as well. */
int renderer_whole_event(const SDL_Event* e) {
    if (!HAS_WINDOW) return 0;
#ifdef SDL_PLATFORM_MACOS
    if (e->type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN || e->type == SDL_EVENT_WINDOW_LEAVE_FULLSCREEN) whole_keep(e->type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN);
#endif
    if (e->type != SDL_EVENT_KEY_DOWN) return 0;
    int enter = e->key.scancode == SDL_SCANCODE_RETURN || e->key.scancode == SDL_SCANCODE_KP_ENTER;
    if (e->key.scancode != SDL_SCANCODE_F11 && !(enter && e->key.mod & SDL_KMOD_ALT)) return 0;
    if (!e->key.repeat) renderer_whole(!whole);
    return 1;
}
/* Windows has two ways to the graphics card, Direct3D 12 and Vulkan. SDL's own choice is Direct3D 12. A player's PC with an AMD RX 570 crashed and froze
   with it and ran well with Vulkan, so the game takes Vulkan for AMD's cards of that kind (windows_old_amd). For all others it learns: a way that lost the card, or
   that never got to show pictures, is left alone from the next start on. What the player chooses in Video goes before that. It is kept for this
   computer, beside the window's. SDL_GPU_DRIVER goes before everything and changes nothing that is kept. */
#ifdef _WIN32
enum { DIRECT3D = 1, VULKAN, SEEN_WELL = 120 };
static const char* const ways[] = {0, "direct3d12", "vulkan"};
static struct { int chosen, avoid, trying; } way;        /* trying: the way of a start that has not shown SEEN_WELL pictures yet */
static int way_kept, way_now, way_itself;
static void way_keep(void) { if (way_kept) save_beside_write("graphics", &way, sizeof way); }
static void way_failed(int which) { way.avoid = which; if (way.chosen == which) way.chosen = 0; way.trying = 0; way_keep(); }
static void way_well(void) { if (way.trying) { way.trying = 0; way_keep(); } }
static int way_wanted(void) {
    size_t n = 0; int* was = save_beside_read("graphics", &n);
    if (was && n == sizeof way) memcpy(&way, was, sizeof way);
    SDL_free(was);
    if ((unsigned)way.chosen > VULKAN || (unsigned)way.avoid > VULKAN || (unsigned)way.trying > VULKAN) memset(&way, 0, sizeof way);
    if (way.trying) { fprintf(stderr, "the last start with %s showed no pictures\n", ways[way.trying]); way_failed(way.trying); }
    way_itself = way.avoid ? DIRECT3D + VULKAN - way.avoid : getenv("MKD_OLD_AMD") || windows_old_amd() ? VULKAN : DIRECT3D;
    return way.chosen ? way.chosen : way_itself;
}
int renderer_can_vulkan(void) { return way_kept; }
static int way_next(void) { return way.chosen ? way.chosen : way_itself; }
int renderer_vulkan(void) { return way_next() == VULKAN; }
void renderer_choose_vulkan(int on) { if (way_kept) { way.chosen = on < 0 ? 0 : on ? VULKAN : DIRECT3D; way_keep(); renderer_vulkan_line(); } }
const char* renderer_vulkan_line(void) { static char line[24]; SDL_strlcpy(line, way_next() == way_now ? "VULKAN" : "VULKAN, NEXT START", sizeof line); return line; }
/* The card went away: 1 when the next start goes the other way. With Vulkan, or where the player chose, nothing changes. */
static int lost_before_vulkan(void) { if (!way_kept || way_now != DIRECT3D || way.chosen) return 0; way_failed(DIRECT3D); return 1; }
#else
static int lost_before_vulkan(void) { return 0; }
int renderer_can_vulkan(void) { return 0; }
int renderer_vulkan(void) { return 0; }
const char* renderer_vulkan_line(void) { return "VULKAN"; }
void renderer_choose_vulkan(int on) {}
#endif
static int make_window(int kind) {
    window = SDL_CreateWindow("Mortal Kombat: Deception", 1280, 720,
                              SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (kind == 2 ? SDL_WINDOW_HIDDEN : 0) | WHOLE_SCREEN | (whole ? SDL_WINDOW_FULLSCREEN : 0));
    return window && SDL_ClaimWindowForGPUDevice(gpu, window);
}
/* The graphics card and, if asked, the window on it. On Windows the other way is taken where one is missing. */
static int reach_card(int kind) {
    const bool careful = getenv("MKD_GPU_DEBUG") != 0;
#ifdef _WIN32
    if (!getenv("SDL_GPU_DRIVER")) {
        way_kept = kind != 0;
        int first = way_wanted();
        for (int i = 0; i < 2; i++) {
            way_now = i ? DIRECT3D + VULKAN - first : first;
            if (way_kept) { way.trying = way_now; way_keep(); }
            if (!(getenv("MKD_WITHOUT") && !strcmp(getenv("MKD_WITHOUT"), ways[way_now])) && (gpu = SDL_CreateGPUDevice(SHADERS, careful, ways[way_now])) != 0 && (!kind || make_window(kind))) return 1;      /* MKD_WITHOUT: for tests, a way that is not there */
            fprintf(stderr, "%s cannot be used: %s\n", ways[way_now], SDL_GetError());
            if (window) SDL_DestroyWindow(window);
            if (gpu) SDL_DestroyGPUDevice(gpu);
            window = 0; gpu = 0;
            if (way.chosen == way_now) way.chosen = 0;
            way_itself = DIRECT3D + VULKAN - way_now;
        }
        way_well();
        return fail("graphics device");
    }
#endif
#ifdef __ANDROID__
    SDL_PropertiesID needs = SDL_CreateProperties();        /* and nothing else, as every feature asked for leaves out some devices */
    SDL_SetBooleanProperty(needs, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
    SDL_SetBooleanProperty(needs, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, careful);
    SDL_SetBooleanProperty(needs, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_CLIP_DISTANCE_BOOLEAN, false);
    SDL_SetBooleanProperty(needs, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_DEPTH_CLAMPING_BOOLEAN, false);
    SDL_SetBooleanProperty(needs, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_INDIRECT_DRAW_FIRST_INSTANCE_BOOLEAN, false);
    gpu = SDL_CreateGPUDeviceWithProperties(needs);
    SDL_DestroyProperties(needs);
#else
    gpu = SDL_CreateGPUDevice(SHADERS, careful, 0);
#endif
    if (gpu == 0) return fail("graphics device");
    return !kind || make_window(kind) || fail("window");
}
/* What a player's log should tell us first */
static void say_computer(void) {
    extern int online_version(void);
    SDL_PropertiesID about = SDL_GetGPUDeviceProperties(gpu); const SDL_DisplayMode* m = SDL_GetDesktopDisplayMode(SDL_GetDisplayForWindow(window));
    int across = 0, down = 0; SDL_GetWindowSizeInPixels(window, &across, &down);
    fprintf(stderr, "Mortal Kombat: Deception, Definitive Edition %s, online version %d, on %s\n", MKD_VERSION, online_version(), SDL_GetPlatform());
    fprintf(stderr, "graphics: %s, driver %s%s, through %s\n", SDL_GetStringProperty(about, SDL_PROP_GPU_DEVICE_NAME_STRING, "unknown"), SDL_HasProperty(about, SDL_PROP_GPU_DEVICE_DRIVER_NAME_STRING) ? SDL_GetStringProperty(about, SDL_PROP_GPU_DEVICE_DRIVER_NAME_STRING, "") : "",
        SDL_GetStringProperty(about, SDL_PROP_GPU_DEVICE_DRIVER_VERSION_STRING, "unknown"), SDL_GetGPUDeviceDriver(gpu));
    if (m) fprintf(stderr, "screen: %dx%d at %.0f Hz, scale %.2f, window %dx%d%s\n", (int)(m->w * m->pixel_density), (int)(m->h * m->pixel_density), m->refresh_rate, SDL_GetWindowDisplayScale(window), across, down, whole ? ", full screen" : "");
#ifdef _WIN32
    windows_say();
#endif
}
int renderer_start(int w, int h, int show_window) {
    SDL_GPUGraphicsPipelineCreateInfo p = {0};
    SDL_GPUVertexBufferDescription buffer = {0, sizeof(NativeVertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
    SDL_GPUVertexAttribute attributes[] = {
        {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(NativeVertex, pos)},
        {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(NativeVertex, normal)},
        {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(NativeVertex, uv)},
        {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(NativeVertex, color)},
        {4, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4, offsetof(NativeVertex, bone)},
        {5, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(NativeVertex, weight)},
        {6, 0, SDL_GPU_VERTEXELEMENTFORMAT_SHORT4_NORM, offsetof(NativeVertex, uv2)},             /* these two only for people who were made rounder, see between() in smooth.c */
        {7, 0, SDL_GPU_VERTEXELEMENTFORMAT_SHORT2_NORM, offsetof(NativeVertex, weight[2])},
    };
    SDL_GPUSamplerCreateInfo s = {0};

    width = asked_w = w; height = asked_h = h;
    if (getenv("MKD_BAKED")) baked = atof(getenv("MKD_BAKED"));
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) return fail("video");
    if (show_window) {
        size_t n = 0; int* was = HAS_WINDOW ? save_beside_read("window", &n) : 0;
        whole = was && n == sizeof *was && *was == 1; SDL_free(was);
    }
    if (show_window) portrait_begin();
    if (!reach_card(show_window)) return 0;
#ifdef __ANDROID__
    if (show_window) {
        /* Waiting for the screen would leave the graphics chip idle in between, which a phone takes for having time: it stays at a low clock, and the
           pictures stay late. So the newest one is always shown, and the game's own clock (see main.c) says when there is a next one. */
        extern int own_clock;
        if (!getenv("MKD_VSYNC") && SDL_WindowSupportsGPUPresentMode(gpu, window, SDL_GPU_PRESENTMODE_MAILBOX))
            android_sixty(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER, 0)),
            own_clock = SDL_SetGPUSwapchainParameters(gpu, window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, SDL_GPU_PRESENTMODE_MAILBOX);
    }
#endif
    if (show_window) say_computer();
    if (!SDL_GPUTextureSupportsSampleCount(gpu, SDL_GPU_TEXTUREFORMAT_R10G10B10A2_UNORM, smoothing)) smoothing = SDL_GPU_SAMPLECOUNT_4;       /* Apple's simulator has no 2 */
    depth = surface(SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, 4);
    if (!depth) return fail("render surfaces");

    s.min_filter = s.mag_filter = SDL_GPU_FILTER_LINEAR;
    s.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    s.max_lod = 16; s.enable_anisotropy = true; s.max_anisotropy = slanted;
    sampler = SDL_CreateGPUSampler(gpu, &s);
    s.enable_anisotropy = false; s.max_anisotropy = 0; s.address_mode_u = s.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    mirror_sampler = SDL_CreateGPUSampler(gpu, &s);

    p.vertex_input_state.vertex_buffer_descriptions = &buffer;
    p.vertex_input_state.num_vertex_buffers = 1;
    p.vertex_input_state.vertex_attributes = attributes;
    p.vertex_input_state.num_vertex_attributes = 8;
    p.multisample_state.sample_count = smoothing;
    p.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    p.depth_stencil_state.enable_depth_test = true;
    p.depth_stencil_state.enable_depth_write = true;
    p.rasterizer_state.enable_depth_clip = true;
    p.target_info.num_color_targets = 1;
    p.target_info.depth_stencil_format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
    p.target_info.has_depth_stencil_target = true;
    like_fighter = p; fighter_buffer = buffer; memcpy(fighter_attributes, attributes, sizeof fighter_attributes);
    if (!start_picture()) return 0;
    p.vertex_input_state.vertex_buffer_descriptions = &fighter_buffer; p.vertex_input_state.vertex_attributes = fighter_attributes;
    if (!start_shadows(&p)) return fail("shadows");
    scenery_vertex = shader("scenery_vertex", SDL_GPU_SHADERSTAGE_VERTEX, 1, 0);
    for (int i = 0; i < 2; i++) {
        static const char* const sizes[SIZES] = {"plain_", "lit_", "wet_", "hot_", ""};
        for (int k = 0; k < SIZES; k++) {
            char name[2][40];
            SDL_snprintf(name[0], 40, "scenery_%s%sfragment", i ? "glow_" : "", sizes[k]); SDL_snprintf(name[1], 40, "solid_%s%sfragment", i ? "over_" : "", sizes[k]);
            scenery_fragments[i][k] = shader(name[0], SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 7); solid_fragments[i][k] = shader(name[1], SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 7);
            if (!scenery_fragments[i][k] || !solid_fragments[i][k]) return fail("scenery shaders");
        }
    }
    static const unsigned char black[4] = {0, 0, 0, 255};
    if ((nothing = make_texture(black, 1, 1)) == 0 || (low_ground = make_low()) == 0) return fail("scenery");
    if (!scenery_vertex) return fail("scenery shaders");
    return 1;
}

/* Everything goes to the graphics card through one area, many things at a time. A buffer for each would have SDL tidy up
   the card's memory while it is in use, which now and then left a texture black with Vulkan. */
enum { STAGING = 16 << 20 };
static SDL_GPUTransferBuffer* staging;
static SDL_GPUCommandBuffer* loading;
static Uint32 staged;

static void send_loaded(void) {
    if (loading) submit(loading);
    loading = 0; staged = 0;
}

/* Puts the data in the area: afterwards `loading` can copy it from there. */
static SDL_GPUTransferBufferLocation stage(const void* data, Uint32 size, SDL_GPUTransferBuffer** own) {
    SDL_GPUTransferBufferCreateInfo t = {SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, size > STAGING ? size : STAGING, 0};
    SDL_GPUTransferBufferLocation at = {0};
    if (staging == 0) { SDL_GPUTransferBufferCreateInfo usual = t; usual.size = STAGING; staging = SDL_CreateGPUTransferBuffer(gpu, &usual); }
    *own = size > STAGING ? SDL_CreateGPUTransferBuffer(gpu, &t) : 0;
    if (*own == 0 && staged + size > STAGING) send_loaded();
    if (loading == 0) loading = commands();
    at.transfer_buffer = *own ? *own : staging; at.offset = *own ? 0 : staged;
    memcpy((char*)to_write(at.transfer_buffer, *own == 0 && staged == 0) + at.offset, data, size);
    SDL_UnmapGPUTransferBuffer(gpu, at.transfer_buffer);
    if (*own == 0) staged += (size + 511) & ~511u;
    return at;
}

static SDL_GPUBuffer* make_buffer(SDL_GPUBufferUsageFlags usage, const void* data, Uint32 size) {
    SDL_GPUBufferCreateInfo info = {usage, size, 0};
    SDL_GPUBuffer* b = SDL_CreateGPUBuffer(gpu, &info);
    SDL_GPUTransferBuffer* own;
    SDL_GPUTransferBufferLocation from = stage(data, size, &own);
    SDL_GPUBufferRegion to = {b, 0, size};
    SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(loading);
    SDL_UploadToGPUBuffer(pass, &from, &to, false);
    SDL_EndGPUCopyPass(pass);
    if (own) SDL_ReleaseGPUTransferBuffer(gpu, own);
    return b;
}

static void send_pixels(SDL_GPUTexture* texture, const unsigned char* pixels, int w, int h, int again) {
    SDL_GPUTransferBuffer* own;
    SDL_GPUTextureTransferInfo from = {0};
    SDL_GPUTextureRegion to = {0};
    SDL_GPUTransferBufferLocation at = stage(pixels, w * h * 4, &own);
    from.transfer_buffer = at.transfer_buffer; from.offset = at.offset;
    to.texture = texture; to.w = w; to.h = h; to.d = 1;
    SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(loading);
    SDL_UploadToGPUTexture(pass, &from, &to, again);
    SDL_EndGPUCopyPass(pass);
    if (own) SDL_ReleaseGPUTransferBuffer(gpu, own);
}
/* Each level from the one above it. SDL's own way asks Vulkan for a copy 0 dots wide where a texture is not square, which some phones answer by giving up. */
static void make_levels(SDL_GPUTexture* texture, int w, int h) {
#ifdef __ANDROID__
    for (int i = 1; w > 1 || h > 1; i++) {
        SDL_GPUBlitInfo b = {0};
        b.source.texture = b.destination.texture = texture; b.source.mip_level = i - 1; b.destination.mip_level = i;
        b.source.w = w; b.source.h = h; b.destination.w = w = SDL_max(w / 2, 1); b.destination.h = h = SDL_max(h / 2, 1);
        b.load_op = SDL_GPU_LOADOP_DONT_CARE; b.filter = SDL_GPU_FILTER_LINEAR;
        SDL_BlitGPUTexture(loading, &b);
    }
#else
    if (w > 1 || h > 1) SDL_GenerateMipmapsForGPUTexture(loading, texture);
#endif
}
static void fill_texture(SDL_GPUTexture* texture, const unsigned char* pixels, int w, int h, int again) {
    send_pixels(texture, pixels, w, h, again);
    make_levels(texture, w, h);
}

static int level_count(int w, int h) { int n = 0; for (int m = w > h ? w : h; m; m >>= 1) n++; return n; }
static SDL_GPUTexture* empty_texture(int w, int h, int levels) {
    SDL_GPUTextureCreateInfo info = {0};
    info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    info.width = w; info.height = h; info.layer_count_or_depth = 1; info.num_levels = levels;
    return SDL_CreateGPUTexture(gpu, &info);
}
static SDL_GPUTexture* make_texture(const unsigned char* pixels, int w, int h) {
    static const unsigned char white[4] = {255, 255, 255, 255};
    if (pixels == 0) { pixels = white; w = h = 1; }
    SDL_GPUTexture* texture = empty_texture(w, h, level_count(w, h));
    fill_texture(texture, pixels, w, h, 0);
    return texture;
}

/* How low the ground lies, which says where puddles stand, in a picture of 60 by 60 metres: soft noise of three sizes. Reckoning it for each
   dot of the screen took a graphics chip longer than all the rest of the ground. */
static float dice(int x, int y) {
    float q[3], p[2] = {x, y}, add; for (int k = 0; k < 3; k++) { float v = p[k & 1] * 0.1031f; q[k] = v - floorf(v); }
    add = q[0] * (q[1] + 33.33f) + q[1] * (q[2] + 33.33f) + q[2] * (q[0] + 33.33f);
    for (int k = 0; k < 3; k++) q[k] += add;
    float v = (q[0] + q[1]) * q[2]; return v - floorf(v);
}
static SDL_GPUTexture* make_low(void) {
    enum { SIDE = 1024 }; static const struct { int cells; float much; } sizes[3] = {{20, 0.62f}, {54, 0.26f}, {186, 0.12f}};
    float* sum = calloc(SIDE * SIDE, sizeof *sum); unsigned char* to = malloc(SIDE * SIDE * 4);
    for (int s = 0; s < 3; s++) {
        int n = sizes[s].cells; float* at = malloc(n * n * sizeof *at);
        for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) at[y * n + x] = dice(x, y);
        for (int y = 0; y < SIDE; y++) {
            float v = (y + 0.5f) * n / SIDE; int j = (int)v, j2 = (j + 1) % n; v -= j; v = v * v * (3 - 2 * v);
            for (int x = 0; x < SIDE; x++) {
                float u = (x + 0.5f) * n / SIDE; int i = (int)u, i2 = (i + 1) % n; u -= i; u = u * u * (3 - 2 * u);
                sum[y * SIDE + x] += sizes[s].much * ((at[j * n + i] * (1 - u) + at[j * n + i2] * u) * (1 - v) + (at[j2 * n + i] * (1 - u) + at[j2 * n + i2] * u) * v);
            }
        }
        free(at);
    }
    for (int i = 0; i < SIDE * SIDE; i++) { to[i * 4] = to[i * 4 + 1] = to[i * 4 + 2] = (unsigned char)(sum[i] * 255 + 0.5f); to[i * 4 + 3] = 255; }
    SDL_GPUTexture* made = make_texture(to, SIDE, SIDE);
    free(sum); free(to);
    return made;
}

/* ---- the texture filter: textures twice as fine, made the first time they are drawn ---- */

typedef struct Known {
    const unsigned char* pixels; SDL_GPUTexture *texture, *finer;
    int w, h, sampling;
    char changed, full, moving, cut, whole;     /* full: no dot lets anything through that one would see; whole: nor anything at all; moving: a video; cut: a shape with nothing around it, such as leaves */
} Known;
static Known* known;
static int known_count, filtering;

void renderer_filter(int on) { filtering = on; }

static SDL_GPUGraphicsPipeline* painter(const char* fragment) {
    SDL_GPUGraphicsPipelineCreateInfo p = {0};
    SDL_GPUColorTargetDescription color = {SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM};
    p.vertex_shader = shader("soft_vertex", SDL_GPU_SHADERSTAGE_VERTEX, 0, 0);
    p.fragment_shader = shader(fragment, SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 1);
    p.target_info.color_target_descriptions = &color; p.target_info.num_color_targets = 1;
    SDL_GPUGraphicsPipeline* made = SDL_CreateGPUGraphicsPipeline(gpu, &p);
    SDL_ReleaseGPUShader(gpu, p.vertex_shader); SDL_ReleaseGPUShader(gpu, p.fragment_shader);
    if (made == 0) fail(fragment);
    return made;
}
static void paint(SDL_GPUTexture* to, SDL_GPUGraphicsPipeline* with, SDL_GPUTexture* from, SDL_GPUSampler* edges) {
    SDL_GPUColorTargetInfo color = {0};
    SDL_GPUTextureSamplerBinding t = {from, edges};
    color.texture = to; color.load_op = SDL_GPU_LOADOP_DONT_CARE; color.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(loading, &color, 1, 0);
    SDL_BindGPUGraphicsPipeline(pass, with);
    SDL_BindGPUFragmentSamplers(pass, 0, &t, 1);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
}

/* Only the finest level is new. From where the original's own size is enough, its own dots are seen, as ever. */
static SDL_GPUTexture* finer(const Known* k) {
    static SDL_GPUGraphicsPipeline *enlarge, *crisp;
    if (enlarge == 0) { enlarge = painter("enlarge_fragment"); crisp = painter("crisp_fragment"); }
    if (!enlarge || !crisp) return 0;
    int levels = level_count(k->w, k->h);
    SDL_GPUSampler* edges = sampler_for(k->sampling);
    SDL_GPUTexture *smooth = empty_texture(k->w * 2, k->h * 2, 1), *out = empty_texture(k->w * 2, k->h * 2, levels + 1);
    if (smooth == 0 || out == 0) { fail("a finer texture"); if (smooth) SDL_ReleaseGPUTexture(gpu, smooth); if (out) SDL_ReleaseGPUTexture(gpu, out); return 0; }
    if (loading == 0) loading = commands();
    paint(smooth, enlarge, k->texture, edges);
    paint(out, crisp, smooth, edges);
    SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(loading);
    for (int i = 0; i < levels; i++) {
        SDL_GPUTextureLocation from = {k->texture, i}, to = {out, i + 1};
        SDL_CopyGPUTextureToTexture(pass, &from, &to, SDL_max(k->w >> i, 1), SDL_max(k->h >> i, 1), 1, false);
    }
    SDL_EndGPUCopyPass(pass);
    SDL_ReleaseGPUTexture(gpu, smooth);
    return out;
}

/* The texture to draw with. */
static SDL_GPUTexture* pick(int i) {
    Known* k = &known[i];
    if (!filtering || k->pixels == 0 || k->moving || k->w < 4 || k->h < 4) return k->texture;
    if (k->finer == 0) k->finer = finer(k);
    return k->finer ? k->finer : k->texture;
}

static ModelBuffers** sent;
static int sent_count;

/* A cut-out picture has some colour, mostly white or black, where nothing shows. Enlarging a picture mixes neighbours, and
   that colour would line the edges. So what does not show takes the colour of what shows next to it. */
static int cut_out;         /* the picture to send is one that lies on the screen by its alpha */
static unsigned char* clean_edges(const unsigned char* pixels, int w, int h) {
    unsigned char *to = malloc((size_t)w * h * 4), *shows = malloc((size_t)w * h);
    int* edge = malloc((size_t)w * h * sizeof *edge);
    memcpy(to, pixels, (size_t)w * h * 4);
    for (int i = 0; i < w * h; i++) shows[i] = pixels[i * 4 + 3];
    for (int round = 0; round < 2; round++) {
        int count = 0;
        for (int i = 0; i < w * h; i++) if (shows[i] == 0) {
            int x = i % w, y = i / w, sum[3] = {0, 0, 0}, all = 0;
            for (int v = y > 0 ? y - 1 : 0; v <= y + 1 && v < h; v++) for (int u = x > 0 ? x - 1 : 0; u <= x + 1 && u < w; u++) {
                int k = v * w + u, much = shows[k];
                for (int c = 0; c < 3; c++) sum[c] += to[k * 4 + c] * much;
                all += much;
            }
            if (all == 0) continue;
            for (int c = 0; c < 3; c++) to[i * 4 + c] = sum[c] / all;
            edge[count++] = i;
        }
        for (int i = 0; i < count; i++) shows[edge[i]] = 1;
    }
    free(shows); free(edge);
    return to;
}

static unsigned int pictures_gone;
#define GONE ((const unsigned char*)1)      /* a place in known that is free again */
/* Scenery parts share pictures, so each is sent once. */
static int shared_texture(const unsigned char* pixels, int w, int h, int sampling) {
    for (int i = 0; i < known_count; i++) if (known[i].pixels == pixels) {
        if (known[i].changed) { known[i].changed = 0; fill_texture(known[i].texture, pixels, w, h, 1); }
        return i;
    }
    int at = 0;
    while (at < known_count && known[at].pixels != GONE) at++;
    if (at == known_count) known = realloc(known, ++known_count * sizeof *known);
    Known* k = &known[at];
    *k = (Known){pixels, 0, 0, w, h, sampling, 0, 1};
    int none = 0, whole = 0;
    for (int i = 0; pixels && i < w * h; i++) { none += pixels[i * 4 + 3] < 8; whole += pixels[i * 4 + 3] > 247; }
    k->cut = none > w * h / 50 && whole > w * h / 10 && (none + whole) * 20 > w * h * 13;     /* a glow or a beam is mostly in between */
    if (!k->cut && none > w * h / 5 && whole > w * h / 16 && (none + whole) * 20 > w * h * 11) k->cut = 2;       /* thin leaves, such as the trees of the Wu Shi Academy */
    int strong = 0; for (int i = 0; pixels && i < w * h; i++) strong += pixels[i * 4 + 3] == 255;
    k->whole = strong == w * h;
    int faint = 0, holes = 0;       /* many walls and roofs have a few dots just below full strength, which nobody sees; drawn as solid they hide what is behind them */
    for (int i = 0; pixels && i < w * h; i++) { faint += pixels[i * 4 + 3] < 248; holes += pixels[i * 4 + 3] < 200; }
    k->full = holes == 0 && faint * 18 <= w * h;
    unsigned char* clean = cut_out && pixels && !k->full ? clean_edges(pixels, w, h) : 0;
    k->texture = make_texture(clean ? clean : pixels, w, h);
    free(clean);
    return at;
}

/* What a changed picture lets through is not looked at again, so it no longer counts as full. */
void renderer_changed(const unsigned char* pixels) { for (int i = 0; i < known_count; i++) if (known[i].pixels == pixels) known[i].changed = known[i].moving = 1, known[i].full = known[i].cut = 0; }

static int wraps(const SceneModel* model, const SceneMaterial* m) { return model->scenery || model->order >= 0x12 ? m->sampling : 0; }      /* as they are drawn below */

/* A material can change its picture while the game runs, as flames do. */
static void follow_pictures(SceneModel* model) {
    ModelBuffers* b = model->mesh->gpu;
    for (int i = 0; i < model->material_count; i++) {
        SceneMaterial* m = &model->materials[i];
        if (b->shadow_pictures[i] != m->shadow) { b->shadow_pictures[i] = m->shadow; b->shadows[i] = shared_texture(m->shadow, m->shadow_width, m->shadow_height, m->shadow_sampling); }
        if (b->pictures[i] == m->pixels) continue;
        b->pictures[i] = m->pixels;
        b->textures[i] = shared_texture(m->pixels, m->width, m->height, wraps(model, m)); b->full_pictures[i] = known[b->textures[i]].full;
    }
}

/* The lowest place of a fighter that moves with the head alone. What hangs from the head has bones of its own, and so has the neck. */
static float find_chin(const SceneModel* model) {
    float much[256] = {0}, chin = 1000;
    int head = 0;
    if (model->bone_count == 0) return chin;
    for (int turn = 0; turn < 2; turn++) {
        for (int i = 0; i < model->mesh->sub_count; i++) if (model->materials[model->mesh->subs[i].material].limb == 0) {
            const NativeSubMesh* sub = &model->mesh->subs[i];
            for (unsigned k = 0; k < sub->index_count; k++) {
                const NativeVertex* v = &model->mesh->vertices[model->mesh->indices[sub->first_index + k]];
                for (int w = 0; w < (v->bone[3] == ROUNDED ? 2 : 3); w++) if (!turn) much[v->bone[w]] += v->weight[w]; else if (v->bone[w] == head && v->weight[w] > 0.9f) chin = fminf(chin, v->pos[1]);
            }
        }
        for (int i = 1; i < 256 && !turn; i++) if (much[i] > much[head]) head = i;
    }
    return chin;
}

/* What a model is made of, in one number. */
static Uint64 mix(Uint64 h, const void* what, size_t bytes) {
    const unsigned char* p = what;
    for (; bytes >= 8; p += 8, bytes -= 8) { Uint64 v; memcpy(&v, p, 8); h = (h ^ v) * 0x9E3779B97F4A7C15u; h ^= h >> 32; }
    for (; bytes; p++, bytes--) h = (h ^ *p) * 0x100000001B3u;
    return h;
}
static Uint64 made_of(const SceneModel* model) {
    const NativeMesh* m = model->mesh;
    Uint64 h = mix(model->material_count + 1, m->vertices, m->vertex_count * sizeof *m->vertices);
    return mix(mix(h, m->indices, m->index_count * sizeof *m->indices), m->subs, m->sub_count * sizeof *m->subs);
}

static ModelBuffers* upload(SceneModel* model) {
    Uint64 print = made_of(model);      /* what one fighter threw is freed, and the next thing thrown may get the same address */
    for (int i = 0; i < sent_count; i++) if (sent[i]->of == model->mesh && sent[i]->made_from == model->mesh->vertices && sent[i]->print == print && !sent[i]->stale) { model->mesh->gpu = sent[i]; follow_pictures(model); return sent[i]; }       /* sent before the game went back */
    ModelBuffers* b = calloc(1, sizeof *b);
    b->of = model->mesh; b->print = print; b->made_from = model->mesh->vertices; b->bytes = model->mesh->vertex_count * sizeof(NativeVertex); b->materials = model->material_count;
    sent = realloc(sent, (sent_count + 1) * sizeof *sent);
    sent[sent_count++] = b;
    b->vertices = make_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, model->mesh->vertices, (model->mesh->vertex_count + !model->mesh->vertex_count) * sizeof(NativeVertex));
    b->indices = make_buffer(SDL_GPU_BUFFERUSAGE_INDEX, model->mesh->indices, (model->mesh->index_count + !model->mesh->index_count) * 4);      /* a few models are empty */
    b->textures = calloc(model->material_count, sizeof *b->textures);
    b->shadows = calloc(model->material_count, sizeof *b->shadows);
    b->pictures = calloc(model->material_count, sizeof *b->pictures);
    b->shadow_pictures = calloc(model->material_count, sizeof *b->shadow_pictures);
    b->full_pictures = calloc(model->material_count, 1);
    for (int i = 0; i < model->material_count; i++) {
        SceneMaterial* m = &model->materials[i];
        b->pictures[i] = m->pixels; b->shadow_pictures[i] = m->shadow;
        b->textures[i] = shared_texture(m->pixels, m->width, m->height, wraps(model, m)); b->full_pictures[i] = known[b->textures[i]].full;
        b->shadows[i] = shared_texture(m->shadow, m->shadow_width, m->shadow_height, m->shadow_sampling);
    }
    b->full = malloc(model->mesh->sub_count + 1); b->lies = malloc(model->mesh->sub_count + 1); b->boxes = malloc((model->mesh->sub_count + 1) * sizeof *b->boxes); b->level = malloc((model->mesh->sub_count + 1) * sizeof *b->level);
    for (int i = 0; i < model->mesh->sub_count; i++) {
        const NativeSubMesh* sub = &model->mesh->subs[i];
        int least = 255; Box box = {{1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}};
        for (unsigned k = 0; k < sub->index_count; k++) {
            const NativeVertex* v = &model->mesh->vertices[model->mesh->indices[sub->first_index + k]];
            if (v->color[3] < least) least = v->color[3];
            for (int c = 0; c < 3; c++) { box.low[c] = fminf(box.low[c], v->pos[c]); box.high[c] = fmaxf(box.high[c], v->pos[c]); }
        }
        b->boxes[i] = box;
        b->full[i] = least == 255 ? 2 : least >= 128;       /* 1: where 128 is full strength; 2: where 255 is, too */
        float flat = 0, all = 0; Box level = {{1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}};
        for (unsigned k = 0; k + 2 < sub->index_count; k += 3) {
            const float *p[3]; float u[3], v[3];
            for (int c = 0; c < 3; c++) p[c] = model->mesh->vertices[model->mesh->indices[sub->first_index + k + c]].pos;
            for (int c = 0; c < 3; c++) { u[c] = p[1][c] - p[0][c]; v[c] = p[2][c] - p[0][c]; }
            float x = u[1] * v[2] - u[2] * v[1], y = u[2] * v[0] - u[0] * v[2], z = u[0] * v[1] - u[1] * v[0];
            flat += fabsf(y); all += sqrtf(x * x + y * y + z * z);
            if (fabsf(y) > 0.9f * sqrtf(x * x + y * y + z * z)) for (int c = 0; c < 3; c++) for (int a = 0; a < 3; a++) { level.low[a] = fminf(level.low[a], p[c][a]); level.high[a] = fmaxf(level.high[a], p[c][a]); }
        }
        b->lies[i] = flat > 0.7f * all; b->level[i] = level;
    }
    b->chin = find_chin(model);
    return b;
}

/* It went to another shape. */
static void resend(ModelBuffers* b, NativeMesh* mesh) {
    SDL_GPUTransferBuffer* own;
    Uint32 size = mesh->vertex_count * sizeof(NativeVertex);
    if (size == 0) return;
    b->resent = 1;
    SDL_GPUTransferBufferLocation from = stage(mesh->vertices, size, &own);
    SDL_GPUBufferRegion to = {b->vertices, 0, size};
    SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(loading);
    SDL_UploadToGPUBuffer(pass, &from, &to, true);
    SDL_EndGPUCopyPass(pass);
    if (own) SDL_ReleaseGPUTransferBuffer(gpu, own);
}

static void release(ModelBuffers* b) {
    SDL_ReleaseGPUBuffer(gpu, b->vertices); SDL_ReleaseGPUBuffer(gpu, b->indices);
    free(b->textures); free(b->shadows); free(b->pictures); free(b->shadow_pictures); free(b->full); free(b->lies); free(b->boxes); free(b->level); free(b->full_pictures); free(b);
}
void renderer_let_go(const NativeMesh* mesh) { for (int i = sent_count - 1; i >= 0; i--) if (sent[i]->of == mesh) { release(sent[i]); sent[i] = sent[--sent_count]; } }

/* After a snapshot is put back: other pictures and models may stand at the same addresses, so all are sent afresh. */
void renderer_forget(void) {
    send_loaded();
    for (int i = 0; i < known_count; i++) { if (known[i].texture) SDL_ReleaseGPUTexture(gpu, known[i].texture); if (known[i].finer) SDL_ReleaseGPUTexture(gpu, known[i].finer); }
    for (int i = 0; i < sent_count; i++) {
        release(sent[i]);
    }
    known_count = sent_count = 0;
}

static void dropped(ModelBuffers* b) { b->stale = 1; if (b->of->gpu == b) ((NativeMesh*)b->of)->gpu = 0; }

static void drop_picture(int i) {
    for (int k = 0; k < sent_count; k++) for (int m = 0; m < sent[k]->materials; m++) {
        if (sent[k]->pictures[m] == known[i].pixels) sent[k]->pictures[m] = GONE;
        if (sent[k]->shadows[m] == i) dropped(sent[k]);
    }
    if (known[i].texture) SDL_ReleaseGPUTexture(gpu, known[i].texture);
    if (known[i].finer) SDL_ReleaseGPUTexture(gpu, known[i].finer);
    known[i] = (Known){.pixels = GONE}; pictures_gone++;
}
static void drop_pictures(int (*touched)(const void* from, size_t size)) {
    for (int i = 0; i < known_count; i++) if (known[i].pixels > GONE && touched(known[i].pixels, (size_t)known[i].w * known[i].h * 4)) drop_picture(i);
}
/* A picture's memory is about to be given back. The next picture may get the same address, and would be drawn as this one. */
void renderer_picture_gone(const void* pixels) { for (int i = 0; i < known_count; i++) if (pixels && known[i].pixels == pixels) { drop_picture(i); return; } }

/* Online play goes back a few ticks, dozens of times a minute, so only what stood where the memory changed is sent again. */
void renderer_went_back(void) {
    drop_pictures(rewind_touched);
    for (int k = 0; k < sent_count; k++) {
        ModelBuffers* b = sent[k];
        if (b->stale || !(rewind_touched(b->of, sizeof *b->of) || rewind_touched(b->made_from, b->bytes))) continue;
        dropped(b);
    }
}

/* A practice fight goes back much further than that, and what a model was sent to may be gone by then. So when its start is remembered no
   model knows. upload() finds what is there already by what the model is made of, except for models that have changed shape since. */
void renderer_unlink(void) {
    int kept = 0;
    for (int i = 0; i < sent_count; i++) {
        ModelBuffers* b = sent[i];
        if (b->of->gpu == b) ((NativeMesh*)b->of)->gpu = 0;
        if (b->stale || b->resent) release(b); else sent[kept++] = b;
    }
    sent_count = kept;
}
void renderer_put_back(void) {          /* here the models know nothing already, as that was put back too */
    int kept = 0;
    drop_pictures(snapshot_touched);
    for (int i = 0; i < sent_count; i++) if (sent[i]->stale || sent[i]->resent) release(sent[i]); else sent[kept++] = sent[i];
    sent_count = kept;
}

static void unit(float v[3]) {
    float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (l > 0) { v[0] /= l; v[1] /= l; v[2] /= l; }
}
static void cross(const float a[3], const float b[3], float o[3]) {
    o[0] = a[1] * b[2] - a[2] * b[1]; o[1] = a[2] * b[0] - a[0] * b[2]; o[2] = a[0] * b[1] - a[1] * b[0];
}

static void bind_mesh(SDL_GPURenderPass* pass, ModelBuffers* b) {
    SDL_GPUBufferBinding vb = {b->vertices, 0}, ib = {b->indices, 0};
    SDL_BindGPUVertexBuffers(pass, 0, &vb, 1);
    SDL_BindGPUIndexBuffer(pass, &ib, SDL_GPU_INDEXELEMENTSIZE_32BIT);
}

/* The bones without their last row, in the two blocks that shaders.glsl reads. */
static void use_bones(SDL_GPUCommandBuffer* c, const SceneModel* model) {
    static float rows[160][3][4];
    for (int b = 0; b < model->bone_count; b++) for (int i = 0; i < 3; i++) for (int k = 0; k < 4; k++) rows[b][i][k] = model->bones[b][k][i];
    SDL_PushGPUVertexUniformData(c, 2, rows[0], sizeof rows / 2);
    if (model->bone_count > 80) SDL_PushGPUVertexUniformData(c, 3, rows[80], sizeof rows / 2);
}

/* A limb that came off is drawn from its own place instead of the body's. */
static void use_limb(SDL_GPUCommandBuffer* c, VertexFrame* frame, const SceneModel* model, int limb) {
    memcpy(frame->world, limb >= 0 && (model->limbs_off >> limb & 1) ? model->limb_worlds[limb] : model->world, sizeof frame->world);
    SDL_PushGPUVertexUniformData(c, 0, frame, sizeof *frame);
}

static int lava_glow;           /* which of the two glows is lava's, or -1: the lamps do not give way to that one */
static SceneLights* scene;      /* the glows are the same for everyone they reach */
static void place_glows(const SceneModel* model, float at[2][4], float color[2][4]) {
    memcpy(at, scene->point_at, sizeof scene->point_at); memcpy(color, scene->point_color, sizeof scene->point_color);
    lava_glow = -1;
    if (!model->glowed_on) at[0][3] = at[1][3] = 0;
    if (scene->lantern_count && !model->scenery && !model->flat_shadow) {       /* people in the light of the nearest street lanterns */
        float far[2] = {1e9f, 1e9f}; int free_ones[2], n = 0, l[2] = {-1, -1};
        for (int i = 0; i < 2; i++) if (at[i][3] == 0) free_ones[n++] = i;
        for (int i = 0; n && i < scene->lantern_count; i++) {
            float d = 0; for (int k = 0; k < 3; k++) d += (scene->lantern[i][k] - model->world[3][k]) * (scene->lantern[i][k] - model->world[3][k]);
            if (d < far[0]) { far[1] = far[0]; l[1] = l[0]; far[0] = d; l[0] = i; } else if (d < far[1]) { far[1] = d; l[1] = i; }
        }
        for (int i = 0; i < n; i++) if (l[i] >= 0 && far[i] < 150) { memcpy(at[free_ones[i]], scene->lantern[l[i]], 16); for (int k = 0; k < 3; k++) color[free_ones[i]][k] = scene->lantern_color[l[i]][k] * 0.55f; }
    }
    if (scene->lava > 0 && !model->scenery && !model->flat_shadow) for (int i = 1; i >= 0; i--) if (at[i][3] == 0) {      /* and beside lava */
        float much = lava_near(model->world[3], at[i]);
        if (much > 0) { lava_glow = i; at[i][3] = 5; color[i][0] = 1.5f * much; color[i][1] = 0.60f * much; color[i][2] = 0.15f * much; }
        break;
    }
}

/* SpecularMaterialCalcMatrix: a highlight sits halfway between lamp and camera; a camera facing the light is folded back */
static Share shared[SHARES]; static int share_count;      /* 0: one view on all of the picture */
void renderer_shares(const Share* shares, int count) { share_count = count < 2 ? 0 : count; for (int i = 0; i < share_count; i++) shared[i] = shares[i]; }

static void aim_highlight(const float eye_at[4], const float from[4], float right[4], float above[4]) {
    float half[3], up[3] = {0, 1, 0}, dot = eye_at[0] * from[0] + eye_at[1] * from[1] + eye_at[2] * from[2];
    for (int i = 0; i < 3; i++) half[i] = eye_at[i] + from[i] - (dot < 0 ? 2 * dot * from[i] : 0);
    unit(half);
    cross(up, half, right); unit(right);
    cross(half, right, above);
}

/* Clothes with an inside and an outside lie in one place, and what comes last is seen. As on the console: plain pieces first,
   then the marked ones from the lowest number up; of two with the same number the earlier one goes first. */
static int piece_order(const SceneModel* model, unsigned char* order) {
    int n = 0, plain, count = model->mesh->sub_count < 256 ? model->mesh->sub_count : 256;
    for (int i = 0; i < count; i++) if (!model->materials[model->mesh->subs[i].material].blended) order[n++] = i;
    plain = n;
    for (int i = 0; i < count; i++) {
        const SceneMaterial* m = &model->materials[model->mesh->subs[i].material];
        int at = plain;
        if (!m->blended) continue;
        while (at < n && model->materials[model->mesh->subs[order[at]].material].order <= m->order) at++;
        memmove(order + at + 1, order + at, n - at); order[at] = i; n++;
    }
    return n;
}

static int marked_turn;     /* 0: a fighter's plain pieces, 1: the marked ones, once everything solid is drawn */
static void draw_fighter(SDL_GPUCommandBuffer* c, SDL_GPURenderPass* pass, SceneModel* model, SceneLights* lights, const float vp[4][4]) {
    static VertexFrame frame;
    int glows = model->blend_from == 2 && model->blend_to == 2;     /* unlit, and added to the picture */
    ModelBuffers* b = model->mesh->gpu;

    memcpy(frame.view_projection, vp, sizeof frame.view_projection);
    memcpy(frame.world, model->world, sizeof frame.world);
    memcpy(frame.light_dir, lights->dir, sizeof frame.light_dir);
    memcpy(frame.light_color, lights->color, sizeof frame.light_color);
    memcpy(frame.ambient, lights->ambient, sizeof frame.ambient);
    place_glows(model, frame.point_at, frame.point_color);
    /* GCSpecSkinLighting: a glow has one strength for the whole fighter, and the arena's lamps give way to it by up to half */
    float most = 0;
    for (int i = 0; i < 2; i++) if (frame.point_at[i][3] > 0) {
        float to[3], far = 0;
        for (int k = 0; k < 3; k++) { to[k] = frame.point_at[i][k] - frame.world[3][k]; far += to[k] * to[k]; }
        far = sqrtf(far);
        float strength = fmaxf(0, 1 - far / frame.point_at[i][3]);
        for (int k = 0; k < 3; k++) { frame.point_at[i][k] = to[k] / fmaxf(far, 1e-4f); frame.point_color[i][k] *= strength; }
        frame.point_at[i][3] = -1;
        if (i != lava_glow) most = fmaxf(most, strength);
    }
    for (int i = 0; i < 2; i++) for (int k = 0; k < 3; k++) frame.light_color[i][k] *= fmaxf(0.5f, 1 - most);
    if (glows) { frame.point_at[0][3] = frame.point_at[1][3] = 0; memset(frame.light_color, 0, sizeof frame.light_color); for (int i = 0; i < 4; i++) frame.ambient[i] = 1; }
    use_bones(c, model);
    memcpy(frame.eye, scene->eye_from, sizeof frame.eye);
    aim_highlight(share_count ? scene->eye_at : lights->eye_at, lights->shine_dir, frame.half_right, frame.half_up);
    SDL_PushGPUVertexUniformData(c, 0, &frame, sizeof frame);

    SDL_BindGPUGraphicsPipeline(pass, glows ? glow_pipelines[hdr] : model->order >= 0x12 ? clear_pipelines[hdr][model->blend_to != 2][!model->no_depth_write] : model->burn[0] != 0 ? burn_pipelines[hdr] : skin_pipelines[hdr]);
    bind_mesh(pass, b);
    unsigned char order[256];
    int pieces = piece_order(model, order), through = 0;
    int main_axis = 0;      /* depth is a + b / distance; b comes out of the camera's matrix */
    for (int k = 1; k < 3; k++) if (fabsf(vp[k][3]) > fabsf(vp[main_axis][3])) main_axis = k;
    float per_distance = vp[3][2] - vp[main_axis][2] / vp[main_axis][3] * vp[3][3];
    /* The console gives some pieces a step in depth, which is worth ever more the farther away they are: a few centimetres in a close fight,
       but 30 metres when an arena is first shown from afar, and robes came through the ground. From here on it stays the same length. */
    enum { STEP_REACH = 4 };
    float away = vp[3][3];
    for (int k = 0; k < 3; k++) away += vp[k][3] * model->world[3][k];
    float full = per_distance;
    if (away > STEP_REACH) per_distance *= STEP_REACH * STEP_REACH / (away * away);
    /* as on the console, marked pieces go in two rounds: from the highest number down what faces away, then from the lowest up what faces the camera */
    int rounds = marked_turn ? 2 : 1;
    for (int j = 0; j < pieces * rounds; j++) {
        NativeSubMesh* sub = &model->mesh->subs[order[rounds == 1 ? j : j < pieces ? pieces - 1 - j : j - pieces]];
        SceneMaterial* m = &model->materials[sub->material];
        Surface s;
        if (m->hidden || sub->index_count == 0) continue;
        if (model->order < 0x12 && !glows && m->blended != marked_turn) continue;
        if (glows && marked_turn) continue;
        if (marked_turn && j < pieces && m->no_inside) continue;
        memcpy(s.color, m->color, 16); memcpy(s.ambient, m->ambient, 16); memcpy(s.shine, m->shine, 16);
        memset(s.mirrors, 0, 16); s.mirrors[0] = m->mirror != 0; s.mirrors[1] = m->iced; s.mirrors[2] = m->boost;
        s.mirrors[3] = m->metres ? (1 / fmaxf(away - m->metres, 0.1f) - 1 / away) * full : m->nearer * per_distance;
        for (int k = 0; k < 3; k++) s.shine[k] = glows ? 0 : m->iced == 2 ? s.shine[k] : m->iced ? 0.4f : s.shine[k] * lights->shine_color[k];
        if (model->limbs_off) use_limb(c, &frame, model, m->limb);
        if (glows) for (int k = 0; k < 4; k++) s.ambient[k] = 1;
        memcpy(s.eyes, m->eyes, 16); memcpy(s.gaze, m->gaze, 16); memcpy(s.around, m->around, 16); memcpy(s.burn, model->burn, 16); memcpy(s.slide, m->slide, 16);
        s.glare[0] = m->glare > 0 ? m->glare : 1; s.glare[1] = glows ? 1 : model->fades && !m->blended ? -1 : 0; s.glare[2] = m->eye_kind; s.glare[3] = m->limb == 0 ? b->chin : 1000;
        if (hdr) glare(pass, m->glow ? m->glare : 0);
        SDL_PushGPUVertexUniformData(c, 1, &s, sizeof s);
        s.mirrors[2] = !marked_turn ? 0 : j < pieces ? -1 : 1;      /* here: which side to draw */
        memset(s.face, 0, sizeof s.face); memcpy(s.lamp_at, frame.light_dir, sizeof s.lamp_at); memcpy(s.lamp_shade, frame.light_color, sizeof s.lamp_shade); s.lamp_at[0][3] = 0;
        if (model->mesh->parts) {      /* Konquest's people, in their rounder shapes */
            static float deep = -1; if (deep < 0) deep = getenv("MKD_RELIEF") ? atof(getenv("MKD_RELIEF")) : 0.0065f;
            if (m->still > 0) s.lamp_at[0][3] = m->still;
            s.face[0] = deep; s.face[1] = 0.0003f; s.face[2] = 0.12f; s.face[3] = m->boost;
        }
        SDL_PushGPUFragmentUniformData(c, 0, &s, sizeof s);
        int mirror = s.lamp_at[0][3] > 0 ? shared_texture(m->before, m->before_width, m->before_height, m->sampling) : shared_texture(m->mirror, m->mirror_width, m->mirror_height, 0x3300);      /* first: it can move the list */
        SDL_GPUTextureSamplerBinding t[2] = {{pick(b->textures[sub->material]), model->order >= 0x12 ? sampler_for(m->sampling) : sampler},
                                             {s.lamp_at[0][3] > 0 ? pick(mirror) : known[mirror].texture, s.lamp_at[0][3] > 0 ? sampler : mirror_sampler}};
        /* marked pieces come last and let what is behind them through, by their picture's alpha */
        if (m->blended && !through && !glows && model->order < 0x12) { through = 1; SDL_BindGPUGraphicsPipeline(pass, clear_pipelines[hdr][1][1]); }
        SDL_BindGPUFragmentSamplers(pass, 0, t, 2);
        for (int k = 0; k < (model->copy_count ? model->copy_count : 1); k++) {        /* sparks and splinters lit by the fighters' lamps */
            if (model->copy_count) { memcpy(frame.world, model->copies[k], sizeof frame.world); SDL_PushGPUVertexUniformData(c, 0, &frame, sizeof frame); }
            SDL_DrawGPUIndexedPrimitives(pass, sub->index_count, 1, sub->first_index, 0, 0);
        }
    }
}

/* Before the scene: the outline of one fighter from the lamp's side. */
static int small_step(SDL_GPUCommandBuffer* c, SDL_GPUGraphicsPipeline** made, const char* name, SDL_GPUTextureFormat format, SDL_GPUTexture* to, SDL_GPUTexture* from, const float how[4]);
static void draw_outline(SDL_GPUCommandBuffer* c, SceneModel* model, const SceneLights* lights, SDL_GPUTexture* to) {
    static VertexFrame frame;
    SDL_GPUColorTargetInfo color = {0};
    for (int row = 0; row < 4; row++) for (int i = 0; i < 2; i++) {
        const float* axis = lights->shadow_axes[i];
        frame.view_projection[row][i] = row < 3 ? axis[row] / SHADOW_REACH
            : -(axis[0] * model->world[3][0] + axis[1] * model->world[3][1] + axis[2] * model->world[3][2]) / SHADOW_REACH;
    }
    frame.view_projection[3][2] = 0.5f; frame.view_projection[3][3] = 1;
    memcpy(frame.world, model->world, sizeof frame.world);
    use_bones(c, model);
    color.texture = outline_target; color.resolve_texture = outline;
    color.load_op = SDL_GPU_LOADOP_CLEAR; color.store_op = SDL_GPU_STOREOP_RESOLVE;
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(c, &color, 1, 0);
    SDL_BindGPUGraphicsPipeline(pass, outline_pipeline);
    SDL_PushGPUVertexUniformData(c, 0, &frame, sizeof frame);
    bind_mesh(pass, model->mesh->gpu);
    for (int i = 0; i < model->mesh->sub_count; i++) {
        NativeSubMesh* sub = &model->mesh->subs[i];
        if (model->materials[sub->material].hidden || sub->index_count == 0) continue;
        if (model->limbs_off) use_limb(c, &frame, model, model->materials[sub->material].limb);
        SDL_DrawGPUIndexedPrimitives(pass, sub->index_count, 1, sub->first_index, 0, 0);
    }
    SDL_EndGPURenderPass(pass);

    SDL_GPUTextureSamplerBinding t = {outline, sampler_for(0x3300)};
    color = (SDL_GPUColorTargetInfo){0};
    color.texture = lights->soft_shadows ? softened : to; color.load_op = SDL_GPU_LOADOP_DONT_CARE; color.store_op = SDL_GPU_STOREOP_STORE;
    pass = SDL_BeginGPURenderPass(c, &color, 1, 0);
    SDL_BindGPUGraphicsPipeline(pass, soft_pipeline);
    SDL_BindGPUFragmentSamplers(pass, 0, &t, 1);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
    if (lights->soft_shadows) {
        static SDL_GPUGraphicsPipeline* made;
        const float (*axis)[4] = lights->shadow_axes; float up = lights->shadow_floor - model->world[3][1];
        small_step(c, &made, "far_fragment", SDL_GPU_TEXTUREFORMAT_R8_UNORM, to, softened, (float[4]){0, 0.5f + 0.5f * up * axis[0][1] / SHADOW_REACH, 0.5f - 0.5f * up * axis[1][1] / SHADOW_REACH, 0.5f / SHADOW_REACH});
    }
}

/* Before the scene: all of them as the camera sees them. Tells whether there are any. */
static void follow_soft(int soft) {
    if (soft == marks_soft) return;
    marks_soft = soft;
    if (marks_target) SDL_ReleaseGPUTexture(gpu, marks_target);
    if (marks) SDL_ReleaseGPUTexture(gpu, marks);
    if (marks_blurred) SDL_ReleaseGPUTexture(gpu, marks_blurred);
    marks_target = marks = marks_blurred = 0;
}
/* Only the squares of the ground that somebody's shadow falls on: asking all of the ground for a shadow took longer than drawing the people. */
enum { SQUARES = 240, SHADOWS = 64 };
static struct { float vp[4][4], side[4], square[SQUARES][2]; } ground;
static struct { float low[2], high[2]; } fallen[SHADOWS];        /* where each shadow lies, along x and z */
static int fallen_count, square_count;
static void shadow_falls(const SceneModel* model) {
    float low[2] = {1e9f, 1e9f}, high[2] = {-1e9f, -1e9f};
    for (unsigned v = 0; v < model->mesh->vertex_count; v++) {
        const NativeVertex* p = &model->mesh->vertices[v]; float at[3] = {0}, left = 1;
        for (int b = 0; b < 4; b++) {
            float w = b < 3 ? p->weight[b] : left; left -= w;
            if (w <= 0 || p->bone[b] >= model->bone_count) continue;
            const float (*m)[4] = (const float (*)[4])model->bones[p->bone[b]];
            for (int k = 0; k < 3; k++) at[k] += w * (m[0][k] * p->pos[0] + m[1][k] * p->pos[1] + m[2][k] * p->pos[2] + m[3][k]);
        }
        for (int k = 0; k < 2; k++) {
            float x = model->world[0][k * 2] * at[0] + model->world[1][k * 2] * at[1] + model->world[2][k * 2] * at[2] + model->world[3][k * 2];
            low[k] = fminf(low[k], x); high[k] = fmaxf(high[k], x);
        }
    }
    int n = SDL_min(fallen_count, SHADOWS - 1);
    if (n < fallen_count) for (int k = 0; k < 2; k++) { low[k] = fminf(low[k], fallen[n].low[k]); high[k] = fmaxf(high[k], fallen[n].high[k]); }       /* more than there is room for share one */
    memcpy(fallen[n].low, low, sizeof low); memcpy(fallen[n].high, high, sizeof high); fallen_count = n + 1;
}
static int draw_marks(SDL_GPUCommandBuffer* c, SceneModel** models, int count, const float vp[4][4]) {
    static VertexFrame frame;
    SDL_GPURenderPass* pass = 0; fallen_count = 0;
    for (int i = 0; i < count; i++) {
        SceneModel* model = models[i];
        float dark = model->materials ? model->materials[0].color[3] : 0;
        if (!model->flat_shadow || model->hidden || model->bones == 0 || dark <= 0 || !start_marks()) continue;
        use_bones(c, model); shadow_falls(model);
        if (pass == 0) {
            SDL_GPUColorTargetInfo color = {0};
            color.texture = marks_target; color.resolve_texture = marks;
            color.load_op = SDL_GPU_LOADOP_CLEAR; color.store_op = SDL_GPU_STOREOP_RESOLVE;
            pass = SDL_BeginGPURenderPass(c, &color, 1, 0);
            middle_part(pass, marks_part);
            SDL_BindGPUGraphicsPipeline(pass, marks_pipeline);
        }
        memcpy(frame.view_projection, vp, sizeof frame.view_projection); memcpy(frame.world, model->world, sizeof frame.world);
        SDL_PushGPUVertexUniformData(c, 0, &frame, sizeof frame);
        SDL_SetGPUBlendConstants(pass, (SDL_FColor){dark, dark, dark, dark});
        bind_mesh(pass, model->mesh->gpu);
        for (int k = 0; k < model->mesh->sub_count; k++)
            if (model->mesh->subs[k].index_count) SDL_DrawGPUIndexedPrimitives(pass, model->mesh->subs[k].index_count, 1, model->mesh->subs[k].first_index, 0, 0);
    }
    if (pass) SDL_EndGPURenderPass(pass);
    return pass != 0;
}

/* And on the ground, where nothing stands before it. */
static struct { float feet[24][4], many[4]; } standing;      /* many: how many, marks_part, and 1 while softening */
static int find_ground(const float eye[3], const float vp[4][4]) {
    enum { EDGE = 1 };      /* metres to spare around a shadow: a soft edge reaches 0.16, and one that lies a little higher or lower is seen beside its place */
    memcpy(ground.vp, vp, sizeof ground.vp); ground.side[1] = 0.02f;
    int n = 0;
    for (int i = 0; i < (int)standing.many[0]; i++) {
        const float* f = standing.feet[i];
        if (vp[0][3] * f[0] + vp[1][3] * f[1] + vp[2][3] * f[2] + vp[3][3] >= -6) memmove(standing.feet[n++], f, 16);      /* not behind the camera */
    }
    standing.many[0] = n;
    for (float side = 1; ; side *= 2) {
        square_count = 0; ground.side[0] = side;
        for (int i = 0; i < fallen_count && square_count <= SQUARES; i++) {
            int from[2], to[2], seen = 0;
            for (int k = 0; k < 2; k++) {
                from[k] = (int)floorf(fmaxf(fallen[i].low[k] - EDGE, eye[k * 2] - 60) / side); to[k] = (int)floorf(fminf(fallen[i].high[k] + EDGE, eye[k * 2] + 60) / side);
            }
            for (int k = 0; k < 4; k++) seen |= vp[0][3] * (from[0] + (k & 1 ? to[0] - from[0] + 1 : 0)) * side + vp[1][3] * 0.02f + vp[2][3] * (from[1] + (k >> 1 ? to[1] - from[1] + 1 : 0)) * side + vp[3][3] > 0;
            if (seen) for (int z = from[1]; z <= to[1]; z++) for (int x = from[0]; x <= to[0]; x++) {
                int k = 0; while (k < square_count && (ground.square[k][0] != x || ground.square[k][1] != z)) k++;
                if (k < square_count) continue;        /* another's shadow falls there too */
                if (square_count == SQUARES) { square_count++; z = to[1]; break; }
                ground.square[square_count][0] = x; ground.square[square_count++][1] = z;
            }
        }
        if (square_count <= SQUARES) return square_count > 0;
    }
}
/* Soft shadows are softened in a picture of their own, so that a 4K picture has that worked out for a quarter of its dots. */
static int blur_marks(SDL_GPUCommandBuffer* c, const float eye[3], const float vp[4][4]) {
    if (!find_ground(eye, vp)) return 0;
    if (!marks_soft) return 1;
    SDL_GPUTextureSamplerBinding t = {marks, sampler_for(0x3300)};
    SDL_GPUColorTargetInfo color = {.texture = marks_blurred, .load_op = SDL_GPU_LOADOP_CLEAR, .store_op = SDL_GPU_STOREOP_STORE};
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(c, &color, 1, 0);
    middle_part(pass, marks_part);
    standing.many[1] = 1; standing.many[2] = 1;
    SDL_PushGPUFragmentUniformData(c, 0, &standing, sizeof standing);
    SDL_BindGPUGraphicsPipeline(pass, blur_pipeline);
    SDL_PushGPUVertexUniformData(c, 0, &ground, sizeof ground);
    SDL_BindGPUFragmentSamplers(pass, 0, &t, 1);
    SDL_DrawGPUPrimitives(pass, 4, square_count, 0, 0);
    SDL_EndGPURenderPass(pass);
    return 1;
}
static void lay_marks(SDL_GPUCommandBuffer* c, SDL_GPURenderPass* pass) {
    SDL_GPUTextureSamplerBinding t = {marks_soft ? marks_blurred : marks, sampler_for(0x3300)};
    glare(pass, 0); standing.many[0] = 0; standing.many[1] = marks_part; standing.many[2] = 0;
    SDL_PushGPUFragmentUniformData(c, 0, &standing, sizeof standing);
    SDL_BindGPUGraphicsPipeline(pass, ground_pipelines[hdr]);
    SDL_PushGPUVertexUniformData(c, 0, &ground, sizeof ground);
    SDL_BindGPUFragmentSamplers(pass, 0, &t, 1);
    SDL_DrawGPUPrimitives(pass, 4, square_count, 0, 0);
}

/* The lamp's square around the fighter, slid along its light onto the floor. */
static void draw_shadow(SDL_GPUCommandBuffer* c, SDL_GPURenderPass* pass, const SceneModel* model, const SceneLights* lights, SDL_GPUTexture* map, const float vp[4][4]) {
    struct { float vp[4][4], corner[4][4]; } floor;
    const float (*axis)[4] = lights->shadow_axes;
    float settings[4] = {lights->shadow_strength, 0, 0, 0};
    SDL_GPUTextureSamplerBinding t = {map, sampler_for(0x3300)};
    memcpy(floor.vp, vp, sizeof floor.vp);
    for (int i = 0; i < 4; i++) {
        float p[3], down;
        for (int k = 0; k < 3; k++) p[k] = model->world[3][k] + SHADOW_REACH * ((i & 1 ? 1 : -1) * axis[0][k] + (i & 2 ? 1 : -1) * axis[1][k]);
        down = (lights->shadow_floor + 0.005f - p[1]) / axis[2][1];
        for (int k = 0; k < 3; k++) floor.corner[i][k] = p[k] + down * axis[2][k];
        floor.corner[i][3] = 1;
    }
    glare(pass, 0);
    SDL_BindGPUGraphicsPipeline(pass, floor_pipelines[hdr]);
    SDL_PushGPUVertexUniformData(c, 0, &floor, sizeof floor);
    SDL_PushGPUFragmentUniformData(c, 0, settings, sizeof settings);
    SDL_BindGPUFragmentSamplers(pass, 0, &t, 1);
    SDL_DrawGPUPrimitives(pass, 4, 1, 0, 0);
}

/* The PS2's routine for unlit parts does not cut triangles at the screen's edge: it leaves out those with a corner behind the eye or outside
   the 4096 x 4096 dots around a picture of 640 x 448. That is why the green beam over a goal goes away when one stands in it. */
static int ps2_draws(const NativeMesh* mesh, unsigned first, const float world[4][4], const float vp[4][4]) {
    float wide = sqrtf(vp[0][0] * vp[0][0] + vp[1][0] * vp[1][0] + vp[2][0] * vp[2][0]), high = sqrtf(vp[0][1] * vp[0][1] + vp[1][1] * vp[1][1] + vp[2][1] * vp[2][1]);
    for (int i = 0; i < 3; i++) {
        const float* p = mesh->vertices[mesh->indices[first + i]].pos;
        float w[3], o[4];
        for (int k = 0; k < 3; k++) w[k] = world[0][k] * p[0] + world[1][k] * p[1] + world[2][k] * p[2] + world[3][k];
        for (int k = 0; k < 4; k++) o[k] = vp[0][k] * w[0] + vp[1][k] * w[1] + vp[2][k] * w[2] + vp[3][k];
        if (o[3] <= 0 || o[2] < 0 || fabsf(o[0]) * high / wide * 0.75f > o[3] * 2048 / 320 || fabsf(o[1]) > o[3] * 2048 / 224) return 0;
    }
    return 1;
}

/* The lanterns that reach this piece, the nearest to the eye first. Far away they fade, so that none goes out at once when a nearer one takes its place. */
/* Of those, the ones whose light touches this one piece: a mesh may be a whole street. */
static int touching(const Box* box, const float world[4][4], const float from[6][4], const float from_color[6][4], float out[6][4], float color[6][4]) {
    int n = 0; float axis[3];
    for (int a = 0; a < 3; a++) axis[a] = world[a][0] * world[a][0] + world[a][1] * world[a][1] + world[a][2] * world[a][2];
    memset(out, 0, 6 * 16);
    for (int i = 0; i < 6 && from[i][3] > 0; i++) {
        float away = 0;
        for (int a = 0; a < 3 && axis[a] > 0; a++) {
            float x = 0; for (int k = 0; k < 3; k++) x += (from[i][k] - world[3][k]) * world[a][k];
            x /= axis[a]; float off = x < box->low[a] ? box->low[a] - x : x > box->high[a] ? x - box->high[a] : 0;
            away += off * off * axis[a];
        }
        if (away >= from[i][3] * from[i][3]) continue;
        memcpy(out[n], from[i], 16); memcpy(color[n++], from_color[i], 16);
    }
    return n;
}
/* Whether rain can be seen on this piece: only what lies flat, at the ground's height, gets wet; see soaked() in shaders.glsl. */
static int gets_wet(const ModelBuffers* b, int piece, const float world[4][4]) {
    const Box* x = &b->level[piece]; float low = world[3][1], high = low;
    if (b->resent || fabsf(world[0][1]) + fabsf(world[2][1]) > 0.02f * fabsf(world[1][1])) return 1;       /* it leans */
    if (x->low[0] > x->high[0]) return 0;
    for (int a = 0; a < 3; a++) { float p = world[a][1] * x->low[a], q = world[a][1] * x->high[a]; low += fminf(p, q); high += fmaxf(p, q); }
    return low < scene->ground + 0.5f && high > scene->ground - 0.5f;
}
static Box in_world(const Box* b, const float world[4][4]) {
    Box o; for (int k = 0; k < 3; k++) { o.low[k] = o.high[k] = world[3][k]; for (int a = 0; a < 3; a++) { float p = world[a][k] * b->low[a], q = world[a][k] * b->high[a]; o.low[k] += fminf(p, q); o.high[k] += fmaxf(p, q); } }
    return o;
}
/* Whether the glow of lava reaches it */
static int gets_hot(const ModelBuffers* b, int piece, const float world[4][4]) {
    if (b->resent) return 1;
    const Box x = in_world(&b->boxes[piece], world);
    return lava_reaches(x.low[0], x.low[2], x.high[0], x.high[2]);
}
static void pick_lamps(const ModelBuffers* b, int piece, const float world[4][4], const float from[6][4], const float from_color[6][4], float out[6][4], float color[6][4]) {
    if (b->resent) { memcpy(out, from, 6 * 16); memcpy(color, from_color, 6 * 16); } else touching(&b->boxes[piece], world, from, from_color, out, color);
}
static int near_lanterns(const SceneLights* lights, NativeMesh* mesh, const float world[4][4], float out[6][4], float color[6][4]) {
    float at[3], low[3] = {1e9f, 1e9f, 1e9f}, high[3] = {-1e9f, -1e9f, -1e9f}, far[6]; int n = 0;
    if (lights->lantern_count == 0) return 0;
    if (mesh->size == 0) {
        for (unsigned i = 0; i < mesh->vertex_count; i++) for (int k = 0; k < 3; k++) { low[k] = fminf(low[k], mesh->vertices[i].pos[k]); high[k] = fmaxf(high[k], mesh->vertices[i].pos[k]); }
        for (int k = 0; k < 3; k++) { mesh->middle[k] = (low[k] + high[k]) / 2; mesh->size += (high[k] - low[k]) * (high[k] - low[k]) / 4; }
        mesh->size = sqrtf(mesh->size) + 0.01f;
    }
    float big = sqrtf(fmaxf(world[0][0] * world[0][0] + world[0][1] * world[0][1] + world[0][2] * world[0][2], fmaxf(world[1][0] * world[1][0] + world[1][1] * world[1][1] + world[1][2] * world[1][2], world[2][0] * world[2][0] + world[2][1] * world[2][1] + world[2][2] * world[2][2])));
    for (int k = 0; k < 3; k++) at[k] = world[0][k] * mesh->middle[0] + world[1][k] * mesh->middle[1] + world[2][k] * mesh->middle[2] + world[3][k];
    float away = 0; for (int k = 0; k < 3; k++) away += (at[k] - lights->eye_from[k]) * (at[k] - lights->eye_from[k]);
    if (away > (85 + mesh->size * big) * (85 + mesh->size * big)) return 0;
    for (int i = 0; i < lights->lantern_count; i++) {
        const float* l = lights->lantern[i]; const float* shine = lights->lantern_color[i]; float d = 0, e = 0, reach = l[3] + mesh->size * big;
        if (shine[0] + shine[1] + shine[2] < 0.003f) continue;      /* by day */
        for (int k = 0; k < 3; k++) { d += (l[k] - at[k]) * (l[k] - at[k]); e += (l[k] - lights->eye_from[k]) * (l[k] - lights->eye_from[k]); }
        if (d > reach * reach || e > 70 * 70) continue;
        int to = n < 6 ? n++ : 6;
        while (to > 0 && far[to - 1] > e) { if (to < 6) { far[to] = far[to - 1]; memcpy(out[to], out[to - 1], 16); memcpy(color[to], color[to - 1], 16); } to--; }
        if (to < 6) { far[to] = e; memcpy(out[to], l, 16); memcpy(color[to], lights->lantern_color[i], 16); out[to][3] = l[3] * fminf(1, (70 - sqrtf(e)) / 20); }
    }
    return n;
}

/* How much light a house has in its windows. Each goes by a clock of its own: some are lit at dusk, others later, and most go dark during the night. */
static float at_home(float hour, const float world[4][4]) {
    if (hour < 0) return 0;
    unsigned h = (unsigned)(int)floorf(world[3][0] * 2 + 0.5f) * 73856093u ^ (unsigned)(int)floorf(world[3][2] * 2 + 0.5f) * 19349663u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    float a = (h & 255) / 255.0f, b = (h >> 8 & 255) / 255.0f, on = 17.2f + 1.6f * a, off = (h >> 16 & 7) == 0 ? 30 : 22 + 3.5f * b, t = hour < 12 ? hour + 24 : hour;     /* one in eight burns until morning */
    float up = (t - on) * 4, down = (off - t) * 12;
    up = fminf(up, down); return up <= 0 ? 0 : up >= 1 ? 1 : up;
}

/* ---- wet ground: what it reflects ---- */

static void forget_mirror(void) {
    SDL_GPUTexture** all[] = {&mirror_target, &mirrored, &mirror_depth, &dull};
    for (int i = 0; i < 4; i++) { if (*all[i]) SDL_ReleaseGPUTexture(gpu, *all[i]); *all[i] = 0; }
}
static int start_mirror(void) {
    if (mirrored) return 1;
    int w = width / 2, h = height / 2;
    SDL_GPUTextureCreateInfo t = {0};
    t.format = FINE; t.width = w; t.height = h; t.layer_count_or_depth = 1; t.num_levels = 1; t.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET; t.sample_count = smoothing;
    mirror_target = SDL_CreateGPUTexture(gpu, &t);
    t.format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT; t.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    mirror_depth = SDL_CreateGPUTexture(gpu, &t);
    t.format = FINE; t.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER; t.sample_count = SDL_GPU_SAMPLECOUNT_1; t.num_levels = 1;
    mirrored = SDL_CreateGPUTexture(gpu, &t);
    t.width = SDL_max(w / 8, 1); t.height = SDL_max(h / 8, 1); t.num_levels = 1;
    dull = SDL_CreateGPUTexture(gpu, &t);
    if (rings == 0) { t.format = SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT; t.width = t.height = 512; t.num_levels = 6; rings = SDL_CreateGPUTexture(gpu, &t); }
    if (mirror_target && mirrored && mirror_depth && dull && rings) return 1;
    forget_mirror(); return 0;
}

/* What is in view there, above the ground, and large enough from here to be worth it */
#define ABOVE 0.06f
static struct { float side[4][4], eye[3], ground; } mirror_sees;
static int reflected(const NativeMesh* mesh, const float world[4][4]) {
    float at[3], big = 0, away = 0;
    if (mesh->size == 0) return 1;      /* not measured yet */
    for (int k = 0; k < 3; k++) { at[k] = world[0][k] * mesh->middle[0] + world[1][k] * mesh->middle[1] + world[2][k] * mesh->middle[2] + world[3][k]; away += (at[k] - mirror_sees.eye[k]) * (at[k] - mirror_sees.eye[k]); }
    for (int a = 0; a < 3; a++) big = fmaxf(big, world[a][0] * world[a][0] + world[a][1] * world[a][1] + world[a][2] * world[a][2]);
    big = sqrtf(big) * mesh->size;
    for (int e = 0; e < 4; e++) if (mirror_sees.side[e][0] * at[0] + mirror_sees.side[e][1] * at[1] + mirror_sees.side[e][2] * at[2] + mirror_sees.side[e][3] < -big) return 0;
    const ModelBuffers* b = mesh->gpu;
    if (b && !b->resent) {      /* the ground itself, and what else lies flat on it, has nothing to show there */
        float top = -1e9f;
        for (int i = 0; i < mesh->sub_count; i++) if (b->boxes[i].low[0] <= b->boxes[i].high[0]) { float y = world[3][1]; for (int a = 0; a < 3; a++) y += fmaxf(world[a][1] * b->boxes[i].low[a], world[a][1] * b->boxes[i].high[a]); top = fmaxf(top, y); }
        if (top < mirror_sees.ground + ABOVE) return 0;
    }
    return at[1] + big >= mirror_sees.ground + ABOVE && away < 45 * 45 * big * big && away < (90 + big) * (90 + big);
}

/* Leaves and flowers have soft edges. Where such an edge fills in the depth, it keeps the leaves behind it from being drawn, and a line of
   whatever is farther back shows around it. So their firm dots go first, and the edges after everything solid, without filling in the depth. */
#define FIRM 0.8f
static int cut_picture(const SceneModel* model, int piece) {       /* paths and grass that lie on the ground stay below people's shadows */
    const ModelBuffers* b = model->mesh->gpu; int material = model->mesh->subs[piece].material;
    return model->edges && !b->lies[piece] && known[b->textures[material]].cut && known[b->textures[material]].cut <= model->edges && model->materials[material].color[3] == 1 && (model->edges == 1 || b->full[piece]);     /* a ghost is no edge */
}
typedef struct Sorted { SceneModel* model; float depth; int at; } Sorted;
static int mixes_usually(const SceneModel* m) { return (m->blend_from == 0 || m->blend_from == 5) && (m->blend_to == 0 || m->blend_to == 6) && !(m->opening[3] > 0); }
/* This piece hides what is behind it. */
static int is_solid(const SceneModel* model, int piece) {
    const ModelBuffers* b = model->mesh->gpu; int material = model->mesh->subs[piece].material; const SceneMaterial* m = &model->materials[material];
    return mixes_usually(model) && m->color[3] == 1 && b->full[piece] > (m->full_at_255 != 0) && b->full_pictures[material];
}
/* What lies past an edge of the picture, or behind the eye. The console's game leaves out whole objects that way; here the copies of one, which
   used to go one at a time, are drawn together. */
typedef struct { float side[5][4]; } Edges;
static Edges edges_of(const float vp[4][4]) {
    Edges o; for (int e = 0; e < 5; e++) for (int k = 0; k < 4; k++) o.side[e][k] = vp[k][3] + (e == 4 ? 0 : e & 1 ? vp[k][e >> 1] : -vp[k][e >> 1]);
    return o;
}
static int out_of_view(const Edges* edges, const ModelBuffers* b, int piece, const float world[4][4]) {
    if (b->resent) return 0;
    const Box box = in_world(&b->boxes[piece], world);
    for (int e = 0; e < 5; e++) { const float* s = edges->side[e]; float most = s[3]; for (int k = 0; k < 3; k++) most += fmaxf(s[k] * box.low[k], s[k] * box.high[k]); if (most < 0) return 1; }
    return 0;
}
/* A see-through piece that fills in the depth, and so keeps out what is drawn after it and lies behind it. near: how close it comes to the eye,
   -1 until somebody asks. */
typedef struct Veil { Box box; const SceneModel* model; int piece; const float (*world)[4]; float near; } Veil;
static float gap(const float p[3], const float a[3], const float b[3], const float c[3]) {      /* from a point to a triangle, squared; never too much */
    float u[3], v[3], n[3], d = 0, l = 0, best = 1e30f; const float* t[3] = {a, b, c}; int inside = 1;
    for (int k = 0; k < 3; k++) { u[k] = b[k] - a[k]; v[k] = c[k] - a[k]; }
    n[0] = u[1] * v[2] - u[2] * v[1]; n[1] = u[2] * v[0] - u[0] * v[2]; n[2] = u[0] * v[1] - u[1] * v[0];
    for (int k = 0; k < 3; k++) { d += n[k] * (p[k] - a[k]); l += n[k] * n[k]; }
    for (int e = 0; e < 3; e++) {
        const float *from = t[e], *to = t[(e + 1) % 3]; float s[3], q[3], along = 0, size = 0, off = 0;
        for (int k = 0; k < 3; k++) { s[k] = to[k] - from[k]; q[k] = p[k] - from[k]; along += s[k] * q[k]; size += s[k] * s[k]; }
        if ((s[1] * q[2] - s[2] * q[1]) * n[0] + (s[2] * q[0] - s[0] * q[2]) * n[1] + (s[0] * q[1] - s[1] * q[0]) * n[2] < 0) inside = 0;
        along = size > 0 ? SDL_clamp(along / size, 0, 1) : 0;
        for (int k = 0; k < 3; k++) off += (q[k] - s[k] * along) * (q[k] - s[k] * along);
        best = fminf(best, off);
    }
    return inside && l > 0 ? d * d / l : best;
}
static float nearest(const Veil* veil, const float eye[3]) {
    const SceneModel* m = veil->model; const NativeSubMesh* sub = &m->mesh->subs[veil->piece]; float best = 1e30f;
    for (unsigned i = 0; i + 2 < sub->index_count; i += 3) {
        float p[3][3];
        for (int j = 0; j < 3; j++) { const float* v = m->mesh->vertices[m->mesh->indices[sub->first_index + i + j]].pos; for (int k = 0; k < 3; k++) p[j][k] = veil->world[0][k] * v[0] + veil->world[1][k] * v[1] + veil->world[2][k] * v[2] + veil->world[3][k]; }
        best = fminf(best, gap(eye, p[0], p[1], p[2]));
    }
    return sqrtf(best);
}
static int may_cover(Veil* veil, const Box* box, const float eye[3]) {
    float far = 0;
    for (int k = 0; k < 3; k++) if (veil->box.low[k] >= fmaxf(eye[k], box->high[k]) || veil->box.high[k] <= fminf(eye[k], box->low[k])) return 0;       /* the eye and the piece are both on this side of it */
    for (int k = 0; k < 3; k++) { float d = fmaxf(fabsf(box->low[k] - eye[k]), fabsf(box->high[k] - eye[k])); far += d * d; }
    if (veil->near < 0) veil->near = nearest(veil, eye);
    return veil->near * veil->near <= far;
}
/* The game paints its arenas from the back to the front: skies and clouds in several layers over the whole picture, and then the walls over
   them. So the walls' depth goes first, and what they will cover is never worked out. The picture is the same, as long as nothing see-through
   that was there before keeps the wall itself out: through a pool, one sees what was painted before the pool, and not what came later. */
static void draw_depths(SDL_GPUCommandBuffer* c, SDL_GPURenderPass* pass, const Sorted* sorted, int n, const float vp[4][4]) {
    enum { VEILS = 96 }; static Veil veils[VEILS]; int veil_count = 0;
    const float* eye = scene->eye_from; const Edges edges = edges_of(vp);
    SceneryFrame frame; int behind = 0, bound = -1; memset(&frame, 0, sizeof frame); memcpy(frame.view_projection, vp, sizeof frame.view_projection);
    for (int i = 0; i < n; i++) {
        SceneModel* model = sorted[i].model;
        if (!model->scenery) { behind = 1; continue; }
        const ModelBuffers* b = model->mesh->gpu; int with_mesh = 0, copies = model->copy_count ? model->copy_count : 1, lies_open = model->no_depth_test || model->no_depth_write || model->sky == 2;
        for (int p = 0; p < model->mesh->sub_count; p++) {
            const NativeSubMesh* sub = &model->mesh->subs[p]; const SceneMaterial* m = &model->materials[sub->material];
            if (m->hidden || sub->index_count == 0 || m->color[3] <= 0) continue;
            if (lies_open || !is_solid(model, p)) {
                behind = 1;
                if (!model->no_depth_write) for (int k = 0; k < copies; k++) {
                    const float (*w)[4] = (const float (*)[4])(model->copy_count ? model->copies[k] : model->world);
                    if (out_of_view(&edges, b, p, w)) continue;
                    if (veil_count == VEILS || b->resent) return;
                    veils[veil_count++] = (Veil){in_world(&b->boxes[p], w), model, p, w, -1};
                }
                continue;
            }
            if (!behind || m->unlit == 1 || m->upright || b->resent) continue;
            int both = model->two_sided != 0;
            for (int k = 0; k < copies; k++) {
                memcpy(frame.world, model->copy_count ? model->copies[k] : model->world, sizeof frame.world);
                if (out_of_view(&edges, b, p, frame.world)) continue;
                const Box box = in_world(&b->boxes[p], frame.world); int covered = 0;
                for (int v = 0; v < veil_count && !covered; v++) covered = may_cover(&veils[v], &box, eye);
                if (covered) continue;
                if (!with_mesh) { bind_mesh(pass, model->mesh->gpu); with_mesh = 1; }
                if (bound != both) { SDL_BindGPUGraphicsPipeline(pass, depth_pipeline(both)); bound = both; }
                SDL_PushGPUVertexUniformData(c, 0, &frame, offsetof(SceneryFrame, lantern));
                SDL_DrawGPUIndexedPrimitives(pass, sub->index_count, 1, sub->first_index, 0, 0);
            }
        }
    }
}
static void draw_scenery(SDL_GPUCommandBuffer* c, SDL_GPURenderPass* pass, SceneModel* model, SceneLights* lights, const float vp[4][4]) {
    SceneryFrame frame;
    int soaks = lights->wet > 0 && !upside_down && mirrored && !model->sky && !model->painted && (model->blend_to == 0 || model->blend_to == 6);
    memset(frame.wet, 0, sizeof frame.wet); memcpy(frame.eye, lights->eye_from, 16);
    int heated = lights->lava > 0 && lava_map && !model->sky && !model->painted;
    memset(frame.lava, 0, sizeof frame.lava); frame.lava[1] = lights->lava_clock; frame.lava[2] = 1 / 500.0f;
    frame.eye[3] = lights->ground;
    if (soaks) { frame.wet[0] = lights->wet; frame.wet[1] = lights->rain_clock; frame.wet[2] = lights->drops; }
    ModelBuffers* b = model->mesh->gpu;
    memcpy(frame.view_projection, vp, sizeof frame.view_projection);
    memcpy(frame.world, model->world, sizeof frame.world);
    memcpy(frame.fog, lights->fog, sizeof frame.fog);
    if (model->sky && model->sky != 3) frame.fog[3] = 0;
    if (model->sky == 2) fit_depth(frame.view_projection, 0.99999f);
    memcpy(frame.opening, model->opening, sizeof frame.opening); memcpy(frame.seen_from, model->seen_from, sizeof frame.seen_from);
    float depth = lights->fog_to - lights->fog_from;
    frame.fog_range[0] = depth > 0 ? 1 / depth : 1; frame.fog_range[1] = lights->fog_to;
    frame.fog_range[3] = model->materials[0].upright;
    frame.fog_range[2] = model->painted;        /* the waves of Sindel's scream fade later than an arena's shadows and windows with the same numbers do */
    place_glows(model, frame.point_at, frame.point_color);
    if (!model->lights && !model->sky && lights->lamp_at[3] > 0) { memcpy(frame.point_at[1], lights->lamp_at, 16); memcpy(frame.point_color[1], lights->lamp_color, 16); }
    if (model->lights) {
        memcpy(frame.lamp_dir, lights->dir[0], 16); memcpy(frame.lamp_color, lights->color[0], 16); memset(frame.lamp2_color, 0, 16);
    } else {
        memcpy(frame.lamp_dir, lights->scenery_dir[0], 16); memcpy(frame.lamp_color, lights->scenery_color[0], 16);
        memcpy(frame.lamp2_dir, lights->scenery_dir[1], 16); memcpy(frame.lamp2_color, lights->scenery_color[1], 16);
    }
    float all_at[6][4] = {{0}}, all_color[6][4] = {{0}};
    memset(frame.lantern, 0, sizeof frame.lantern); memset(frame.lantern_color, 0, sizeof frame.lantern_color);
    if (!model->sky && !model->painted) near_lanterns(lights, model->mesh, model->world, all_at, all_color);      /* of copies, each asks for itself below */
    static const float none[4]; float lamps[2][4], points[2][4];
    memcpy(points, frame.point_color, sizeof points);
    memcpy(lamps[0], frame.lamp_color, 16); memcpy(lamps[1], frame.lamp2_color, 16);
    aim_highlight(share_count ? scene->eye_at : lights->eye_at, lights->scenery_shine_dir, frame.half_right, frame.half_up);
    bind_mesh(pass, b);
    enum { KEPT = 512 }; static struct { float at[6][4], color[6][4]; } kept[KEPT]; static unsigned char kept_yet[KEPT], gone[KEPT]; memset(kept_yet, 0, sizeof kept_yet);     /* the lamps of each copy, for its other pictures, and whether it is out of view */
    const Edges edges = edges_of(vp);
    int bound = -1;
    for (int i = 0; i < model->mesh->sub_count; i++) {
        NativeSubMesh* sub = &model->mesh->subs[i];
        SceneMaterial* m = &model->materials[sub->material];
        if (m->hidden || sub->index_count == 0 || m->color[3] <= 0 || (upside_down && m->grass)) continue;       /* the third: nothing of it would be seen */
        int cut = cut_picture(model, i);
        if (soft_turn && !cut) continue;
        int any = 0; for (int k = 0; k < (model->copy_count ? model->copy_count : 1); k++) { int out = out_of_view(&edges, b, i, model->copy_count ? model->copies[k] : model->world); if (k < KEPT) gone[k] = out; any |= !out; }
        if (!any) continue;
        memcpy(frame.color, m->color, sizeof frame.color); memcpy(frame.slide, m->slide, sizeof frame.slide);
        for (int k = 0; k < 4; k++) frame.ambient[k] = (model->lights ? lights->ambient : lights->scenery_ambient)[k] * m->ambient[k];
        if (model->sky && model->lights == 0) memset(frame.ambient, 0, 12);
        frame.ambient[3] = m->full_at_255 ? baked * 128 / 255 : baked;
        if (m->unlit) memset(frame.ambient, 0, 12);
        if (m->unlit == 2) memset(frame.point_color, 0, sizeof frame.point_color); else memcpy(frame.point_color, points, sizeof points);
        memcpy(frame.lamp_color, m->unlit ? none : lamps[0], 16); memcpy(frame.lamp2_color, m->unlit ? none : lamps[1], 16);
        for (int k = 0; k < 3; k++) frame.shine[k] = m->shine[k] * m->shine_limit * lights->scenery_shine_color[k];
        frame.shine[3] = m->shine[0] > 0 ? m->shine[3] : 0;
        frame.second[0] = m->shadow_covers;
        frame.second[1] = !cut ? model->cutoff : soft_turn ? -FIRM : FIRM; frame.second[2] = model->blend_from == 2; frame.second[3] = m->glare;
        int hides = is_solid(model, i);
        if (hdr) glare(pass, m->glare);
        frame.wet[0] = soaks && !m->upright && !m->burns ? lights->wet : 0; frame.wet[3] = lights->ice > 0 ? -lights->ice : m->grass ? 0.6f : 1;
        frame.lava[0] = heated && !m->lava && !m->burns ? lights->lava : 0;
        pick_lamps(b, i, frame.world, all_at, all_color, frame.lantern, frame.lantern_color);
        frame.lantern_color[0][3] = m->burns;
        memcpy(frame.pane, m->pane, 16); frame.window[0] = m->paned; frame.window[2] = m->upright; frame.window[1] = m->paned > 0 && !model->copy_count ? at_home(lights->evening, model->world) : 0;
        SDL_PushGPUFragmentUniformData(c, 0, &frame, sizeof frame);
        SDL_GPUTextureSamplerBinding t[7] = {{pick(b->textures[sub->material]), sampler_for(m->sampling)},
                                             {pick(b->shadows[sub->material]), sampler_for(m->shadow_sampling)},
                                             {soaks ? mirrored : nothing, sampler_for(0x3300)}, {heated ? lava_map : nothing, sampler_for(0x3300)}, {low_ground, sampler_for(0)},
                                             {soaks ? rings : nothing, sampler_for(0)}, {soaks ? dull : nothing, sampler_for(0x3300)}};
        SDL_BindGPUFragmentSamplers(pass, 0, t, 7);
        for (int k = 0; k < (model->copy_count ? model->copy_count : 1); k++) {
            if (k < KEPT && gone[k]) continue;
            if (model->copy_count) {
                if (upside_down && !model->sky && !reflected(model->mesh, model->copies[k])) continue;
                float was_at[6][4], was_lit = frame.window[1]; memcpy(was_at, frame.lantern, sizeof was_at);
                memcpy(frame.world, model->copies[k], sizeof frame.world);
                if (m->paned > 0) frame.window[1] = at_home(lights->evening, frame.world);
                if (lights->lantern_count && !model->sky) {
                    if (k < KEPT && kept_yet[k]) { memcpy(all_at, kept[k].at, sizeof all_at); memcpy(all_color, kept[k].color, sizeof all_color); }
                    else {
                        memset(all_at, 0, sizeof all_at); near_lanterns(lights, model->mesh, frame.world, all_at, all_color);
                        if (k < KEPT) { memcpy(kept[k].at, all_at, sizeof all_at); memcpy(kept[k].color, all_color, sizeof all_color); kept_yet[k] = 1; }
                    }
                    pick_lamps(b, i, frame.world, all_at, all_color, frame.lantern, frame.lantern_color);
                    frame.lantern_color[0][3] = m->burns;
                }
                if (was_lit != frame.window[1] || memcmp(was_at, frame.lantern, sizeof was_at)) SDL_PushGPUFragmentUniformData(c, 0, &frame, sizeof frame);
            }
            int does = frame.lava[0] > 0 && gets_hot(b, i, frame.world) ? frame.wet[0] > 0 ? ALL : HOT : frame.wet[0] > 0 && gets_wet(b, i, frame.world) ? WET : frame.lantern[0][3] > 0 && !m->burns ? LIT : PLAIN;
            if (bound != (hides | does << 1)) { bound = hides | does << 1; SDL_BindGPUGraphicsPipeline(pass, scenery_pipeline(model, hides, does)); }
            SDL_PushGPUVertexUniformData(c, 0, &frame, offsetof(SceneryFrame, lantern));     /* the lamps are for the dots alone */
            if (m->unlit != 1) { SDL_DrawGPUIndexedPrimitives(pass, sub->index_count, 1, sub->first_index, 0, 0); continue; }
            for (unsigned from = 0, at = 0; at <= sub->index_count; at += 3) {
                if (at < sub->index_count && ps2_draws(model->mesh, sub->first_index + at, frame.world, vp)) continue;
                if (at > from) SDL_DrawGPUIndexedPrimitives(pass, at - from, 1, sub->first_index + from, 0, 0);
                from = at + 3;
            }
        }
    }
}

/* ---- flat pictures ---- */

static SDL_GPUBuffer *sprite_vertices[ALL_LISTS], *sprite_indices;
static SDL_GPUTransferBuffer* sprite_upload[ALL_LISTS];
static int sprite_room[ALL_LISTS], sprite_index_room;

static SDL_GPUGraphicsPipeline* sprite_pipeline(int which, int from, int to) {
    static struct { int key; SDL_GPUGraphicsPipeline* pipeline; } made[64];
    static SDL_GPUShader *vertex, *fragments[3];
    static int count;
    int key = which | from << 3 | to << 7 | hdr << 11, on_top = which == 1;
    SDL_GPUGraphicsPipelineCreateInfo p = {0};
    SDL_GPUColorTargetDescription color = {0};
    SDL_GPUVertexBufferDescription buffer = {0, sizeof(SpriteVertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
    SDL_GPUVertexAttribute attributes[] = {
        {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(SpriteVertex, pos)},
        {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(SpriteVertex, uv)},
        {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(SpriteVertex, color)},
        {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(SpriteVertex, box)}};
    for (int i = 0; i < count; i++) if (made[i].key == key) return made[i].pipeline;
    if (count == 64) return made[0].pipeline;
    if (vertex == 0) {
        vertex = shader("sprite_vertex", SDL_GPU_SHADERSTAGE_VERTEX, 1, 0);
        fragments[0] = shader("sprite_fragment", SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 1);
        fragments[1] = shader("sprite_glow_fragment", SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 1);
        fragments[2] = shader("sprite_full_glow_fragment", SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 1);
        if (!vertex || !fragments[0] || !fragments[1] || !fragments[2]) fail("sprite shaders");
    }
    p.vertex_shader = vertex; p.fragment_shader = fragments[hdr ? blend_kind(from, to) - MIXED : 0];
    p.vertex_input_state.vertex_buffer_descriptions = &buffer; p.vertex_input_state.num_vertex_buffers = 1;
    p.vertex_input_state.vertex_attributes = attributes; p.vertex_input_state.num_vertex_attributes = 4;
    p.multisample_state.sample_count = smoothing;
    p.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    p.depth_stencil_state.enable_depth_test = which == 0;
    p.rasterizer_state.enable_depth_clip = !UNCUT || !on_top;
    color.format = FINE;
    set_blend(&color.blend_state, from, to);
    p.target_info.color_target_descriptions = &color; p.target_info.num_color_targets = 1;
    p.target_info.depth_stencil_format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT; p.target_info.has_depth_stencil_target = true;
    made[count].key = key;
    made[count].pipeline = SDL_CreateGPUGraphicsPipeline(gpu, &p);
    if (made[count].pipeline == 0) fail("sprite pipeline");
    return made[count++].pipeline;
}

static void inset(float at[2], float by[2]);
static float upright, narrow; static int crops(void);

/* The part of the picture's height that no bar covers, as talks and fatalities have them above and below. What is beneath those is not worked out. */
static float bare[2] = {0, 1};
static void find_bars(const SpriteList* l, const SpriteVertex* sent) {
    for (int i = 0; i < l->batch_count; i++) {
        const SpriteBatch* b = &l->batches[i];
        if (b->blend_from != 5 || b->blend_to != 6 || (b->pixels && !known[shared_texture(b->pixels, b->width, b->height, b->sampling)].whole)) continue;
        for (int q = 0; q < b->quads; q++) {
            const SpriteVertex *was = &l->corners[(b->first + q) * 4], *v = &sent[(b->first + q) * 4]; float low[2] = {1e9f, 1e9f}, high[2] = {-1e9f, -1e9f}; int fits = 1;
            for (int k = 0; k < 4; k++) if (was[k].color[3] < 255) fits = 0;
            for (int k = 0; k < 4 && fits; k++) for (int a = 0; a < 2; a++) { low[a] = fminf(low[a], v[k].pos[a]); high[a] = fmaxf(high[a], v[k].pos[a]); }
            if (!fits || low[0] > 0 || high[0] < 1) continue;
            for (int k = 0; k < 4; k++) if ((v[k].pos[0] != low[0] && v[k].pos[0] != high[0]) || (v[k].pos[1] != low[1] && v[k].pos[1] != high[1]) || (v[k].pos[0] == v[(k + 2) % 4].pos[0]) || (v[k].pos[1] == v[(k + 2) % 4].pos[1])) fits = 0;
            if (fits && low[1] <= 0) bare[0] = fmaxf(bare[0], high[1]);
            if (fits && high[1] >= 1) bare[1] = fminf(bare[1], low[1]);
        }
    }
}
/* Rain, sparks and shafts of light are thin things in the middle of large pictures with nothing around them: a raindrop is 4 of its picture's
   64 dots wide. All that nothing would be worked out four times for each dot of the screen, so each quad is cut down to what shows. */
typedef struct Filled { const unsigned char* pixels; unsigned int age; float from[2], to[2]; int low[2], high[2]; } Filled;     /* the part of the picture that was asked about, and where in it something is, in dots */
static const Filled* filled(const Known* k, const float from[2], const float to[2]) {
    static Filled found[512]; unsigned int at = (unsigned int)((size_t)k->pixels >> 4) * 2654435761u ^ (unsigned int)(int)(from[0] * 512) * 73856093u ^ (unsigned int)(int)(from[1] * 512) * 19349663u;
    Filled* f = &found[(at ^ at >> 15) & 511];
    if (f->pixels == k->pixels && f->age == pictures_gone && !memcmp(f->from, from, 8) && !memcmp(f->to, to, 8)) return f;
    int size[2] = {k->w, k->h}, a[2], z[2];
    for (int c = 0; c < 2; c++) { a[c] = SDL_max((int)floorf(from[c] * size[c]), 0); z[c] = SDL_min((int)ceilf(to[c] * size[c]), size[c]); f->low[c] = size[c]; f->high[c] = -1; }
    for (int y = a[1]; y < z[1]; y++) for (int x = a[0]; x < z[0]; x++) if (k->pixels[(y * k->w + x) * 4 + 3]) {
        f->low[0] = SDL_min(f->low[0], x); f->high[0] = SDL_max(f->high[0], x); f->low[1] = SDL_min(f->low[1], y); f->high[1] = SDL_max(f->high[1], y);
    }
    f->pixels = k->pixels; f->age = pictures_gone; memcpy(f->from, from, 8); memcpy(f->to, to, 8);
    return f;
}
static int trim(const Known* k, SpriteVertex v[4], const float vp[4][4]) {
    float from[2], to[2], cut[2][2], side[2] = {0, 0}, x[4], y[4];
    if (memcmp(v[0].color, v[1].color, 4) || memcmp(v[0].color, v[2].color, 4) || memcmp(v[0].color, v[3].color, 4)) return 0;
    for (int c = 0; c < 3; c++) if (fabsf(v[0].pos[c] + v[2].pos[c] - v[1].pos[c] - v[3].pos[c]) > 1e-4f * (1 + fabsf(v[0].pos[c]))) return 0;
    /* upright in its picture, one way or the other */
    int turned = v[0].uv[0] != v[1].uv[0], i = turned ? 1 : 3, j = turned ? 3 : 1;       /* i: the corner across from the first, j: the one below it */
    if (v[0].uv[1] != v[i].uv[1] || v[0].uv[0] != v[j].uv[0] || v[2].uv[0] != v[i].uv[0] || v[2].uv[1] != v[j].uv[1]) return 0;
    for (int c = 0; c < 2; c++) { from[c] = fminf(v[0].uv[c], v[2].uv[c]); to[c] = fmaxf(v[0].uv[c], v[2].uv[c]); if (from[c] < 0 || to[c] > 1 || to[c] <= from[c]) return 0; }
    for (int n = 0; n < 4; n++) {
        float w = vp[0][3] * v[n].pos[0] + vp[1][3] * v[n].pos[1] + vp[2][3] * v[n].pos[2] + vp[3][3]; if (w < 1e-3f) return 0;
        x[n] = (vp[0][0] * v[n].pos[0] + vp[1][0] * v[n].pos[1] + vp[2][0] * v[n].pos[2] + vp[3][0]) / w * width / 2;
        y[n] = (vp[0][1] * v[n].pos[0] + vp[1][1] * v[n].pos[1] + vp[2][1] * v[n].pos[2] + vp[3][1]) / w * height / 2;
    }
    side[0] = fminf(hypotf(x[i] - x[0], y[i] - y[0]), hypotf(x[2] - x[j], y[2] - y[j])); side[1] = fminf(hypotf(x[j] - x[0], y[j] - y[0]), hypotf(x[2] - x[i], y[2] - y[i]));
    const Filled* f = filled(k, from, to); float dots = 1;       /* of the picture for one of the screen: a small copy of it is softer, so it reaches farther */
    for (int c = 0; c < 2; c++) dots = fmaxf(dots, (to[c] - from[c]) * (c ? k->h : k->w) / fmaxf(side[c], 0.5f));
    if (f->high[0] < 0) { for (int n = 1; n < 4; n++) memcpy(v[n].pos, v[0].pos, 12); return 1; }
    for (int c = 0; c < 2; c++) {
        float size = c ? k->h : k->w, edge = 1 + 2 * dots, a = fmaxf((f->low[c] - edge) / size, from[c]), z = fminf((f->high[c] + 1 + edge) / size, to[c]), first = v[0].uv[c], last = v[2].uv[c];
        cut[c][0] = (first < last ? a - first : z - first) / (last - first); cut[c][1] = (first < last ? z - first : a - first) / (last - first);
    }
    if ((cut[0][1] - cut[0][0]) * (cut[1][1] - cut[1][0]) > 0.9f) return 0;
    SpriteVertex was[4]; memcpy(was, v, sizeof was);
    for (int n = 0; n < 4; n++) {
        float s = cut[0][n == i || n == 2], t = cut[1][n == j || n == 2];
        for (int c = 0; c < 3; c++) v[n].pos[c] = was[0].pos[c] + s * (was[i].pos[c] - was[0].pos[c]) + t * (was[j].pos[c] - was[0].pos[c]);
        v[n].uv[0] = was[0].uv[0] + s * (was[2].uv[0] - was[0].uv[0]); v[n].uv[1] = was[0].uv[1] + t * (was[2].uv[1] - was[0].uv[1]);
    }
    return 1;
}
/* Before any drawing: this frame's corners, and pictures not seen before. */
static void send_sprites(SDL_GPUCommandBuffer* c, int which, const float vp[4][4]) {
    SpriteList* l = sprites(which);
    Uint32 size = l->quad_count * 4 * sizeof *l->corners;
    if (l->quad_count == 0) return;
    for (int i = 0; i < l->batch_count; i++) {
        SpriteBatch* b = &l->batches[i];
        cut_out = (which == 1 || which == 4) && b->blend_from == 5;
        pick(shared_texture(b->pixels, b->width, b->height, b->sampling));
    }
    cut_out = 0;
    if (l->quad_count > sprite_index_room) {
        Uint32* list = malloc((sprite_index_room = l->quad_count * 2) * 6 * sizeof *list);
        static const int corner[6] = {0, 1, 2, 0, 2, 3};
        for (int i = 0; i < sprite_index_room * 6; i++) list[i] = i / 6 * 4 + corner[i % 6];
        if (sprite_indices) SDL_ReleaseGPUBuffer(gpu, sprite_indices);
        sprite_indices = make_buffer(SDL_GPU_BUFFERUSAGE_INDEX, list, sprite_index_room * 6 * sizeof *list);
        free(list);
    }
    if (l->quad_count > sprite_room[which]) {
        Uint32 room = (sprite_room[which] = l->quad_count * 2) * 4 * sizeof *l->corners;
        SDL_GPUBufferCreateInfo b = {SDL_GPU_BUFFERUSAGE_VERTEX, room, 0};
        SDL_GPUTransferBufferCreateInfo t = {SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, room, 0};
        if (sprite_vertices[which]) { SDL_ReleaseGPUBuffer(gpu, sprite_vertices[which]); SDL_ReleaseGPUTransferBuffer(gpu, sprite_upload[which]); }
        sprite_vertices[which] = SDL_CreateGPUBuffer(gpu, &b); sprite_upload[which] = SDL_CreateGPUTransferBuffer(gpu, &t);
    }
    SpriteVertex* to_card = to_write(sprite_upload[which], true);
    float at[2], by[2];
    memcpy(to_card, l->corners, size);
    if ((which == 0 || which >= SPRITE_LISTS)) for (int i = 0; i < l->batch_count; i++) {
        const SpriteBatch* b = &l->batches[i];
        if (b->pixels == 0 || (b->blend_from != 5 && b->blend_from != 0)) continue;
        const Known* k = &known[shared_texture(b->pixels, b->width, b->height, b->sampling)];
        if (!k->moving && !k->full) for (int q = 0; q < b->quads; q++) {
            SpriteVertex v[4]; memcpy(v, &l->corners[(b->first + q) * 4], sizeof v);
            if (trim(k, v, vp)) memcpy(&to_card[(b->first + q) * 4], v, sizeof v);
        }
    }
    inset(at, by);
    float lift = which == 1 && upright > 0 && narrow == 0 && hud_lifted() ? SDL_max((renderer_shape() / (4 / 3.0f) - by[1]) / 2, 0) : 0;       /* placed for a wider screen: the life bars go up to where they are on the original's, and the styles' names down */
    if (which && which < SPRITE_LISTS && crops()) for (int i = 0; i < l->quad_count * 4; i++) for (int k = 0; k < 2; k++) to_card[i].pos[k] = at[k] + l->corners[i].pos[k] * by[k];
    else if (which && which < SPRITE_LISTS && (by[0] < 1 || by[1] < 1)) for (int i = 0; i < l->quad_count * 4; i += 4) for (int k = 0; k < 2; k++) {
        const SpriteVertex* v = &l->corners[i];
        float least = fminf(fminf(v[0].pos[k], v[1].pos[k]), v[2].pos[k]), most = fmaxf(fmaxf(v[0].pos[k], v[1].pos[k]), v[2].pos[k]);
        float from = fminf(fminf(v[0].pos[0], v[1].pos[0]), v[2].pos[0]), till = fmaxf(fmaxf(v[0].pos[0], v[1].pos[0]), v[2].pos[0]);
        if (k == 1 && most - least <= 0.3f && from < 0.02f && till > 0.98f && (least < 0.005f || most > 0.995f)) {       /* the dark bar along an edge, above or below a scene in Konquest: it goes on to the edge */
            for (int j = 0; j < 4; j++) { float p = v[j].pos[1]; to_card[i + j].pos[1] = p < 0.005f ? fminf(p, 0) : p > 0.995f ? fmaxf(p, 1) : at[1] + p * by[1]; }
            continue;
        }
        int large = most - least > 0.3f;         /* part of a background: that still goes to the edge */
        if (most <= 0 || least >= 1) continue;    /* parked out of sight, and stays there */
        for (int j = 0; j < 4; j++) {
            float p = v[j].pos[k];
            if (!large) {       /* what would hang over the old edge stays cut off there */
                float edge = p < 0 ? 0 : p > 1 ? 1 : p;
                for (int o = 0; o < 4 && edge != p; o++) if (fabsf(v[o].pos[1 - k] - v[j].pos[1 - k]) < 0.0005f && v[o].pos[k] != p) {
                    float part = (edge - p) / (v[o].pos[k] - p);
                    for (int t = 0; t < 2; t++) to_card[i + j].uv[t] += (v[o].uv[t] - v[j].uv[t]) * part;
                    p = edge;
                }
            }
            if (!large || (p > 0.02f && p < 0.98f)) to_card[i + j].pos[k] = at[k] + p * by[k] + (k == 0 ? 0 : most < 0.34f ? -lift : least > 0.66f ? lift : 0);
            else if (large) to_card[i + j].pos[k] = p < 0.5f ? fminf(p, 0) : fmaxf(p, 1);
        }
    }
    if (which == 1) find_bars(l, to_card);
    SDL_UnmapGPUTransferBuffer(gpu, sprite_upload[which]);
    SDL_GPUTransferBufferLocation from = {sprite_upload[which], 0};
    SDL_GPUBufferRegion to = {sprite_vertices[which], 0, size};
    SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(c);
    SDL_UploadToGPUBuffer(pass, &from, &to, true);
    SDL_EndGPUCopyPass(pass);
}

static void draw_sprites(SDL_GPUCommandBuffer* c, SDL_GPURenderPass* pass, int which, const float vp[4][4]) {       /* which: SHARED_LISTS and on are drawn as 0 */
    SpriteList* l = sprites(which);
    SDL_GPUBufferBinding vb = {sprite_vertices[which], 0}, ib = {sprite_indices, 0};
    float seen[4][4]; memcpy(seen, vp, sizeof seen);
    if (l->quad_count == 0) return;
    if (which == 1) fit_depth(seen, 0.5f);
    for (int i = 0; i < l->batch_count; i++) {
        SpriteBatch* b = &l->batches[i];
        SDL_GPUTextureSamplerBinding t = {pick(shared_texture(b->pixels, b->width, b->height, b->sampling)), sampler_for(b->sampling)};
        SDL_BindGPUGraphicsPipeline(pass, sprite_pipeline(which < SPRITE_LISTS ? which : 0, b->blend_from, b->blend_to));
        if (i == 0) { SDL_BindGPUVertexBuffers(pass, 0, &vb, 1); SDL_BindGPUIndexBuffer(pass, &ib, SDL_GPU_INDEXELEMENTSIZE_32BIT); }
        if (hdr) glare(pass, 0);
        SDL_PushGPUVertexUniformData(c, 0, seen, 64);
        SDL_BindGPUFragmentSamplers(pass, 0, &t, 1);
        SDL_DrawGPUIndexedPrimitives(pass, b->quads * 6, 1, b->first * 6, 0, 0);
    }
}

static int by_depth(const void* a, const void* b) {
    const Sorted *x = a, *y = b;
    return x->depth != y->depth ? (x->depth > y->depth ? -1 : 1) : x->model != y->model ? (x->model > y->model ? 1 : -1) : x->at - y->at;
}
/* By the game's priority number, then far to near, then as listed. */
static int by_order(const void* a, const void* b) {
    const Sorted *x = a, *y = b;
    if (x->model->sky != y->model->sky) return y->model->sky - x->model->sky;      /* the backdrop goes before everything */
    if (x->model->order != y->model->order) return x->model->order - y->model->order;
    if (x->depth != y->depth) return x->depth > y->depth ? -1 : 1;
    return x->at - y->at;
}

/* The soft edges of all that, the farthest first, so that none hides another. Copies are sorted one by one. */
static void draw_edges(SDL_GPUCommandBuffer* c, SDL_GPURenderPass* pass, const Sorted* sorted, int n, SceneLights* lights, const float vp[4][4]) {
    static Sorted* edges; static int room; int count = 0;       /* at: which copy */
    for (int i = 0; i < n; i++) {
        SceneModel* m = sorted[i].model; int piece = 0, copies = m->copy_count ? m->copy_count : 1;
        if (!m->edges || !m->scenery) continue;
        while (piece < m->mesh->sub_count && (m->mesh->subs[piece].index_count == 0 || !cut_picture(m, piece))) piece++;
        if (piece == m->mesh->sub_count) continue;
        if (count + copies > room) edges = realloc(edges, (room = (count + copies) * 2) * sizeof *edges);
        const float* p = m->mesh->vertices[m->mesh->indices[m->mesh->subs[piece].first_index]].pos;
        for (int k = 0; k < copies; k++) {
            const float (*w)[4] = m->copy_count ? m->copies[k] : m->world; float d = vp[3][3];
            for (int a = 0; a < 3; a++) d += vp[a][3] * (w[0][a] * p[0] + w[1][a] * p[1] + w[2][a] * p[2] + w[3][a]);
            edges[count++] = (Sorted){m, d, k};
        }
    }
    if (count > 1) qsort(edges, count, sizeof *edges, by_depth);
    soft_turn = 1;
    for (int i = 0; i < count; i++) {
        SceneModel one = *edges[i].model;
        if (one.copy_count) { one.copies += edges[i].at; one.copy_count = 1; }
        draw_scenery(c, pass, &one, one.lights ? one.lights : lights, vp);
    }
    soft_turn = 0;
}

/* Menus are made for one shape: they stand in the middle of a wider window. Online, both players see the same picture whatever their
   windows are (exact), so there can also be bars above and below. */
static int narrow_exact;
void renderer_narrow(float widest, int exact) { narrow = upright > 0 && widest > 4 / 3.0f ? 4 / 3.0f : widest; narrow_exact = exact; }       /* upright a menu is as wide as the phone, and what it had beyond 4:3 at the sides is not seen */
static float shape_width(void) { return narrow && width > height * narrow ? height * narrow : width; }
static float shape_height(void) { return narrow && narrow_exact && height > width / narrow * 1.005f ? width / narrow : height; }
static void middle(SDL_GPURenderPass* pass) { middle_part(pass, 1); }
static void middle_part(SDL_GPURenderPass* pass, float part) {
    float wide = shape_width(), high = shape_height();
    int side = (int)((width - wide) / 2), above = (int)((height - high) / 2);
    SDL_SetGPUViewport(pass, &(SDL_GPUViewport){side * part, above * part, wide * part, high * part, 0, 1});
    if (part != 1) return;
    SDL_SetGPUScissor(pass, &(SDL_Rect){side, above, (int)wide, (int)high});
}
float renderer_shape(void) { return shape_width() / shape_height(); }
/* A phone held upright: the picture is at the top of the screen and has this shape, higher than 4:3, and below are the buttons. The camera sees as
   much from side to side as in the original, and more above and below. What lies flat on the picture is on the 4:3 in its middle. 0: not held upright. */
int renderer_is_upright(void) { return upright > 0; }
static int crops(void) { return upright > 0 && narrow > 0 && screen_laid_for() > 1.34f; }        /* a menu that was placed for a wider screen before the phone was turned */
float renderer_taller(void) { float now = renderer_shape(); return upright > 0 && now < 4 / 3.0f ? 4 / 3.0f / now : 1; }
/* Bars, words and menus are placed once, when their screen begins. If the window gets another shape later, the scene fills it at once, and
   what lies flat on it goes a little smaller into the middle until the next screen, except for what reaches an edge. */
static void inset(float at[2], float by[2]) {
    float now = renderer_shape(), then = screen_laid_for();
    if (crops()) { by[0] = then / (4 / 3.0f); by[1] = now / (4 / 3.0f); at[0] = (1 - by[0]) / 2; at[1] = (1 - by[1]) / 2; return; }
    by[0] = now > then * 1.005f ? then / now : 1; by[1] = now < then / 1.005f ? now / then : 1;
    at[0] = (1 - by[0]) / 2; at[1] = (1 - by[1]) / 2;
}

/* The picture takes the window's shape, from 4:3 on: as fine as it was asked to be, and more of it at the sides or in height. */
void renderer_resize(float shape) {
    int w = (int)(asked_w * part_asked / 2 + 0.5f) * 2, h = (int)(asked_h * part_asked / 2 + 0.5f) * 2;
    if (upright > 0) { w = SDL_min(w, h); h = (int)(w / upright / 2 + 0.5f) * 2; shape = (float)w / h; }      /* as wide as the phone is, which was asked for as the height */
    else shape = SDL_max(shape, 4 / 3.0f);
    if (shape * h > w * 1.002f) w = (int)(shape * h / 2 + 0.5f) * 2; else if (shape * h < w * 0.998f) h = (int)(w / shape / 2 + 0.5f) * 2;
    if (w == width && h == height) return;
    SDL_WaitForGPUIdle(gpu);
    width = w; height = h;
    SDL_ReleaseGPUTexture(gpu, depth);
    if (marks_target) SDL_ReleaseGPUTexture(gpu, marks_target);
    if (marks) SDL_ReleaseGPUTexture(gpu, marks);
    if (marks_blurred) SDL_ReleaseGPUTexture(gpu, marks_blurred);
    marks_target = marks = marks_blurred = 0; forget_mirror();
    depth = surface(SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, 4);
    if (!depth || !start_picture()) { fail("render surfaces"); exit(1); }
}
void renderer_part(float part) { if (part != part_asked) { part_asked = part; renderer_resize((float)width / height); } }
/* Before each picture. While somebody drags the window's edge, the old picture is shown in it, as large as fits. */
void renderer_follow_window(void) {
    static int last_w, last_h, still = 6;       /* the first time at once */
    int w, h;
    if (!window || !SDL_GetWindowSizeInPixels(window, &w, &h) || w <= 0 || h <= 0) return;
    static float last_upright; float now = touch_upright(window);
    if (w != last_w || h != last_h || now != last_upright) { if (last_w) still = 0; last_w = w; last_h = h; last_upright = now; }
    if (still <= 6 && still++ == 6) {
        upright = now; renderer_resize((float)w / h);
#ifdef __ANDROID__
        extern int own_clock; if (own_clock) android_sixty(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER, 0));      /* turning can make a new surface, which was not told yet */
#endif
    }
}
void renderer_point(float* x, float* y) {
    int w = width, h = height;
    if (window) SDL_GetWindowSizeInPixels(window, &w, &h);
    float k = SDL_min((float)w / width, (float)h / height);
    *x = ((*x * w - w / 2.0f) / k) / shape_width() + 0.5f;
    *y = ((*y * h - (upright > 0 ? height * k : h) / 2.0f) / k) / shape_height() + 0.5f;
    float at[2], by[2];
    inset(at, by);
    if (*x > 0 && *x < 1) *x = (*x - at[0]) / by[0];
    if (*y > 0 && *y < 1) *y = (*y - at[1]) / by[1];
}

/* The world as the ground reflects it: from below, at half the size, and turned upside down once more, so that what is a front stays one. Only what
   is above the ground is let through: the depth is the height above it for each metre away, which is nothing at the ground. */
/* A picture worked out from another one, or from numbers */
static int small_step(SDL_GPUCommandBuffer* c, SDL_GPUGraphicsPipeline** made, const char* name, SDL_GPUTextureFormat format, SDL_GPUTexture* to, SDL_GPUTexture* from, const float how[4]) {
    if (*made == 0) {
        SDL_GPUGraphicsPipelineCreateInfo p = {0}; SDL_GPUColorTargetDescription color = {format};
        p.vertex_shader = shader("soft_vertex", SDL_GPU_SHADERSTAGE_VERTEX, 0, 0); p.fragment_shader = shader(name, SDL_GPU_SHADERSTAGE_FRAGMENT, how != 0, from != 0);
        p.target_info.color_target_descriptions = &color; p.target_info.num_color_targets = 1;
        *made = SDL_CreateGPUGraphicsPipeline(gpu, &p);
        SDL_ReleaseGPUShader(gpu, p.vertex_shader); SDL_ReleaseGPUShader(gpu, p.fragment_shader);
        if (*made == 0) return fail(name);
    }
    SDL_GPUColorTargetInfo color = {.texture = to, .load_op = SDL_GPU_LOADOP_DONT_CARE, .store_op = SDL_GPU_STOREOP_STORE, .cycle = true};
    SDL_GPUTextureSamplerBinding t = {from, sampler_for(0x3300)};
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(c, &color, 1, 0);
    SDL_BindGPUGraphicsPipeline(pass, *made);
    if (from) SDL_BindGPUFragmentSamplers(pass, 0, &t, 1);
    if (how) SDL_PushGPUFragmentUniformData(c, 0, how, 16);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
    return 1;
}

static void draw_mirror(SDL_GPUCommandBuffer* c, const Sorted* sorted, int n, SceneLights* lights, const float vp[4][4]) {
    SDL_GPUColorTargetInfo color = {0};
    SDL_GPUDepthStencilTargetInfo z = {0};
    float m[4][4], steepest = 0.05f, (*side)[4] = mirror_sees.side;
    for (int k = 0; k < 4; k++) for (int r = 0; r < 4; r++) m[k][r] = vp[k][r] * (k == 1 ? -1 : 1) + (k == 3 ? 2 * lights->ground * vp[1][r] : 0);
    for (int i = 0; i < 4; i++) for (int k = 0; k < 4; k++) side[i][k] = m[k][3] + (i & 1 ? 1 : -1) * m[k][i >> 1];      /* what is inside the picture's edges */
    for (int i = 0; i < 4; i++) { float l = sqrtf(side[i][0] * side[i][0] + side[i][1] * side[i][1] + side[i][2] * side[i][2]); for (int k = 0; k < 4; k++) side[i][k] /= l; }
    memcpy(mirror_sees.eye, lights->eye_from, 12); mirror_sees.ground = lights->ground;
    /* the most height for a metre away, at the picture's corners: from w = a direction's share ahead */
    float ahead[3] = {m[0][3], m[1][3], m[2][3]}, right[3] = {m[0][0], m[1][0], m[2][0]}, up[3] = {m[0][1], m[1][1], m[2][1]};
    float r2 = right[0] * right[0] + right[1] * right[1] + right[2] * right[2], u2 = up[0] * up[0] + up[1] * up[1] + up[2] * up[2];
    for (int i = 0; i < 4; i++) steepest = fmaxf(steepest, ahead[1] + (i & 1 ? 1 : -1) * right[1] / r2 + (i & 2 ? 1 : -1) * up[1] / u2);
    for (int k = 0; k < 4; k++) { m[k][1] = -m[k][1]; m[k][2] = 0; }
    m[1][2] = 0.98f / steepest; m[3][2] = -(lights->ground + ABOVE) * m[1][2];

    color.texture = mirror_target; color.resolve_texture = mirrored; color.load_op = SDL_GPU_LOADOP_CLEAR; color.store_op = SDL_GPU_STOREOP_RESOLVE;
    color.clear_color = (SDL_FColor){lights->back[0], lights->back[1], lights->back[2], hdr ? 0 : 1};
    z.texture = mirror_depth; z.clear_depth = 1; z.load_op = SDL_GPU_LOADOP_CLEAR; z.store_op = SDL_GPU_STOREOP_DONT_CARE;
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(c, &color, 1, &z);
    float wide = shape_width() / 2, high = shape_height() / 2;
    SDL_SetGPUViewport(pass, &(SDL_GPUViewport){(int)((width / 2 - wide) / 2), (int)((height / 2 - high) / 2), wide, high, 0, 1});
    /* Ground is seen only below the horizon, and between the bars if there are any. So only that much of the reflection is ever looked at, and a bit more, as it is blurred and shaken. */
    float horizon = 0, flat = sqrtf(ahead[0] * ahead[0] + ahead[2] * ahead[2]);
    if (flat > 0.2f * fabsf(ahead[1])) for (int i = -1; i <= 1; i += 2) {
        float way[3]; for (int k = 0; k < 3; k++) way[k] = (k == 1 ? 0 : ahead[k] / flat) + i * right[k] / r2;
        way[1] = 0; float y = 0, w = 0; for (int k = 0; k < 3; k++) { y += way[k] * up[k]; w += way[k] * ahead[k]; }
        horizon = i < 0 ? 0.5f - y / w / 2 : fminf(horizon, 0.5f - y / w / 2);
    }
    float first = fmaxf(horizon, bare[0]) - 0.08f, last = fminf(bare[1] + 0.08f, 1); first = SDL_clamp(first, 0, 1);
    int above = (int)((height / 2 - high) / 2), from = above + (int)((1 - last) * high), to = above + (int)ceilf((1 - first) * high);
    SDL_SetGPUScissor(pass, &(SDL_Rect){0, SDL_max(from, 0), width / 2, SDL_max(SDL_min(to, height / 2) - SDL_max(from, 0), 1)});
    upside_down = 1;
    for (int i = 0; i < n; i++) {
        SceneModel* s = sorted[i].model;
        if (s->materials[0].upright || s->order > 0x12 || (!s->scenery && s->copy_count)) continue;
        if (!s->sky && s->scenery && !s->copy_count && !reflected(s->mesh, s->world)) continue;
        if (s->scenery) draw_scenery(c, pass, s, s->lights ? s->lights : lights, m);
        else for (marked_turn = 0; marked_turn < 2; marked_turn++) draw_fighter(c, pass, s, s->lights ? s->lights : lights, m);
        marked_turn = 0;
    }
    draw_sprites(c, pass, 0, m);
    upside_down = 0;
    SDL_EndGPURenderPass(pass);
    static SDL_GPUGraphicsPipeline *dulls[2], *ringing;
    if (small_step(c, &dulls[hdr], "dull_fragment", FINE, dull, mirrored, 0) && lights->drops > 0) {
        float clock[4] = {lights->rain_clock};
        if (small_step(c, &ringing, "rings_fragment", SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT, rings, 0, clock)) SDL_GenerateMipmapsForGPUTexture(c, rings);
    }
}

/* ---- lava: a map of it for the scenery, and the air that shimmers over it ---- */
static void follow_lava(const SceneLights* lights) {
    static int known_version = -1;
    if (lights->lava <= 0 || (lava_map && known_version == lights->lava_version)) return;
    if (lava_map) fill_texture(lava_map, lights->lava_map, 512, 512, 1); else lava_map = make_texture(lights->lava_map, 512, 512);
    known_version = lights->lava_version;
}
static int lines_shown(SDL_Rect at[2]);
/* Where the hot air over lava moves the picture, and how much. The last step of all, finish(), then does it. Words and bars lie still. */
static void find_heat(SDL_GPUCommandBuffer* c, SceneModel** models, int count, const SceneLights* lights, const float vp[4][4], const float flat[4][4]) {
    static SDL_GPUGraphicsPipeline *warms, *cools, *cools_all;
    struct { float eye[4], ahead[4], right[4], up[4], hero[4]; } way;
    float r2 = 0, u2 = 0, a2 = 0;
    for (int k = 0; k < 3; k++) { r2 += vp[k][0] * vp[k][0]; u2 += vp[k][1] * vp[k][1]; a2 += vp[k][3] * vp[k][3]; }
    for (int k = 0; k < 3; k++) { way.eye[k] = lights->eye_from[k]; way.ahead[k] = vp[k][3] / a2; way.right[k] = vp[k][0] / r2; way.up[k] = vp[k][1] / u2; }
    way.eye[3] = lights->lava_clock; way.ahead[3] = 1 / 500.0f; way.right[3] = (float)height / width; way.up[3] = 0;
    if (!lava_seen(way.eye, way.ahead, way.right, way.up)) return;
    if (!warms) {
        SDL_GPUGraphicsPipelineCreateInfo p = {0}; SDL_GPUColorTargetDescription d = {0};
        SDL_GPUVertexBufferDescription buffer = {0, sizeof(SpriteVertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
        SDL_GPUVertexAttribute attributes[] = {
            {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(SpriteVertex, pos)}, {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(SpriteVertex, uv)},
            {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(SpriteVertex, color)}, {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(SpriteVertex, box)}};
        d.format = SDL_GPU_TEXTUREFORMAT_R8_UNORM; p.target_info.color_target_descriptions = &d; p.target_info.num_color_targets = 1;
        p.vertex_shader = shader("soft_vertex", SDL_GPU_SHADERSTAGE_VERTEX, 0, 0); p.fragment_shader = shader("heat_fragment", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1);
        if (!p.vertex_shader || !p.fragment_shader || !(warms = SDL_CreateGPUGraphicsPipeline(gpu, &p))) { fail("hot air"); return; }
        p.fragment_shader = shader("cold_fragment", SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 0);
        if (!p.fragment_shader || !(cools_all = SDL_CreateGPUGraphicsPipeline(gpu, &p))) { fail("hot air behind the meter"); return; }
        p.vertex_shader = shader("sprite_vertex", SDL_GPU_SHADERSTAGE_VERTEX, 1, 0);
        p.vertex_input_state.vertex_buffer_descriptions = &buffer; p.vertex_input_state.num_vertex_buffers = 1; p.vertex_input_state.vertex_attributes = attributes; p.vertex_input_state.num_vertex_attributes = 4;
        p.rasterizer_state.enable_depth_clip = !UNCUT;
        if (!p.vertex_shader || !(cools = SDL_CreateGPUGraphicsPipeline(gpu, &p))) { fail("hot air behind words"); return; }
    }
    if (!cools) return;
    if (!heat) {
        SDL_GPUTextureCreateInfo t = {0};
        t.format = SDL_GPU_TEXTUREFORMAT_R8_UNORM; t.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER; t.width = SDL_max(width / 4, 1); t.height = SDL_max(height / 4, 1); t.layer_count_or_depth = t.num_levels = 1;
        if (!(heat = SDL_CreateGPUTexture(gpu, &t))) return;
    }
    way.hero[0] = way.hero[1] = -9; way.hero[2] = way.hero[3] = 0.01f;
    float nearest = 1e9f;
    for (int i = 0; i < count; i++) if (models[i]->casts_shadow && !models[i]->hidden) {        /* whoever stands nearest before the camera */
        float p[4], at[3] = {models[i]->world[3][0], models[i]->world[3][1], models[i]->world[3][2]};
        for (int k = 0; k < 4; k++) p[k] = vp[0][k] * at[0] + vp[1][k] * at[1] + vp[2][k] * at[2] + vp[3][k];
        if (p[3] < 0.5f || p[3] > nearest) continue;
        nearest = p[3]; way.hero[0] = 0.5f + 0.5f * p[0] / p[3]; way.hero[1] = 0.5f - 0.5f * p[1] / p[3];
        way.hero[3] = 0.62f * sqrtf(u2) / p[3]; way.hero[2] = 0.36f * sqrtf(r2) / p[3];
    }
    SDL_GPUColorTargetInfo color = {0};
    color.texture = heat; color.load_op = SDL_GPU_LOADOP_DONT_CARE; color.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(c, &color, 1, 0);
    SDL_BindGPUGraphicsPipeline(pass, warms);
    SDL_PushGPUFragmentUniformData(c, 0, &way, sizeof way);
    SDL_BindGPUFragmentSamplers(pass, 0, &(SDL_GPUTextureSamplerBinding){lava_map, sampler_for(0x3300)}, 1);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_Rect lines[2]; int n = lines_shown(lines);
    if (n) SDL_BindGPUGraphicsPipeline(pass, cools_all);
    for (int i = 0; i < n; i++) { SDL_SetGPUScissor(pass, &(SDL_Rect){lines[i].x / 4 - 1, lines[i].y / 4 - 1, lines[i].w / 4 + 3, lines[i].h / 4 + 3}); SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0); }
    if (n) SDL_SetGPUScissor(pass, &(SDL_Rect){0, 0, SDL_max(width / 4, 1), SDL_max(height / 4, 1)});
    const SpriteList* l = sprites(1);
    if (l->quad_count) {
        middle_part(pass, 0.25f);
        SDL_BindGPUGraphicsPipeline(pass, cools);
        SDL_BindGPUVertexBuffers(pass, 0, &(SDL_GPUBufferBinding){sprite_vertices[1], 0}, 1); SDL_BindGPUIndexBuffer(pass, &(SDL_GPUBufferBinding){sprite_indices, 0}, SDL_GPU_INDEXELEMENTSIZE_32BIT);
        float seen[4][4]; memcpy(seen, flat, sizeof seen); fit_depth(seen, 0.5f);
        SDL_PushGPUVertexUniformData(c, 0, seen, 64);
        for (int i = 0, from = 0; i <= l->quad_count; i++) {        /* but a veil over the whole picture, or what is not to be seen, keeps nothing still */
            const SpriteVertex* v = &l->corners[i * 4];
            int still = i < l->quad_count && fabsf((v[0].pos[0] - v[2].pos[0]) * (v[0].pos[1] - v[2].pos[1])) < 0.25f && v[0].color[3] + v[1].color[3] + v[2].color[3] + v[3].color[3] > 0;
            if (still) continue;
            if (i > from) SDL_DrawGPUIndexedPrimitives(pass, (i - from) * 6, 1, from * 6, 0, 0);
            from = i + 1;
        }
    }
    SDL_EndGPURenderPass(pass);
    air[0] = 1; air[1] = lights->lava_clock; air[2] = (float)height / width;
}

typedef struct { Sorted* models; int count, room; } Order;
static Order in_order(SceneModel** models, int count, const SceneLights* lights, const float vp[4][4], int particles) {
    static Order o;
    static SceneModel turned[64]; int turns = 0, n = 0;
    float yaw = particles ? atan2f(lights->eye_at[0], lights->eye_at[2]) - atan2f(shared[0].eye_at[0], shared[0].eye_at[2]) : 0;
    if (count > o.room) o.models = realloc(o.models, (o.room = count) * sizeof *o.models);
    Sorted* sorted = o.models;
    for (int i = 0; i < count; i++) {
        SceneModel* m = models[i];
        float d = 0;
        if (m->hidden || m->flat_shadow || m->unseen >> (particles ? particles - SHARED_LISTS + 1 : 0) & 1) continue;
        if (m->faces && particles && turns < 64) {        /* it was turned to the first player */
            SceneModel* t = &turned[turns++]; *t = *m; m = t;
            for (int k = 0; k < 3; k++) { float x = m->world[k][0], z = m->world[k][2]; m->world[k][0] = x * cosf(yaw) + z * sinf(yaw); m->world[k][2] = z * cosf(yaw) - x * sinf(yaw); }
        }
        if (m->order == 0x12) {     /* see-through: clip w is the distance along the camera's view */
            d = vp[3][3] + m->depth_bias;
            for (int k = 0; k < 3; k++) d += vp[k][3] * m->world[3][k];
        }
        sorted[n++] = (Sorted){m, d, i + m->turn};
    }
    qsort(sorted, n, sizeof *sorted, by_order);
    o.count = n;
    return o;
}

/* What stands in the scene, as one eye sees it. The game's order: by priority, and see-through parts from far to near. */
static void draw_view(SDL_GPUCommandBuffer* c, SDL_GPURenderPass* pass, SceneModel** models, int count, SceneLights* lights, const float vp[4][4], int particles, SceneModel** casters, int shadows, int marked_ground) {
    const Order o = in_order(models, count, lights, vp, particles); Sorted* sorted = o.models;
    int n = o.count, laid = 0;
    scene = lights;
    int marked = -1, left = 0, sprites_drawn = 0, edged = 0;
    draw_depths(c, pass, sorted, n, vp);
    for (int i = 0; i <= n; i++) {
        /* A fighter's marked pieces go after the see-through scenery behind them: they fill in the depth too, and would keep it from being drawn. */
        if (i == n || (sorted[i].model->order >= 0x12 && !sorted[i].model->sky)) {
            if (marked < 0) for (int k = marked = left = 0; k < i; k++) if (!sorted[k].model->scenery && sorted[k].model->order < 0x12) {
                sorted[k].depth = vp[3][3];
                for (int j = 0; j < 3; j++) sorted[k].depth += vp[j][3] * sorted[k].model->world[3][j];
                marked = k + 1; left++;
            }
            marked_turn = 1;
            while (left > 0) {      /* the farthest first */
                int far = -1;
                for (int k = 0; k < marked; k++) if (!sorted[k].model->scenery && sorted[k].model->order < 0x12 && sorted[k].at >= 0 && (far < 0 || sorted[k].depth > sorted[far].depth)) far = k;
                if (far < 0 || (i < n && sorted[i].model->order == 0x12 && sorted[i].depth > sorted[far].depth)) break;
                draw_fighter(c, pass, sorted[far].model, sorted[far].model->lights ? sorted[far].model->lights : lights, vp);
                sorted[far].at = -1; left--;
            }
            marked_turn = 0;
        }
        if (i == n || (sorted[i].model->order > 0x12 && !sorted[i].model->sky)) {       /* 0x12 has solid buildings too */
            if (!edged) draw_edges(c, pass, sorted, i, lights, vp);
            edged = 1;
        }
        if (i == n) break;
        if (sorted[i].model->order > SHADOW_ORDER && !sorted[i].model->sky) while (laid < shadows) { draw_shadow(c, pass, casters[laid], lights, shadow_maps[laid], vp); laid++; }
        if (marked_ground && sorted[i].model->order > SHADOW_ORDER && !sorted[i].model->sky) { lay_marks(c, pass); marked_ground = 0; }
        if (sorted[i].model->over_sprites && !sprites_drawn) { draw_sprites(c, pass, particles, vp); sprites_drawn = 1; }
        (sorted[i].model->scenery ? draw_scenery : draw_fighter)(c, pass, sorted[i].model, sorted[i].model->lights ? sorted[i].model->lights : lights, vp);
    }
    if (!sprites_drawn) draw_sprites(c, pass, particles, vp);
}

static void draw_scene(SDL_GPUCommandBuffer* c, SceneModel** models, int count, SceneLights* lights, const float vp[4][4]) {
    static const float flat[4][4] = {{2, 0, 0, 0}, {0, -2, 0, 0}, {0, 0, 1, 0}, {-1, 1, 0, 1}};
    SDL_GPUColorTargetInfo color = {0};
    SDL_GPUDepthStencilTargetInfo z = {0};
    scene = lights;
    for (int i = 0; i < count; i++) if (models[i]->mesh->gpu == 0) models[i]->mesh->gpu = upload(models[i]); else {
        follow_pictures(models[i]);
        if (models[i]->mesh->moved) resend(models[i]->mesh->gpu, models[i]->mesh);
    }
    for (int i = 0; i < count; i++) models[i]->mesh->moved = 0;

    bare[0] = 0; bare[1] = 1;
    for (int i = 0; i < SPRITE_LISTS + (share_count > 1 ? share_count - 1 : 0); i++) send_sprites(c, i, share_count ? (const float (*)[4])shared[i < SPRITE_LISTS ? 0 : i - SPRITE_LISTS + 1].view_projection : vp);
    follow_lava(lights);
    SceneModel* casters[STAGE_FIGHTERS];
    int shadows = 0;
    if (lights->shadow_strength > 0 && fabsf(lights->shadow_axes[2][1]) > 0.05f)
        for (int i = 0; i < count && shadows < STAGE_FIGHTERS; i++) if (models[i]->casts_shadow && !models[i]->hidden) {
            draw_outline(c, models[i], lights, shadow_maps[shadows]);
            casters[shadows++] = models[i];
        }

    int marked_ground = (follow_soft(lights->soft_shadows), draw_marks(c, models, count, vp));
    if (marked_ground) {
        standing.many[0] = 0;
        for (int k = 0; k < count && marks_soft; k++) if (models[k]->flat_shadow && !models[k]->hidden && standing.many[0] < 24) memcpy(standing.feet[(int)standing.many[0]++], models[k]->feet, 12);
        marked_ground = blur_marks(c, lights->eye_from, vp);
    }
    color = (SDL_GPUColorTargetInfo){0};
    color.texture = target; color.resolve_texture = resolved;
    color.load_op = SDL_GPU_LOADOP_CLEAR; color.store_op = SDL_GPU_STOREOP_RESOLVE;
    color.clear_color = (SDL_FColor){lights->back[0], lights->back[1], lights->back[2], hdr ? 0 : 1};
    z.texture = depth; z.clear_depth = 1; z.load_op = SDL_GPU_LOADOP_CLEAR; z.store_op = SDL_GPU_STOREOP_DONT_CARE;
    if (lights->wet > 0 && share_count == 0 && lights->eye_from[1] > lights->ground && start_mirror()) { const Order o = in_order(models, count, lights, vp, 0); draw_mirror(c, o.models, o.count, lights, vp); }
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(c, &color, 1, &z);
    middle(pass);
    if (share_count == 0 && lights->lava <= 0 && (bare[0] > 0 || bare[1] < 1)) {       /* the air over lava takes its picture from a little beside */
        float wide = shape_width(), high = shape_height(); int above = (int)((height - high) / 2), from = (int)floorf(fminf(bare[0], 1) * high), to = (int)ceilf(fmaxf(bare[1], 0) * high);
        SDL_SetGPUScissor(pass, &(SDL_Rect){(int)((width - wide) / 2), above + SDL_min(from, (int)high - 1), (int)wide, SDL_max(SDL_min(to, (int)high) - from, 1)});
    }
    int over = boards_in_front();
    draw_sprites(c, pass, 2, flat);
    for (int i = 3; i <= 4 && !over; i++) draw_sprites(c, pass, i, flat);
    if (share_count == 0) draw_view(c, pass, models, count, lights, vp, 0, casters, shadows, marked_ground);
    for (int i = 0; i < share_count; i++) {
        const Share* s = &shared[i]; SceneLights seen = *lights; memcpy(seen.eye_at, s->eye_at, sizeof seen.eye_at); memcpy(seen.eye_from, s->eye_from, sizeof seen.eye_from);
        int x = (int)(s->x * width + 0.5f), y = (int)(s->y * height + 0.5f), w = (int)((s->x + s->w) * width + 0.5f) - x, h = (int)((s->y + s->h) * height + 0.5f) - y;
        SDL_SetGPUViewport(pass, &(SDL_GPUViewport){x, y, w, h, 0, 1}); SDL_SetGPUScissor(pass, &(SDL_Rect){x, y, w, h});
        draw_view(c, pass, models, count, &seen, s->view_projection, i ? SHARED_LISTS + i - 1 : 0, casters, shadows, 0);
    }
    scene = lights;
    if (share_count) middle(pass);
    for (int i = 3; i <= 4 && over; i++) draw_sprites(c, pass, i, flat);
    middle(pass); draw_sprites(c, pass, 1, flat);      /* bars and words: in this pass, as a picture of this size costs much to put away and take up again */
    SDL_EndGPURenderPass(pass);
    air[0] = 0;
    if (lights->lava > 0) find_heat(c, models, count, lights, vp, flat);
    send_loaded();      /* before the scene itself goes */
}

/* The PS2 game shows every picture, health bars and all, a little flatter and lighter: x 122/128 + 14. It keeps 5 bits per
   colour, and dropping the rest makes every shade about 4 darker than that, black 3. */
static float level[4] = {122 / 128.0f, 11 / 255.0f, 1 / 255.0f, 0};
void renderer_deep_blacks(int on) { level[0] = on ? 1 : 122 / 128.0f; level[1] = on ? 0 : 11 / 255.0f; level[2] = on ? 0 : 1 / 255.0f; }
/* The CRT look at full strength: how much more light the middle shades give and how much stronger colours are, as in a recording
   of João's television, and how much of the light of bright places spreads. */
static float tube[4] = {6, 1.5f, 0.5f, 0};
void renderer_crt(float strength) { if (getenv("MKD_TUBE")) sscanf(getenv("MKD_TUBE"), "%f,%f,%f", &tube[0], &tube[1], &tube[2]); tube[3] = strength; level[3] = strength * tube[2]; }

#ifdef SDL_PLATFORM_TVOS
enum { ASK_ROOM = 1 };
static const float SCREEN_POWER = 2.4f;     /* a television without HDR darkens dark shades as a tube did; a computer's screen a little less */
#else
enum { ASK_ROOM = 0 };
static const float SCREEN_POWER = 2.2f;
#endif
/* HDR: how strong the light brighter than white is, 0 for none. It is there only while the screen has room for it. */
static float hdr_strength, screen_room = 1;
static int film_on;
static float square;
void renderer_hdr(float strength) { hdr_strength = strength; }
void renderer_hdr_square(float level) { square = level; }
int renderer_bright(void) { return hdr; }
int renderer_knows_room(void) { return !ASK_ROOM && !getenv("MKD_ASK_ROOM"); }
static void follow_screen(void) {
    static float asked = -1;
    if (asked < 0) asked = getenv("MKD_ROOM") ? atof(getenv("MKD_ROOM")) : 0;      /* for tests without such a screen */
    int now = asked > 1 && !window && hdr_strength > 0;
    SDL_GPUPresentMode pace = SDL_GPU_PRESENTMODE_VSYNC;
#ifdef __ANDROID__
    extern int own_clock; if (own_clock) pace = SDL_GPU_PRESENTMODE_MAILBOX;
#endif
    if (window && hdr_strength > 0) {
#ifdef SDL_PLATFORM_TVOS
        extern int tv_has_hdr(void);        /* topshelf.m; how bright the television gets, only the player can say */
        screen_room = tv_has_hdr() ? hdr_room() : 1;
#else
        screen_room = SDL_GetFloatProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_HDR_HEADROOM_FLOAT, 1);
#endif
        now = screen_room > 1 && SDL_WindowSupportsGPUSwapchainComposition(gpu, window, SDL_GPU_SWAPCHAINCOMPOSITION_HDR_EXTENDED_LINEAR);
    }
    if (asked > 1) screen_room = asked;
    static float told;
    if (hdr_strength > 0 && screen_room != told && getenv("MKD_ROOM_TOLD")) fprintf(stderr, "room above white: %.2f of %.2f\n", told = screen_room, window ? SDL_GetFloatProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_SDR_WHITE_LEVEL_FLOAT, 1) : 1);
    now = now && SDL_GPUTextureSupportsFormat(gpu, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_UNORM, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
    if (now == hdr) return;
    SDL_WaitForGPUIdle(gpu);
    if (window && !SDL_SetGPUSwapchainParameters(gpu, window, now ? SDL_GPU_SWAPCHAINCOMPOSITION_HDR_EXTENDED_LINEAR : SDL_GPU_SWAPCHAINCOMPOSITION_SDR, pace)) { fail("HDR"); hdr_strength = 0; return; }
    hdr = now;
    if (!start_picture()) exit(1);
}

/* What a television's tube spreads around bright places: the picture as light, a quarter as large and in ever smaller copies,
   and from those the glow. */
static SDL_GPUTexture* tones;
static SDL_GPUSampler* tone_sampler;
/* The light that a screen gives for each colour, in a cube of 32 by 32 by 32, as working it out takes six powers for each dot of the picture. A television
   with a tube was set to be vivid. tube: how much more light it gives in the middle shades and how much stronger colours are, black and white stay;
   how a screen without HDR darkens its own shades; how much of all this. Kept as its square root, which comes closest to what the eye sees. */
#ifdef __ANDROID__      /* chips there need not blend whole numbers of 16 bits */
static const SDL_GPUTextureFormat TONE_FORMAT = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
static Uint16 tone(float v) { __fp16 half = v; Uint16 bits; memcpy(&bits, &half, 2); return bits; }
#else
static const SDL_GPUTextureFormat TONE_FORMAT = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_UNORM;
static Uint16 tone(float v) { return (Uint16)(v * 65535 + 0.5f); }
#endif
static int make_tones(SDL_GPUCommandBuffer* c, const float tube[4]) {
    enum { SIDE = 32 }; static float made_for[4] = {-1}; const float K[3] = {0.299f, 0.587f, 0.114f};
    if (tones && !memcmp(made_for, tube, sizeof made_for)) return 1;
    if (!tones) {
        SDL_GPUTextureCreateInfo t = {0}; SDL_GPUSamplerCreateInfo s = {0};
        t.type = SDL_GPU_TEXTURETYPE_3D; t.format = TONE_FORMAT; t.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER; t.width = t.height = t.layer_count_or_depth = SIDE; t.num_levels = 1;
        s.min_filter = s.mag_filter = SDL_GPU_FILTER_LINEAR; s.address_mode_u = s.address_mode_v = s.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        tones = SDL_CreateGPUTexture(gpu, &t); tone_sampler = SDL_CreateGPUSampler(gpu, &s);
        if (!tones || !tone_sampler) return fail("tones");
    }
    SDL_GPUTransferBufferCreateInfo b = {SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, SIDE * SIDE * SIDE * 8, 0};
    SDL_GPUTransferBuffer* sent = SDL_CreateGPUTransferBuffer(gpu, &b); Uint16* to = sent ? to_write(sent, false) : 0;
    if (!to) return fail("tones");
    for (int i = 0; i < SIDE * SIDE * SIDE; i++) {
        float v[3] = {i % SIDE / (SIDE - 1.0f), i / SIDE % SIDE / (SIDE - 1.0f), i / SIDE / SIDE / (SIDE - 1.0f)}, light[3], most = 0, grey = v[0] * K[0] + v[1] * K[1] + v[2] * K[2];
        for (int k = 0; k < 3; k++) { light[k] = powf(SDL_clamp(grey + (v[k] - grey) * tube[1], 0, 1), 2.4f); most = fmaxf(most, light[k]); }
        for (int k = 0; k < 3; k++) {
            float plain = tube[2] > 0 ? powf(v[k], tube[2]) : v[k] > 0.04045f ? powf((v[k] + 0.055f) / 1.055f, 2.4f) : v[k] / 12.92f;
            float vivid = light[k] * tube[0] / (1 + (tube[0] - 1) * most), all = tube[3] > 0 ? plain + (vivid - plain) * tube[3] : plain;
            to[i * 4 + k] = tone(sqrtf(SDL_clamp(all, 0, 1)));
        }
        to[i * 4 + 3] = tone(1);
    }
    SDL_UnmapGPUTransferBuffer(gpu, sent);
    SDL_GPUTextureTransferInfo from = {sent, 0, SIDE, SIDE}; SDL_GPUTextureRegion where = {.texture = tones, .w = SIDE, .h = SIDE, .d = SIDE};
    SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(c); SDL_UploadToGPUTexture(pass, &from, &where, false); SDL_EndGPUCopyPass(pass);
    SDL_ReleaseGPUTransferBuffer(gpu, sent); memcpy(made_for, tube, sizeof made_for);
    return 1;
}
static SDL_GPUTexture* tube_glow(SDL_GPUCommandBuffer* c, SDL_GPUSampler* edge, const float how[16]) {
    static SDL_GPUTexture* small[2]; static SDL_GPUGraphicsPipeline* pipelines[2]; static int w, h;
    static const char* const names[2] = {"spread_fragment", "around_fragment"};
    if (small[0] == 0 || w != SDL_max(width / 4, 1) || h != SDL_max(height / 4, 1)) {
        w = SDL_max(width / 4, 1); h = SDL_max(height / 4, 1);
        for (int i = 0; i < 2; i++) {
            SDL_GPUTextureCreateInfo info = {0};
            if (small[i]) SDL_ReleaseGPUTexture(gpu, small[i]);
            info.format = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT; info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
            info.width = i ? SDL_max(w / 2, 1) : w; info.height = i ? SDL_max(h / 2, 1) : h; info.layer_count_or_depth = 1; info.num_levels = 1;       /* the glow itself is so soft that half the dots do */
            while (i == 0 && info.num_levels < 8 && SDL_min(w, h) >> info.num_levels) info.num_levels++;
            small[i] = SDL_CreateGPUTexture(gpu, &info);
        }
    }
    for (int i = 0; i < 2; i++) {
        if (pipelines[i] == 0) {
            SDL_GPUGraphicsPipelineCreateInfo p = {0};
            SDL_GPUColorTargetDescription color = {SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT};
            p.vertex_shader = shader("soft_vertex", SDL_GPU_SHADERSTAGE_VERTEX, 0, 0);
            p.fragment_shader = shader(names[i], SDL_GPU_SHADERSTAGE_FRAGMENT, i == 0, i ? 1 : 2);
            p.target_info.color_target_descriptions = &color; p.target_info.num_color_targets = 1;
            pipelines[i] = SDL_CreateGPUGraphicsPipeline(gpu, &p);
            SDL_ReleaseGPUShader(gpu, p.vertex_shader); SDL_ReleaseGPUShader(gpu, p.fragment_shader);
        }
        if (small[i] == 0 || pipelines[i] == 0) { fail("the glow around bright places"); return 0; }
        SDL_GPUColorTargetInfo to = {0};
        SDL_GPUTextureSamplerBinding t[2] = {{i ? small[0] : resolved, edge}, {tones, tone_sampler}};
        to.texture = small[i]; to.load_op = SDL_GPU_LOADOP_DONT_CARE; to.store_op = SDL_GPU_STOREOP_STORE; to.cycle = true;
        SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(c, &to, 1, 0);
        SDL_BindGPUGraphicsPipeline(pass, pipelines[i]);
        SDL_BindGPUFragmentSamplers(pass, 0, t, i ? 1 : 2);
        if (i == 0) SDL_PushGPUFragmentUniformData(c, 0, how, 24 * sizeof *how);
        SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
        SDL_EndGPURenderPass(pass);
        if (i == 0) SDL_GenerateMipmapsForGPUTexture(c, small[0]);
    }
    return small[1];
}

static int soft_picture;        /* Konquest's setting */
/* Puts the picture on a screen or into a file, as large as fits. */
static void finish(SDL_GPUCommandBuffer* c, SDL_GPUTexture* to, SDL_GPUTextureFormat format, Uint32 w, Uint32 h, int bright) {
    static SDL_GPUGraphicsPipeline* made[4];
    static SDL_GPUTextureFormat made_for[4];
    static SDL_GPUSampler* edge;
    int which = 2 * bright + !(made_for[2 * bright] == format || made[2 * bright] == 0);
    if (made[which] == 0 || made_for[which] != format) {
        SDL_GPUGraphicsPipelineCreateInfo p = {0};
        SDL_GPUColorTargetDescription color = {format};
        SDL_GPUSamplerCreateInfo s = {0};
        p.vertex_shader = shader("soft_vertex", SDL_GPU_SHADERSTAGE_VERTEX, 0, 0);
        p.fragment_shader = shader(bright ? "bright_fragment" : "finish_fragment", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 4);
        p.target_info.color_target_descriptions = &color; p.target_info.num_color_targets = 1;
        made[which] = SDL_CreateGPUGraphicsPipeline(gpu, &p); made_for[which] = format;
        SDL_ReleaseGPUShader(gpu, p.vertex_shader); SDL_ReleaseGPUShader(gpu, p.fragment_shader);
        s.min_filter = s.mag_filter = SDL_GPU_FILTER_LINEAR; s.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR; s.max_lod = 16;
        s.address_mode_u = s.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        if (edge == 0) edge = SDL_CreateGPUSampler(gpu, &s);
        if (made[which] == 0) { fail("the last step"); return; }
    }
    SDL_GPUColorTargetInfo target_info = {0};
    float k = SDL_min((float)w / width, (float)h / height);
    SDL_GPUViewport view = {(w - width * k) / 2, upright > 0 ? 0 : (h - height * k) / 2, width * k, height * k, 0, 1};
    if (view.w > w * 0.995f && view.h > h * 0.995f) { view.x = view.y = 0; view.w = w; view.h = h; }      /* no line at an edge from rounding */
    float how[24] = {level[0], level[1], level[2], level[3], film_on || !bright ? 0 : hdr_strength, screen_room, window ? SDL_GetFloatProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_SDR_WHITE_LEVEL_FLOAT, 1) : 1, bright && format == SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
        view.x + view.w * 0.5f, view.y + view.h * 0.48f, view.h * 0.15f, square, tube[0], tube[1], bright ? 0 : SCREEN_POWER, tube[3],
        soft_picture ? 0.75f / 448 * height / width : 0, soft_picture ? 0.75f / 448 : 0, soft_picture && !film_on ? 0.8f : 0, 0};
    if (!make_tones(c, how + 12)) return;
    SDL_GPUTexture* glow = tube[3] > 0 ? tube_glow(c, edge, how) : 0;
    if (glow == 0) how[3] = how[15] = 0;
    if (air[0] > 0 && heat && !film_on) memcpy(how + 20, air, 16);
    SDL_GPUTextureSamplerBinding t[4] = {{resolved, edge}, {glow ? glow : resolved, edge}, {tones, tone_sampler}, {how[20] > 0 ? heat : nothing, edge}};
    target_info.texture = to; target_info.load_op = SDL_GPU_LOADOP_CLEAR; target_info.store_op = SDL_GPU_STOREOP_STORE;
    target_info.clear_color.a = 1;
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(c, &target_info, 1, 0);
    SDL_SetGPUViewport(pass, &view);
    if (upright > 0) { float high = shape_height() * k; SDL_SetGPUScissor(pass, &(SDL_Rect){0, (int)((view.h - high) / 2), (int)w, (int)(high + 0.5f)}); }      /* beside a menu it is as black as below the picture */
    SDL_BindGPUGraphicsPipeline(pass, made[which]);
    SDL_BindGPUFragmentSamplers(pass, 0, t, 4);
    SDL_PushGPUFragmentUniformData(c, 0, how, sizeof how);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
}

/* A video fills the picture, as far as its own shape allows. */
static int draw_film(SDL_GPUCommandBuffer* c) {
    static SDL_GPUTexture* film;
    static int film_w, film_h, shown;
    int w, h, turn;
    const unsigned char* pixels = film_picture(&w, &h, &turn);
    if (pixels == 0) return 0;
    if (film == 0 || w != film_w || h != film_h) { if (film) SDL_ReleaseGPUTexture(gpu, film); film = make_texture(pixels, film_w = w, film_h = h); }
    else if (turn != shown) fill_texture(film, pixels, w, h, 1);
    shown = turn;
    send_loaded();
    SDL_GPUBlitInfo b = {0};
    float shape = film_shape(), across = SDL_min(width, height * shape), down = across / shape;
    b.source.texture = film; b.source.w = w; b.source.h = h;
    b.destination.texture = resolved; b.destination.x = (Uint32)((width - across) / 2); b.destination.y = (Uint32)((height - down) / 2); b.destination.w = (Uint32)across; b.destination.h = (Uint32)down;
    b.load_op = SDL_GPU_LOADOP_CLEAR; b.clear_color.a = 1; b.filter = SDL_GPU_FILTER_LINEAR;
    SDL_BlitGPUTexture(c, &b);
    return 1;
}

/* Words in the lower left corner, whatever the game is showing: a line of plain letters, white on black. */
typedef struct Line { SDL_GPUTexture* picture; int w, h; } Line;
static void write_line(Line* to, const char* words) {
    SDL_Surface* s = SDL_CreateSurface((int)strlen(words) * 8 + 8, 16, SDL_PIXELFORMAT_RGBA32);
    SDL_Renderer* r = s ? SDL_CreateSoftwareRenderer(s) : 0;
    if (r == 0) { if (s) SDL_DestroySurface(s); return; }
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255); SDL_RenderClear(r);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 255); SDL_RenderDebugText(r, 4, 4, words); SDL_RenderPresent(r);
    for (int i = 0; i < s->w * s->h; i++) ((unsigned char*)s->pixels)[i * 4 + 3] = 0;       /* it is no light, see shaders.glsl */
    int again = to->picture && to->w == s->w;
    if (!again) { if (to->picture) SDL_ReleaseGPUTexture(gpu, to->picture); to->picture = empty_texture(to->w = s->w, to->h = s->h, 1); }
    if (to->picture) send_pixels(to->picture, s->pixels, s->w, s->h, again);
    SDL_DestroyRenderer(r); SDL_DestroySurface(s);
}
static int line_place(const Line* l, int from_below, SDL_Rect* to) {
    int times = SDL_max(height / 360, 1);
    if (l->picture == 0 || l->w * times + 32 * times > width) return 0;
    *to = (SDL_Rect){16 * times, height - (from_below + l->h) * times, l->w * times, l->h * times};
    return 1;
}
static void put_line(SDL_GPUCommandBuffer* c, const Line* l, int from_below) {
    SDL_GPUBlitInfo b = {0}; SDL_Rect to;
    if (!line_place(l, from_below, &to)) return;
    b.source.texture = l->picture; b.source.w = l->w; b.source.h = l->h;
    b.destination.texture = resolved; b.destination.x = to.x; b.destination.y = to.y; b.destination.w = to.w; b.destination.h = to.h;
    b.load_op = SDL_GPU_LOADOP_LOAD; b.filter = SDL_GPU_FILTER_NEAREST;
    SDL_BlitGPUTexture(c, &b);
}
static Line notice, meter;
static Uint64 notice_until;
static int metering;
void renderer_say(const char* words) { write_line(&notice, words); notice_until = SDL_GetTicks() + 1500; }
void renderer_meter(int on) { metering = on; }
/* Written twice a second: the pictures of the last second, how long the slowest of them took to come, and the picture's lines, as src/ease.c may change them. */
static void follow_meter(void) {
    enum { KEPT = 256 }; static Uint64 at[KEPT], written; static unsigned int n; static int was;
    Uint64 now = SDL_GetTicksNS(); char words[64]; int count = 0; float slowest = 0;
    if (!metering) { was = 0; return; }
    if (!was) { was = 1; n = 0; written = now; if (meter.picture) SDL_ReleaseGPUTexture(gpu, meter.picture); meter.picture = 0; }
    at[n++ % KEPT] = now;
    if (now - written < SDL_NS_PER_SECOND / 2) return;
    written = now;
    for (unsigned int k = n - 1; k > 0 && n - k < KEPT && now - at[(k - 1) % KEPT] < SDL_NS_PER_SECOND; k--) { count++; slowest = SDL_max(slowest, (at[k % KEPT] - at[(k - 1) % KEPT]) / 1e6f); }
    if (count == 0) return;
    SDL_snprintf(words, sizeof words, "%3.0f FPS  SLOWEST %3.0f MS  %d LINES", count * 1e9 / (now - at[(n - 1 - count) % KEPT]), slowest, height);
    write_line(&meter, words);
}
static int lines_shown(SDL_Rect at[2]) {
    int n = metering && line_place(&meter, 8, &at[0]);
    return n + (notice.picture && SDL_GetTicks() <= notice_until && line_place(&notice, metering ? 28 : 16, &at[n]));
}
static void draw_notice(SDL_GPUCommandBuffer* c) {
    int says = notice.picture && SDL_GetTicks() <= notice_until;
    follow_meter();
    if (!says && !metering) return;
    send_loaded();
    if (metering) put_line(c, &meter, 8);
    if (says) put_line(c, &notice, metering ? 28 : 16);
}

/* The buttons for playing on the screen of a phone or tablet. They are no part of the game's picture: they lie over it as sharp as the
   screen is, at the same size whatever the picture does. */
#ifdef MKD_PHONE
#include "touch.h"
#include "words.h"
static void draw_signs(SDL_GPUCommandBuffer* c, SDL_GPUTexture* to, SDL_GPUTextureFormat format, Uint32 w, Uint32 h) {
    enum { MOST = 24 };
    static SDL_GPUGraphicsPipeline* made; static SDL_GPUTextureFormat made_for;
    static SDL_GPUTexture* picture; static SDL_GPUSampler* smooth; static float drawn_for; static int drawn_in;
    TouchSign s[MOST];
    float all[3 * MOST][4] = {{0}}, across, down, dots = touch_window(window, &across, &down);
    int n = touch_signs(s, MOST);
    if (n == 0 || dots <= 0) return;
    if (picture == 0 || drawn_for != dots || drawn_in != game_language()) {
        int pw, ph;
        drawn_in = game_language();
        unsigned char* pixels = touch_picture(drawn_for = dots, &pw, &ph);
        if (pixels == 0) return;
        if (picture) SDL_ReleaseGPUTexture(gpu, picture);
        picture = empty_texture(pw, ph, 1); send_pixels(picture, pixels, pw, ph, 0);
        send_loaded(); free(pixels);
    }
    if (made == 0 || made_for != format) {
        SDL_GPUGraphicsPipelineCreateInfo p = {0};
        SDL_GPUColorTargetDescription color = {format};
        SDL_GPUSamplerCreateInfo how = {0};
        color.blend_state.enable_blend = true;
        color.blend_state.src_color_blendfactor = color.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        color.blend_state.dst_color_blendfactor = color.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        p.vertex_shader = shader("touch_vertex", SDL_GPU_SHADERSTAGE_VERTEX, 1, 0);
        p.fragment_shader = shader("touch_fragment", SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 1);
        p.target_info.color_target_descriptions = &color; p.target_info.num_color_targets = 1;
        if (made) SDL_ReleaseGPUGraphicsPipeline(gpu, made);
        made = SDL_CreateGPUGraphicsPipeline(gpu, &p); made_for = format;
        SDL_ReleaseGPUShader(gpu, p.vertex_shader); SDL_ReleaseGPUShader(gpu, p.fragment_shader);
        how.min_filter = how.mag_filter = SDL_GPU_FILTER_LINEAR;
        how.address_mode_u = how.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        if (smooth == 0) smooth = SDL_CreateGPUSampler(gpu, &how);
        if (made == 0) { fail("the buttons to touch"); return; }
    }
    for (int i = 0; i < n; i++) {
        float place[4] = {s[i].x / across, s[i].y / down, s[i].w / across, s[i].h / down};
        memcpy(all[i], place, 16); memcpy(all[MOST + i], s[i].part, 16); all[2 * MOST + i][0] = s[i].strength;
    }
    SDL_GPUColorTargetInfo target_info = {0};
    SDL_GPUTextureSamplerBinding t = {picture, smooth};
    target_info.texture = to; target_info.load_op = SDL_GPU_LOADOP_LOAD; target_info.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(c, &target_info, 1, 0);
    SDL_SetGPUViewport(pass, &(SDL_GPUViewport){0, 0, w, h, 0, 1});
    SDL_BindGPUGraphicsPipeline(pass, made);
    SDL_PushGPUVertexUniformData(c, 0, all, sizeof all);
    SDL_BindGPUFragmentSamplers(pass, 0, &t, 1);
    SDL_DrawGPUPrimitives(pass, 6 * n, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
}
#else
#define draw_signs(c, to, format, w, h)
#endif

void renderer_draw(SceneModel** models, int count, SceneLights* lights, const float vp[4][4]) {
    extern int display_off;
#ifdef _WIN32
    static int drawn, lose = -1; if (lose < 0) lose = getenv("MKD_LOSE") ? atoi(getenv("MKD_LOSE")) : 0;      /* for tests: the card goes away before that picture */
    if (lose && ++drawn == lose) windows_lose_card();
#endif
    follow_screen();
    SDL_GPUCommandBuffer* c = commands();
    SceneLights dark;
    if (display_off) {
        dark = *lights; memset(dark.back, 0, sizeof dark.back); lights = &dark;
        count = 0; for (int i = 0; i < 3; i++) sprites_clear(i);
    }
    soft_picture = lights && lights->soft;
    if (!(film_on = draw_film(c))) draw_scene(c, models, count, lights, vp);
    draw_notice(c);
    if (window) {
        SDL_GPUTexture* screen = 0; Uint32 w, h;
        SDL_WindowFlags f = SDL_GetWindowFlags(window);
        bool unseen = !(f & SDL_WINDOW_HIDDEN) && (f & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_OCCLUDED));      /* the system might make us wait long for a picture nobody sees; the game goes on, as a controller still plays it */
        if (!unseen && SDL_WaitAndAcquireGPUSwapchainTexture(c, window, &screen, &w, &h) && screen) {
            finish(c, screen, SDL_GetGPUSwapchainTextureFormat(gpu, window), w, h, hdr);
            draw_signs(c, screen, SDL_GetGPUSwapchainTextureFormat(gpu, window), w, h);
        } else SDL_DelayNS(8000000);        /* no screen to wait for */
    }
    submit(c);
#ifdef _WIN32
    static int shown; if (shown < SEEN_WELL && ++shown == SEEN_WELL) way_well();
#endif
}

/* Average time from handing over a frame to the GPU finishing it. */
double renderer_gpu_ms(int frames, SceneModel** models, int count, SceneLights* lights, const float vp[4][4]) {
    Uint64 total = 0, least = ~0ull;
    follow_screen();
    SDL_GPUTexture* shown = surface(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, 1);
    for (int i = 0; i < frames + 20; i++) {
        SDL_GPUCommandBuffer* c = commands();
        Uint64 t = SDL_GetTicksNS();
        draw_scene(c, models, count, lights, vp);
        finish(c, shown, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, width, height, hdr);
        SDL_GPUFence* f = SDL_SubmitGPUCommandBufferAndAcquireFence(c);
        SDL_WaitForGPUFences(gpu, true, &f, 1);
        SDL_ReleaseGPUFence(gpu, f);
        t = SDL_GetTicksNS() - t;
        if (i >= 20) total += t;    /* skip warm-up */
        if (i >= 20 && t < least) least = t;
    }
    SDL_ReleaseGPUTexture(gpu, shown);
    printf("the quickest frame: %.2f ms\n", least / 1e6);
    return total / 1e6 / frames;
}

int renderer_save(const char* path) {
    SDL_GPUTransferBufferCreateInfo t = {SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, width * height * 4, 0};
    SDL_GPUTransferBuffer* down = SDL_CreateGPUTransferBuffer(gpu, &t);
    SDL_GPUCommandBuffer* c = commands();
    SDL_GPUTexture* finished = surface(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, 1);
    finish(c, finished, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, width, height, hdr && getenv("MKD_BRIGHT") != 0);      /* or, for tests, all the light with the brightest as white */
    SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(c);
    SDL_GPUTextureRegion from = {0};
    SDL_GPUTextureTransferInfo to = {0};
    from.texture = finished; from.w = width; from.h = height; from.d = 1;
    to.transfer_buffer = down;
    SDL_DownloadFromGPUTexture(pass, &from, &to);
    SDL_EndGPUCopyPass(pass);
    SDL_GPUFence* f = SDL_SubmitGPUCommandBufferAndAcquireFence(c);
    SDL_WaitForGPUFences(gpu, true, &f, 1);
    SDL_ReleaseGPUFence(gpu, f);
    void* pixels = to_write(down, false);
    SDL_Surface* s = SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_RGBA32, pixels, width * 4);
    static FILE* film;          /* for tests: MKD_FILM=file has the pictures one after another, as they are; it can be a pipe to what makes a video */
    if (film == 0 && getenv("MKD_FILM")) film = fopen(getenv("MKD_FILM"), "wb");
    int good = film ? fwrite(pixels, (size_t)width * height * 4, 1, film) == 1 && fflush(film) == 0 : SDL_SavePNG(s, path);
    SDL_DestroySurface(s);
    SDL_UnmapGPUTransferBuffer(gpu, down);
    SDL_ReleaseGPUTransferBuffer(gpu, down);
    SDL_ReleaseGPUTexture(gpu, finished);
    return good ? 1 : fail("saving the picture");
}

int renderer_width(void) { return width; }
int renderer_height(void) { return height; }
void renderer_stop(void) {
#ifdef _WIN32
    way_well();
#endif
    send_loaded(); SDL_WaitForGPUIdle(gpu); if (staging) SDL_ReleaseGPUTransferBuffer(gpu, staging); SDL_DestroyGPUDevice(gpu); if (window) SDL_DestroyWindow(window); SDL_Quit();
}
