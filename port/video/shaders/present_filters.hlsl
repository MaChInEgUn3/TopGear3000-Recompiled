// SPDX-License-Identifier: GPL-3.0-or-later

// The picture filters as fragment shaders, for SDL's GPU renderer (port/video/gpu_present.c).
// Presentation only: they read the game's finished picture (a texture: 256x224, or 256k x 224k
// when the internal resolution drew it larger) and put it on the window. Nothing of the console
// is modelled here; the game's picture is already complete when these run.
//
// Compiled by tools/shaders.sh with Microsoft's DXC to SPIR-V (Vulkan) and DXIL (Direct3D 12),
// one entry point per filter; the blobs are in present_filters_blobs.h (in git, so the build
// never needs DXC).
//
// SDL's GPU renderer binds, for a fragment shader: the texture and its sampler at slot 0 of
// space 2 (the sampler follows the texture's scale mode), the uniform buffers in space 3. Its
// vertex shader hands over the vertex colour (location 0) and the texture position (location 1).

cbuffer PresentParams : register(b0, space3)
{
    float4 u_sizes;  // xy: the texture's size in texels; zw: the picture's size on the window, pixels
    float4 u_shape;  // x: window pixels per game pixel (k, whole); y: CRT curvature (0: flat);
                     // z: the game's lines (224); w: the game's columns (256)
};

Texture2D<float4> u_picture : register(t0, space2);
SamplerState u_sampler : register(s0, space2);

// Vulkan matches the inputs by location, Direct3D 12 by name. SDL's own vertex shaders reach
// DXIL through SPIRV-Cross, which names every output TEXCOORD<location>: the colour is TEXCOORD0
// and the texture position TEXCOORD1 there (COLOR0 fails to link: E_INVALIDARG).
#ifdef __spirv__
#define AT_LOCATION(n) [[vk::location(n)]]
#else
#define AT_LOCATION(n)
#endif

struct PresentIn
{
    AT_LOCATION(0) float4 color : TEXCOORD0;
    AT_LOCATION(1) float2 uv : TEXCOORD1;
};

// One texel, by whole texel coordinates (no filtering at all: the sampler is not used).
float4 texel_at(float2 t)
{
    const float2 last = u_sizes.xy - 1.0;
    const int2 i = int2(clamp(t, float2(0.0, 0.0), last));
    return u_picture.Load(int3(i, 0));
}

float4 finish(float3 rgb, float4 vertex_colour)
{
    return float4(rgb * vertex_colour.rgb, vertex_colour.a);
}

// ---- sharp: each texel a block of window pixels (the original look) ----
float4 present_sharp(PresentIn i) : SV_Target
{
    return finish(texel_at(floor(i.uv * u_sizes.xy)).rgb, i.color);
}

// ---- smooth: the sampler's bilinear filtering (gpu_present.c sets it to linear) ----
float4 present_smooth(PresentIn i) : SV_Target
{
    return finish(u_picture.Sample(u_sampler, i.uv).rgb, i.color);
}

// ---- scanlines: sharp, the lower third of each game line darkened ----
// The same pattern as present_filter.c's (the classic renderer's): over a game line's k window
// rows, the last max(k/3, 1) rows darker and darker, the bottom row 120/255 black; from k = 4
// the row above them a quarter as dark; nothing at k = 1.
float line_shade(float row, float k, float strength)
{
    if (k < 2.0) {
        return 0.0;
    }
    const float r = row - floor(row / k) * k;  // the window row inside its game line, 0 .. k-1
    const float dark = max(floor(k / 3.0), 1.0);
    float a = 0.0;
    if (r >= k - dark) {
        a = floor(strength * (r - (k - dark) + 1.0) / dark);
    } else if (r == k - dark - 1.0 && k >= 4.0) {
        a = floor(strength / 4.0);
    }
    return a / 255.0;
}

float4 present_scanlines(PresentIn i) : SV_Target
{
    const float3 c = texel_at(floor(i.uv * u_sizes.xy)).rgb;
    const float row = floor(i.uv.y * u_sizes.w);
    return finish(c * (1.0 - line_shade(row, u_shape.x, 120.0)), i.color);
}

// ---- crt: a picture tube ----
// The game's 224 lines as glowing beams (wider where brighter), a vertical red/green/blue
// phosphor mask in window pixels, a soft glow of the picture, the corners a little darker and,
// when asked, the glass bent. The light is mixed as squares of the colour values (about the
// screen's gamma), then put back.

static const float CRT_BEAM_THIN = 0.28;   // a dark line's beam: its spread, in lines
static const float CRT_BEAM_WIDE = 0.44;   // a white line's beam
static const float CRT_GLOW = 0.16;        // the soft picture added on top
static const float CRT_MASK_DIM = 0.72;    // each phosphor column: the other two colours' share
static const float CRT_GAIN = 1.22;        // brings the average back up after the lines and mask

// A texel position in the texture, sharp inside a texel and soft only over its last window pixel
// (`px_per_texel`: window pixels per texel), so the columns stay crisp but never jagged.
float crisp(float t, float px_per_texel)
{
    const float s = t - 0.5;
    const float base = floor(s);
    const float f = saturate((s - base - 0.5) * px_per_texel + 0.5);
    return base + f + 0.5;
}

// The colour of game line `game_line` (0 .. lines-1) at texture column `tx`, light (squared).
float3 line_light(float tx, float game_line)
{
    const float l = clamp(game_line, 0.0, u_shape.z - 1.0);
    const float2 uv = float2(tx / u_sizes.x, (l + 0.5) / u_shape.z);
    const float3 c = u_picture.SampleLevel(u_sampler, uv, 0.0).rgb;
    return c * c;
}

float beam(float distance, float3 light)
{
    const float peak = max(light.r, max(light.g, light.b));
    const float spread = lerp(CRT_BEAM_THIN, CRT_BEAM_WIDE, sqrt(peak));
    const float d = distance / spread;
    return exp(-0.5 * d * d);
}

// The glass bent: the picture's position (0..1) seen through a curved tube. Outside: < 0 or > 1.
float2 bend(float2 p, float amount)
{
    float2 c = p * 2.0 - 1.0;
    const float2 sq = c * c;
    c.x *= 1.0 + amount * sq.y;
    c.y *= 1.0 + amount * sq.x;
    c /= 1.0 + amount;  // the edges' middles stay at the edges
    return c * 0.5 + 0.5;
}

float4 present_crt(PresentIn i) : SV_Target
{
    float2 p = i.uv;
    if (u_shape.y > 0.0) {
        p = bend(p, u_shape.y);
        if (p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0) {
            return float4(0.0, 0.0, 0.0, i.color.a);
        }
    }
    const float k = u_shape.x;

    // across: the texture's own columns (the internal resolution's too), crisp
    const float tx = crisp(p.x * u_sizes.x, u_sizes.z / u_sizes.x);

    // down: the two game lines around this point, each a beam
    const float y = p.y * u_shape.z - 0.5;  // in lines, 0 at line 0's middle
    const float above = floor(y);
    const float f = y - above;               // 0 .. 1 from that line's middle to the next's
    const float3 l0 = line_light(tx, above);
    const float3 l1 = line_light(tx, above + 1.0);
    float3 light;
    if (k >= 2.0) {
        light = l0 * beam(f, l0) + l1 * beam(1.0 - f, l1);
    } else {
        light = f < 0.5 ? l0 : l1;  // one window row a line: no room for lines
    }

    // a soft glow: the picture blurred over about a game pixel around, added on top
    const float2 game = float2(u_shape.w, u_shape.z);
    const float2 d = 0.8 / game;
    float3 glow = 0.0;
    glow += u_picture.SampleLevel(u_sampler, p + float2(-d.x, -d.y), 0.0).rgb;
    glow += u_picture.SampleLevel(u_sampler, p + float2(d.x, -d.y), 0.0).rgb;
    glow += u_picture.SampleLevel(u_sampler, p + float2(-d.x, d.y), 0.0).rgb;
    glow += u_picture.SampleLevel(u_sampler, p + float2(d.x, d.y), 0.0).rgb;
    glow *= 0.25;
    light += glow * glow * CRT_GLOW;

    // the phosphor mask: columns of red, green and blue in window pixels (from k = 3)
    if (k >= 3.0) {
        const float column = floor(i.uv.x * u_sizes.z);
        const float m = column - floor(column / 3.0) * 3.0;
        float3 mask = float3(CRT_MASK_DIM, CRT_MASK_DIM, CRT_MASK_DIM);
        if (m < 0.5) {
            mask.r = 1.0;
        } else if (m < 1.5) {
            mask.g = 1.0;
        } else {
            mask.b = 1.0;
        }
        light *= mask;
    }

    // the corners a little darker
    const float2 e = p * (1.0 - p);
    const float vignette = pow(saturate(16.0 * e.x * e.y), 0.12);
    light *= vignette * CRT_GAIN;

    return finish(sqrt(saturate(light)), i.color);
}
