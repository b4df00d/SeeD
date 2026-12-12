#include "structs.hlsl"

cbuffer CustomRT : register(b3)
{
    HLSL::RTParameters rtParameters;
};
#define CUSTOM_ROOT_BUFFER_1

#include "binding.hlsl"
#include "common.hlsl"

// The emissive triangles of the instances in the TLAS, the light list NEE samples them from.
// Rebuilt every frame after culling (it picks each instance's LOD and drops it from ray tracing):
//   Count      per instance: its triangle count in the LOD the TLAS holds, 0 if it does not emit
//   Prefix     per-instance offsets into the list, the list size and the Triangles dispatch
//   Triangles  one thread per triangle: world-space corners and power
//   Cdf        inclusive prefix of the powers, to pick a triangle in proportion to its power
//   Guide      a lookup into the cdf, so a pick only searches the triangles of one bucket

#define EMISSIVE_THREADS 64
#define PREFIX_THREADS 1024

#pragma compute Count EmissiveCount

[RootSignature(SeeDRootSignature)]
[numthreads(EMISSIVE_THREADS, 1, 1)]
void EmissiveCount(uint3 dtid : SV_DispatchThreadID)
{
    // culling.hlsl writes one TLAS entry per scene instance, culled ones with no BLAS
    if (dtid.x >= commonResourcesIndices.instanceCount)
        return;

    RWStructuredBuffer<HLSL::D3D12_RAYTRACING_INSTANCE_DESC> instancesRaytracing = ResourceDescriptorHeap[rtParameters.instancesRaytracingHeapIndex];
    HLSL::D3D12_RAYTRACING_INSTANCE_DESC desc = instancesRaytracing[dtid.x];
    uint instanceIndex = desc.InstanceID & ~HLSL::RTInstanceLowLodBit;
    bool lowLod = (desc.InstanceID & HLSL::RTInstanceLowLodBit) != 0;

    HLSL::EmissiveInstance emissive;
    emissive.triangleOffset = 0;
    emissive.triangleCount = 0;
    emissive.lowLod = lowLod ? HLSL::RTInstanceLowLodBit : 0;
    emissive.pad = 0;
    if (desc.AccelerationStructure != 0)
    {
        StructuredBuffer<HLSL::Instance> instances = ResourceDescriptorHeap[commonResourcesIndices.instancesHeapIndex];
        StructuredBuffer<HLSL::Material> materials = ResourceDescriptorHeap[commonResourcesIndices.materialsHeapIndex];
        StructuredBuffer<HLSL::Mesh> meshes = ResourceDescriptorHeap[commonResourcesIndices.meshesHeapIndex];
        HLSL::Instance instance = instances[instanceIndex];
        float4 emission = materials[instance.materialIndex].emissionColorLuminance;
        if (emission.a > 0.0f && any(emission.rgb > 0.0f))
        {
            HLSL::Mesh mesh = meshes[instance.meshIndex];
            emissive.triangleCount = mesh.LODs[lowLod ? mesh.lodCount - 1 : mesh.rtHighLod].indexCount / 3;
        }
    }

    RWStructuredBuffer<HLSL::EmissiveInstance> emissiveInstances = ResourceDescriptorHeap[rtParameters.emissiveInstancesIndex];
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
        uint listed = min(wanted, rtParameters.emissiveCapacity);
        RWStructuredBuffer<uint> counter = ResourceDescriptorHeap[rtParameters.emissiveCounterIndex];
        counter[0] = listed;
        counter[1] = wanted;

        RWStructuredBuffer<HLSL::InstanceCullingDispatch> args = ResourceDescriptorHeap[rtParameters.emissiveArgsIndex];
        HLSL::InstanceCullingDispatch dispatch = (HLSL::InstanceCullingDispatch)0;
        dispatch.ThreadGroupCountX = (listed + EMISSIVE_THREADS - 1) / EMISSIVE_THREADS;
        dispatch.ThreadGroupCountY = 1;
        dispatch.ThreadGroupCountZ = 1;
        args[0] = dispatch;
    }
}

#pragma compute Triangles EmissiveTriangles

[RootSignature(SeeDRootSignature)]
[numthreads(EMISSIVE_THREADS, 1, 1)]
void EmissiveTriangles(uint3 dtid : SV_DispatchThreadID)
{
    RWStructuredBuffer<uint> counter = ResourceDescriptorHeap[rtParameters.emissiveCounterIndex];
    uint triangleIndex = dtid.x;
    if (triangleIndex >= counter[0])
        return;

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
}

groupshared float gsChunkPower[PREFIX_THREADS];

#pragma compute Cdf EmissiveCdf

[RootSignature(SeeDRootSignature)]
[numthreads(PREFIX_THREADS, 1, 1)]
void EmissiveCdf(uint3 gtid : SV_GroupThreadID)
{
    RWStructuredBuffer<uint> counter = ResourceDescriptorHeap[rtParameters.emissiveCounterIndex];
    RWStructuredBuffer<HLSL::EmissiveTriangle> triangles = ResourceDescriptorHeap[rtParameters.emissiveTrianglesIndex];
    RWStructuredBuffer<float> cdf = ResourceDescriptorHeap[rtParameters.emissiveCdfIndex];

    uint count = counter[0];
    uint chunkSize = (count + PREFIX_THREADS - 1) / PREFIX_THREADS;
    uint chunkBegin = min(gtid.x * chunkSize, count);
    uint chunkEnd = min(chunkBegin + chunkSize, count);

    float chunkTotal = 0.0f;
    for (uint i = chunkBegin; i < chunkEnd; i++)
        chunkTotal += triangles[i].p0.w;

    gsChunkPower[gtid.x] = chunkTotal;
    GroupMemoryBarrierWithGroupSync();
    for (uint offset = 1; offset < PREFIX_THREADS; offset <<= 1)
    {
        float add = gtid.x >= offset ? gsChunkPower[gtid.x - offset] : 0.0f;
        GroupMemoryBarrierWithGroupSync();
        gsChunkPower[gtid.x] += add;
        GroupMemoryBarrierWithGroupSync();
    }

    float running = gsChunkPower[gtid.x] - chunkTotal;
    for (uint j = chunkBegin; j < chunkEnd; j++)
    {
        running += triangles[j].p0.w;
        cdf[j] = running;
    }
}

// Guide table (Chen, "Inversion of empirical distribution functions", 1974): with as many buckets as
// triangles, bucket b holds the first triangle whose cdf exceeds b / count of the total power. Each
// triangle writes the buckets it starts, computed from the same cdf values as its neighbours' so the
// buckets are covered once each.
#pragma compute Guide EmissiveGuide

[RootSignature(SeeDRootSignature)]
[numthreads(EMISSIVE_THREADS, 1, 1)]
void EmissiveGuide(uint3 dtid : SV_DispatchThreadID)
{
    RWStructuredBuffer<uint> counter = ResourceDescriptorHeap[rtParameters.emissiveCounterIndex];
    uint count = counter[0];
    uint triangleIndex = dtid.x;
    if (triangleIndex >= count)
        return;

    RWStructuredBuffer<float> cdf = ResourceDescriptorHeap[rtParameters.emissiveCdfIndex];
    RWStructuredBuffer<uint> guide = ResourceDescriptorHeap[rtParameters.emissiveGuideIndex];
    float bucketsPerPower = count / cdf[count - 1];
    uint first = triangleIndex == 0 ? 0 : min(uint(ceil(cdf[triangleIndex - 1] * bucketsPerPower)), count);
    uint end = triangleIndex == count - 1 ? count : min(uint(ceil(cdf[triangleIndex] * bucketsPerPower)), count);
    for (uint b = first; b < end; b++)
        guide[b] = triangleIndex;
}

