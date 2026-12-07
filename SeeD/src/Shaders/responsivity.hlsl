#include "structs.hlsl"

cbuffer CustomRT : register(b3)
{
    HLSL::RTParameters rtParameters;
};
#define CUSTOM_ROOT_BUFFER_1

#include "binding.hlsl"
#include "common.hlsl"

#pragma compute Responsivity Responsivity

// DLSS-RR responsivity mask (pInResponsivityMask, Preset F only), run by Lighting after raytracing2.hlsl.
//
// raytracing2.hlsl only flags the pixels in a moving object's shadow THIS frame. The ground the shadow
// just left is lit again, so it is not flagged, and RR keeps its old "shadowed" history there: the trail.
// Here the raw flags are softly dilated (RR works on neighbourhoods, and the soft shadow edge is noisy)
// and max'ed with last frame's presence, reprojected through the motion vectors and decayed, so the
// trail stays in the mask for a few frames after the shadow left.
//   presence = max(dilated raw, history(previous pixel) * decay)   in [0,1], kept in the history
//   mask     = presence * strength                                  (responsivityFull: strength everywhere)
[RootSignature(SeeDRootSignature)]
[numthreads(16, 16, 1)]
void Responsivity(uint3 dtid : SV_DispatchThreadID)
{
    int2 res = (int2)viewContext.renderResolution.xy;
    if (any((int2)dtid.xy >= res)) return;

    RWTexture2D<float> raw = ResourceDescriptorHeap[rtParameters.responsivityRawIndex];

    // soft dilation: a flagged pixel reaches radius r with a linearly falling weight
    int r = (int)rtParameters.responsivityRadius;
    float current = 0.0f;
    for (int y = -r; y <= r; y++)
    {
        for (int x = -r; x <= r; x++)
        {
            float w = saturate(1.0f - length(float2(x, y)) / (r + 1.0f));
            if (w <= current) continue;
            int2 p = clamp((int2)dtid.xy + int2(x, y), 0, res - 1);
            current = max(current, raw[p] * w);
        }
    }

    // ping-pong by frame parity: each thread reads the other texture at its reprojected pixel
    bool odd = (viewContext.frameNumber & 1) != 0;
    RWTexture2D<float> historyRead = ResourceDescriptorHeap[odd ? rtParameters.responsivityHistoryIndex1 : rtParameters.responsivityHistoryIndex0];
    RWTexture2D<float> historyWrite = ResourceDescriptorHeap[odd ? rtParameters.responsivityHistoryIndex0 : rtParameters.responsivityHistoryIndex1];

    float history = 0.0f;
    if (viewContext.frameNumber > 1 && !rtParameters.resetHistory)
    {
        Texture2D<float2> motionT = ResourceDescriptorHeap[viewContext.motionIndex];
        float2 previousUV = ((float2)dtid.xy + 0.5f) * viewContext.renderResolution.zw + motionT[dtid.xy];
        if (all(previousUV > 0.0f) && all(previousUV < 1.0f))
        {
            history = historyRead[clamp((int2)(previousUV * res), 0, res - 1)];
            if (!(history >= 0.0f && history <= 1.0f)) // never-written texture memory (first frames)
                history = 0.0f;
        }
    }

    float presence = max(current, history * rtParameters.responsivityDecay);
    historyWrite[dtid.xy] = presence;

    RWTexture2D<float> mask = ResourceDescriptorHeap[rtParameters.responsivityMaskIndex];
    mask[dtid.xy] = (rtParameters.responsivityFull ? 1.0f : presence) * rtParameters.responsivityStrength;
}
