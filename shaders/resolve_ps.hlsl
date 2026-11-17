// Supersampling resolve (Direct3D 9, ps_3_0): average each NxN block of the enlarged scene texture into one
// screen pixel (a box filter), for N = 1..4. Input uv is the centre of a screen pixel.
sampler2D Big : register(s0);    // point sampling, clamped
float4 Params : register(c0);    // (1 / big width, 1 / big height, N, 0)

float4 main(float2 uv : TEXCOORD0) : COLOR0
{
    float n = Params.z;
    float4 sum = 0;
    [unroll] for (int y = 0; y < 4; y++) {
        [unroll] for (int x = 0; x < 4; x++) {
            if (x < n && y < n) {
                float2 o = float2(x + 0.5 - 0.5 * n, y + 0.5 - 0.5 * n) * Params.xy;
                sum += tex2Dlod(Big, float4(uv + o, 0, 0));
            }
        }
    }
    return sum / (n * n);
}
