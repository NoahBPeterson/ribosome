// SMAA 1x for Spore's 3D scene (Direct3D 9, vs_3_0 / ps_3_0): the reference implementation in
// third_party/smaa (MIT), three passes, each compiled from this file with its own entry points:
//   Edge*:   luma edges of the frame (color, gamma-encoded) into the edges texture
//   Weight*: blending weights from the edges, the area texture and the search texture
//   Blend*:  the frame blended with its neighbours by those weights, into the backbuffer
// The vertex shaders take the full-screen triangle (fullscreen_vs.hlsl's input) and shift positions half a
// pixel, as Direct3D 9 needs to line pixels up with texels.

float4 RtMetrics : register(c0);   // (1/width, 1/height, width, height), for every pass
#define SMAA_RT_METRICS RtMetrics
#define SMAA_HLSL_3 1
#define SMAA_PRESET_HIGH 1
#include "../third_party/smaa/SMAA.hlsl"

sampler2D ColorTex : register(s0);   // linear, clamped
sampler2D EdgesTex : register(s1);   // linear, clamped
sampler2D AreaTex : register(s2);    // linear, clamped (A8L8)
sampler2D SearchTex : register(s3);  // point, clamped (L8)
sampler2D BlendTex : register(s4);   // linear, clamped

float4 Place(float4 position)
{
    return float4(position.xy + float2(-RtMetrics.x, RtMetrics.y) * position.w, position.zw);
}

struct EdgeOut {
    float4 position : POSITION;
    float2 uv : TEXCOORD0;
    float4 offset0 : TEXCOORD1;
    float4 offset1 : TEXCOORD2;
    float4 offset2 : TEXCOORD3;
};

EdgeOut EdgeVS(float4 position : POSITION, float2 uv : TEXCOORD0)
{
    EdgeOut o;
    o.position = Place(position);
    o.uv = uv;
    float4 offset[3];
    SMAAEdgeDetectionVS(uv, offset);
    o.offset0 = offset[0];
    o.offset1 = offset[1];
    o.offset2 = offset[2];
    return o;
}

float4 EdgePS(EdgeOut i) : COLOR0
{
    float4 offset[3] = {i.offset0, i.offset1, i.offset2};
    return float4(SMAALumaEdgeDetectionPS(i.uv, offset, ColorTex), 0, 0);
}

struct WeightOut {
    float4 position : POSITION;
    float2 uv : TEXCOORD0;
    float2 pixcoord : TEXCOORD1;
    float4 offset0 : TEXCOORD2;
    float4 offset1 : TEXCOORD3;
    float4 offset2 : TEXCOORD4;
};

WeightOut WeightVS(float4 position : POSITION, float2 uv : TEXCOORD0)
{
    WeightOut o;
    o.position = Place(position);
    o.uv = uv;
    float4 offset[3];
    SMAABlendingWeightCalculationVS(uv, o.pixcoord, offset);
    o.offset0 = offset[0];
    o.offset1 = offset[1];
    o.offset2 = offset[2];
    return o;
}

float4 WeightPS(WeightOut i) : COLOR0
{
    float4 offset[3] = {i.offset0, i.offset1, i.offset2};
    return SMAABlendingWeightCalculationPS(i.uv, i.pixcoord, offset, EdgesTex, AreaTex, SearchTex, float4(0, 0, 0, 0));
}

struct BlendOut {
    float4 position : POSITION;
    float2 uv : TEXCOORD0;
    float4 offset : TEXCOORD1;
};

BlendOut BlendVS(float4 position : POSITION, float2 uv : TEXCOORD0)
{
    BlendOut o;
    o.position = Place(position);
    o.uv = uv;
    SMAANeighborhoodBlendingVS(uv, o.offset);
    return o;
}

float4 BlendPS(BlendOut i) : COLOR0
{
    return SMAANeighborhoodBlendingPS(i.uv, i.offset, ColorTex, BlendTex);
}
