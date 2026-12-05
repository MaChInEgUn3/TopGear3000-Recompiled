// SPDX-License-Identifier: GPL-3.0-or-later

// The one-player race's road at the internal resolution, as a fragment shader for SDL's GPU
// renderer (port/video/gpu_road.c; docs/DECISIONS.md, "The race's road drawn by a shader").
// It is race_screen_draw_hd's loop (port/screens/race_screen.c), line for line: the 256x224
// picture the CPU drew, each pixel k x k times, except where that picture's pass found plain
// road (no HUD, no object over it) on a road row; there the road is read again from the race's
// two road pictures at the rows in between. Its inputs are TG3000's race facts only (the list
// is in DECISIONS): no tile map, tile, palette, layer, priority, sprite or window of the console
// is an input, and the sizes below are the race road's.
//
// Compiled by tools/shaders.sh with DXC to SPIR-V and DXIL (race_road_blobs.h, in git).
//
// SDL's GPU renderer binds the drawn texture (the 256x224 picture) at slot 0 of space 2 and the
// render state's own textures after it (slots 1-3); the uniforms in space 3.

cbuffer RoadParams : register(b0, space3)
{
    int4 u_k;  // x: k (2..8); y, z: the target's size (256k, 224k)
};

Texture2D<float4> u_picture : register(t0, space2);  // the 256x224 picture
SamplerState u_sampler0 : register(s0, space2);
Texture2D<float4> u_rows : register(t1, space2);     // 16 x 224: each row's facts (below)
SamplerState u_sampler1 : register(s1, space2);
Texture2D<float4> u_plain : register(t2, space2);    // 256 x 224: the plain-road mask
SamplerState u_sampler2 : register(s2, space2);
Texture2D<float4> u_roads : register(t3, space2);    // 1024 x 768: the two road pictures
SamplerState u_sampler3 : register(s3, space2);

#ifdef __spirv__
#define AT_LOCATION(n) [[vk::location(n)]]
#else
#define AT_LOCATION(n)
#endif

struct RoadIn
{
    AT_LOCATION(0) float4 color : TEXCOORD0;
    AT_LOCATION(1) float2 uv : TEXCOORD1;
};

#define ROAD_COLUMNS 1024  // the road picture's columns, wrapping
#define ROAD_LINES 384     // its lines; road 2's picture follows road 1's

// A texel's 32 bits as gpu_road.c wrote them (an ARGB8888 word: A R G B from the top byte).
uint word_at(Texture2D<float4> t, int2 p)
{
    const uint4 b = uint4(round(t.Load(int3(p, 0)) * 255.0));
    return b.b | (b.g << 8) | (b.r << 16) | (b.a << 24);
}

// The rows' texels (gpu_road.c, row_texels):
//   0: bit 0 a road row, bit 1 road 1 continues, bit 2 road 2 continues; bits 8-15 the second
//      road's first column, 16-23 its last;
//   1, 3: road 1's, road 2's column (bits 0-15) and line (16-31) on this row;
//   2, 4: their steps to the next row's column (+512, bits 0-15) and line (16-31);
//   5-8, 9-12: road 1's, road 2's colours 1..4, lit.
float4 road_main(RoadIn i) : SV_Target
{
    const int k = u_k.x;
    const int2 P = int2(floor(i.uv * float2(u_k.yz)));  // the target's pixel (X, Y)
    const int y = P.y / k;
    const int s = P.y - y * k;
    const int x = P.x / k;
    const float4 picture = float4(u_picture.Load(int3(x, y, 0)).rgb, 1.0);
    const uint flags = word_at(u_rows, int2(0, y));
    if ((flags & 1u) == 0u || word_at(u_plain, int2(x, y)) == 0u) {
        return picture;
    }
    const int wl = int((flags >> 8) & 0xFFu);
    const int wr = int((flags >> 16) & 0xFFu);
    const int road = (x >= wl && x <= wr) ? 1 : 0;
    const uint at = word_at(u_rows, int2(1 + 2 * road, y));
    const uint step = word_at(u_rows, int2(2 + 2 * road, y));
    int H = int(at & 0xFFFFu) * k;
    int pline = int(at >> 16);  // ("line" is a word HLSL keeps)
    if ((flags & (2u << road)) != 0u) {
        H += (int(step & 0xFFFFu) - 512) * s;
        pline += (int(step >> 16) * s) / k;
    }
    // C's division truncates toward zero, as HLSL's does for signed ints (H may be negative)
    const int column = ((P.x + H) / k) & (ROAD_COLUMNS - 1);
    const uint n = word_at(u_roads, int2(column, road * ROAD_LINES + pline)) & 0xFFu;
    if (n < 1u || n > 4u) {
        return picture;  // never: gpu_road.c sends no row reaching such a cell
    }
    return float4(u_rows.Load(int3(5 + 4 * road + int(n) - 1, y, 0)).rgb, 1.0);
}
