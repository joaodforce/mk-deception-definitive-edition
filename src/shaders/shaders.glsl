#version 450
// All of the port's shaders. tools/shaders.py builds each one by name and writes them, for Metal, Vulkan and Direct3D 12,
// to src/shaders/built.h. Sets are SDL's: 0 and 1 a vertex shader's textures and numbers, 2 and 3 a fragment shader's.

// With HDR on, the picture's alpha holds how much light of its own is at each dot, a sixteenth of it, so that strong lights and
// several layers have room. The colours themselves stay as they are without HDR. What is added to the picture is light, and so is what goes
// beyond white on a solid thing; anything else covers it.
// Scenery comes in five sizes, since a graphics chip pays for what a shader could do too: plain ones, lit ones that street lanterns
// reach, wet ground, hot ones that the glow of lava reaches, and those with all of it.
#if defined(scenery_plain_fragment) || defined(scenery_glow_plain_fragment) || defined(solid_plain_fragment) || defined(solid_over_plain_fragment)
#define PLAIN
#elif defined(scenery_lit_fragment) || defined(scenery_glow_lit_fragment) || defined(solid_lit_fragment) || defined(solid_over_lit_fragment)
#define LIT
#elif defined(scenery_wet_fragment) || defined(scenery_glow_wet_fragment) || defined(solid_wet_fragment) || defined(solid_over_wet_fragment)
#define WET
#elif defined(scenery_hot_fragment) || defined(scenery_glow_hot_fragment) || defined(solid_hot_fragment) || defined(solid_over_hot_fragment)
#define HOT
#endif
#if defined(scenery_plain_fragment) || defined(scenery_lit_fragment) || defined(scenery_wet_fragment) || defined(scenery_hot_fragment)
#define scenery_fragment
#elif defined(scenery_glow_plain_fragment) || defined(scenery_glow_lit_fragment) || defined(scenery_glow_wet_fragment) || defined(scenery_glow_hot_fragment)
#define scenery_glow_fragment
#elif defined(solid_plain_fragment) || defined(solid_lit_fragment) || defined(solid_wet_fragment) || defined(solid_hot_fragment)
#define solid_fragment
#elif defined(solid_over_plain_fragment) || defined(solid_over_lit_fragment) || defined(solid_over_wet_fragment) || defined(solid_over_hot_fragment)
#define solid_over_fragment
#endif
#if defined(skin_burn_fragment)          // a fighter whom fire eats away, see mask_off.h. Apart, since leaving dots out costs time
#define skin_fragment
#define BURNS
#elif defined(skin_over_burn_fragment)
#define skin_fragment
#define skin_over_fragment
#define BURNS
#elif defined(clear_fragment) || defined(clear_glow_fragment)
#define BURNS
#endif
#if defined(skin_glow_fragment)
#define skin_fragment
#elif defined(clear_glow_fragment)
#define clear_fragment
#elif defined(scenery_glow_fragment)
#define scenery_fragment
#elif defined(sprite_glow_fragment) || defined(sprite_full_glow_fragment)
#define sprite_fragment
#elif defined(skin_over_fragment)
#define skin_fragment
#elif defined(solid_over_fragment)
#define solid_fragment
#endif
const float UNIT = 1.0 / 16.0;
float peak(vec3 c) { return max(c.r, max(c.g, c.b)); }
vec4 light_added(vec4 c, float much, float gain) { vec3 l = clamp(c.rgb, 0.0, 1.0) * clamp(much, 0.0, 1.0); return vec4(l, peak(l) * gain * UNIT); }
vec4 light_over(vec4 c, float glare) { float p = peak(c.rgb); return vec4(c.rgb, (max(p - 1.0, 0.0) + glare * min(p, 1.0)) * UNIT); }

#if defined(skin_vertex) || defined(outline_vertex)
layout(set = 1, binding = 0) uniform Frame { mat4 vp, world; vec4 dir[2], light[2]; vec4 half_right, half_up, ambient, point_at[2], point_color[2], eye; } f;
// SDL has four blocks of 4096 bytes for each shader, so the bones come without their last row (0 0 0 1) and in two blocks
layout(set = 1, binding = 2) uniform Bones { vec4 row[240]; } bones;
layout(set = 1, binding = 3) uniform MoreBones { vec4 row[240]; } more_bones;
mat4 bone(uint i) {
    uint at = (i < 80 ? i : i - 80) * 3;
    return transpose(i < 80 ? mat4(bones.row[at], bones.row[at + 1], bones.row[at + 2], vec4(0, 0, 0, 1))
                            : mat4(more_bones.row[at], more_bones.row[at + 1], more_bones.row[at + 2], vec4(0, 0, 0, 1)));
}
layout(location = 0) in vec3 v_pos;
layout(location = 1) in vec3 v_normal;
layout(location = 2) in vec2 v_uv;
layout(location = 3) in vec4 v_color;
layout(location = 4) in uvec4 v_bone;
layout(location = 5) in vec3 v_weight;
layout(location = 6) in vec4 v_off;
layout(location = 7) in vec2 v_off2;
// in the figure's own space. The points that smooth.c adds stay on their triangle however its corners move, see between() there
vec3 posed(out mat4 m) {
    mat4 a = bone(v_bone.x), b = bone(v_bone.y), c = bone(v_bone.z);
    bool rounded = v_bone.w == 255u;
    vec3 w = vec3(v_weight.xy, rounded ? 1.0 - v_weight.x - v_weight.y : v_weight.z);
    m = a * w.x + b * w.y + c * w.z;
    float left = rounded ? 0.0 : 1.0 - w.x - w.y - w.z;
    if (left > 0.001) m += bone(v_bone.w) * left;       // a few of Deadly Alliance's models hang on four bones: the skeleton that Sub-Zero pulls out
    vec3 p = (m * vec4(v_pos, 1)).xyz;
    if (rounded) {
        vec3 d = v_off.xyz * 0.5, e = vec3(v_off.w, v_off2) * 0.5;
        p += mat3(a) * d + mat3(b) * e - mat3(c) * (d + e);
    }
    return p;
}
#endif

#if defined(scenery_vertex) || defined(scenery_fragment) || defined(solid_fragment)
#ifdef scenery_vertex
invariant gl_Position;       // the pieces drawn beforehand for their depth alone must land on the very same dots
layout(set = 1, binding = 0)
#else
layout(set = 3, binding = 0)
#endif
uniform SceneryFrame { mat4 vp, world; vec4 color, ambient, slide, fog, fog_range, point_at[2], point_color[2], lamp_dir, lamp_color, half_right, half_up, shine, opening, seen_from, second, lamp2_dir, lamp2_color, lantern[6], lantern_color[6], pane, window, wet, eye, lava; } f;
#endif

#if defined(skin_vertex) || defined(scenery_vertex)
// the glow of hits and projectiles, weaker with distance
vec3 glow(vec3 p, vec3 n) {
    vec3 sum = vec3(0);
    for (int i = 0; i < 2; i++) {
        vec4 at = f.point_at[i];
        if (at.w < 0) sum += max(0.0, dot(n, at.xyz)) * f.point_color[i].rgb;      // the same all over
        else if (at.w > 0) {
            vec3 to = at.xyz - p; float d = length(to);
            sum += max(0.0, dot(n, to) / max(d, 1e-4)) * max(0.0, 1.0 - d / at.w) * f.point_color[i].rgb;
        }
    }
    return sum;
}
#endif

#if defined(skin_vertex) || defined(skin_fragment) || defined(clear_fragment)
#ifdef skin_vertex
layout(set = 1, binding = 1)
#else
layout(set = 3, binding = 0)
#endif
uniform Surface { vec4 color, ambient, shine, mirrors, eyes, gaze, glare, slide, around, face, lamp_at[2], lamp_shade[2], burn; } s;       // glare: added light's strength, its colour's, how the eyes are painted, see give_eyes in assets.c; how high the head begins
#endif

#ifdef skin_vertex
layout(location = 0) out vec2 uv;
layout(location = 1) out vec3 lighting;
layout(location = 2) out vec2 spot;
layout(location = 3) out float facing;
layout(location = 4) out vec3 way;
layout(location = 5) out vec3 place;
layout(location = 6) out vec3 there;       // where on the body, however it moves
void main() {
    mat4 m; vec4 p = f.world * vec4(posed(m), 1);
    vec3 n = normalize((f.world * vec4((m * vec4(v_normal, 0)).xyz, 0)).xyz);
    vec3 lit = s.ambient.rgb * f.ambient.rgb;
    for (int i = 0; i < 2; i++) lit += max(0.0, -dot(n, f.dir[i].xyz)) * f.light[i].rgb;
    lit += glow(p.xyz, n);
    // hair may win over the back it hangs down, but beside the face that much would bring its far side through the cheeks
    gl_Position = f.vp * p; gl_Position.z += s.mirrors.w * mix(1.0, 0.15, smoothstep(s.glare.w - 0.06, s.glare.w + 0.02, v_pos.y)) * gl_Position.w;
    uv = v_uv + s.slide.xy; lighting = min(lit * s.mirrors.z, vec3(1)) * s.color.rgb;
    spot = vec2(dot(n, f.half_right.xyz), dot(n, f.half_up.xyz)); facing = dot(n, f.eye.xyz - p.xyz);
    way = n; place = p.xyz; there = v_pos;
}
#endif

#if defined(skin_fragment) || defined(clear_fragment)
layout(set = 2, binding = 0) uniform sampler2D base;
layout(set = 2, binding = 1) uniform sampler2D mirror;
layout(location = 0) in vec2 uv;
layout(location = 1) in vec3 lighting;
layout(location = 2) in vec2 spot;
layout(location = 3) in float facing;
layout(location = 4) in vec3 way;
layout(location = 5) in vec3 place;
#ifdef BURNS
layout(location = 6) in vec3 there;
#endif
layout(location = 0) out vec4 result;
// Konquest's people have small pictures, half a face each, on round heads. What is painted there gets a relief for the lamps to fall on, and skin a fine
// grain; both only from near enough. face: how deep, how rough, how speckled
float grey(vec2 at, float level) { return dot(textureLod(base, at, level).rgb, vec3(0.3, 0.6, 0.1)); }
float chance(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
float noise(vec2 p) { vec2 i = floor(p), f = p - i; f = f * f * (3.0 - 2.0 * f); return mix(mix(chance(i), chance(i + vec2(1, 0)), f.x), mix(chance(i + vec2(0, 1)), chance(i + vec2(1, 1)), f.x), f.y); }
#ifdef BURNS
float chance3(vec3 p) { p = fract(p * 0.1031); p += dot(p, p.zyx + 31.32); return fract((p.x + p.y) * p.z); }
float noise3(vec3 p) {
    vec3 i = floor(p), f = p - i; f = f * f * (3.0 - 2.0 * f); const vec2 e = vec2(0, 1);
    return mix(mix(mix(chance3(i), chance3(i + e.yxx), f.x), mix(chance3(i + e.xyx), chance3(i + e.yyx), f.x), f.y),
               mix(mix(chance3(i + e.xxy), chance3(i + e.yxy), f.x), mix(chance3(i + e.xyy), chance3(i + e.yyy), f.x), f.y), f.z);
}
// burn.x: how far it has come, 0 to 1, from burn.yzw on the body outwards. What it reaches turns black, then glows along a ragged edge, and then is gone.
// Less than 0: the skeleton in him, which only comes to light where the fire has been
float eaten(inout vec3 c) {
    float n = noise3(there * 8.0 + 40.0) * 0.55 + noise3(there * 21.0 + 7.0) * 0.30 + noise3(there * 55.0) * 0.15;
    float left = 0.30 + clamp(n * 1.5 - 0.25, 0.0, 1.0) * 0.30 + clamp(distance(there, s.burn.yzw) / 1.5, 0.0, 1.0) * 0.40 - abs(s.burn.x);
    if (s.burn.x < 0.0) { if (left > 0.01) discard; c = mix(c, vec3(1.0, 0.45, 0.08), 0.8 * smoothstep(-0.14, 0.0, left)); return 0.0; }
    if (left < 0.0) discard;
    float black = 1.0 - smoothstep(0.05, 0.28, left), edge = 1.0 - smoothstep(0.0, 0.035, left), veins = black * smoothstep(0.80, 1.0, 1.0 - abs(2.0 * noise3(there * 26.0 + 3.0) - 1.0)) * smoothstep(0.35, 0.65, noise3(there * 9.0 + 11.0)) * 0.9;
    c = mix(c, c * 0.10 + vec3(0.015, 0.01, 0.008), black);
    c = mix(c, vec3(1.0, 0.33, 0.04), veins); c = mix(c, mix(vec3(1.0, 0.42, 0.06), vec3(1.0, 0.86, 0.45), edge * edge), edge);
    return max(edge, veins * 0.5);
}
#endif
vec3 worked(vec3 lit, inout vec3 paint) {
    vec2 size = vec2(textureSize(base, 0)), one = 1.0 / size, ux = dFdx(uv), uy = dFdy(uv);
    vec3 n = normalize(way), dx = dFdx(place), dy = dFdy(place), a = cross(dy, n), b = cross(n, dx);
    float det = dot(dx, a), dots = max(length(ux * size), length(uy * size)), close = 1.0 - smoothstep(0.8, 2.0, dots);     // dots of the picture to one of the screen
    if (abs(det) < 1e-12 || close <= 0.0) return lit;
    vec3 gu = (ux.x * a + uy.x * b) / det, gv = (ux.y * a + uy.y * b) / det;
    // the other half is a mirror image, so nothing slopes where they meet, and the picture must not be read across its edge
    vec2 tile = floor(uv), low = tile + one, high = tile + 1.0 - one, l = clamp(uv - one, low, high), h = clamp(uv + one, low, high), c = clamp(uv, low, high);
    vec2 edge = smoothstep(vec2(0.5), vec2(4.0), min(uv - tile, tile + 1.0 - uv) * size);
    const float level = 1.0;      // a little blurred: the pictures are packed in blocks, and those are no wrinkles
    vec3 slope = (grey(vec2(h.x, c.y), level) - grey(vec2(l.x, c.y), level)) * 0.5 * size.x * edge.x * gu + (grey(vec2(c.x, h.y), level) - grey(vec2(c.x, l.y), level)) * 0.5 * size.y * edge.y * gv;
    slope *= s.face.x; slope /= 1.0 + 0.9 * length(slope);       // a white badge on black cloth is not a cliff
    float fine = 1.0 - smoothstep(0.04, 0.15, dots), g = 0.5;
    if (fine > 0.0) { vec2 q = uv * size * 5.0; g = noise(q) * 0.6 + noise(q * 2.3) * 0.4; slope += s.face.y * fine * (dFdx(g) * a + dFdy(g) * b) / det; }
    vec3 t = normalize(n - close * slope), more = vec3((t.y - n.y) * 0.12);
    for (int i = 0; i < 2; i++) more += (max(0.0, -dot(t, s.lamp_at[i].xyz)) - max(0.0, -dot(n, s.lamp_at[i].xyz))) * s.lamp_shade[i].rgb;
    paint *= 1.0 + s.face.z * fine * (g - 0.5);
    return clamp(lit + more * s.face.w * s.color.rgb, lit * 0.35, max(vec3(1), lit));
}
// a round spot, or a picture spread over all directions. The picture is always laid out as if 128 wide; the weapons' is
// 32, so most directions get its dark edge.
vec3 highlight(vec2 at) {
    if (s.mirrors.x > 0) return texture(mirror, (64.0 + 63.0 * at) / vec2(textureSize(mirror, 0))).rgb;
    return vec3(pow(max(0.0, 1.0 - dot(at, at)), 0.5 * (2.0 + s.shine.w)));
}
#endif
#ifdef skin_fragment
void main() {
    vec4 t = texture(base, uv);
    vec3 bright = highlight(spot), lighting = lighting;
    if (s.face.x > 0.0) lighting = worked(lighting, t.rgb);
    if (s.mirrors.y > 1) result = vec4(t.rgb * lighting + s.shine.rgb * bright, 1);
    else if (s.mirrors.y > 0) result = vec4(mix(t.rgb * lighting, bright, s.shine.x), 1);
    else if (s.glare.y > 0) result = vec4(min(t.rgb * lighting, vec3(1)) * t.a, 1);      // weapon trails: added by as much as the picture's alpha says
    else result = vec4(t.rgb * lighting + min(s.shine.rgb * bright, vec3(1)) * t.a, 1);
#ifdef skin_glow_fragment
    result = light_added(vec4(result.rgb, 1), 1.0, s.glare.x);
#elif defined(skin_over_fragment)
    result = light_over(result, 0.0);
    vec2 at = fract(uv);
    if (s.around.z > 0 && s.mirrors.y == 0) {       // skin beside glowing eyes
        vec2 off = (at - (s.around.xy + s.around.zw) * 0.5) / (s.around.zw - s.around.xy) * 2.0;
        off.x = (abs(off.x) - 0.6) / 0.4;
        result.rgb = min(result.rgb + t.rgb * s.gaze.rgb * 0.7 * (1.0 - smoothstep(0.0, 1.0, length(off))), vec3(1));
    }
    if (s.gaze.w > 0 && s.mirrors.y == 0 && all(greaterThan(at, s.eyes.xy)) && all(lessThan(at, s.eyes.zw))) {
        vec2 off = (at - (s.eyes.xy + s.eyes.zw) * 0.5) / (s.eyes.zw - s.eyes.xy) * 2.0;
        float much, high = peak(t.rgb), low = min(t.r, min(t.g, t.b));
        if (s.glare.z == 1) much = smoothstep(0.15, 0.4, t.r - max(t.g, t.b));                                  // what is red
        else if (s.glare.z >= 3) {                                                                              // on the painted eye, or on both
            if (s.glare.z == 4) off.x = (abs(off.x) - 0.6) / 0.4;
            much = 1.0 - smoothstep(0.0, 0.9, length(off)); high = 1.0;
        } else {
            much = smoothstep(0.1, 0.35, high) * (1.0 - smoothstep(0.45, 0.6, high - low));
            if (s.glare.z == 0 && dot(off, off) > 1.0) much = 0;       // a ball is painted in a circle; what is next to it belongs to other parts
        }
        result = mix(result, vec4(s.gaze.rgb * (0.6 + 0.4 * high), s.gaze.w * UNIT), much * 0.8);
    }
#endif
#ifdef BURNS
    float hot = eaten(result.rgb);
#ifdef skin_over_fragment
    result.a = mix(result.a, 1.5 * UNIT, hot);
#endif
#endif
}
#endif
#ifdef clear_fragment
void main() {
    if (s.mirrors.z != 0 && (facing > 0) != (s.mirrors.z > 0)) discard;
    vec4 t = texture(base, uv);
    if (s.lamp_at[0].w > 0.0) t = mix(t, texture(mirror, uv), s.lamp_at[0].w);       // a mouth on its way from one picture to the next
    vec3 bright = highlight(spot), lighting = lighting;
    if (s.face.x > 0.0) lighting = worked(lighting, t.rgb);
    float through = s.glare.y < 0.0 ? s.color.a : t.a * s.color.a;       // a solid fighter who fades: the picture's alpha only says where he shines
    if (through <= 0.0) discard;
    result = vec4(t.rgb * lighting + min(s.shine.rgb * bright, vec3(1)) * t.a, through);
    if (s.burn.x > 0.0) eaten(result.rgb);
#ifdef clear_glow_fragment
    result = light_added(result, result.a, 1.0);
#endif
}
#endif

// ---- scenery: colours baked into the vertices, plus the arena's ambient light ----

#ifdef scenery_vertex
layout(location = 0) in vec3 v_pos;
layout(location = 1) in vec2 v_uv;
layout(location = 2) in vec2 v_uv2;
layout(location = 3) in vec4 v_color;
layout(location = 4) in vec3 v_normal;
layout(location = 0) out vec2 uv;
layout(location = 1) out vec2 uv2;
layout(location = 2) out vec4 color;
layout(location = 3) out float clear;
layout(location = 4) out vec2 spot;
layout(location = 5) out vec3 at;
void main() {
    vec4 p = f.world * vec4(v_pos, 1);
    gl_Position = f.vp * p; at = p.xyz; uv = v_uv + f.slide.xy; uv2 = v_uv2 + f.slide.zw;
    vec4 baked = v_color * (255.0 / 128.0);     // 128 is full strength, and the console stops there however much light is added
    vec3 n = (f.world * vec4(v_normal, 0)).xyz; if (dot(n, n) > 0) n = normalize(n);
    if (f.fog_range.w > 0) n = vec3(0, 1, 0);       // a tuft of grass takes light as the ground below it, and has that one's colour in place of a direction
    spot = vec2(dot(n, f.half_right.xyz), dot(n, f.half_up.xyz));
    vec3 lit = glow(p.xyz, n) + max(0.0, -dot(n, f.lamp_dir.xyz)) * f.lamp_color.rgb + max(0.0, -dot(n, f.lamp2_dir.xyz)) * f.lamp2_color.rgb;
    color = vec4(min(baked.rgb * f.ambient.a + f.ambient.rgb + lit, vec3(1)), min(baked.a * f.ambient.a, 1.0)) * f.color;
    if (f.fog_range.w > 0) { color.rgb *= v_normal; spot = v_normal.xy; uv2.x = v_normal.z; }      // it has no highlight and no second picture
    if (f.fog_range.z > 0) color.a = min(baked.a * f.ambient.a * f.color.a, 1.0);      // what fighters throw: faded first and stopped at full after that, so it stays strong for longer
    // distance fog; fighters, blood and pools do not get it, as on the PS2
    clear = f.fog.w > 0 ? (f.fog_range.y - gl_Position.w) * f.fog_range.x : 1.0;
}
#endif
// solid_fragment is for parts that hide everything behind them. It never gives up a dot, so the graphics chip can skip
// what will be covered; Apple's do that before any colour is worked out. Single dots on edges round differently.
#if defined(scenery_fragment) || defined(solid_fragment)
layout(set = 2, binding = 0) uniform sampler2D base;
layout(set = 2, binding = 1) uniform sampler2D shadow;
layout(set = 2, binding = 2) uniform sampler2D mirrored;
layout(set = 2, binding = 3) uniform sampler2D lava_map;
layout(set = 2, binding = 4) uniform sampler2D low_map;        // how low the ground lies, see make_low in renderer.c
layout(set = 2, binding = 5) uniform sampler2D rings_map;      // see rings_fragment
layout(set = 2, binding = 6) uniform sampler2D dull_map;       // see dull_fragment
layout(location = 0) in vec2 uv;
layout(location = 1) in vec2 uv2;
layout(location = 2) in vec4 color;
layout(location = 3) in float clear;
layout(location = 4) in vec2 spot;
layout(location = 5) in vec3 at;
layout(location = 0) out vec4 result;
// the street lanterns of Konquest, dot by dot because the ground is made of large triangles
vec3 two_lanterns(int i, vec3 n) {
    vec3 a = f.lantern[i].xyz - at, b = f.lantern[i + 1].xyz - at; vec2 d2 = max(vec2(dot(a, a), dot(b, b)), vec2(1e-6)), wide = vec2(f.lantern[i].w, f.lantern[i + 1].w);
    if (all(greaterThanEqual(d2, wide * wide))) return vec3(0);     // most dots of a large piece are out of reach
    vec2 by = inversesqrt(d2), d = d2 * by, far = max(vec2(0), 1.0 - d / max(wide, vec2(1e-3)));
    vec2 body = 1.0 - smoothstep(vec2(0.35), vec2(0.8), d);      // the lantern itself glows from within
    far *= far * mix(0.25 + 0.75 * max(vec2(0), vec2(dot(n, a), dot(n, b)) * by), vec2(1.6), body);
    return f.lantern_color[i].rgb * far.x + f.lantern_color[i + 1].rgb * far.y;
}
vec3 lanterns() {       // without a loop, which costs a graphics chip several times as much as the light itself
    vec3 n = cross(dFdy(at), dFdx(at));
    n = f.window.z > 0 ? vec3(0, 1, 0) : n * inversesqrt(max(dot(n, n), 1e-20));
    if (f.lantern[0].w <= 0 || f.lantern_color[0].w > 0) return vec3(0);
    vec3 sum = two_lanterns(0, n);
    if (f.lantern[2].w > 0) sum += two_lanterns(2, n);
    if (f.lantern[4].w > 0) sum += two_lanterns(4, n);
    return sum;
}
// the glow of lava on what stands beside it. lava: how strong, a clock, how many of the map a metre is. The map, see lava.c: how much, how high it lies, and which way there is more
vec3 lava_light() {
    vec2 uv = at.xz * f.lava.z + 0.5, to; vec4 m = textureLod(lava_map, uv, 0.0);
    vec3 n = cross(dFdy(at), dFdx(at));
    if (m.x < 0.01) return vec3(0);
    n *= inversesqrt(max(dot(n, n), 1e-20));
    float above = at.y - (m.y * 63.75 - 56.0);
    to = m.ba - 128.0 / 255.0;      // where there is more of it
    vec3 from = normalize(vec3(to * 6.0, -0.25 - 0.12 * max(above, 0.0)));
    from = from.xzy;
    float slow = 0.9 + 0.1 * sin(f.lava.y * 1.7 + at.x * 0.35 + 2.0 * sin(at.z * 0.27 + f.lava.y * 0.6));
    return vec3(1.0, 0.40, 0.10) * f.lava.x * slow * m.x * exp(-max(above - 0.5, 0.0) * 0.24) * (0.8 + 1.7 * max(0.0, dot(n, from)));
}
// Konquest's ground in the rain: darker, with a dull shine all over and puddles in the low places. wet: how wet, a clock, how much falls, how bare the ground is.
// The world is reflected at the height that every realm's ground has, 0; it was drawn before, upside down.
vec3 soaked(vec3 c, vec3 paint) {
    vec3 x = dFdx(at), y = dFdy(at), n = cross(y, x), to = f.eye.xyz - at;
    float much = f.wet.x * smoothstep(0.93, 0.99, n.y * inversesqrt(max(dot(n, n), 1e-20))) * (1.0 - smoothstep(0.15, 0.5, abs(at.y - f.eye.w)));
    if (much <= 0.0) return c;
    if (f.wet.w < 0.0) {        // smooth ice: all of it mirrors, a little blurred, and less where frost has drawn its lines
        float up = clamp(to.y * inversesqrt(dot(to, to)), 0.0, 1.0), low = 1.0 - up, l2 = low * low;
        vec2 p = gl_FragCoord.xy / (2.0 * vec2(textureSize(mirrored, 0))); p.y = 1.0 - p.y;
        vec3 seen = mix(textureLod(mirrored, p, 0.0).rgb, textureLod(dull_map, p, 0.0).rgb, 0.3);
        much *= 1.0 - 0.5 * smoothstep(0.35, 0.7, dot(c, vec3(0.3, 0.6, 0.1)));
        much *= 0.45 + 0.3 * l2 * l2;
        return c * (1.0 - 0.85 * much) + seen * (-f.wet.w * much);
    }
    float away = dot(to, to), wide = sqrt(max(dot(x.xz, x.xz), dot(y.xz, y.xz)));       // how many metres a dot of the screen is
    float green = smoothstep(1.02, 1.2, paint.g / max(max(paint.r, paint.b), 0.02)), bare = f.wet.w * (1.0 - 0.8 * green), lum = dot(paint, vec3(0.3, 0.6, 0.1));
    float low = textureLod(low_map, at.xz / 60.0, log2(max(wide * 8.5, 1.0))).r - 0.10 * smoothstep(0.1, 0.6, lum);      // stones stand out of the water between them
    float pool = smoothstep(0.42, 0.49, low + 0.12 * (much - 1.0)) * bare * much, glance = 1.0 - clamp(to.y * inversesqrt(away), 0.0, 1.0), g2 = glance * glance;
    glance *= g2 * g2;
    vec2 q = gl_FragCoord.xy / (2.0 * vec2(textureSize(mirrored, 0))); q.y = 1.0 - q.y;
    c *= mix(1.0, mix(0.78, 0.55, pool), much * mix(0.4, 1.0, bare));
    if (pool > 0.0) {
        vec2 shake = vec2(0);
        float seen = f.wet.z * (1.0 - smoothstep(0.012, 0.05, wide));
        if (seen > 0.0 && away < 400.0) {       // rings, in two sizes; only puddles show them
            float fine = log2(max(wide * 96.0, 1.0)); vec2 on = to.xz * inversesqrt(dot(to.xz, to.xz));
            shake = (textureLod(rings_map, at.xz * (1.5 / 8.0), fine).rg + textureLod(rings_map, at.xz * (2.3 / 8.0) + 17.3 / 8.0, fine + 0.6).rg) * (seen * (1.0 - smoothstep(9.0, 20.0, sqrt(away))));
            q += vec2(dot(shake, vec2(on.y, -on.x)), dot(shake, on) * 0.6) * (0.02 * pool);
        }
        vec3 dull = textureLod(dull_map, q, 0.0).rgb;
        return c + dull * ((0.05 + 0.30 * glance) * much * mix(0.15, 1.0, bare) * (1.0 - pool) * (0.5 + 0.9 * lum)) + (textureLod(mirrored, q, 0.0).rgb * (0.16 + 0.62 * glance) + max(dot(shake, vec2(0.5, 0.8)), 0.0) * 0.10 * peak(dull)) * pool;
    }
    return c + textureLod(dull_map, q, 0.0).rgb * ((0.05 + 0.30 * glance) * much * mix(0.15, 1.0, bare) * (0.5 + 0.9 * lum));
}
void main() {
    vec3 light = color.rgb;
#ifndef PLAIN
    light += lanterns() * (f.window.z > 0 ? vec3(spot, uv2.x) : vec3(1));
#endif
#if !defined(PLAIN) && !defined(LIT) && !defined(WET)
    if (f.lava.x > 0) light += lava_light();
#endif
    vec4 t = texture(base, uv), over = texture(shadow, uv2), tint = vec4(min(light, vec3(1.6)), color.a), c = t * tint;
#ifdef scenery_fragment
    if (f.second.y < 0 ? c.a > -f.second.y || c.a <= 0 : c.a <= f.second.y) discard;      // below 0: only the soft edges
    if (f.second.y > 0.7) c.a = 1.0;        // and here only the firm dots, FIRM in renderer.c
    if (f.opening.w > 0 && at.z < f.opening.z) {
        float x = mix(f.seen_from.x, at.x, (f.opening.z - f.seen_from.z) / (at.z - f.seen_from.z));
        if (x < f.opening.x || x > f.opening.y) discard;
    }
#endif
    if (f.shine.w > 0) c.rgb += f.shine.rgb * (t.a * pow(max(0.0, 1.0 - dot(spot, spot)), 0.5 * (2.0 + f.shine.w)));
    if (f.window.y > 0) {       // somebody is at home: light behind the bright parts of the picture, inside the window's frame
        vec2 q = fract(uv); float bright = max(t.r, max(t.g, t.b));
        if (all(greaterThan(q, f.pane.xy)) && all(lessThan(q, f.pane.zw))) c.rgb = max(c.rgb, f.window.y * smoothstep(f.window.x - 0.12, f.window.x + 0.12, bright) * bright * mix(vec3(1.0, 0.68, 0.36), t.rgb / max(bright, 0.01), 0.18) * 0.62);
    }
    c.rgb = f.second.x > 1 ? c.rgb + over.rgb * tint.rgb * over.a : f.second.x > 0 ? mix(c.rgb, over.rgb * tint.rgb, over.a) : c.rgb * over.a;
#if !defined(PLAIN) && !defined(LIT) && !defined(HOT)
    if (f.wet.x > 0) c.rgb = soaked(c.rgb, t.rgb);
#endif
    result = vec4(mix(f.fog.rgb, c.rgb, clamp(clear, 0.0, 1.0)), c.a);
#ifdef scenery_glow_fragment
    result = light_added(result, f.second.z > 0 ? 1.0 : result.a, 1.0 + f.second.w);
#elif defined(solid_over_fragment)
    result = light_over(result, f.second.w);
#endif
}
#endif

// ---- the fighters' shadows ----

#ifdef outline_vertex       // the fighter's outline as the lamp sees it
void main() {
    mat4 m; gl_Position = f.vp * (f.world * vec4(posed(m), 1));
}
#endif
#ifdef outline_fragment
layout(location = 0) out vec4 result;
void main() { result = vec4(1); }
#endif
#ifdef floor_vertex         // and laid on the floor
layout(set = 1, binding = 0) uniform Floor { mat4 vp; vec4 corner[4]; } f;
#endif
#ifdef marks_vertex         // Direct3D refuses a pair where the first gives something that the second never reads, so marks_fragment has its own
layout(set = 1, binding = 0) uniform Squares { mat4 vp; vec4 side; vec4 square[120]; } f;       // side: how long, and how high they lie. Two squares in one
layout(location = 0) out vec3 at;
void main() {
    vec4 two = f.square[gl_InstanceIndex >> 1];
    vec2 square = ((gl_InstanceIndex & 1) == 0 ? two.xy : two.zw) + vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1);
    at = vec3(square.x * f.side.x, f.side.y, square.y * f.side.x); gl_Position = f.vp * vec4(at, 1);
}
#endif
#ifdef floor_vertex
layout(location = 0) out vec2 uv;
void main() { gl_Position = f.vp * vec4(f.corner[gl_VertexIndex].xyz, 1); uv = vec2(gl_VertexIndex & 1, 1 - (gl_VertexIndex >> 1)); }
#endif
#if defined(floor_fragment) || defined(far_fragment) || defined(marks_fragment) || defined(finish_fragment) || defined(bright_fragment) || defined(spread_fragment) || defined(around_fragment) || defined(soft_fragment) || defined(heat_fragment) || defined(dull_fragment)
layout(set = 2, binding = 0) uniform sampler2D picture;
#ifdef marks_fragment
layout(location = 0) in vec3 at;
#else
layout(location = 0) in vec2 uv;
#endif
layout(location = 0) out vec4 result;
#endif
#if defined(floor_fragment) || defined(far_fragment) || defined(finish_fragment) || defined(bright_fragment) || defined(spread_fragment)
layout(set = 3, binding = 0) uniform Level { vec4 level, room, square, tube, soft, air; };
#endif
// a shadow is sharp at the feet, and softer and lighter the farther what casts it is from the ground. Twenty places in a spiral.
#if defined(far_fragment) || defined(marks_fragment)
vec2 place(int i) { float a = 2.39996 * float(i); return vec2(cos(a), sin(a)) * sqrt((float(i) + 0.5) / 20.0); }
#endif
#ifdef floor_fragment
void main() { result = vec4(0, 0, 0, level.x * texture(picture, uv).r); }
#endif
#ifdef far_fragment         // a shadow's edge is softer the farther it falls from the feet. Also worked out once, small. level.yz: the feet; level.w: how many of the picture's widths a metre is
void main() {
    float far = min(distance(uv, level.yz) / level.w, 2.0), wide = (0.01 + 0.075 * far) * level.w, dark = 0;
    for (int i = 0; i < 20; i++) dark += textureLod(picture, uv + place(i) * wide, 0.0).r / 20.0;
    result = vec4(dark * (1.0 - 0.22 * far));
}
#endif
#ifdef marks_fragment       // shadows drawn beforehand as the camera sees them
layout(set = 3, binding = 0) uniform Feet { vec4 feet[24]; vec4 many; };
void main() {
    vec2 size = vec2(textureSize(picture, 0)) / many.y;
    float dark = textureLod(picture, gl_FragCoord.xy / size, 0).r, far = 100;
    vec2 x = dFdx(at.xz), y = dFdy(at.xz); float whole = x.x * y.y - x.y * y.x;
    for (int i = 0; i < int(many.x); i++) far = min(far, distance(at.xz, feet[i].xz));
    if (far < 5 && abs(whole) > 1e-9) {
        float up = min(far, 2.0), wide = 0.01 + 0.075 * up; dark = 0;
        for (int i = 0; i < 20; i++) {
            if (i == 10 && dark <= 0.0) break;      // every other place first; most ground near people has no shadow at all
            vec2 p = place(i < 10 ? i * 2 + 1 : i * 2 - 20) * wide, dots = vec2(p.x * y.y - p.y * y.x, p.y * x.x - p.x * x.y) / whole;       // so many metres on the ground are so many dots
            dark += textureLod(picture, (gl_FragCoord.xy + dots) / size, 0).r / 20.0;
        }
        dark *= 1.0 - 0.22 * up;
    }
    result = vec4(dark * many.z, 0, 0, dark);
}
#endif
#ifdef dull_fragment        // the reflection as rough ground shows it, which draws lights out towards us
void main() {
    result = vec4(0, 0, 0, 1);
    vec2 one = 3.0 / vec2(textureSize(picture, 0));
    for (int i = 0; i < 4; i++) for (int k = 0; k < 16; k++) result.rgb += textureLod(picture, uv + vec2(0, (float(i) - 1.5) * 0.035) + (vec2(k & 3, k >> 2) - 1.5) * one, 0.0).rgb / 64.0;
}
#endif
#ifdef rings_fragment       // the rings that drops make in puddles, 8 by 8 of them, over and over: which way the water leans. Reckoned here once, and not for each dot of the screen
layout(set = 3, binding = 0) uniform Clock { vec4 clock; };
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 result;
float dice(vec2 p) { vec3 q = fract(p.xyx * 0.1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
void main() {
    vec2 q = uv * 8.0, cell = floor(q);
    float age = clock.x * 1.1 + dice(cell + 91.0), turn = floor(age); age -= turn;
    vec2 to = q - cell - 0.3 - 0.4 * vec2(dice(cell + turn * 1.7), dice(cell + turn * 2.3 + 40.0));
    float d = length(to), off = d - age * 0.3;
    result = vec4(to / max(d, 1e-3) * sin(off * 90.0) * (1.0 - smoothstep(0.0, 0.07, abs(off))) * (1.0 - age) * (1.0 - age), 0, 1);
}
#endif
#ifdef soft_vertex          // a triangle over the whole picture
layout(location = 0) out vec2 uv;
void main() { vec2 p = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2); gl_Position = vec4(p * 2 - 1, 0, 1); uv = vec2(p.x, 1 - p.y); }
#endif
#ifdef touch_vertex         // the signs to touch: place on the screen and in their picture, both 0 to 1, left, top, width, height
layout(set = 1, binding = 0) uniform Signs { vec4 place[24], part[24], strength[24]; };
layout(location = 0) out vec3 uv;
void main() {
    int i = gl_VertexIndex / 6, k = gl_VertexIndex % 6;
    vec2 p = vec2(k == 1 || k == 2 || k == 4 ? 1.0 : 0.0, k == 2 || k == 4 || k == 5 ? 1.0 : 0.0);
    vec2 at = place[i].xy + p * place[i].zw;
    gl_Position = vec4(at.x * 2.0 - 1.0, 1.0 - at.y * 2.0, 0, 1); uv = vec3(part[i].xy + p * part[i].zw, strength[i].x);
}
#endif
#ifdef touch_fragment
layout(set = 2, binding = 0) uniform sampler2D picture;
layout(location = 0) in vec3 uv;
layout(location = 0) out vec4 result;
void main() { result = texture(picture, uv.xy) * uv.z; }
#endif
#ifdef soft_fragment        // softened once, small, so that it costs the same at any window size: 7 by 7 dots, the nearest e^(-r^2/4) strongest, two by two in one go
void main() {
    const vec4 at = vec4(-2.2227, -0.4378, 1.3208, 3.0) / 256.0, much = vec4(0.4733, 1.7788, 1.1467, 0.1054) / 3.5042;
    float sum = 0;
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) sum += much[x] * much[y] * textureLod(picture, uv + vec2(at[x], at[y]), 0.0).r;
    result = vec4(sum);
}
#endif
#ifdef heat_fragment        // how much the air over lava shimmers, once and small, as it changes little from dot to dot. The way of each dot's sight; what is before the air, the hero, stays still
layout(set = 3, binding = 0) uniform Haze { vec4 eye, ahead, right, up, hero; } h;       // eye.w: a clock; ahead.w: how many of the map a metre is; right.w: height for width
void main() {
    vec3 way = h.ahead.xyz + (uv.x * 2.0 - 1.0) * h.right.xyz + (1.0 - uv.y * 2.0) * h.up.xyz;
    float much = 0.0;
    for (int i = 0; i < 6; i++) {
        vec3 p = h.eye.xyz + way * (9.0 + 5.5 * float(i) + 1.2 * float(i * i));
        vec2 m = textureLod(picture, p.xz * h.ahead.w + 0.5, 0.0).rg; float above = p.y - (m.y * 63.75 - 56.0);
        much += smoothstep(0.15, 0.6, m.x) * smoothstep(-0.4, 0.1, above) * (1.0 - smoothstep(0.8, 4.0, above));
    }
    vec2 from = (uv - h.hero.xy) / max(h.hero.zw, vec2(1e-3));
    result = vec4(min(much * 0.55, 1.0) * smoothstep(0.8, 1.3, length(from)));
}
#endif
#if defined(finish_fragment) || defined(bright_fragment) || defined(spread_fragment)
// level: how much the PS2 made the picture flatter and lighter, what its 5 bits per colour lost, and how much light a tube spreads, 0 for none
vec3 shades(vec3 c) { return clamp(max(c - level.z, 0.0) * level.x + level.y, 0.0, 1.0); }
#ifdef spread_fragment
layout(set = 2, binding = 1) uniform sampler3D tones;
#else
layout(set = 2, binding = 2) uniform sampler3D tones;
#endif
// the light a screen gives for a colour, a television with a tube its own; looked up, see make_tones in renderer.c
vec3 amount(vec3 v) { vec3 root = textureLod(tones, v * (31.0 / 32.0) + 0.5 / 32.0, 0.0).rgb; return root * root; }
float brighter(vec4 c) {        // room: how strong, the brightest the screen can do, its white, and for tests an ordinary picture
    float most = peak(c.rgb), above = room.y - 1.0;
    return c.a > 0 && room.x > 0 && above > 0 ? 1.0 + above * (1.0 - exp(-room.x * c.a / UNIT * most * most / above)) : 1.0;
}
#endif
#ifdef spread_fragment      // the light of bright places, a quarter as large, for what a tube spreads
void main() {
    vec2 dot_size = 1.0 / vec2(textureSize(picture, 0));
    vec3 sum = vec3(0);
    vec4 c[4]; for (int i = 0; i < 4; i++) c[i] = texture(picture, uv + (vec2(i & 1, i >> 1) * 2.0 - 1.0) * dot_size);
    if (peak(shades(max(max(c[0].rgb, c[1].rgb), max(c[2].rgb, c[3].rgb)))) <= 0.5) { result = vec4(0, 0, 0, 1); return; }        // most of a picture
    for (int i = 0; i < 4; i++) { vec3 v = shades(c[i].rgb); sum += amount(v) * brighter(c[i]) * smoothstep(0.5, 0.9, peak(v)); }
    result = vec4(sum * 0.25, 1);
}
#endif
#ifdef around_fragment       // the glow around bright places, from ever smaller copies of that
vec3 around(float rows) {       // the light around a dot, where the picture would have so many rows
    vec2 size = vec2(textureSize(picture, 0)), apart = vec2(rows * size.x / size.y, rows);
    float smaller = max(0.0, log2(size.y / rows));
    vec3 sum = vec3(0);
    for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) sum += textureLod(picture, uv + vec2(x, y) / apart, smaller).rgb * float((2 - abs(x)) * (2 - abs(y)));
    return sum / 16.0;
}
// only what is brighter than the wider surroundings, or a bright arena would turn pale
void main() { result = vec4(max(0.5 * around(100.0) + 0.5 * around(34.0) - 1.5 * around(9.0), 0.0), 1); }
#endif
#if defined(finish_fragment) || defined(bright_fragment)
layout(set = 2, binding = 1) uniform sampler2D glow;
layout(set = 2, binding = 3) uniform sampler2D heat;
// the picture shimmers in the hot air over lava, see heat_fragment. air: whether there is any, a clock, the picture's height for its width
vec2 shaken() {
    if (air.x <= 0) return uv;
    float much = textureLod(heat, uv, 0.0).r, t = air.y;
    if (much <= 0) return uv;
    vec2 q = vec2(uv.x / air.z, uv.y);
    vec2 wave = vec2(sin(q.y * 95.0 + t * 6.1 + 2.5 * sin(q.x * 21.0 + t * 1.3)) + 0.6 * sin(q.y * 171.0 + t * 9.7 + q.x * 60.0), 0.7 * sin(q.y * 70.0 + t * 7.3 + q.x * 48.0));
    return uv + wave * vec2(air.z, 1.0) * 0.00065 * much;
}
// soft: the picture as the PS2 sent it, 448 lines that a television mixed with their neighbours. How far apart the dots taken lie, and how much of it
vec4 seen() {
    vec2 uv = shaken(); vec4 c = textureLod(picture, uv, 0.0), sum = vec4(0);
    if (soft.z <= 0) return c;
    for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) sum += textureLod(picture, uv + vec2(x, y) * soft.xy, 0.0) * float((2 - abs(x)) * (2 - abs(y)));
    return mix(c, sum / 16.0, soft.z);
}
vec3 on_a_tube(vec3 light) { return level.w > 0 ? light + level.w * texture(glow, uv).rgb * max(1.0 - light, 0.0) : light; }
#endif
#ifdef finish_fragment      // the finished picture for a screen with 8 bits: rounding falls differently on neighbouring dots
void main() {
    float dots = fract(52.9829189 * fract(dot(floor(gl_FragCoord.xy), vec2(0.06711056, 0.00583715)))) - 0.5;
    vec3 v = shades(seen().rgb);
    if (tube.w > 0) v = pow(min(on_a_tube(amount(v)), 1.0), vec3(1.0 / tube.z));
    result = vec4(v + dots / 255.0, 1);
}
#endif
#ifdef bright_fragment      // for a screen with room above white, which wants amounts of light. What has no light of its own is as without HDR.
void main() {
    vec4 c = seen();
    vec3 light = on_a_tube(amount(shades(c.rgb)) * brighter(c));
    vec2 from_middle = abs(gl_FragCoord.xy - square.xy) / square.z;     // the setup's: 1 at the edge of the brightest white
    if (square.w > 0 && max(from_middle.x, from_middle.y) < 1.0) light = vec3(max(from_middle.x, from_middle.y) < 0.5 ? square.w : 50.0);
    result = vec4(room.w > 0 ? pow(light / room.y, vec3(1.0 / 2.2)) : light * room.z, 1);
}
#endif

// ---- flat pictures: position, picture and colour, multiplied ----

#ifdef cold_fragment        // none of that where words and bars lie
layout(location = 0) out vec4 result;
void main() { result = vec4(0); }
#endif
#ifdef sprite_vertex
layout(set = 1, binding = 0) uniform View { mat4 vp; };
layout(location = 0) in vec3 v_pos;
layout(location = 1) in vec2 v_uv;
layout(location = 2) in vec4 v_color;
layout(location = 3) in vec4 v_box;
layout(location = 0) out vec2 uv;
layout(location = 1) out vec4 color;
layout(location = 2) flat out vec4 box;
void main() { gl_Position = vp * vec4(v_pos, 1); uv = v_uv; color = v_color; box = v_box; }
#endif
#ifdef sprite_fragment
layout(set = 2, binding = 0) uniform sampler2D picture;
layout(location = 0) in vec2 uv;
layout(location = 1) in vec4 color;
layout(location = 2) flat in vec4 box;
layout(location = 0) out vec4 result;
void main() {
    result = texture(picture, clamp(uv, box.xy, box.zw)) * color;
#ifdef sprite_glow_fragment
    result = light_added(result, result.a, 1.0);
#elif defined(sprite_full_glow_fragment)
    result = light_added(result, 1.0, 1.0);
#endif
}
#endif

// ---- pictures twice as fine ----

#if defined(enlarge_fragment) || defined(crisp_fragment)
layout(set = 2, binding = 0) uniform sampler2D picture;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 result;
#endif
#ifdef enlarge_fragment     // follows edges instead of making steps of them: after EASU from AMD's FidelityFX Super Resolution 1 (MIT, see NOTICE.md)
vec4 dot_at(vec2 p) { return textureLod(picture, (p + 0.5) / vec2(textureSize(picture, 0)), 0); }
float light(vec4 c) { return c.g + 0.5 * (c.r + c.b); }
void lean(inout vec2 dir, inout float len, float w, float up, float left, float here, float right, float down) {
    float x = right - left, y = down - up;
    float lx = clamp(abs(x) / max(max(abs(right - here), abs(here - left)), 1e-5), 0.0, 1.0);
    float ly = clamp(abs(y) / max(max(abs(down - here), abs(here - up)), 1e-5), 0.0, 1.0);
    dir += vec2(x, y) * w; len += (lx * lx + ly * ly) * w;
}
void main() {
    vec2 at = uv * vec2(textureSize(picture, 0)) - 0.5, p = floor(at), f = at - p;
    vec4 c[16];
    for (int i = 0; i < 16; i++) c[i] = dot_at(p + vec2(i & 3, i >> 2) - 1.0);
    float l[16];
    for (int i = 0; i < 16; i++) l[i] = light(c[i]);
    vec2 dir = vec2(0); float len = 0;
    lean(dir, len, (1.0 - f.x) * (1.0 - f.y), l[1], l[4], l[5], l[6], l[9]);
    lean(dir, len, f.x * (1.0 - f.y), l[2], l[5], l[6], l[7], l[10]);
    lean(dir, len, (1.0 - f.x) * f.y, l[5], l[8], l[9], l[10], l[13]);
    lean(dir, len, f.x * f.y, l[6], l[9], l[10], l[11], l[14]);
    float much = dot(dir, dir);
    dir = much < 1.0 / 32768.0 ? vec2(1, 0) : dir / sqrt(much);
    len *= 0.5; len *= len;
    float stretch = 1.0 / max(abs(dir.x), abs(dir.y));
    vec2 size = vec2(1.0 + (stretch - 1.0) * len, 1.0 - 0.5 * len);
    float lobe = 0.5 + (0.21 - 0.5) * len, most = 1.0 / lobe, all = 0;
    vec4 sum = vec4(0);
    for (int i = 0; i < 16; i++) {
        if (i == 0 || i == 3 || i == 12 || i == 15) continue;
        vec2 o = vec2(i & 3, i >> 2) - 1.0 - f;
        vec2 v = vec2(dot(o, dir), dot(o, vec2(-dir.y, dir.x))) * size;
        float d = min(dot(v, v), most), b = 0.4 * d - 1.0, a = lobe * d - 1.0;
        float w = (1.5625 * b * b - 0.5625) * a * a;
        sum += c[i] * w; all += w;
    }
    // nothing beyond the four dots around: no halos, and no colour that was not there
    result = clamp(sum / all, min(min(c[5], c[6]), min(c[9], c[10])), max(max(c[5], c[6]), max(c[9], c[10])));
}
#endif
#ifdef crisp_fragment       // a little sharper, within what the neighbours allow: after RCAS, from the same
void main() {
    vec2 one = 1.0 / vec2(textureSize(picture, 0));
    vec4 e = textureLod(picture, uv, 0);
    vec3 b = textureLod(picture, uv - vec2(0, one.y), 0).rgb, d = textureLod(picture, uv - vec2(one.x, 0), 0).rgb;
    vec3 f = textureLod(picture, uv + vec2(one.x, 0), 0).rgb, h = textureLod(picture, uv + vec2(0, one.y), 0).rgb;
    vec3 low = min(min(b, d), min(f, h)), high = max(max(b, d), max(f, h));
    vec3 room = max(-low / max(4.0 * high, vec3(1e-4)), (1.0 - high) / min(4.0 * low - 4.0, vec3(-1e-4)));
    float k = max(-0.1875, min(max(room.r, max(room.g, room.b)), 0.0)) * 0.8;
    result = vec4(clamp((k * (b + d + f + h) + e.rgb) / (4.0 * k + 1.0), 0.0, 1.0), e.a);
}
#endif
