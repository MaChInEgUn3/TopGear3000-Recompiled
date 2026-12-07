// SPDX-License-Identifier: GPL-3.0-or-later

// 3D mode (experimental): the one-player race as a 3D scene (port/video/gpu_race3d.c;
// docs/DECISIONS.md, "3D mode (experimental)"). Two plain shaders of our own: the vertex shader
// moves a point by one matrix (the chase camera's, or none for the 2D sky and HUD, whose points
// are already on the screen); the fragment shader gives the vertex colour, or a texel of the
// layers' texture (three 256x224 layers of the picture race_screen.c drew: the objects, the HUD,
// the background) times it, dropping the texels the layer leaves empty. Their inputs are points,
// colours and that one texture: no tile, map, palette, layer, priority or sprite of the console.
//
// Compiled by tools/shaders.sh with DXC to SPIR-V and DXIL (race_3d_blobs.h, in git).
//
// SDL's GPU API: the vertex shader's uniforms in space 1; the fragment shader's texture and sampler
// in space 2. Vertex attributes: location n is TEXCOORDn for Direct3D 12.

#ifdef __spirv__
#define AT_LOCATION(n) [[vk::location(n)]]
#else
#define AT_LOCATION(n)
#endif

cbuffer Camera : register(b0, space1)
{
    row_major float4x4 u_matrix;  // points to the clip space
};

struct PointIn
{
    AT_LOCATION(0) float3 pos : TEXCOORD0;
    AT_LOCATION(1) float2 uv : TEXCOORD1;      // x < 0: no texture, the colour alone
    AT_LOCATION(2) float4 colour : TEXCOORD2;
};

struct PointOut
{
    AT_LOCATION(0) float4 colour : TEXCOORD0;
    AT_LOCATION(1) float2 uv : TEXCOORD1;
    float4 pos : SV_Position;
};

PointOut race3d_vs(PointIn i)
{
    PointOut o;
    o.pos = mul(u_matrix, float4(i.pos, 1.0));
    o.uv = i.uv;
    o.colour = i.colour;
    return o;
}

Texture2D<float4> u_layers : register(t0, space2);
SamplerState u_sampler : register(s0, space2);

struct PixelIn
{
    AT_LOCATION(0) float4 colour : TEXCOORD0;
    AT_LOCATION(1) float2 uv : TEXCOORD1;
};

float4 race3d_ps(PixelIn i) : SV_Target
{
    if (i.uv.x < 0.0)
    {
        return i.colour;
    }
    const float4 t = u_layers.Sample(u_sampler, i.uv);
    if (t.a < 0.5)
    {
        discard;
    }
    return float4(t.rgb * i.colour.rgb, 1.0);
}
