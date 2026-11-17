// FXAA for Spore's 3D scene (Direct3D 9, ps_3_0).
// An implementation of the FXAA 3.11 "quality" algorithm by Timothy Lottes (NVIDIA, 2011), written from its
// published description: find edges by local luma contrast, walk along each edge to find its ends, and blend
// across the edge in proportion to where the pixel sits along it; add a sub-pixel blend for very thin detail.
// Input: a copy of the backbuffer (gamma-encoded color), sampled with bilinear filtering and clamping.

sampler2D Source : register(s0);
float4 RcpFrame : register(c0);   // (1/width, 1/height, 0, 0)

static const float kEdgeThreshold = 0.125;      // minimum local contrast, relative to the brightest neighbour
static const float kEdgeThresholdMin = 0.0312;  // ignore contrast in very dark areas
static const float kSubpixelQuality = 0.75;     // 0 = no sub-pixel blending, 1 = softest
static const int kSearchSteps = 12;
static const float kStepSize[12] = {1.0, 1.0, 1.0, 1.0, 1.0, 1.5, 2.0, 2.0, 2.0, 2.0, 4.0, 8.0};

float Luma(float3 rgb)
{
    return dot(rgb, float3(0.299, 0.587, 0.114));
}

float4 Fetch(float2 uv)
{
    return tex2Dlod(Source, float4(uv, 0, 0));
}

float LumaAt(float2 uv)
{
    return Luma(Fetch(uv).rgb);
}

float4 main(float2 uv : TEXCOORD0) : COLOR0
{
    float4 center = Fetch(uv);
    float lM = Luma(center.rgb);
    float lN = LumaAt(uv + float2(0, -RcpFrame.y));
    float lS = LumaAt(uv + float2(0, RcpFrame.y));
    float lW = LumaAt(uv + float2(-RcpFrame.x, 0));
    float lE = LumaAt(uv + float2(RcpFrame.x, 0));

    float lMax = max(lM, max(max(lN, lS), max(lW, lE)));
    float lMin = min(lM, min(min(lN, lS), min(lW, lE)));
    float range = lMax - lMin;
    if (range < max(kEdgeThresholdMin, lMax * kEdgeThreshold))
        return center;

    float lNW = LumaAt(uv + float2(-RcpFrame.x, -RcpFrame.y));
    float lNE = LumaAt(uv + float2(RcpFrame.x, -RcpFrame.y));
    float lSW = LumaAt(uv + float2(-RcpFrame.x, RcpFrame.y));
    float lSE = LumaAt(uv + float2(RcpFrame.x, RcpFrame.y));

    // Edge orientation: compare horizontal and vertical second differences.
    float edgeHorz = abs(lNW + lSW - 2.0 * lW) + 2.0 * abs(lN + lS - 2.0 * lM) + abs(lNE + lSE - 2.0 * lE);
    float edgeVert = abs(lNW + lNE - 2.0 * lN) + 2.0 * abs(lW + lE - 2.0 * lM) + abs(lSW + lSE - 2.0 * lS);
    bool horizontal = edgeHorz >= edgeVert;   // a horizontal edge: blend vertically

    float l1 = horizontal ? lN : lW;
    float l2 = horizontal ? lS : lE;
    float g1 = l1 - lM;
    float g2 = l2 - lM;
    bool steepest1 = abs(g1) >= abs(g2);
    float gradientScaled = 0.25 * max(abs(g1), abs(g2));

    float stepLength = horizontal ? RcpFrame.y : RcpFrame.x;
    float localAverage;
    if (steepest1) {
        stepLength = -stepLength;
        localAverage = 0.5 * (l1 + lM);
    } else {
        localAverage = 0.5 * (l2 + lM);
    }

    // Start half a pixel towards the steeper side, then walk both ways along the edge.
    float2 edgeUv = uv;
    if (horizontal)
        edgeUv.y += 0.5 * stepLength;
    else
        edgeUv.x += 0.5 * stepLength;
    float2 offset = horizontal ? float2(RcpFrame.x, 0) : float2(0, RcpFrame.y);

    float2 uv1 = edgeUv - offset;
    float2 uv2 = edgeUv + offset;
    float end1 = LumaAt(uv1) - localAverage;
    float end2 = LumaAt(uv2) - localAverage;
    bool done1 = abs(end1) >= gradientScaled;
    bool done2 = abs(end2) >= gradientScaled;

    [unroll]
    for (int i = 1; i < kSearchSteps; i++) {
        if (!done1) {
            uv1 -= offset * kStepSize[i];
            end1 = LumaAt(uv1) - localAverage;
            done1 = abs(end1) >= gradientScaled;
        }
        if (!done2) {
            uv2 += offset * kStepSize[i];
            end2 = LumaAt(uv2) - localAverage;
            done2 = abs(end2) >= gradientScaled;
        }
    }

    float dist1 = horizontal ? (uv.x - uv1.x) : (uv.y - uv1.y);
    float dist2 = horizontal ? (uv2.x - uv.x) : (uv2.y - uv.y);
    bool closer1 = dist1 < dist2;
    float distFinal = min(dist1, dist2);
    float edgeLength = dist1 + dist2;
    float pixelOffset = 0.5 - distFinal / edgeLength;

    // Only blend if the luma at the nearer edge end varies the same way as at this pixel.
    bool centerSmaller = lM < localAverage;
    bool goodSpan = ((closer1 ? end1 : end2) < 0.0) != centerSmaller;
    float finalOffset = goodSpan ? pixelOffset : 0.0;

    // Sub-pixel anti-aliasing for detail thinner than a pixel.
    float average = (2.0 * (lN + lS + lW + lE) + (lNW + lNE + lSW + lSE)) / 12.0;
    float sub1 = saturate(abs(average - lM) / range);
    float sub2 = (-2.0 * sub1 + 3.0) * sub1 * sub1;
    finalOffset = max(finalOffset, sub2 * sub2 * kSubpixelQuality);

    float2 finalUv = uv;
    if (horizontal)
        finalUv.y += finalOffset * stepLength;
    else
        finalUv.x += finalOffset * stepLength;
    return float4(Fetch(finalUv).rgb, center.a);
}
