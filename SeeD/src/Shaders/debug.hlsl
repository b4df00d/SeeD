#include "structs.hlsl"
#include "binding.hlsl"
#include "common.hlsl"

struct VS_OUTPUT
{
	float4 pos: SV_POSITION;
	float4 color: TEXCOORD0;
};

// Declared before the #pragma: the DXGI_FORMAT comment after SV_Target is the PSO render target
// format (ShaderLoader, Loading.h), here the 'lighted' target the debug lines draw into.
struct PS_OUTPUT
{
    float4 albedo : SV_Target0; // DXGI_FORMAT_R16G16B16A16_FLOAT
};

#pragma debug Debug VertexMain PixelMain

[RootSignature(SeeDRootSignature)]
VS_OUTPUT VertexMain(in uint vertexID : SV_VertexID, in uint instanceID : SV_InstanceID)
{
    VS_OUTPUT o;
    
    StructuredBuffer<HLSL::Camera> cameras = ResourceDescriptorHeap[commonResourcesIndices.camerasHeapIndex];
    HLSL::Camera camera = cameras[viewContext.cameraIndex];
    
    StructuredBuffer<HLSL::IndirectCommand> indirectCommands = ResourceDescriptorHeap[editorContext.debugBufferHeapIndex];
    HLSL::IndirectCommand indirectCommand = indirectCommands[0];
    
    StructuredBuffer<HLSL::DebugVertex> debugVertices = ResourceDescriptorHeap[editorContext.debugVerticesHeapIndex];
    HLSL::DebugVertex vertex = debugVertices[vertexID];

    float4 worldPos = float4(vertex.pos.xyz, 1);
    o.pos = mul(camera.viewProj, worldPos);
    o.color = float4(vertex.color, 0);
    
    return o;
}

[RootSignature(SeeDRootSignature)]
PS_OUTPUT PixelMain(VS_OUTPUT inVerts)
{
    PS_OUTPUT o;
    
    o.albedo = float4(inVerts.color.xyz, 1);
    
    return o;
}

#pragma debug DebugCPU CPUVertexMain PixelMain

[RootSignature(SeeDRootSignature)]
VS_OUTPUT CPUVertexMain(in uint vertexID : SV_VertexID, in uint instanceID : SV_InstanceID)
{
    VS_OUTPUT o;

    StructuredBuffer<HLSL::Camera> cameras = ResourceDescriptorHeap[commonResourcesIndices.camerasHeapIndex];
    HLSL::Camera camera = cameras[viewContext.cameraIndex];

    StructuredBuffer<HLSL::DebugVertex> debugVertices = ResourceDescriptorHeap[editorContext.cpuDebugVerticesHeapIndex];
    HLSL::DebugVertex vertex = debugVertices[vertexID];

    float4 worldPos = float4(vertex.pos.xyz, 1);
    o.pos = mul(camera.viewProj, worldPos);
    o.color = float4(vertex.color, 0);

    return o;
}

#pragma compute DebugInit DebugInit

[RootSignature(SeeDRootSignature)]
[numthreads(1, 1, 1)]
void DebugInit(uint3 gtid : SV_GroupThreadID, uint3 dtid : SV_DispatchThreadID, uint3 gid : SV_GroupID)
{
    RWStructuredBuffer<uint> counter = ResourceDescriptorHeap[editorContext.debugVerticesCountHeapIndex];
    counter[0] = 0; // draw count
    counter[1] = 0; // vertex count
    
    RWStructuredBuffer<HLSL::IndirectCommand> debugIndirect = ResourceDescriptorHeap[editorContext.debugBufferHeapIndex];
    HLSL::IndirectCommand di = (HLSL::IndirectCommand) 0;
    
	//di.cbv = debugParameters.cbv;
	//di.index = 0;
	//di.stuff = 0;
	di.drawArguments.InstanceCount = 1;
	di.drawArguments.StartInstanceLocation = 0;
	//di.drawArguments.IndexCountPerInstance = 0;
	//di.drawArguments.StartIndexLocation = 0;
	//di.drawArguments.BaseVertexLocation = 0;
    di.drawArguments.VertexCountPerInstance = 0;
    di.drawArguments.StartVertexLocation = 0;
    
    debugIndirect[0] = di;
}
