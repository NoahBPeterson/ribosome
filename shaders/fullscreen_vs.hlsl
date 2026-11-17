// Full-screen triangle for Direct3D 9 post-processing passes (vs_3_0; ps_3_0 shaders require one).
// Input positions are in clip space. Direct3D 9 puts pixel centres half a pixel off texel centres,
// so the position is shifted by (-1/width, +1/height) to line pixels up with the source texture.

float4 HalfPixel : register(c0);   // (-1/width, 1/height, 0, 0)

struct Output {
    float4 position : POSITION;
    float2 uv : TEXCOORD0;
};

Output main(float4 position : POSITION, float2 uv : TEXCOORD0)
{
    Output o;
    o.position = position;
    o.position.xy += HalfPixel.xy * position.w;
    o.uv = uv;
    return o;
}
