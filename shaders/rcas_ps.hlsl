// Sharpening for Spore's 3D scene (Direct3D 9, ps_3_0): robust contrast-adaptive sharpening (RCAS), as
// AMD describes it for FidelityFX Super Resolution 1, written from that description. Each pixel is pushed away
// from the average of its four neighbours (a negative lobe), by as much as it can be without leaving the range
// its neighbours span (so no halos and no clipping), and by less where the neighbourhood looks like noise.
sampler2D Source : register(s0);  // point sampling, clamped
float4 Params : register(c0);     // (1/width, 1/height, sharpness 0..1, 0)

static const float kLimit = 0.25 - 1.0 / 16.0;  // the strongest lobe: keeps the filter from inverting

float Luma(float3 c) { return c.g + 0.5 * (c.r + c.b); }

float4 main(float2 uv : TEXCOORD0) : COLOR0
{
    float2 px = Params.xy;
    float3 b = tex2Dlod(Source, float4(uv + float2(0, -px.y), 0, 0)).rgb;
    float3 d = tex2Dlod(Source, float4(uv + float2(-px.x, 0), 0, 0)).rgb;
    float4 e4 = tex2Dlod(Source, float4(uv, 0, 0));
    float3 e = e4.rgb;
    float3 f = tex2Dlod(Source, float4(uv + float2(px.x, 0), 0, 0)).rgb;
    float3 h = tex2Dlod(Source, float4(uv + float2(0, px.y), 0, 0)).rgb;

    float3 mn4 = min(min(b, d), min(f, h));
    float3 mx4 = max(max(b, d), max(f, h));
    // the largest negative lobe that keeps the result within [0, 1] for each channel
    float3 hitMin = mn4 / (4.0 * mx4 + 1e-5);
    float3 hitMax = (1.0 - mx4) / (4.0 * mn4 - 4.0 - 1e-5);
    float3 lobe3 = max(-hitMin, hitMax);
    float lobe = max(-kLimit, min(max(lobe3.r, max(lobe3.g, lobe3.b)), 0.0)) * Params.z;

    // less where the centre stands out from all four neighbours alike (noise, not an edge)
    float bl = Luma(b), dl = Luma(d), el = Luma(e), fl = Luma(f), hl = Luma(h);
    float nz = 0.25 * (bl + dl + fl + hl) - el;
    float range = max(max(max(bl, dl), max(fl, hl)), el) - min(min(min(bl, dl), min(fl, hl)), el);
    nz = saturate(abs(nz) / max(range, 1e-5));
    lobe *= 1.0 - 0.5 * nz;

    float3 c = (lobe * (b + d + f + h) + e) / (4.0 * lobe + 1.0);
    return float4(c, e4.a);
}
