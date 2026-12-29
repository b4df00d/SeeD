#include "structs.hlsl"

cbuffer CustomRT : register(b3)
{
    HLSL::RTParameters rtParameters;
};
#define CUSTOM_ROOT_BUFFER_1

#include "binding.hlsl"
#include "common.hlsl"
#include "lightPick.hlsli"

// The lights NEE samples, in one list: the emissive triangles of the instances in the TLAS, then the
// scene's point and spot lights, then its directional lights.
// Rebuilt every frame after culling (it picks each instance's LOD and drops it from ray tracing):
//   Count      per instance: its triangle count in the LOD the TLAS holds, 0 if it does not emit
//   Prefix     per-instance offsets into the list, the triangle count and the per-light dispatch
//   Feedback   per pixel: counts the light that lit it last frame (pathtracer.hlsl)
//   Weights    one thread per light: its power, its feedback, and a triangle's world-space corners
//   Cdf        the weights, blended from the two, and their inclusive prefix, to pick a light in proportion
//   Guide      a lookup into the cdf, so a pick only searches the lights of one bucket
//   Tiles      per tile of the screen, before the path tracer: the lights that lit it last frame
// The feedback and the tiles follow NEE-AT, https://github.com/NVIDIA-RTX/RTXPT

// The share of the picks last frame's feedback decides. The rest goes by power, so that a light nobody
// has seen yet still gets its chance.
#define LIGHT_FEEDBACK_SHARE 0.75f

#define LIGHT_THREADS 64
#define PREFIX_THREADS 1024

#pragma compute Count EmissiveCount

[RootSignature(SeeDRootSignature)]
[numthreads(LIGHT_THREADS, 1, 1)]
void EmissiveCount(uint3 dtid : SV_DispatchThreadID)
{
    // culling.hlsl writes one TLAS entry per scene instance, culled ones with no BLAS
    if (dtid.x >= commonResourcesIndices.instanceCount)
        return;

    RWStructuredBuffer<HLSL::D3D12_RAYTRACING_INSTANCE_DESC> instancesRaytracing = ResourceDescriptorHeap[rtParameters.instancesRaytracingHeapIndex];
    HLSL::D3D12_RAYTRACING_INSTANCE_DESC desc = instancesRaytracing[dtid.x];
    uint instanceIndex = desc.InstanceID & ~HLSL::RTInstanceLowLodBit;
    bool lowLod = (desc.InstanceID & HLSL::RTInstanceLowLodBit) != 0;

    StructuredBuffer<HLSL::Instance> instances = ResourceDescriptorHeap[commonResourcesIndices.instancesHeapIndex];
    HLSL::Instance instance = instances[instanceIndex];

    HLSL::EmissiveInstance emissive;
    emissive.triangleOffset = 0;
    emissive.triangleCount = 0;
    emissive.lowLod = lowLod ? HLSL::RTInstanceLowLodBit : 0;
    emissive.objectID = instance.objectID;
    if (desc.AccelerationStructure != 0)
    {
        StructuredBuffer<HLSL::Material> materials = ResourceDescriptorHeap[commonResourcesIndices.materialsHeapIndex];
        StructuredBuffer<HLSL::Mesh> meshes = ResourceDescriptorHeap[commonResourcesIndices.meshesHeapIndex];
        float4 emission = materials[instance.materialIndex].emissionColorLuminance;
        if (emission.a > 0.0f && any(emission.rgb > 0.0f))
        {
            HLSL::Mesh mesh = meshes[instance.meshIndex];
            emissive.triangleCount = mesh.LODs[lowLod ? mesh.lodCount - 1 : mesh.rtHighLod].indexCount / 3;
        }
    }

    RWStructuredBuffer<HLSL::EmissiveInstance> emissiveInstances = ResourceDescriptorHeap[rtParameters.emissiveInstancesIndex];
    HLSL::EmissiveInstance previous = emissiveInstances[instanceIndex]; // last frame's, about to be overwritten
    bool sameTriangles = previous.objectID == emissive.objectID && previous.triangleCount == emissive.triangleCount && previous.lowLod == emissive.lowLod;
    emissive.previousOffset = sameTriangles ? previous.triangleOffset : HLSL::invalidUINT;
    emissiveInstances[instanceIndex] = emissive;
}

groupshared uint gsChunkPrefix[PREFIX_THREADS];

// Same chunked scan as culling.hlsl's InstanceMeshletPrefix
#pragma compute Prefix EmissivePrefix

[RootSignature(SeeDRootSignature)]
[numthreads(PREFIX_THREADS, 1, 1)]
void EmissivePrefix(uint3 gtid : SV_GroupThreadID)
{
    RWStructuredBuffer<HLSL::EmissiveInstance> emissiveInstances = ResourceDescriptorHeap[rtParameters.emissiveInstancesIndex];

    uint instanceCount = commonResourcesIndices.instanceCount;
    uint chunkSize = (instanceCount + PREFIX_THREADS - 1) / PREFIX_THREADS;
    uint chunkBegin = min(gtid.x * chunkSize, instanceCount);
    uint chunkEnd = min(chunkBegin + chunkSize, instanceCount);

    uint chunkTotal = 0;
    for (uint i = chunkBegin; i < chunkEnd; i++)
        chunkTotal += emissiveInstances[i].triangleCount;

    gsChunkPrefix[gtid.x] = chunkTotal;
    GroupMemoryBarrierWithGroupSync();
    for (uint offset = 1; offset < PREFIX_THREADS; offset <<= 1)
    {
        uint add = gtid.x >= offset ? gsChunkPrefix[gtid.x - offset] : 0;
        GroupMemoryBarrierWithGroupSync();
        gsChunkPrefix[gtid.x] += add;
        GroupMemoryBarrierWithGroupSync();
    }

    uint running = gsChunkPrefix[gtid.x] - chunkTotal;
    for (uint j = chunkBegin; j < chunkEnd; j++)
    {
        emissiveInstances[j].triangleOffset = running;
        running += emissiveInstances[j].triangleCount;
    }

    if (gtid.x == PREFIX_THREADS - 1)
    {
        uint wanted = gsChunkPrefix[gtid.x];
        uint listed = min(wanted, rtParameters.lightCapacity - commonResourcesIndices.lightCount);
        RWStructuredBuffer<uint> counter = ResourceDescriptorHeap[rtParameters.emissiveCounterIndex];
        counter[2] = counter[0];
        counter[0] = listed;
        counter[1] = wanted;

        RWStructuredBuffer<HLSL::InstanceCullingDispatch> args = ResourceDescriptorHeap[rtParameters.lightArgsIndex];
        HLSL::InstanceCullingDispatch dispatch = (HLSL::InstanceCullingDispatch)0;
        dispatch.ThreadGroupCountX = (listed + commonResourcesIndices.lightCount + LIGHT_THREADS - 1) / LIGHT_THREADS;
        dispatch.ThreadGroupCountY = 1;
        dispatch.ThreadGroupCountZ = 1;
        args[0] = dispatch;
    }
}

#pragma compute Feedback LightFeedback

[RootSignature(SeeDRootSignature)]
[numthreads(8, 8, 1)]
void LightFeedback(uint3 dtid : SV_DispatchThreadID)
{
    if (any(dtid.xy >= uint2(viewContext.renderResolution.xy)))
        return;

    RWTexture2D<uint> feedback = ResourceDescriptorHeap[rtParameters.lightFeedbackIndex];
    RWStructuredBuffer<uint> feedbackCount = ResourceDescriptorHeap[rtParameters.lightFeedbackCountIndex];
    uint previousLight = feedback[dtid.xy];
    if (previousLight < rtParameters.lightCapacity)
        InterlockedAdd(feedbackCount[previousLight], 1);
}

// A light's power is its radiant intensity at normal incidence (W/sr, luminance): what it sends to a
// surface is this over the squared distance, whether it is a triangle or a point.

float AnalyticLightPower(HLSL::Light light)
{
    if (light.type == HLSL::LightType::Directional)
        return 0.0f; // set against the power of the others (LightCdf)
    return Luminance(light.color.rgb) * light.color.w / (4.0f * PI);
}

// Lists the triangle, returns its power: area x luminance of its constant emission (no texture)
float ListEmissiveTriangle(uint triangleIndex, out uint previousIndex)
{
    // Owning instance = the last one whose offset <= this triangle. Instances with no triangles
    // share their offset with a later one, so they never win (as in culling.hlsl's CullingMeshlets).
    RWStructuredBuffer<HLSL::EmissiveInstance> emissiveInstances = ResourceDescriptorHeap[rtParameters.emissiveInstancesIndex];
    uint lo = 0;
    uint hi = commonResourcesIndices.instanceCount - 1;
    while (lo < hi)
    {
        uint mid = (lo + hi + 1) / 2;
        if (emissiveInstances[mid].triangleOffset <= triangleIndex)
            lo = mid;
        else
            hi = mid - 1;
    }
    HLSL::EmissiveInstance owner = emissiveInstances[lo];
    uint primitiveIndex = triangleIndex - owner.triangleOffset;
    previousIndex = owner.previousOffset == HLSL::invalidUINT ? HLSL::invalidUINT : owner.previousOffset + primitiveIndex;

    StructuredBuffer<HLSL::Instance> instances = ResourceDescriptorHeap[commonResourcesIndices.instancesHeapIndex];
    StructuredBuffer<HLSL::Material> materials = ResourceDescriptorHeap[commonResourcesIndices.materialsHeapIndex];
    StructuredBuffer<HLSL::Mesh> meshes = ResourceDescriptorHeap[commonResourcesIndices.meshesHeapIndex];
    StructuredBuffer<HLSL::Vertex> vertices = ResourceDescriptorHeap[commonResourcesIndices.verticesHeapIndex];
    StructuredBuffer<uint> indices = ResourceDescriptorHeap[commonResourcesIndices.indicesHeapIndex];
    HLSL::Instance instance = instances[lo];
    HLSL::Mesh mesh = meshes[instance.meshIndex];

    // the triangle GetRTHit fetches for this (instance, primitive) hit
    uint iBase = primitiveIndex * 3 + mesh.LODs[owner.lowLod ? mesh.lodCount - 1 : mesh.rtHighLod].indexOffset;
    float4x4 worldMatrix = instance.unpack(instance.current);
    float3 p0 = mul(worldMatrix, float4(DecodeMeshVertexPosition(mesh, vertices[indices[iBase + 0] + mesh.vertexOffset]), 1)).xyz;
    float3 p1 = mul(worldMatrix, float4(DecodeMeshVertexPosition(mesh, vertices[indices[iBase + 1] + mesh.vertexOffset]), 1)).xyz;
    float3 p2 = mul(worldMatrix, float4(DecodeMeshVertexPosition(mesh, vertices[indices[iBase + 2] + mesh.vertexOffset]), 1)).xyz;

    float4 emission = materials[instance.materialIndex].emissionColorLuminance;
    float3 radiance = emission.rgb * (emission.a * OpenPBRNitsToRadiance);

    HLSL::EmissiveTriangle tri;
    tri.e1 = float4(p1 - p0, 0.0f);
    tri.e2 = float4(p2 - p0, 0.0f);
    float area = 0.5f * length(cross(tri.e1.xyz, tri.e2.xyz));
    tri.p0 = float4(p0, area * Luminance(radiance));
    tri.instanceID = lo | owner.lowLod;
    tri.primitiveIndex = primitiveIndex;
    tri.pad0 = 0;
    tri.pad1 = 0;

    RWStructuredBuffer<HLSL::EmissiveTriangle> triangles = ResourceDescriptorHeap[rtParameters.emissiveTrianglesIndex];
    triangles[triangleIndex] = tri;
    return tri.p0.w;
}

#pragma compute Weights LightWeights

[RootSignature(SeeDRootSignature)]
[numthreads(LIGHT_THREADS, 1, 1)]
void LightWeights(uint3 dtid : SV_DispatchThreadID)
{
    RWStructuredBuffer<uint> counter = ResourceDescriptorHeap[rtParameters.emissiveCounterIndex];
    uint triangleCount = counter[0];
    if (dtid.x >= triangleCount + commonResourcesIndices.lightCount)
        return;

    float power;
    uint previousIndex; // in last frame's list
    if (dtid.x < triangleCount)
        power = ListEmissiveTriangle(dtid.x, previousIndex);
    else
    {
        StructuredBuffer<HLSL::Light> lights = ResourceDescriptorHeap[commonResourcesIndices.lightsHeapIndex];
        HLSL::Light light = lights[dtid.x - triangleCount];
        power = AnalyticLightPower(light);
        previousIndex = light.previousIndex == HLSL::invalidUINT ? HLSL::invalidUINT : counter[2] + light.previousIndex;
    }

    // LightCdf blends the two into the weight and its prefix
    RWStructuredBuffer<float> weights = ResourceDescriptorHeap[rtParameters.lightWeightsIndex];
    RWStructuredBuffer<float> cdf = ResourceDescriptorHeap[rtParameters.lightCdfIndex];
    RWStructuredBuffer<uint> feedbackCount = ResourceDescriptorHeap[rtParameters.lightFeedbackCountIndex];
    weights[dtid.x] = power;
    cdf[dtid.x] = previousIndex < rtParameters.lightCapacity ? feedbackCount[previousIndex] : 0;

    RWStructuredBuffer<uint> nextIndex = ResourceDescriptorHeap[rtParameters.lightNextIndexIndex];
    if (previousIndex < rtParameters.lightCapacity)
        nextIndex[previousIndex] = dtid.x;
}

groupshared float2 gsChunkSum[PREFIX_THREADS]; // power, feedback

#pragma compute Cdf LightCdf

[RootSignature(SeeDRootSignature)]
[numthreads(PREFIX_THREADS, 1, 1)]
void LightCdf(uint3 gtid : SV_GroupThreadID)
{
    RWStructuredBuffer<uint> counter = ResourceDescriptorHeap[rtParameters.emissiveCounterIndex];
    RWStructuredBuffer<float> weights = ResourceDescriptorHeap[rtParameters.lightWeightsIndex];
    RWStructuredBuffer<float> cdf = ResourceDescriptorHeap[rtParameters.lightCdfIndex];

    uint directionalCount = commonResourcesIndices.directionalLightCount;
    uint count = counter[0] + commonResourcesIndices.lightCount;
    uint localCount = count - directionalCount;
    uint chunkSize = (count + PREFIX_THREADS - 1) / PREFIX_THREADS;
    uint chunkBegin = min(gtid.x * chunkSize, count);
    uint chunkEnd = min(chunkBegin + chunkSize, count);

    float2 chunkTotal = 0.0f;
    for (uint i = chunkBegin; i < chunkEnd; i++)
        chunkTotal += float2(weights[i], cdf[i]);

    gsChunkSum[gtid.x] = chunkTotal;
    GroupMemoryBarrierWithGroupSync();
    for (uint offset = 1; offset < PREFIX_THREADS; offset <<= 1)
    {
        float2 add = gtid.x >= offset ? gsChunkSum[gtid.x - offset] : 0.0f;
        GroupMemoryBarrierWithGroupSync();
        gsChunkSum[gtid.x] += add;
        GroupMemoryBarrierWithGroupSync();
    }

    // A directional light has no power to compare with the others': together they count as much as
    // all the local lights, so neither side can starve the other.
    float2 total = gsChunkSum[PREFIX_THREADS - 1];
    float directionalPower = (total.x > 0.0f ? total.x : 1.0f) / max(directionalCount, 1);
    total.x += directionalPower * directionalCount;
    float feedbackScale = total.y > 0.0f ? LIGHT_FEEDBACK_SHARE / (1.0f - LIGHT_FEEDBACK_SHARE) * total.x / total.y : 0.0f;

    float2 running = gsChunkSum[gtid.x] - chunkTotal;
    running.x += directionalPower * (max(chunkBegin, localCount) - localCount);
    for (uint j = chunkBegin; j < chunkEnd; j++)
    {
        float2 light = float2(j < localCount ? weights[j] : directionalPower, cdf[j]);
        running += light;
        weights[j] = light.x + light.y * feedbackScale;
        cdf[j] = running.x + running.y * feedbackScale;
    }
}

// Guide table (Chen, "Inversion of empirical distribution functions", 1974): with as many buckets as
// lights, bucket b holds the first light whose cdf exceeds b / count of the total weight.
#pragma compute Guide LightGuide

[RootSignature(SeeDRootSignature)]
[numthreads(LIGHT_THREADS, 1, 1)]
void LightGuide(uint3 dtid : SV_DispatchThreadID)
{
    RWStructuredBuffer<uint> counter = ResourceDescriptorHeap[rtParameters.emissiveCounterIndex];
    uint count = counter[0] + commonResourcesIndices.lightCount;
    if (dtid.x >= count)
        return;

    RWStructuredBuffer<float> cdf = ResourceDescriptorHeap[rtParameters.lightCdfIndex];
    RWStructuredBuffer<uint> guide = ResourceDescriptorHeap[rtParameters.lightGuideIndex];
    guide[dtid.x] = SearchCdf(cdf, cdf[count - 1] * dtid.x / count, 0, count - 1);

    // every count this frame's feedback can touch, ready for the next LightFeedback
    RWStructuredBuffer<uint> feedbackCount = ResourceDescriptorHeap[rtParameters.lightFeedbackCountIndex];
    feedbackCount[dtid.x] = 0;
}

// The side, in pixels, of the square around a tile its lights are taken from
#define LIGHT_TILE_WINDOW 24
// Pixels an entry asks before it settles for a light of the whole list
#define LIGHT_TILE_TRIES 4

groupshared uint gsTileLights[HLSL::LightTileEntries];

// The light that lit a random pixel around the tile, where its surface was last frame. invalidUINT if none did.
uint VotedLight(uint2 tile, uint lightCount, inout uint rngState)
{
    float2 resolution = viewContext.renderResolution.xy;
    float2 corner = float2(tile * HLSL::LightTileSize) - LightTileOffset() - (LIGHT_TILE_WINDOW - HLSL::LightTileSize) * 0.5f;
    float2 window = float2(RNG(rngState), RNG(rngState)) * LIGHT_TILE_WINDOW;
    uint2 pixel = uint2(clamp(corner + window, 0.0f, resolution - 1.0f));

    Texture2D<float2> motion = ResourceDescriptorHeap[viewContext.motionIndex];
    float2 previousPixel = pixel + 0.5f + motion[pixel] * resolution;
    if (any(previousPixel < 0.0f) || any(previousPixel >= resolution))
        return HLSL::invalidUINT;

    RWTexture2D<uint> feedback = ResourceDescriptorHeap[rtParameters.lightFeedbackIndex];
    uint previousLight = feedback[uint2(previousPixel)];
    if (previousLight >= rtParameters.lightCapacity)
        return HLSL::invalidUINT;

    // a light that is gone leaves an old entry here: a poor pick for one frame, not a wrong one
    RWStructuredBuffer<uint> nextIndex = ResourceDescriptorHeap[rtParameters.lightNextIndexIndex];
    uint light = nextIndex[previousLight];
    return light < lightCount ? light : HLSL::invalidUINT;
}

#pragma compute Tiles LightTiles

[RootSignature(SeeDRootSignature)]
[numthreads(HLSL::LightTileEntries, 1, 1)]
void LightTiles(uint3 gid : SV_GroupID, uint entry : SV_GroupIndex)
{
    LightList list = GetLightList(HLSL::invalidUINT);
    if (!(list.totalWeight > 0.0f))
        return;

    uint tile = gid.y * LightTileCountX() + gid.x;
    uint rngState = InitRNG(uint2(entry, tile), uint2(HLSL::LightTileEntries, 1), viewContext.frameTime ^ JenkinsHash(HLSL::LightTileEntries));
    uint light = HLSL::invalidUINT;
    for (uint t = 0; t < LIGHT_TILE_TRIES && light == HLSL::invalidUINT; t++)
        light = VotedLight(gid.xy, list.count, rngState);
    if (light == HLSL::invalidUINT)
        light = PickLight(rngState, list);

    gsTileLights[entry] = light;
    GroupMemoryBarrierWithGroupSync();

    // sorted, for CountInTile
    uint rank = 0;
    uint count = 0;
    for (uint i = 0; i < HLSL::LightTileEntries; i++)
    {
        uint other = gsTileLights[i];
        rank += other < light || (other == light && i < entry) ? 1 : 0;
        count += other == light ? 1 : 0;
    }
    RWStructuredBuffer<uint> tiles = ResourceDescriptorHeap[rtParameters.lightTilesIndex];
    tiles[tile * HLSL::LightTileEntries + rank] = light << 8 | count;
}
