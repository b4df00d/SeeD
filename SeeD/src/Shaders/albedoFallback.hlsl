#include "structs.hlsl"

// RT/DLSS fallback (Renderer.h View::albedoFallback): no lighting, the material base color of the
// visibility buffer, resolved here in float. Not from the "albedo" GBuffer target: that one is
// R8G8B8A8_UNORM holding LINEAR color (a DLSS-RR guide), which posterizes dark surfaces into blocks.
// Written to "lighted"; PostProcess (albedoOnly) only sRGB-encodes it.
cbuffer CustomRT : register(b3)
{
    HLSL::TAAParameters TAAParameters; // only lightedIndex is used
};
#define CUSTOM_ROOT_BUFFER_1

#include "binding.hlsl"
#include "common.hlsl"

#pragma compute AlbedoToLighted AlbedoToLighted

[RootSignature(SeeDRootSignature)]
[numthreads(8, 8, 1)]
void AlbedoToLighted(uint3 dtid : SV_DispatchThreadID)
{
    if (any(dtid.xy >= (uint2)viewContext.renderResolution.xy))
        return;

    RWTexture2D<float4> lighted = ResourceDescriptorHeap[TAAParameters.lightedIndex];

    VisibilityHit hit;
    if (!GetVisibilityHit(dtid.xy, hit))
    {
        lighted[dtid.xy] = float4(0.0f, 0.0f, 0.0f, 1.0f);
        return;
    }

    // OpenPBRSampleTexture reads one mip sharper than the footprint (for DLSS): no upscaler and no
    // temporal filter here, so undo it to sample the footprint's own mip and not alias
    OpenPBRTexCoord uv = hit.uv;
    uv.ddx *= 2.0f;
    uv.ddy *= 2.0f;
    OpenPBRSurface s = ResolveOpenPBR(hit.material, uv, hit.normal, hit.tangent, hit.bitangent);

    float3 color = s.base_weight * s.base_color;
    if (editorContext.debugFlags & HLSL::EditorDebugClusters)
        color = RandUINT(hit.meshletIndex);
    if (editorContext.debugFlags & HLSL::EditorDebugTriangles)
        color = RandUINT(hit.meshletIndex * HLSL::max_triangles + hit.triangleIndex);

    lighted[dtid.xy] = float4(color, 1.0f);
}
