#include "structs.hlsl"
#include "SharcCommon.h"

cbuffer CustomRT : register(b3)
{
    HLSL::RTParameters rtParameters;
};
#define CUSTOM_ROOT_BUFFER_1

#include "binding.hlsl"
#include "common.hlsl"

#pragma compute Lighting Lighting

// number of overdraws that maps to the hot end (red) of the heatmap
#define OVERDRAW_MAX 16.0

// blue -> green -> red ramp for t in [0,1]
float3 OverdrawColor(float t)
{
    t = saturate(t);
    float3 cold = float3(0, 0, 1);
    float3 mid = float3(0, 1, 0);
    float3 hot = float3(1, 0, 0);
    return t < 0.5 ? lerp(cold, mid, t * 2) : lerp(mid, hot, t * 2 - 1);
}

[RootSignature(SeeDRootSignature)]
[numthreads(16, 16, 1)]
void Lighting(uint3 gtid : SV_GroupThreadID, uint3 dtid : SV_DispatchThreadID, uint3 gid : SV_GroupID)
{
    if (any(dtid.xy >= (uint2)viewContext.renderResolution.xy)) return;

    RWTexture2D<float4> lighted = ResourceDescriptorHeap[rtParameters.lightedIndex];

    GBufferCameraData cd = GetGBufferCameraData(dtid.xy, true);

    // Everything resolved here from the visibility buffer, no GBuffer target: albedo / normal are
    // DLSS-RR guides the DLSS pass resolves for itself, and never exist on the albedo fallback.
    // Debug only: the surface fetch is done twice (hit, then GetPrimarySurface).
    VisibilityHit hit;
    bool hasHit = GetVisibilityHit(cd.pixel.xy, hit);
    OpenPBRSurface s = GetPrimarySurface(cd.pixel.xy);
    float3 albedo = hasHit ? s.base_weight * s.base_color : 0.0f;
    if (hasHit && (editorContext.debugFlags & HLSL::EditorDebugClusters))
        albedo = RandUINT(hit.meshletIndex); // per-meshlet debug color
    if (hasHit && (editorContext.debugFlags & HLSL::EditorDebugTriangles))
        albedo = RandUINT(hit.meshletIndex * HLSL::max_triangles + hit.triangleIndex); // unique seed per triangle

    // the albedo fallback has no TLAS or SHARC (View::albedoFallback): RT-only views stay off
    bool raytracing = rtParameters.instancesRaytracingCountHeapIndex != HLSL::invalidUINT;

    if ((editorContext.debugFlags & (HLSL::EditorDebugAlbedo | HLSL::EditorDebugClusters | HLSL::EditorDebugTriangles)) != 0)
    {
        // unlit, linear (PostProcess sRGB-encodes the albedo view)
        lighted[dtid.xy] = float4(albedo, 1.0f);
    }
    else if (editorContext.debugFlags & HLSL::EditorDebugNormals)
    {
        lighted[dtid.xy].xyz = normalize(s.normal.xyz) * 0.5 + 0.5;
    }
    else if (editorContext.debugFlags & HLSL::EditorDebugOverdraw)
    {
        RWTexture2D<uint> overdraw = ResourceDescriptorHeap[viewContext.overdrawIndex];
        uint count = overdraw[dtid.xy];
        float3 color = count == 0 ? float3(0, 0, 0) : OverdrawColor(count / OVERDRAW_MAX);
        lighted[dtid.xy] = float4(color, 1);
    }
    else if (editorContext.debugFlags & HLSL::EditorDebugHazeMap)
    {
        // What editorContext.debugHazeLayer's map holds under this pixel (the map FogMedium reads):
        // black outside the windows, red no surface, green a surface within 0.5 m of this pixel's
        // height, yellow a surface elsewhere in height; blue added on the coarse level, darker = older.
        // Magenta: the layer has no maps
        float3 color = float3(1, 0, 1);
        HLSL::HazeMap hazeMap = viewContext.hazeMap;
        uint debugLayer = editorContext.debugHazeLayer;
        if (hazeMap.layersIndex != HLSL::invalidUINT && (hazeMap.activeMask & (1u << debugLayer)) != 0)
        {
            color = 0;
            StructuredBuffer<HLSL::HazeLayer> layers = ResourceDescriptorHeap[hazeMap.layersIndex];
            HLSL::HazeLayer layer = layers[debugLayer];
            if (layer.readable != 0)
            {
                Texture2D<uint2> map = ResourceDescriptorHeap[layer.readIndex];
                for (uint level = 0; level < HLSL::HazeMapLevels; level++)
                {
                    uint2 texel;
                    if (!HazeTexel(HazeCell(cd.worldPos.xz, HazeTexelSize(layer, level)), HazeOrigin(layer.previousOrigin, level), level, layer.resolution, texel))
                        continue;
                    uint2 value = map[texel];
                    if (value.x == 0) // no fallback to the coarse level inside the fine window, as SurfaceHazeLayer
                    {
                        color = float3(1, 0, 0);
                        break;
                    }
                    float fresh = 1.0f - 0.75f * saturate(value.y / 600.0f);
                    color = (abs(cd.worldPos.y - HazeHeight(value.x)) < 0.5f ? float3(0, 1, 0) : float3(1, 1, 0)) * fresh;
                    color.b = level == 1 ? 0.6f : 0.0f;
                    break;
                }
            }
        }
        lighted[dtid.xy] = float4(lerp(albedo * 0.2f, color, 0.8f), 1);
    }
    else if (editorContext.debugFlags & HLSL::EditorDebugMotionVectors)
    {
        // Motion in render pixels: hue = direction (+x red, +y green), brightness = log2(1 + length)/4:
        // 0.1 px -> 0.03, 1 px -> 0.25, 3 px -> 0.5, 15+ px -> 1, so a car spinning under a tracking
        // camera still shows. Black = no motion: static ground under a still camera must read black.
        Texture2D<float2> motionT = ResourceDescriptorHeap[viewContext.motionIndex];
        float2 px = motionT[dtid.xy] * viewContext.renderResolution.xy;
        float len = length(px);
        float3 color = len > 0.01f ? float3(0.5f + 0.5f * px / len, 0.5f) * saturate(log2(1.0f + len) / 4.0f) : 0.0f;
        lighted[dtid.xy] = float4(color, 1);
    }
    else if ((editorContext.debugFlags & HLSL::EditorDebugResponsivityMask) && raytracing)
    {
        // Over the dimmed albedo: red = this frame's shadow of a moving instance (raw), yellow = the mask
        // DLSS-RR gets relative to responsivityStrength (dilation + decaying trail)
        RWTexture2D<float> mask = ResourceDescriptorHeap[rtParameters.responsivityMaskIndex];
        RWTexture2D<float> raw = ResourceDescriptorHeap[rtParameters.responsivityRawIndex];
        float relative = saturate(abs(mask[dtid.xy] / (abs(rtParameters.responsivityStrength) > 1e-4f ? rtParameters.responsivityStrength : 1.0f)));
        float3 color = lerp(albedo * 0.3f, float3(1, 1, 0), relative);
        lighted[dtid.xy] = float4(raw[dtid.xy] > 0.5f ? float3(1, 0, 0) : color, 1);
    }
    else if (editorContext.debugFlags & HLSL::EditorDebugLighting)
    {
    }
    else if ((editorContext.debugFlags & HLSL::EditorDebugGIprobes) && raytracing)
    {
        HashGridParameters gridParameters;
        gridParameters.cameraPosition = cd.camera.worldPos.xyz;
        gridParameters.logarithmBase = SHARC_GRID_LOGARITHM_BASE;
        gridParameters.sceneScale = rtParameters.SHARCSceneScale;
        gridParameters.levelBias = SHARC_GRID_LEVEL_BIAS;

        // Must match the position the SHARC update/query passes hash at bounce 0 (pathtracer.hlsl uses
        // cd.offsetedWorldPos). The raw depth-reconstructed worldPos jitters by +-epsilon, so on a plane lying
        // exactly on a voxel boundary (floor at y=0, ...) floor(pos/voxelSize) flips per pixel -> random keys.
        float3 probePos = cd.offsetedWorldPos;
        float3 color = HashGridDebugColoredHash(probePos, cd.worldNorm, gridParameters);
        //lighted[dtid.xy] = float4(color, 1);

        // Initialize SHARC parameters
        SharcParameters sharcParameters;
        {
            sharcParameters.gridParameters.cameraPosition = cd.camera.worldPos.xyz;
            sharcParameters.gridParameters.sceneScale = rtParameters.SHARCSceneScale;
            sharcParameters.gridParameters.logarithmBase = SHARC_GRID_LOGARITHM_BASE;
            sharcParameters.gridParameters.levelBias = SHARC_GRID_LEVEL_BIAS;

            sharcParameters.hashMapData.capacity = rtParameters.SHARCEntriesNum;
            sharcParameters.hashMapData.hashEntriesBuffer = ResourceDescriptorHeap[rtParameters.SHARCHashEntriesBufferIndex];

        #if !SHARC_ENABLE_64_BIT_ATOMICS
            sharcParameters.hashMapData.lockBuffer = u_SharcLockBuffer;
        #endif // !SHARC_ENABLE_64_BIT_ATOMICS

            sharcParameters.accumulationBuffer = ResourceDescriptorHeap[rtParameters.SHARCAccumulationBufferIndex];
            sharcParameters.resolvedBuffer = ResourceDescriptorHeap[rtParameters.SHARCResolvedBufferIndex];
            sharcParameters.radianceScale = rtParameters.SHARCRadianceScale;
            sharcParameters.enableAntiFireflyFilter = rtParameters.SHARCEnableAntifirefly;
        }
        // Construct SharcHitData structure needed for creating a query point at this hit location
        SharcHitData sharcHitData;
        sharcHitData.positionWorld = probePos;
        sharcHitData.normalWorld = cd.worldNorm;
#if SHARC_MATERIAL_DEMODULATION
        {
            float3 diffuseAlbedo, specularAlbedo;
            OpenPBRGuides(OpenPBRPrepare(s, -cd.viewDir), diffuseAlbedo, specularAlbedo);
            sharcHitData.materialDemodulation = max(diffuseAlbedo, 0.05f) + max(specularAlbedo, 0.02f);
        }
#endif // SHARC_MATERIAL_DEMODULATION
#if SHARC_SEPARATE_EMISSIVE
        sharcHitData.emissive = 0; // the GBuffer keeps no emission
#endif // SHARC_SEPARATE_EMISSIVE

        float3 sharcRadiance;
        if (SharcGetCachedRadiance(sharcParameters, sharcHitData, sharcRadiance, false))
        {
            lighted[dtid.xy] = float4(sharcRadiance, 1);
        }
        else
        {
            // cache miss: show it explicitly instead of leaving the lit image underneath
            lighted[dtid.xy] = float4(0, 0, 0, 1);
        }
    }

    // Emissive list check: the camera ray's TLAS hit, rebuilt from the listed triangle, must land where
    // the ray hit. Green: listed and matching, red: listed but elsewhere, blue: an emitter missing from the list.
    if ((editorContext.debugFlags & HLSL::EditorDebugEmissiveTriangles) && raytracing && cd.reverseZ > 0.0f)
    {
        RaytracingAccelerationStructure bvh = ResourceDescriptorHeap[rtParameters.BVH];
        RayDesc ray;
        ray.Origin = cd.camera.worldPos.xyz;
        ray.Direction = cd.viewDir;
        ray.TMin = 0.01f;
        ray.TMax = 10000.0f;
        RayQuery<RAY_FLAG_FORCE_OPAQUE> query;
        query.TraceRayInline(bvh, RAY_FLAG_NONE, 0xFF, ray);
        query.Proceed();
        if (query.CommittedStatus() == COMMITTED_TRIANGLE_HIT)
        {
            RWStructuredBuffer<HLSL::EmissiveInstance> emissiveInstances = ResourceDescriptorHeap[rtParameters.emissiveInstancesIndex];
            HLSL::EmissiveInstance emissive = emissiveInstances[query.CommittedInstanceID() & ~HLSL::RTInstanceLowLodBit];
            if (emissive.triangleCount > 0)
            {
                RWStructuredBuffer<uint> emissiveCounter = ResourceDescriptorHeap[rtParameters.emissiveCounterIndex];
                RWStructuredBuffer<HLSL::EmissiveTriangle> triangles = ResourceDescriptorHeap[rtParameters.emissiveTrianglesIndex];
                uint triangleIndex = emissive.triangleOffset + query.CommittedPrimitiveIndex();
                float3 color = float3(0, 0, 1);
                if (triangleIndex < emissiveCounter[0])
                {
                    HLSL::EmissiveTriangle tri = triangles[triangleIndex];
                    float2 bary = query.CommittedTriangleBarycentrics();
                    float3 rebuilt = tri.p0.xyz + bary.x * tri.e1.xyz + bary.y * tri.e2.xyz;
                    float3 hit = ray.Origin + ray.Direction * query.CommittedRayT();
                    color = length(rebuilt - hit) < 0.001f * query.CommittedRayT() + 0.001f ? float3(0, 1, 0) : float3(1, 0, 0);
                }
                lighted[dtid.xy] = float4(color, 1);
            }
        }
    }

    if (editorContext.debugFlags & HLSL::EditorDebugBoundingVolumes) // daw boundingbox
    {
        int2 debugPixel = viewContext.mousePixel.xy / float2(viewContext.displayResolution.xy) * float2(viewContext.renderResolution.xy);
        bool inRange = abs(length(debugPixel - int2(dtid.xy))) <= 0;
        if (inRange)
        {

            Texture2D<uint2> visibility = ResourceDescriptorHeap[viewContext.visibilityIndex];
            uint sampleInstanceID = visibility[debugPixel].x;
            Texture2D<float> depth = ResourceDescriptorHeap[viewContext.depthIndex];
            // sky under the mouse (reverse Z 0): the visibility texel holds no instance
            if (depth[debugPixel] > 0.0f && sampleInstanceID < commonResourcesIndices.instanceCount)
            {
            StructuredBuffer<HLSL:: Instance > instances = ResourceDescriptorHeap[commonResourcesIndices.instancesHeapIndex];
            HLSL::Instance instance = instances[sampleInstanceID];

            StructuredBuffer<HLSL:: Mesh > meshes = ResourceDescriptorHeap[commonResourcesIndices.meshesHeapIndex];
            HLSL::Mesh mesh = meshes[instance.meshIndex];

            float4x4 worldMatrix = instance.unpack(instance.current);
            float4 meshBS = mesh.GetBoundingSphere();
            float3 center = mul(worldMatrix, float4(meshBS.xyz, 1)).xyz;
            float radius = instance.GetScale() * meshBS.w;
            DrawSphere(center, radius);
            }
        }
    }
}
