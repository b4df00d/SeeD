#pragma once

extern "C" { _declspec(dllexport) extern const UINT D3D12SDKVersion = D3D12_SDK_VERSION; }
extern "C" { _declspec(dllexport) extern const char* D3D12SDKPath = ".\\bin\\D3D12\\"; } // relative to the exe; = Microsoft_Direct3D_D3D12_D3D12SDKPath in SeeD.vcxproj

#include "Shaders/structs.hlsl"

#define FRAMEBUFFERING 2

        // Helper to compute aligned buffer sizes
#ifndef ROUND_UP
#define ROUND_UP(v, powerOf2Alignment)                                         \
  (((v) + (powerOf2Alignment)-1) & ~((powerOf2Alignment)-1))
#endif

struct SRV
{
    uint offset;
    D3D12_GPU_DESCRIPTOR_HANDLE handle;
};

struct UAV
{
    uint offset;
};

struct RTV
{
    uint offset;
    D3D12_CPU_DESCRIPTOR_HANDLE handle;
    ID3D12Resource* raw;
};

struct DSV
{
    uint offset;
    D3D12_CPU_DESCRIPTOR_HANDLE handle;
};

struct CommandBuffer;

enum class ResourceCategory
{
    AssetTexture,           // textures streamed in from assets
    RenderingTexture,       // render targets, depth, GI volumes, etc.
    RenderingBuffer,        // structured / geometry / scratch buffers on DEFAULT heap
    UploadBuffer,           // CPU->GPU upload heap buffers
    ReadbackBuffer,         // GPU->CPU readback heap buffers
    AccelerationStructure,  // raytracing BLAS / TLAS
    Count
};
static const char* ResourceCategoryName(ResourceCategory c)
{
    switch (c)
    {
    case ResourceCategory::AssetTexture:          return "Asset Textures";
    case ResourceCategory::RenderingTexture:      return "Rendering Textures";
    case ResourceCategory::RenderingBuffer:       return "Rendering Buffers";
    case ResourceCategory::UploadBuffer:          return "Upload Buffers";
    case ResourceCategory::ReadbackBuffer:        return "Readback Buffers";
    case ResourceCategory::AccelerationStructure: return "Acceleration Structures";
    default:                                      return "Unknown";
    }
}

// Registry entry for the memory window / leak report (one per live allocation).
struct ResourceInfo
{
    D3D12MA::Allocation* allocation{ nullptr };
    ResourceCategory category{ ResourceCategory::RenderingBuffer };
    uint stride{ 0 };
    String name;
};

// Move-only GPU resource. The destructor (and Create* on a live resource) releases it deferred:
// the allocation and its descriptor slots are freed ~2 frames later by ReleaseResources.
// After GPU::Off (Resource::shutdown) destructors are no-ops: everything was freed with the allocator.
class Resource
{
public:
    Resource() = default;
    Resource(const Resource&) = delete;
    Resource& operator=(const Resource&) = delete;
    Resource(Resource&& o) noexcept { Steal(o); }
    Resource& operator=(Resource&& o) noexcept
    {
        if (this != &o)
        {
            Release(true);
            Steal(o);
        }
        return *this;
    }
    ~Resource() { if (!shutdown) Release(true); }

    D3D12MA::Allocation* allocation{ 0 };
    void* mapped{ nullptr };
    uint stride{ 0 };
    ResourceCategory category{ ResourceCategory::RenderingBuffer };
    SRV srv{ UINT32_MAX };
    UAV uav{ UINT32_MAX };
    RTV rtv{ UINT32_MAX, 0, 0 };
    DSV dsv{ UINT32_MAX, 0 };

    void Create(D3D12_RESOURCE_DESC desc, String name = "Texture", ResourceCategory category = ResourceCategory::RenderingTexture);
    void CreateTexture(uint2 resolution, DXGI_FORMAT format, bool mips, String name = "Texture");
    void CreateTexture(uint3 resolution, DXGI_FORMAT format, bool mips, String name = "Texture");
    void CreateRenderTarget(uint2 resolution, DXGI_FORMAT format, String name = "Texture");
    void CreateDepthTarget(uint2 resolution, String name = "Texture");
    void CreateBuffer(uint size, uint stride, bool upload = false, String name = "Buffer", D3D12_RESOURCE_STATES initialState = D3D12_RESOURCE_STATE_COMMON);
    template <typename T>
    void CreateBuffer(uint count, String name = "Buffer");
    template <typename T>
    void CreateUploadBuffer(uint count, String name = "UploadBuffer");
    template <typename T>
    void CreateAppendBuffer(uint count, String name = "AppendBuffer");
    void CreateReadBackBuffer(uint size, String name = "ReadBackBuffer");
    void CreateAccelerationStructure(uint size, String name = "AccelerationStructure");
    void CreateAccelerationStructureView();
    void BackBuffer(ID3D12Resource* backBuffer);
    void Release(bool deferred = false);
    ID3D12Resource* GetResource();
    uint BufferSize();
    void* Map();
    void Upload(void* data, uint dataSize, uint offset, CommandBuffer& cb);
    void UploadElements(void* data, uint count, uint index, CommandBuffer& cb);
    void Transition(CommandBuffer& cb, D3D12_RESOURCE_STATES stateBefore, D3D12_RESOURCE_STATES stateAfter);
    void Transition(CommandBuffer& cb, D3D12_RESOURCE_STATES stateBefore, D3D12_RESOURCE_STATES stateAfter, ID3D12Resource* resource);
    void Barrier(CommandBuffer& cb);
    uint AlignForUavCounter(uint bufferSize)
    {
        const uint alignment = D3D12_UAV_COUNTER_PLACEMENT_ALIGNMENT;
        return (bufferSize + (alignment - 1)) & ~(alignment - 1);
    }
    uint StrideForStructuredBuffer(uint stride)
    {
        const uint alignment = D3D12_RAW_UAV_SRV_BYTE_ALIGNMENT;
        return (stride + (alignment - 1)) & ~(alignment - 1);
    }
    static void ReleaseResources(bool everything = false);

    static std::mutex lock;
    static std::vector<ResourceInfo> allResources;
    static bool shutdown;

private:
    struct PendingRelease
    {
        uint frame;
        D3D12MA::Allocation* allocation;
        SRV srv;
        UAV uav;
        RTV rtv;
        DSV dsv;
    };
    static std::vector<PendingRelease> releaseResources;
    static void FreeNow(PendingRelease& r);
    void Steal(Resource& o)
    {
        allocation = o.allocation;
        mapped = o.mapped;
        stride = o.stride;
        category = o.category;
        srv = o.srv;
        uav = o.uav;
        rtv = o.rtv;
        dsv = o.dsv;
        o.Forget();
    }
    void Forget()
    {
        allocation = nullptr;
        mapped = nullptr;
        stride = 0;
        srv = { UINT32_MAX };
        uav = { UINT32_MAX };
        rtv = { UINT32_MAX, 0, 0 };
        dsv = { UINT32_MAX, 0 };
    }
};

template<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE SubObjectType, typename T>
struct alignas(void*) StreamSubObject
{
    StreamSubObject() = default;

    StreamSubObject(const T& rhs)
        : Type(SubObjectType), InnerObject(rhs)
    {
    }
    operator T& () { return InnerObject; }

private:
    D3D12_PIPELINE_STATE_SUBOBJECT_TYPE Type = SubObjectType;
    T InnerObject{};
};

struct PipelineStateStream
{
    StreamSubObject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_VS, D3D12_SHADER_BYTECODE> VS;
    StreamSubObject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_PS, D3D12_SHADER_BYTECODE> PS;
    StreamSubObject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_CS, D3D12_SHADER_BYTECODE> CS;
    StreamSubObject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_AS, D3D12_SHADER_BYTECODE> AS;
    StreamSubObject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_MS, D3D12_SHADER_BYTECODE> MS;
    StreamSubObject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_RENDER_TARGET_FORMATS, D3D12_RT_FORMAT_ARRAY> RTFormats;
    StreamSubObject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_DEPTH_STENCIL_FORMAT, DXGI_FORMAT> DSVFormat;
    StreamSubObject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_DEPTH_STENCIL1, D3D12_DEPTH_STENCIL_DESC1> DepthStencil;
    StreamSubObject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_RASTERIZER, D3D12_RASTERIZER_DESC> Rasterizer;
    StreamSubObject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_BLEND, D3D12_BLEND_DESC> Blend;
    StreamSubObject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_PRIMITIVE_TOPOLOGY, D3D12_PRIMITIVE_TOPOLOGY_TYPE> PrimitiveTopology;
    StreamSubObject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_INPUT_LAYOUT, D3D12_INPUT_LAYOUT_DESC> InputLayout;
    StreamSubObject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_ROOT_SIGNATURE, ID3D12RootSignature*> pRootSignature;
    StreamSubObject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_SAMPLE_MASK, UINT> SampleMask;
    StreamSubObject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_SAMPLE_DESC, DXGI_SAMPLE_DESC> SampleDesc;
    StreamSubObject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_IB_STRIP_CUT_VALUE, D3D12_INDEX_BUFFER_STRIP_CUT_VALUE> StripCutValue;
    StreamSubObject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_STREAM_OUTPUT, D3D12_STREAM_OUTPUT_DESC> StreamOutput;
    StreamSubObject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_FLAGS, D3D12_PIPELINE_STATE_FLAGS> Flags;
    StreamSubObject<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_NODE_MASK, UINT> NodeMask;

    PipelineStateStream()
    {
        PrimitiveTopology = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;

        D3D12_RASTERIZER_DESC& raster = Rasterizer;
        raster.FillMode = D3D12_FILL_MODE_SOLID;
        raster.CullMode = D3D12_CULL_MODE_NONE;
        raster.FrontCounterClockwise = TRUE;
        raster.DepthBias = D3D12_DEFAULT_DEPTH_BIAS;
        raster.DepthBiasClamp = D3D12_DEFAULT_DEPTH_BIAS_CLAMP;
        raster.SlopeScaledDepthBias = D3D12_DEFAULT_SLOPE_SCALED_DEPTH_BIAS;
        raster.DepthClipEnable = FALSE;
        raster.MultisampleEnable = FALSE;
        raster.AntialiasedLineEnable = FALSE;
        raster.ForcedSampleCount = 0;

        D3D12_RT_FORMAT_ARRAY& rts = RTFormats;
        rts.NumRenderTargets = 1;
        rts.RTFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;

        DXGI_SAMPLE_DESC& samples = SampleDesc;
        samples.Count = 1;
        samples.Quality = 0;

        DXGI_FORMAT& dsv = DSVFormat;
        dsv = DXGI_FORMAT_D32_FLOAT;

        D3D12_DEPTH_STENCIL_DESC1& ds = DepthStencil;
        ds.DepthEnable = TRUE;
        ds.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
        ds.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
        if (HLSL::reverseZ) ds.DepthFunc = D3D12_COMPARISON_FUNC_GREATER_EQUAL;
        ds.StencilEnable = FALSE;
        ds.StencilReadMask = D3D12_DEFAULT_STENCIL_READ_MASK;
        ds.StencilWriteMask = D3D12_DEFAULT_STENCIL_WRITE_MASK;
        ds.FrontFace.StencilFailOp = D3D12_STENCIL_OP_KEEP;
        ds.FrontFace.StencilDepthFailOp = D3D12_STENCIL_OP_KEEP;
        ds.FrontFace.StencilPassOp = D3D12_STENCIL_OP_KEEP;
        ds.FrontFace.StencilFunc = D3D12_COMPARISON_FUNC_NEVER;
        ds.BackFace = ds.FrontFace;

        D3D12_BLEND_DESC& blend = Blend;
        blend.AlphaToCoverageEnable = FALSE;
        blend.IndependentBlendEnable = FALSE;
        blend.RenderTarget[0].BlendEnable = FALSE;
        blend.RenderTarget[0].LogicOpEnable = FALSE;
        blend.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_COLOR;
        blend.RenderTarget[0].DestBlend = D3D12_BLEND_ZERO;
        blend.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
        blend.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_SRC_ALPHA;
        blend.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_ZERO;
        blend.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;
        blend.RenderTarget[0].LogicOp = D3D12_LOGIC_OP_NOOP;
        blend.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;

        SampleMask = D3D12_DEFAULT_SAMPLE_MASK;
    }
};

struct Shader
{
    // recompile a shader when its source file changes (the editor's Rendering window toggles it)
#ifdef _DEBUG
    static inline bool hotReload = true;
#else
    static inline bool hotReload = false;
#endif

    enum class Type
    {
        Graphic,
        Mesh,
        Compute,
        Raytracing
    } type;

    ID3D12CommandSignature* commandSignature = 0;
    ID3D12RootSignature* rootSignature = 0;
    ID3D12PipelineState* pso = 0;
    ID3D12PipelineState* psoCullBack = 0; // gBuffer shaders only: same PSO with CULL_BACK, for single-sided material buckets
    D3D12_PRIMITIVE_TOPOLOGY primitiveTopology = D3D_PRIMITIVE_TOPOLOGY_UNDEFINED;

    // read those from shader reflection
    uint3 numthreads;
    std::vector<DXGI_FORMAT> outputs; // PSO render target formats (reflected, or declared after SV_Target, see ShaderLoader)
#if _DEBUG
    bool targetMismatchReported = false;
#endif

    // for raytracing
    // no parameters, just have one global root sig ?
    ID3D12StateObject* rtStateObject = 0;
    ID3D12StateObjectProperties* rtStateObjectProps = 0;
    Resource shaderBindingTable;
    std::vector<std::wstring> rayGen;
    std::vector<std::wstring> miss;
    std::vector<std::wstring> hitGroups;
    static constexpr uint progIdSize = D3D12_RAYTRACING_SHADER_RECORD_BYTE_ALIGNMENT;

    std::map<String, __time64_t> creationTime;

    void Release()
    {
        if (commandSignature) commandSignature->Release();
        if (rootSignature) rootSignature->Release();
        if (pso) pso->Release();
        if (psoCullBack) psoCullBack->Release();
        if (rtStateObject) rtStateObject->Release();
        if (rtStateObjectProps) rtStateObjectProps->Release();
    }

    bool NeedReload()
    {
        if (hotReload)
        {
            for (auto& item : creationTime)
            {
                auto file = item.first;
                struct stat result;
                if (stat(file.c_str(), &result) == 0)
                {
                    auto mod_time = result.st_mtime;
                    if (mod_time != item.second)
                        return true;
                }
            }
        }
        return false;
    }

    uint DispatchX(uint count)
    {
        return uint(ceil(float(count) / float(numthreads.x)));
    }

    uint DispatchY(uint count)
    {
        return uint(ceil(float(count) / float(numthreads.y)));
    }

    uint DispatchZ(uint count)
    {
        return uint(ceil(float(count) / float(numthreads.z)));
    }

    D3D12_DISPATCH_RAYS_DESC GetRTDesc()
    {
        uint rayGenSize = ROUND_UP(progIdSize, D3D12_RAYTRACING_SHADER_TABLE_BYTE_ALIGNMENT);
        uint missSize = ROUND_UP(progIdSize * miss.size(), D3D12_RAYTRACING_SHADER_TABLE_BYTE_ALIGNMENT);
        uint hitGroupSize = ROUND_UP(progIdSize * hitGroups.size(), D3D12_RAYTRACING_SHADER_TABLE_BYTE_ALIGNMENT);

        uint bufferSize = rayGenSize + missSize + hitGroupSize;
        if (shaderBindingTable.GetResource() == nullptr || shaderBindingTable.GetResource()->GetDesc().Width < bufferSize)
        {
            shaderBindingTable.CreateBuffer(bufferSize, 4, true, "ShaderBindingTable", D3D12_RESOURCE_STATE_COMMON);
        }

        D3D12_DISPATCH_RAYS_DESC drd = {};

        drd.Depth = 1;

        drd.RayGenerationShaderRecord.StartAddress = shaderBindingTable.GetResource()->GetGPUVirtualAddress();
        drd.RayGenerationShaderRecord.SizeInBytes = rayGenSize;

        drd.MissShaderTable.StartAddress = drd.RayGenerationShaderRecord.StartAddress + drd.RayGenerationShaderRecord.SizeInBytes;
        drd.MissShaderTable.SizeInBytes = missSize;
        drd.MissShaderTable.StrideInBytes = progIdSize;

        drd.HitGroupTable.StartAddress = drd.MissShaderTable.StartAddress + drd.MissShaderTable.SizeInBytes;
        drd.HitGroupTable.SizeInBytes = hitGroupSize;
        drd.HitGroupTable.StrideInBytes = progIdSize;

        UINT64 shaderBindingTableSize = drd.RayGenerationShaderRecord.SizeInBytes + drd.MissShaderTable.SizeInBytes + drd.HitGroupTable.SizeInBytes;
        //seedAssert(bufferSize == shaderBindingTableSize);

        uint8_t* sbt;
        shaderBindingTable.GetResource()->Map(0, nullptr, (void**)&sbt);

        CopyRTShaderData(sbt, rayGen);
        sbt += drd.RayGenerationShaderRecord.SizeInBytes;

        CopyRTShaderData(sbt, miss);
        sbt += drd.MissShaderTable.SizeInBytes;

        CopyRTShaderData(sbt, hitGroups);
        sbt += drd.HitGroupTable.SizeInBytes;

        shaderBindingTable.GetResource()->Unmap(0, nullptr);

        return drd;
    }
    uint CopyRTShaderData(uint8_t* outputData, const std::vector<std::wstring>& shaders)
    {
        uint8_t* pData = outputData;
        for (const auto& shader : shaders)
        {
            // Get the shader identifier, and check whether that identifier is known
            void* id = rtStateObjectProps->GetShaderIdentifier(shader.c_str());
            if (!id)
            {
                String shaderName = WCharToString(shader.c_str());
                IOs::Log("Unknown shader identifier used in the SBT: {}", shaderName.c_str());
                seedAssert(!id);
            }
            // Copy the shader identifier
            memcpy(pData, id, progIdSize);
            /*
            // Copy all its resources pointers or values in bulk
            memcpy(pData + progIdSize, shader.m_inputData.data(), shader.m_inputData.size() * 8);
            */

            pData += progIdSize;
        }
        // Return the number of bytes actually written to the output buffer
        return 0;
    }
};

struct Fence
{
    ID3D12Fence* fence = NULL;
    UINT64 fenceValue = 0;
    HANDLE fenceEvent;
};

struct CommandBuffer
{
    ID3D12GraphicsCommandList7* cmd = NULL;
    ID3D12CommandAllocator* cmdAlloc = NULL;
    ID3D12CommandQueue* queue = NULL;
    Fence passEnd;
    uint profileIdx;
    bool open;
#if _DEBUG
    // render target formats bound by the last SetupView, checked against the PSO in SetGraphic
    // (D3D12 only reports a mismatch on an executed draw, and only under the debug layer)
    DXGI_FORMAT boundTargets[8] = {};
    uint boundTargetCount = 0;
#endif

    void SetCompute(Shader& shader);
    void SetRaytracing(Shader& shader);
    // Shader + its root constant buffers in register order: b0 CommonResourcesIndices, b1 ViewContext,
    // b2 EditorContext, b3 Custom1, b4 Custom2 (SeeDRootSignature, shared by every shader). 0 = leave unbound.
    template<typename... Cbv>
    void SetCompute(Shader& shader, Cbv... cbvs)
    {
        SetCompute(shader);
        SetComputeCbvs({ D3D12_GPU_VIRTUAL_ADDRESS(cbvs)... });
    }
    template<typename... Cbv>
    void SetRaytracing(Shader& shader, Cbv... cbvs)
    {
        SetRaytracing(shader);
        SetComputeCbvs({ D3D12_GPU_VIRTUAL_ADDRESS(cbvs)... });
    }
    template<typename... Cbv>
    void SetGraphic(Shader& shader, Cbv... cbvs)
    {
        SetGraphic(shader);
        uint slot = 0;
        for (D3D12_GPU_VIRTUAL_ADDRESS address : { D3D12_GPU_VIRTUAL_ADDRESS(cbvs)... })
        {
            if (address != 0)
                cmd->SetGraphicsRootConstantBufferView(slot, address);
            slot++;
        }
    }
    void SetComputeCbvs(std::initializer_list<D3D12_GPU_VIRTUAL_ADDRESS> cbvs)
    {
        uint slot = 0;
        for (D3D12_GPU_VIRTUAL_ADDRESS address : cbvs)
        {
            if (address != 0)
                cmd->SetComputeRootConstantBufferView(slot, address);
            slot++;
        }
    }
    void SetGraphic(Shader& shader);
    void On(ID3D12CommandQueue* queue, String name);
    void Off();

    // Recording: Open resets the allocator/list and starts the PIX event + profile range named `name`
    // (the same pointer must be passed to Close's matching Execute for logging).
    void Open(const char* name);
    void Close();
    // GPU-side wait on another command buffer's last submission. Same queue: already ordered by
    // submission order, so no Wait (each Wait splits the queue stream and leaves a bubble).
    void WaitFor(CommandBuffer& dependency);
    // Submit and signal passEnd.
    void Execute(const char* name);
    // The same for several, of one queue, in one call: the GPU idles tens of us between two calls.
    static constexpr uint maxBatch = 64;
    static void Execute(CommandBuffer** batch, uint count);
    // CPU-side wait until the last submission of this command buffer has completed.
    void WaitCPU(DWORD timeoutMs = INFINITE);
    // The last submission of this command buffer has completed (no wait).
    bool Done() { return passEnd.fence->GetCompletedValue() >= passEnd.fenceValue; }
};

struct DescriptorHeap
{
    static const uint maxDescriptorCount = 65535;
    static const uint maxRTVDSVDescriptorCount = 1024;
    ID3D12DescriptorHeap* globalDescriptorHeap;
    Slots globalDescriptorHeapSlots;
    int descriptorIncrementSize;
    ID3D12DescriptorHeap* rtvDescriptorHeap;
    Slots rtvDescriptorHeapSlots;
    int rtvdescriptorIncrementSize;
    ID3D12DescriptorHeap* dsvDescriptorHeap;
    Slots dsvDescriptorHeapSlots;
    int dsvdescriptorIncrementSize;

    std::mutex lock;

    void On(ID3D12Device10* device)
    {
        {
            D3D12_DESCRIPTOR_HEAP_DESC heapDesc = {};
            heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
            heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
            heapDesc.NumDescriptors = maxDescriptorCount;

            auto hr = device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&globalDescriptorHeap));
            if (FAILED(hr))
            {
                //GPU::PrintDeviceRemovedReason(hr);
            }
            globalDescriptorHeap->SetName(L"Global Desc Heap");

            globalDescriptorHeapSlots.On(maxDescriptorCount);

            descriptorIncrementSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        }

        {
            D3D12_DESCRIPTOR_HEAP_DESC heapDesc = {};
            heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
            heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
            heapDesc.NumDescriptors = maxRTVDSVDescriptorCount;

            auto hr = device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&rtvDescriptorHeap));
            if (FAILED(hr))
            {
                //GPU::PrintDeviceRemovedReason(hr);
            }
            rtvDescriptorHeap->SetName(L"RTV Desc Heap");

            rtvDescriptorHeapSlots.On(maxRTVDSVDescriptorCount);

            rtvdescriptorIncrementSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
        }

        {
            D3D12_DESCRIPTOR_HEAP_DESC heapDesc = {};
            heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
            heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
            heapDesc.NumDescriptors = maxRTVDSVDescriptorCount;

            auto hr = device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&dsvDescriptorHeap));
            if (FAILED(hr))
            {
                //GPU::PrintDeviceRemovedReason(hr);
            }
            dsvDescriptorHeap->SetName(L"DSV Desc Heap");

            dsvDescriptorHeapSlots.On(maxRTVDSVDescriptorCount);

            dsvdescriptorIncrementSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
        }
    }
    void Off()
    {
        globalDescriptorHeap->Release();
        rtvDescriptorHeap->Release();
        dsvDescriptorHeap->Release();
    }
    D3D12_CPU_DESCRIPTOR_HANDLE GetSlot(uint* offset, Slots* slots, ID3D12DescriptorHeap* heap, int descriptorIncrementSize)
    {
        D3D12_CPU_DESCRIPTOR_HANDLE handle;
        /*
        // do we ?!
        if (*offset != UINT32_MAX)
        {
            slots->Release(*offset);
        }
        */

        lock.lock();
        if (slots->Full())
        {
            // writing past the heap would remove the device: stop here with the reason instead
            IOs::Log("CRITICAL: a descriptor heap is full");
            seedAssert(false);
            std::abort();
        }
        *offset = (uint)slots->Get();
        lock.unlock();
        handle.ptr = static_cast<SIZE_T>(heap->GetCPUDescriptorHandleForHeapStart().ptr + INT64(*offset) * UINT64(descriptorIncrementSize));

        return handle;
    }
    D3D12_CPU_DESCRIPTOR_HANDLE GetGlobalSlot(SRV& srv)
    {
        return GetSlot(&srv.offset, &globalDescriptorHeapSlots, globalDescriptorHeap, descriptorIncrementSize);
    }
    D3D12_CPU_DESCRIPTOR_HANDLE GetGlobalSlot(UAV& uav)
    {
        return GetSlot(&uav.offset, &globalDescriptorHeapSlots, globalDescriptorHeap, descriptorIncrementSize);
    }
    D3D12_CPU_DESCRIPTOR_HANDLE GetRTVSlot(RTV& rtv)
    {
        return GetSlot(&rtv.offset, &rtvDescriptorHeapSlots, rtvDescriptorHeap, rtvdescriptorIncrementSize);
    }
    D3D12_CPU_DESCRIPTOR_HANDLE GetDSVSlot(DSV& dsv)
    {
        return GetSlot(&dsv.offset, &dsvDescriptorHeapSlots, dsvDescriptorHeap, dsvdescriptorIncrementSize);
    }

    void FreeSlot(uint* offset, Slots* slots, ID3D12DescriptorHeap* heap, int descriptorIncrementSize)
    {
        if (*offset != UINT32_MAX)
        {
            lock.lock();
            slots->Release(*offset);
            lock.unlock();
        }
        *offset = UINT32_MAX;
    }
    void FreeGlobalSlot(SRV& srv)
    {
        FreeSlot(&srv.offset, &globalDescriptorHeapSlots, globalDescriptorHeap, descriptorIncrementSize);
    }
    void FreeGlobalSlot(UAV& uav)
    {
        FreeSlot(&uav.offset, &globalDescriptorHeapSlots, globalDescriptorHeap, descriptorIncrementSize);
    }
    void FreeRTVSlot(RTV& rtv)
    {
        FreeSlot(&rtv.offset, &rtvDescriptorHeapSlots, rtvDescriptorHeap, rtvdescriptorIncrementSize);
    }
    void FreeDSVSlot(DSV& dsv)
    {
        FreeSlot(&dsv.offset, &dsvDescriptorHeapSlots, dsvDescriptorHeap, dsvdescriptorIncrementSize);
    }

    // Diagnostic: a healthy free list never holds the same slot twice. A duplicate means a slot was
    // Release()d more than once, so a later Get() can hand out a slot that is still in use -> two
    // resources share one descriptor. Logs and asserts if any heap's free list is corrupt.
    uint CheckSlotsValidity()
    {
        auto badSlots = [](Slots& slots, uint16_t slotCount) -> uint
        {
            std::vector<uint16_t> copy = slots.freeslots;
            std::sort(copy.begin(), copy.end());
            uint bad = 0;
            for (size_t i = 0; i < copy.size(); i++)
            {
                if (copy[i] >= slotCount) { bad++; continue; }            // out of range
                if (i > 0 && copy[i] == copy[i - 1]) bad++;               // duplicate (double free)
            }
            return bad;
        };

        lock.lock();
        uint g = badSlots(globalDescriptorHeapSlots, maxDescriptorCount);
        uint r = badSlots(rtvDescriptorHeapSlots, maxDescriptorCount);
        uint d = badSlots(dsvDescriptorHeapSlots, maxDescriptorCount);
        lock.unlock();

        if (g || r || d)
            IOs::Log("DescriptorHeap::CheckSlotsValidity FAILED: bad free slots  global={} rtv={} dsv={}", g, r, d);
        seedAssert(g == 0 && r == 0 && d == 0);
        return g + r + d;
    }
};

// c�est crade, c�est parceque GPU est pas encore definit et j�ai pas acces a GPU::frameIndex;
uint g_frameIndex;
template<class T>
class PerFrame
{
    T data[FRAMEBUFFERING];
public:
    T& Get(uint frameIndex)
    {
        return data[frameIndex];
    }
    T& Get()
    {
        return Get(g_frameIndex);
    }
    T& GetPrevious()
    {
        return Get((g_frameIndex + 1) % FRAMEBUFFERING);
    }
    T* operator -> ()
    {
        return &Get();
    }
};

static PerFrame<CommandBuffer>* endOfLastFrame = nullptr;

// The one source of CPU->GPU staging memory: persistently mapped upload-heap buffers, pooled by
// power-of-two capacity from 4 KB to 8 MB. A larger request gets a buffer of its own, released
// instead of pooled. Acquire from any thread; Retire once the copies reading it are recorded, and
// Recycle (end of frame) hands it back once the GPU frames that may read it are done.
class UploadBufferPool
{
public:
    static constexpr uint MIN_SHIFT = 12;
    static constexpr uint MAX_SHIFT = 23;
    static constexpr uint MAX_SIZE = 1u << MAX_SHIFT;
    static constexpr uint NUM_BUCKETS = MAX_SHIFT - MIN_SHIFT + 1;

    struct Buffer
    {
        D3D12MA::Allocation* alloc = nullptr;
        uint8_t* mapped = nullptr;
        uint capacity = 0;
        int bucket = -1;            // -1: its own buffer, released when recycled
        ID3D12Resource* Get() const { return alloc ? alloc->GetResource() : nullptr; }
    };

    struct Pending
    {
        uint frameNumber;
        Buffer buf;
    };

    D3D12MA::Allocator* allocator = nullptr;
    std::vector<Buffer> freeLists[NUM_BUCKETS];
    std::vector<Pending> pending;
    std::mutex poolLock;

    void On(D3D12MA::Allocator* alloc)
    {
        allocator = alloc;
    }

    static int BucketFor(uint size)
    {
        if (size > MAX_SIZE)
            return -1;
        uint shift = MIN_SHIFT;
        while ((1u << shift) < size)
            shift++;
        return (int)(shift - MIN_SHIFT);
    }

    Buffer Acquire(uint size)
    {
        ZoneScoped;
        int bucket = BucketFor(size);
        if (bucket >= 0)
        {
            std::lock_guard<std::mutex> guard(poolLock);
            if (!freeLists[bucket].empty())
            {
                Buffer buf = freeLists[bucket].back();
                freeLists[bucket].pop_back();
                return buf;
            }
        }

        D3D12_RESOURCE_DESC resourceDesc = {};
        resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        resourceDesc.Width = bucket >= 0 ? 1u << (MIN_SHIFT + (uint)bucket) : size;
        resourceDesc.Height = 1;
        resourceDesc.DepthOrArraySize = 1;
        resourceDesc.MipLevels = 1;
        resourceDesc.Format = DXGI_FORMAT_UNKNOWN;
        resourceDesc.SampleDesc.Count = 1;
        resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

        D3D12MA::ALLOCATION_DESC allocationDesc = {};
        allocationDesc.HeapType = D3D12_HEAP_TYPE_UPLOAD;

        Buffer buf;
        buf.capacity = (uint)resourceDesc.Width;
        buf.bucket = bucket;
        {
            ZoneScopedN("CreateUploadBuffer");
            allocator->CreateResource(&allocationDesc, &resourceDesc, D3D12_RESOURCE_STATE_GENERIC_READ, NULL, &buf.alloc, IID_NULL, NULL);
            buf.alloc->SetName(bucket >= 0 ? L"UploadBufferPool" : L"UploadBufferLarge");
            buf.alloc->GetResource()->Map(0, nullptr, (void**)&buf.mapped);
        }
        return buf;
    }

    void Retire(Buffer& buf, uint frameNumber)
    {
        if (buf.alloc == nullptr)
            return;
        std::lock_guard<std::mutex> guard(poolLock);
        pending.push_back({ frameNumber, buf });
        buf = {};
    }

    // Buffers retired before frameNumberThreshold go back to their bucket, large ones are released.
    void Recycle(uint frameNumberThreshold)
    {
        std::lock_guard<std::mutex> guard(poolLock);
        for (int i = (int)pending.size() - 1; i >= 0; i--)
        {
            if (pending[i].frameNumber >= frameNumberThreshold)
                continue;
            Buffer& buf = pending[i].buf;
            if (buf.bucket >= 0)
                freeLists[buf.bucket].push_back(buf);
            else
                Free(buf);
            pending[i] = pending.back();
            pending.pop_back();
        }
    }

    // Must run before the D3D12MA allocator is destroyed.
    void Off()
    {
        std::lock_guard<std::mutex> guard(poolLock);
        for (auto& p : pending)
            Free(p.buf);
        pending.clear();
        for (auto& list : freeLists)
        {
            for (auto& buf : list)
                Free(buf);
            list.clear();
        }
        allocator = nullptr;
    }

private:
    static void Free(Buffer& buf)
    {
        buf.alloc->GetResource()->Unmap(0, nullptr);
        buf.alloc->Release();
    }
};

class GPU;
extern GPU gpu; // defined after the class: its static helpers reach it
class GPU
{
public:
    IDXGIFactory4* dxgiFactory{};
    IDXGIAdapter3* adapter{};
    ID3D12Device10* device{};

    struct Features
    {
        bool vSync : 1;
        bool fullscreen : 1;
        bool meshShader : 1;
        bool raytracing : 1;
        bool raytracingTier12 : 1;
        bool gpuUploadHeap : 1;
    };
    Features features{};
    // -noRT on the command line (Main.cpp): behave as a GPU without raytracing, to test the fallback.
    // features.raytracing = the device can AND the renderer uses it: MainView::On clears it when the
    // albedo fallback is chosen (no DLSS), so no BLAS / RT pipeline is ever built for nothing.
    bool forceNoRaytracing = false;
    // On battery the main view renders the albedo fallback, and goes back to RT once plugged in
    // (Renderer::ApplyPendingViewChange). BLAS and RT pipelines are kept. -keepRT: RT on battery too.
    bool keepRaytracing = false;
    bool SavesBattery() const { return ios.onBattery && !keepRaytracing; }
    // -noDLSS on the command line: skip NGX init, as on a non-NVIDIA GPU (DLSS::CreateDLSS)
    bool forceNoDLSS = false;
    // compute passes on their own queue, overlapping graphics. Off: one queue, each pass timed alone
    bool asyncCompute = true;
    bool stopBufferUpload = false; // debug: freeze every buffer upload (the editor's Rendering window)
    bool isNvidia = false; // the adapter CreateDevice picked (DLSS needs it)
    // Highest HLSL shader model the device accepts (capped at 6_9), e.g. 0x69. Shader profiles
    // written as "xx_6_9" are rewritten to this before compiling.
    int shaderModel = 0x66;

    ID3D12CommandQueue* graphicQueue{};
    ID3D12CommandQueue* computeQueue{};
    ID3D12CommandQueue* copyQueue{};

    IDXGISwapChain3* swapChain{};

    PerFrame<Resource> backBuffer;

    D3D12MA::Allocator* allocator{};

    UploadBufferPool uploadBufferPool;

    DescriptorHeap descriptorHeap;

    // for the perFrame stuff
    uint frameIndex{};
    uint frameNumber{};


    void On(IOs::WindowInformation* window)
    {
        ZoneScoped;
        features.fullscreen = window->fullScreen;
        CreateDevice(window);
        descriptorHeap.On(device);
        CreateSwapChain(window);
        CreateMemoryAllocator();
        uploadBufferPool.On(allocator);
    }

    void Off()
    {
        ZoneScoped;
        descriptorHeap.Off();
        graphicQueue->Release();
        if (asyncCompute)
            computeQueue->Release();
        copyQueue->Release();

        Resource::ReleaseResources(true);
        uploadBufferPool.Off();
        // Resources still owned by globals: freed here with the allocator; their destructors no-op after this.
        for (auto& info : Resource::allResources)
            info.allocation->Release();
        Resource::allResources.clear();
        Resource::shutdown = true;

        allocator->Release();

#if defined(_DEBUG)
        ID3D12DebugDevice* debugController = nullptr;
        device->QueryInterface(IID_PPV_ARGS(&debugController));
        if (debugController != nullptr)
        {
            debugController->ReportLiveDeviceObjects(D3D12_RLDO_DETAIL | D3D12_RLDO_IGNORE_INTERNAL);
            debugController->Release();
        }
#endif

        //swapChain->Release();
        device->Release();
        adapter->Release();
        dxgiFactory->Release();
    }

    void CreateDevice(IOs::WindowInformation* window)
    {
        ZoneScoped;
        HRESULT hr;

        uint debugFlags = 0;
#if defined(_DEBUG)
        ID3D12Debug* debugController;
        if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debugController))))
        {
            debugController->EnableDebugLayer();

            // GPU-Based Validation: catches out-of-bounds descriptor access, uninitialized resources, etc.
            ID3D12Debug1* debugController1 = nullptr;
            if (SUCCEEDED(debugController->QueryInterface(IID_PPV_ARGS(&debugController1))))
            {
                debugController1->SetEnableGPUBasedValidation(TRUE);
                debugController1->Release();
            }

            debugController->Release();
        }

        // DRED: if GPU-Based Validation doesn't catch the corruption before a TDR actually happens
        {
            ID3D12DeviceRemovedExtendedDataSettings* dredSettings = nullptr;
            if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&dredSettings))))
            {
                dredSettings->SetAutoBreadcrumbsEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
                dredSettings->SetPageFaultEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
                dredSettings->Release();
            }
        }

        debugFlags = DXGI_CREATE_FACTORY_DEBUG;
#endif
        CreateDXGIFactory2(debugFlags, IID_PPV_ARGS(&dxgiFactory));

        // NVIDIA first (DLSS + the RT path), then any other hardware adapter, which runs the
        // albedo-only fallback (MainView::albedoFallback). 12_0 is the floor: 12_2 would demand
        // DXR 1.1 and so rule out exactly the GPUs the fallback is for.
        bool adapterFound = false;
        DXGI_ADAPTER_DESC2 desc;
        for (int pass = 0; pass < 2 && !adapterFound; pass++)
        {
            int adapterIndex = 0;
            while (dxgiFactory->EnumAdapters1(adapterIndex, (IDXGIAdapter1**)&adapter) != DXGI_ERROR_NOT_FOUND)
            {
                adapterIndex++;
                adapter->GetDesc2(&desc);

                bool isNvidia = String(WCharToString(desc.Description)).find("NVIDIA") != String::npos;
                if (pass == 0 && !isNvidia) { adapter->Release(); continue; }
                if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) { adapter->Release(); continue; }

                hr = D3D12CreateDevice(adapter, D3D_FEATURE_LEVEL_12_0, _uuidof(ID3D12Device14), nullptr);
                if (SUCCEEDED(hr))
                {
                    adapterFound = true;
                    break;
                }
                adapter->Release();
            }
        }
        if (!adapterFound)
        {
            IOs::Log("No D3D12 (feature level 12_0) hardware adapter found");
            adapter = nullptr;
            return;
        }
        isNvidia = desc.VendorId == 0x10DE;
        IOs::Log("GPU: {}", WCharToString(desc.Description));
        hr = D3D12CreateDevice(adapter, D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&device));
        if (FAILED(hr))
        {
            GPU::PrintDeviceRemovedReason(hr);
            return;
        }

#if 0 //defined(_DEBUG)
        // Break in the debugger on debug-layer errors.
        ID3D12InfoQueue* infoQueue = nullptr;
        if (SUCCEEDED(device->QueryInterface(IID_PPV_ARGS(&infoQueue))))
        {
            infoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_CORRUPTION, TRUE);
            infoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_ERROR, TRUE);
            //infoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_WARNING, TRUE);

            // Pre-existing GBV noise from the third-party FidelityFX SPD component (Third\FidelityFX-SDK-v1.1.3):
            // its 'SPD_AtomicCounter' UAV is created with StructureByteStride 4 but some bindless shader
            // permutation reflects a 24-byte struct for that slot. Fires every frame (HZB runs every frame),
            // which would otherwise break the debugger before a GPU-based-validation session ever reaches
            // whatever we're actually hunting. Muted here, not fixed, since it's SDK code -- if this specific
            // message ID starts showing a DIFFERENT resource name, that's no longer this issue.
            D3D12_MESSAGE_ID deniedIds[] = { D3D12_MESSAGE_ID_GPU_BASED_VALIDATION_STRUCTURED_BUFFER_STRIDE_MISMATCH };
            D3D12_INFO_QUEUE_FILTER filter = {};
            filter.DenyList.NumIDs = _countof(deniedIds);
            filter.DenyList.pIDList = deniedIds;
            infoQueue->AddStorageFilterEntries(&filter);

            infoQueue->Release();
        }
#endif

        {
            // Probe from the highest known model downwards; the first one the device accepts wins.
            // 0x69 is the cap: it is the highest the shader profiles are written for.
            for (int sm = 0x69; sm >= 0x60; --sm)
            {
                D3D12_FEATURE_DATA_SHADER_MODEL shaderModelData = { (D3D_SHADER_MODEL)sm };
                if (SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL, &shaderModelData, sizeof(shaderModelData))))
                {
                    shaderModel = (int)shaderModelData.HighestShaderModel;
                    if (shaderModel > 0x69) shaderModel = 0x69;
                    break;
                }
            }
            IOs::Log("Shader model: compiling with {}_{}", shaderModel >> 4, shaderModel & 0xF);
        }

        D3D12_FEATURE_DATA_D3D12_OPTIONS7 featureData = {};
        device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS7, &featureData, sizeof(featureData));
        features.meshShader = (featureData.MeshShaderTier >= D3D12_MESH_SHADER_TIER_1);
        IOs::Log("D3D12 runtime {} | mesh shader tier {}", (uint)D3D12_SDK_VERSION, (int)featureData.MeshShaderTier);

        D3D12_FEATURE_DATA_D3D12_OPTIONS5 featureData5 = {};
        device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS5, &featureData5, sizeof(featureData5));
        features.raytracing = (featureData5.RaytracingTier >= D3D12_RAYTRACING_TIER_1_0) && !forceNoRaytracing;
        features.raytracingTier12 = (featureData5.RaytracingTier >= D3D12_RAYTRACING_TIER_1_2) && features.raytracing;
        if (!features.raytracing)
            IOs::Log("Raytracing {}: no BLAS/TLAS/RT pipelines, the main view renders the albedo-only fallback", forceNoRaytracing ? "disabled (-noRT)" : "not supported");
        if (!features.meshShader)
            IOs::Log("Mesh shaders not supported: the GBuffer can't be drawn on this GPU");

        D3D12_FEATURE_DATA_D3D12_OPTIONS22 featureData22 = {};
        device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS22, &featureData22, sizeof(featureData22));
        IOs::Log("D3D12 runtime {} | raytracing tier {} | SER reorders {}", (uint)D3D12_SDK_VERSION, (int)featureData5.RaytracingTier, featureData22.ShaderExecutionReorderingActuallyReorders ? "yes" : "no");

        // A failed CheckFeatureSupport leaves the zero-initialized struct alone, so an old runtime
        // reports "unsupported" and Resource::CreateBuffer takes the plain UPLOAD heap path.
        D3D12_FEATURE_DATA_D3D12_OPTIONS16 featureData16 = {};
        device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS16, &featureData16, sizeof(featureData16));
        features.gpuUploadHeap = featureData16.GPUUploadHeapSupported;
        IOs::Log("D3D12 runtime {} | GPU upload heap {}", (uint)D3D12_SDK_VERSION, features.gpuUploadHeap ? "yes" : "no (falling back to UPLOAD)");


        D3D12_COMMAND_QUEUE_DESC commandQueueDesc;
        commandQueueDesc = {};
        commandQueueDesc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
        commandQueueDesc.Priority = D3D12_COMMAND_QUEUE_PRIORITY_HIGH;
        commandQueueDesc.Type = D3D12_COMMAND_LIST_TYPE::D3D12_COMMAND_LIST_TYPE_DIRECT;
        hr = device->CreateCommandQueue(&commandQueueDesc, IID_PPV_ARGS(&graphicQueue));
        if (FAILED(hr))
        {
            GPU::PrintDeviceRemovedReason(hr);
            return;
        }
        graphicQueue->SetName(L"graphicQueue");

        if (asyncCompute)
        {
            commandQueueDesc.Flags = D3D12_COMMAND_QUEUE_FLAG_ALLOW_DYNAMIC_PRIORITY;
            commandQueueDesc.Priority = D3D12_COMMAND_QUEUE_PRIORITY_NORMAL;
            commandQueueDesc.Type = D3D12_COMMAND_LIST_TYPE::D3D12_COMMAND_LIST_TYPE_COMPUTE;
            hr = device->CreateCommandQueue(&commandQueueDesc, IID_PPV_ARGS(&computeQueue));
            if (FAILED(hr))
            {
                GPU::PrintDeviceRemovedReason(hr);
                return;
            }
            computeQueue->SetName(L"computeQueue");
        }
        else
            computeQueue = graphicQueue;

        commandQueueDesc.Priority = D3D12_COMMAND_QUEUE_PRIORITY_NORMAL;
        commandQueueDesc.Type = D3D12_COMMAND_LIST_TYPE::D3D12_COMMAND_LIST_TYPE_COPY;
        hr = device->CreateCommandQueue(&commandQueueDesc, IID_PPV_ARGS(&copyQueue));
        if (FAILED(hr))
        {
            GPU::PrintDeviceRemovedReason(hr);
            return;
        }
        copyQueue->SetName(L"copyQueue");
    }

    void CreateSwapChain(IOs::WindowInformation* window)
    {
        ZoneScoped;

        HRESULT hr;
        // Describe and create the swap chain.
        DXGI_SWAP_CHAIN_DESC1 swapChainDesc = {};
        swapChainDesc.BufferCount = FRAMEBUFFERING;
        swapChainDesc.Width = (int)window->windowResolution.x;
        swapChainDesc.Height = (int)window->windowResolution.y;
        swapChainDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        swapChainDesc.Stereo = FALSE;
        swapChainDesc.SampleDesc.Count = 1;
        swapChainDesc.SampleDesc.Quality = 0;
        swapChainDesc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
        swapChainDesc.Scaling = DXGI_SCALING_NONE;
        swapChainDesc.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING | DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;


        DXGI_SWAP_CHAIN_FULLSCREEN_DESC swapChainDescFullscreen = {};
        swapChainDescFullscreen.RefreshRate = { 0, 0 }; // forcing 1, 60 screw the thing ups and we end up at 30hz https://www.gamedev.net/forums/topic/687484-correct-way-of-creating-the-swapchain-fullscreenwindowedvsync-about-refresh-rate/5337872/
        swapChainDescFullscreen.Scaling = DXGI_MODE_SCALING_UNSPECIFIED;
        swapChainDescFullscreen.ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_PROGRESSIVE;
        swapChainDescFullscreen.Windowed = !features.fullscreen;

        IDXGISwapChain1* tempSwapChain;

        hr = dxgiFactory->CreateSwapChainForHwnd(
            graphicQueue, // the queue will be flushed once the swap chain is created
            window->windowHandle,
            &swapChainDesc, // give it the swap chain description we created above
            features.fullscreen ? &swapChainDescFullscreen : nullptr,
            nullptr,
            &tempSwapChain // store the created swap chain in a temp IDXGISwapChain interface
        );
        if (FAILED(hr))
        {
            GPU::PrintDeviceRemovedReason(hr);
            return;
        }

        swapChain = static_cast<IDXGISwapChain3*>(tempSwapChain);

        //dxgiFactory->MakeWindowAssociation(window->windowHandle, DXGI_MWA_NO_ALT_ENTER);

        for (uint i = 0; i < swapChainDesc.BufferCount; i++)
        {
            ID3D12Resource2* res;
            HRESULT hr = swapChain->GetBuffer(i, IID_PPV_ARGS(&res));
            backBuffer.Get(i).BackBuffer(res);
        }
    }

    void CreateMemoryAllocator()
    {
        ZoneScoped;
        HRESULT hr;
        D3D12MA::ALLOCATOR_DESC allocatorDesc = {};
        allocatorDesc.pDevice = device;
        allocatorDesc.pAdapter = adapter;
        allocatorDesc.Flags = D3D12MA::ALLOCATOR_FLAG_MSAA_TEXTURES_ALWAYS_COMMITTED | D3D12MA::ALLOCATOR_FLAG_DEFAULT_POOLS_NOT_ZEROED; // These flags are optional but recommended.

        hr = D3D12MA::CreateAllocator(&allocatorDesc, &allocator);
    }

    void Resize(IOs::WindowInformation* window)
    {
        ZoneScoped;
        if (swapChain)
        {
            DXGI_SWAP_CHAIN_DESC1 desc;
            swapChain->GetDesc1(&desc);

            for (uint i = 0; i < desc.BufferCount; i++)
            {
                ID3D12Resource2* res;
                HRESULT hr = swapChain->GetBuffer(i, IID_PPV_ARGS(&res));
                res->Release();
            }

            swapChain->ResizeBuffers(desc.BufferCount, desc.Width, desc.Height, desc.Format, desc.Flags);

            for (uint i = 0; i < desc.BufferCount; i++)
            {
                ID3D12Resource2* res;
                HRESULT hr = swapChain->GetBuffer(i, IID_PPV_ARGS(&res));
                backBuffer.Get(i).BackBuffer(res);
            }
        }
    }

    // Blocks until everything submitted to `queue` so far has run.
    void WaitQueueIdle(ID3D12CommandQueue* queue)
    {
        ID3D12Fence* fence = nullptr;
        HRESULT hr = device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence));
        if (FAILED(hr))
        {
            PrintDeviceRemovedReason(hr);
            return;
        }
        queue->Signal(fence, 1);
        HANDLE event = CreateEvent(nullptr, FALSE, FALSE, nullptr);
        if (event)
        {
            fence->SetEventOnCompletion(1, event);
            WaitForSingleObject(event, INFINITE);
            CloseHandle(event);
        }
        fence->Release();
    }

    // Runs a command list now and waits for it. The graphics queue is drained first: the list may
    // touch resources that frames in flight still use (an editor texture preview copy, for instance).
    void ExecuteImmediate(ID3D12GraphicsCommandList* cmd, ID3D12CommandQueue* queue)
    {
        ZoneScoped;
        WaitQueueIdle(graphicQueue);
        ID3D12CommandList* lists[] = { cmd };
        queue->ExecuteCommandLists(1, lists);
        WaitQueueIdle(queue);
    }

    void FrameStart()
    {
        frameNumber++;
        frameIndex = swapChain->GetCurrentBackBufferIndex();
        g_frameIndex = frameIndex;
    }

    static __declspec(noinline) void PrintDeviceRemovedReason(HRESULT hr)
    {
        HRESULT reason = gpu.device->GetDeviceRemovedReason();
        IOs::Log("Device removed! DXGI_ERROR code: 0x{} | 0x{}", (int)reason, (int)hr);

#if defined(_DEBUG)
        // DRED breadcrumbs/page-fault dump (see the SetAutoBreadcrumbsEnablement/SetPageFaultEnablement
        // call in CreateDevice). Only meaningful once the device has actually been removed -- reading
        // this on a live device returns stale/empty data.
        ID3D12DeviceRemovedExtendedData1* dred = nullptr;
        if (SUCCEEDED(gpu.device->QueryInterface(IID_PPV_ARGS(&dred))))
        {
            D3D12_DRED_AUTO_BREADCRUMBS_OUTPUT1 breadcrumbs = {};
            if (SUCCEEDED(dred->GetAutoBreadcrumbsOutput1(&breadcrumbs)))
            {
                for (const D3D12_AUTO_BREADCRUMB_NODE1* node = breadcrumbs.pHeadAutoBreadcrumbNode; node != nullptr; node = node->pNext)
                {
                    uint completed = node->pLastBreadcrumbValue ? *node->pLastBreadcrumbValue : 0;
                    IOs::Log("DRED command list '{}': {} ops queued, {} completed",
                             node->pCommandListDebugNameA ? node->pCommandListDebugNameA : "?",
                             node->BreadcrumbCount, completed);
                    // op codes are D3D12_AUTO_BREADCRUMB_OP (d3d12.h) -- the op AFTER the last
                    // completed one is the one that hung/faulted.
                    for (uint i = 0; i < node->BreadcrumbCount; i++)
                        IOs::Log("  [{}] op {}{}", i, (int)node->pCommandHistory[i], i == completed ? "  <-- suspect (first not completed)" : "");
                }
            }

            D3D12_DRED_PAGE_FAULT_OUTPUT1 pageFault = {};
            if (SUCCEEDED(dred->GetPageFaultAllocationOutput1(&pageFault)) && pageFault.PageFaultVA != 0)
            {
                IOs::Log("DRED page fault at GPU VA 0x{:x}", pageFault.PageFaultVA);
                for (const D3D12_DRED_ALLOCATION_NODE1* node = pageFault.pHeadExistingAllocationNode; node != nullptr; node = node->pNext)
                    IOs::Log("  nearby live allocation: '{}' (type {})", node->ObjectNameA ? node->ObjectNameA : "?", (int)node->AllocationType);
                for (const D3D12_DRED_ALLOCATION_NODE1* node = pageFault.pHeadRecentFreedAllocationNode; node != nullptr; node = node->pNext)
                    IOs::Log("  nearby recently-freed allocation: '{}' (type {})", node->ObjectNameA ? node->ObjectNameA : "?", (int)node->AllocationType);
            }
            dred->Release();
        }
#endif
    }
};
GPU gpu;

//------------------------------
// definitions of Resource
//------------------------------

void Resource::Create(D3D12_RESOURCE_DESC resourceDesc, String name, ResourceCategory category)
{
    ZoneScoped;
    Release(true);
    this->category = category;
    D3D12MA::ALLOCATION_DESC allocationDesc = {};
    allocationDesc.HeapType = D3D12_HEAP_TYPE_DEFAULT;

    HRESULT hr = gpu.allocator->CreateResource(
        &allocationDesc,
        &resourceDesc,
        D3D12_RESOURCE_STATE_COMMON,
        NULL,
        &allocation,
        IID_NULL, NULL);
    if (FAILED(hr) || allocation == nullptr || allocation->GetResource() == nullptr)
    {
        IOs::Log("Buffer {} creation failed {}", name.c_str(), hr);
        return;
    }

    std::wstring wname = name.ToWString();
    allocation->SetName(wname.c_str());
    allocation->GetResource()->SetName(wname.c_str());
    lock.lock();
    allResources.push_back({ allocation, category, stride, name });
    lock.unlock();

    {
        D3D12_CPU_DESCRIPTOR_HANDLE handle;
        auto desc = GetResource()->GetDesc();
        srv.offset = (uint)gpu.descriptorHeap.globalDescriptorHeapSlots.Get();
        handle.ptr = static_cast<SIZE_T>(gpu.descriptorHeap.globalDescriptorHeap->GetCPUDescriptorHandleForHeapStart().ptr + INT64(srv.offset) * UINT64(gpu.descriptorHeap.descriptorIncrementSize));
        srv.handle.ptr = static_cast<SIZE_T>(gpu.descriptorHeap.globalDescriptorHeap->GetGPUDescriptorHandleForHeapStart().ptr + INT64(srv.offset) * UINT64(gpu.descriptorHeap.descriptorIncrementSize));

        D3D12_SHADER_RESOURCE_VIEW_DESC SRVDesc = {};
        SRVDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        SRVDesc.Format = desc.Format;
        SRVDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        SRVDesc.Texture2D.MipLevels = desc.MipLevels;
        gpu.device->CreateShaderResourceView(GetResource(), &SRVDesc, handle);
    }

    //exclude BC format for UAV
    if (!((resourceDesc.Format >= DXGI_FORMAT_BC1_TYPELESS && resourceDesc.Format <= DXGI_FORMAT_BC5_SNORM)
        || (resourceDesc.Format >= DXGI_FORMAT_BC6H_TYPELESS && resourceDesc.Format <= DXGI_FORMAT_BC7_UNORM_SRGB)
        || !(resourceDesc.Flags & D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS)))
    {
        auto desc = GetResource()->GetDesc();
        D3D12_CPU_DESCRIPTOR_HANDLE handle;
        uav.offset = (uint)gpu.descriptorHeap.globalDescriptorHeapSlots.Get();
        handle.ptr = static_cast<SIZE_T>(gpu.descriptorHeap.globalDescriptorHeap->GetCPUDescriptorHandleForHeapStart().ptr + INT64(uav.offset) * UINT64(gpu.descriptorHeap.descriptorIncrementSize));

        D3D12_UNORDERED_ACCESS_VIEW_DESC UAVDesc = {};
        UAVDesc.Format = desc.Format;
        UAVDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
        UAVDesc.Texture2D.MipSlice = 0;
        gpu.device->CreateUnorderedAccessView(GetResource(), nullptr, &UAVDesc, handle);
    }
}

void Resource::CreateTexture(uint2 resolution, DXGI_FORMAT format, bool mips, String name)
{
    CreateTexture(uint3(resolution.x, resolution.y, 1), format, mips, name);
}

void Resource::CreateTexture(uint3 resolution, DXGI_FORMAT format, bool mips, String name)
{
    //ZoneScoped;
    Release(true);
    category = ResourceCategory::RenderingTexture;
    D3D12_RESOURCE_DESC resourceDesc = {};
    resourceDesc.Dimension = resolution.z > 1 ? D3D12_RESOURCE_DIMENSION_TEXTURE3D : D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    resourceDesc.Alignment = 0;
    resourceDesc.Width = resolution.x;
    resourceDesc.Height = resolution.y;
    resourceDesc.DepthOrArraySize = resolution.z;
    resourceDesc.MipLevels = mips ? 10 : 1;
    resourceDesc.Format = format;
    resourceDesc.SampleDesc.Count = 1;
    resourceDesc.SampleDesc.Quality = 0;
    resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    resourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;

    D3D12MA::ALLOCATION_DESC allocationDesc = {};
    allocationDesc.HeapType = D3D12_HEAP_TYPE_DEFAULT;

    HRESULT hr = gpu.allocator->CreateResource(
        &allocationDesc,
        &resourceDesc,
        D3D12_RESOURCE_STATE_COMMON,
        NULL,
        &allocation,
        IID_NULL, NULL);
    if (FAILED(hr) || allocation->GetResource() == nullptr)
    {
        IOs::Log("Buffer {} creation failed {}", name.c_str(), hr);
    }

    std::wstring wname = name.ToWString();
    allocation->SetName(wname.c_str());
    allocation->GetResource()->SetName(wname.c_str());
    lock.lock();
    allResources.push_back({ allocation, category, stride, name });
    lock.unlock();

    {
        D3D12_CPU_DESCRIPTOR_HANDLE handle;
        auto desc = GetResource()->GetDesc();
        srv.offset = (uint)gpu.descriptorHeap.globalDescriptorHeapSlots.Get();
        handle.ptr = static_cast<SIZE_T>(gpu.descriptorHeap.globalDescriptorHeap->GetCPUDescriptorHandleForHeapStart().ptr + INT64(srv.offset) * UINT64(gpu.descriptorHeap.descriptorIncrementSize));
        srv.handle.ptr = static_cast<SIZE_T>(gpu.descriptorHeap.globalDescriptorHeap->GetGPUDescriptorHandleForHeapStart().ptr + INT64(srv.offset) * UINT64(gpu.descriptorHeap.descriptorIncrementSize));

        D3D12_SRV_DIMENSION dim = resourceDesc.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE3D ? D3D12_SRV_DIMENSION_TEXTURE3D : D3D12_SRV_DIMENSION_TEXTURE2D;

        D3D12_SHADER_RESOURCE_VIEW_DESC SRVDesc = {};
        SRVDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        SRVDesc.Format = desc.Format;
        SRVDesc.ViewDimension = dim;
        SRVDesc.Texture2D.MipLevels = desc.MipLevels;
        gpu.device->CreateShaderResourceView(GetResource(), &SRVDesc, handle);
    }

    {
        auto desc = GetResource()->GetDesc();
        D3D12_CPU_DESCRIPTOR_HANDLE handle;
        uav.offset = (uint)gpu.descriptorHeap.globalDescriptorHeapSlots.Get();
        handle.ptr = static_cast<SIZE_T>(gpu.descriptorHeap.globalDescriptorHeap->GetCPUDescriptorHandleForHeapStart().ptr + INT64(uav.offset) * UINT64(gpu.descriptorHeap.descriptorIncrementSize));

        D3D12_UNORDERED_ACCESS_VIEW_DESC UAVDesc = {};
        UAVDesc.Format = desc.Format;
        if (resourceDesc.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE2D)
        {
            UAVDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
            UAVDesc.Texture2D.MipSlice = 0;
        }
        else if (resourceDesc.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE3D)
        {
            UAVDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE3D;
            UAVDesc.Texture3D.MipSlice = 0;
            UAVDesc.Texture3D.FirstWSlice = 0;
            UAVDesc.Texture3D.WSize = resolution.z;
        }
        gpu.device->CreateUnorderedAccessView(GetResource(), nullptr, &UAVDesc, handle);
    }
}

void Resource::CreateRenderTarget(uint2 resolution, DXGI_FORMAT format, String name)
{
    //ZoneScoped;
    Release(true);
    category = ResourceCategory::RenderingTexture;
    D3D12_RESOURCE_DESC resourceDesc = {};
    resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    resourceDesc.Alignment = 0;
    resourceDesc.Width = resolution.x;
    resourceDesc.Height = resolution.y;
    resourceDesc.DepthOrArraySize = 1;
    resourceDesc.MipLevels = 1;
    resourceDesc.Format = format;
    resourceDesc.SampleDesc.Count = 1;
    resourceDesc.SampleDesc.Quality = 0;
    resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    resourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET | D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;

    D3D12MA::ALLOCATION_DESC allocationDesc = {};
    allocationDesc.HeapType = D3D12_HEAP_TYPE_DEFAULT;

    D3D12_CLEAR_VALUE clearValue = {};
    clearValue.Format = resourceDesc.Format;
    clearValue.Color[0] = 0;
    clearValue.Color[1] = 0;
    clearValue.Color[2] = 0;
    clearValue.Color[3] = 0;

    HRESULT hr = gpu.allocator->CreateResource(
        &allocationDesc,
        &resourceDesc,
        D3D12_RESOURCE_STATE_COMMON,
        &clearValue,
        &allocation,
        IID_NULL, NULL);
    if (FAILED(hr) || allocation->GetResource() == nullptr)
    {
        IOs::Log("Buffer {} creation failed {}", name.c_str(), hr);
    }

    std::wstring wname = name.ToWString();
    allocation->SetName(wname.c_str());
    allocation->GetResource()->SetName(wname.c_str());
    lock.lock();
    allResources.push_back({ allocation, category, stride, name });
    lock.unlock();

    {
        auto desc = GetResource()->GetDesc();
        D3D12_CPU_DESCRIPTOR_HANDLE handle;
        srv.offset = (uint)gpu.descriptorHeap.globalDescriptorHeapSlots.Get();
        handle.ptr = static_cast<SIZE_T>(gpu.descriptorHeap.globalDescriptorHeap->GetCPUDescriptorHandleForHeapStart().ptr + INT64(srv.offset) * UINT64(gpu.descriptorHeap.descriptorIncrementSize));
        srv.handle.ptr = static_cast<SIZE_T>(gpu.descriptorHeap.globalDescriptorHeap->GetGPUDescriptorHandleForHeapStart().ptr + INT64(srv.offset) * UINT64(gpu.descriptorHeap.descriptorIncrementSize));

        D3D12_SHADER_RESOURCE_VIEW_DESC SRVDesc = {};
        SRVDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        SRVDesc.Format = desc.Format == DXGI_FORMAT_D32_FLOAT ? DXGI_FORMAT_R32_FLOAT : desc.Format;
        SRVDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        SRVDesc.Texture2D.MipLevels = desc.MipLevels;
        gpu.device->CreateShaderResourceView(GetResource(), &SRVDesc, handle);
    }

    {
        auto desc = GetResource()->GetDesc();
        D3D12_CPU_DESCRIPTOR_HANDLE handle;
        uav.offset = (uint)gpu.descriptorHeap.globalDescriptorHeapSlots.Get();
        handle.ptr = static_cast<SIZE_T>(gpu.descriptorHeap.globalDescriptorHeap->GetCPUDescriptorHandleForHeapStart().ptr + INT64(uav.offset) * UINT64(gpu.descriptorHeap.descriptorIncrementSize));

        D3D12_UNORDERED_ACCESS_VIEW_DESC UAVDesc = {};
        UAVDesc.Format = desc.Format == DXGI_FORMAT_D32_FLOAT ? DXGI_FORMAT_R32_FLOAT : desc.Format;
        UAVDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
        UAVDesc.Texture2D.MipSlice = 0;
        gpu.device->CreateUnorderedAccessView(GetResource(), nullptr, &UAVDesc, handle);
    }

    {
        rtv.handle = gpu.descriptorHeap.GetRTVSlot(rtv);

        auto desc = GetResource()->GetDesc();
        D3D12_RENDER_TARGET_VIEW_DESC RTVDesc = {};
        RTVDesc.Format = desc.Format;
        RTVDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
        gpu.device->CreateRenderTargetView(GetResource(), &RTVDesc, rtv.handle);
    }
}

void Resource::CreateDepthTarget(uint2 resolution, String name)
{
    //ZoneScoped;
    Release(true);
    category = ResourceCategory::RenderingTexture;
    D3D12_RESOURCE_DESC resourceDesc = {};
    resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    resourceDesc.Alignment = 0;
    resourceDesc.Width = resolution.x;
    resourceDesc.Height = resolution.y;
    resourceDesc.DepthOrArraySize = 1;
    resourceDesc.MipLevels = 1;
    resourceDesc.Format = DXGI_FORMAT_D32_FLOAT;
    resourceDesc.SampleDesc.Count = 1;
    resourceDesc.SampleDesc.Quality = 0;
    resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    resourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;

    D3D12MA::ALLOCATION_DESC allocationDesc = {};
    allocationDesc.HeapType = D3D12_HEAP_TYPE_DEFAULT;

    D3D12_CLEAR_VALUE clear;
    clear.DepthStencil = { 1,0 };
    if (HLSL::reverseZ) clear.DepthStencil = { 0,0 };
    clear.Format = resourceDesc.Format;

    HRESULT hr = gpu.allocator->CreateResource(
        &allocationDesc,
        &resourceDesc,
        D3D12_RESOURCE_STATE_DEPTH_WRITE,
        &clear,
        &allocation,
        IID_NULL, NULL);
    if (FAILED(hr) || allocation->GetResource() == nullptr)
    {
        IOs::Log("Buffer {} creation failed {}", name.c_str(), hr);
    }

    std::wstring wname = name.ToWString();
    allocation->SetName(wname.c_str());
    allocation->GetResource()->SetName(wname.c_str());
    lock.lock();
    allResources.push_back({ allocation, category, stride, name });
    lock.unlock();

    {
        auto desc = GetResource()->GetDesc();
        D3D12_CPU_DESCRIPTOR_HANDLE handle;
        srv.offset = (uint)gpu.descriptorHeap.globalDescriptorHeapSlots.Get();
        handle.ptr = static_cast<SIZE_T>(gpu.descriptorHeap.globalDescriptorHeap->GetCPUDescriptorHandleForHeapStart().ptr + INT64(srv.offset) * UINT64(gpu.descriptorHeap.descriptorIncrementSize));
        srv.handle.ptr = static_cast<SIZE_T>(gpu.descriptorHeap.globalDescriptorHeap->GetGPUDescriptorHandleForHeapStart().ptr + INT64(srv.offset) * UINT64(gpu.descriptorHeap.descriptorIncrementSize));

        D3D12_SHADER_RESOURCE_VIEW_DESC SRVDesc = {};
        SRVDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        SRVDesc.Format = DXGI_FORMAT_R32_FLOAT;
        SRVDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        SRVDesc.Texture2D.MipLevels = desc.MipLevels;
        gpu.device->CreateShaderResourceView(GetResource(), &SRVDesc, handle);
    }

    /*
    {
        auto desc = GetResource()->GetDesc();
        D3D12_CPU_DESCRIPTOR_HANDLE handle;
        uav.offset = (uint)gpu.descriptorHeap.globalDescriptorHeapSlots.Get();
        handle.ptr = static_cast<SIZE_T>(gpu.descriptorHeap.globalDescriptorHeap->GetCPUDescriptorHandleForHeapStart().ptr + INT64(uav.offset) * UINT64(gpu.descriptorHeap.descriptorIncrementSize));

        D3D12_UNORDERED_ACCESS_VIEW_DESC UAVDesc = {};
        UAVDesc.Format = DXGI_FORMAT_R32_FLOAT;
        UAVDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
        UAVDesc.Texture2D.MipSlice = 0;
        gpu.device->CreateUnorderedAccessView(GetResource(), nullptr, &UAVDesc, handle);
    }
    */

    {
        dsv.handle = gpu.descriptorHeap.GetDSVSlot(dsv);

        auto desc = GetResource()->GetDesc();
        D3D12_DEPTH_STENCIL_VIEW_DESC DepthDesc = {};
        DepthDesc.Format = desc.Format;
        DepthDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
        gpu.device->CreateDepthStencilView(GetResource(), &DepthDesc, dsv.handle);
    }
}

void Resource::CreateBuffer(uint size, uint _stride, bool upload, String name, D3D12_RESOURCE_STATES initialState)
{
    //ZoneScoped;
    Release(true);

    category = upload ? ResourceCategory::UploadBuffer : ResourceCategory::RenderingBuffer;
    stride = _stride;

    D3D12_RESOURCE_DESC resourceDesc = {};
    resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    resourceDesc.Alignment = 0;
    resourceDesc.Width = size;
    resourceDesc.Height = 1;
    resourceDesc.DepthOrArraySize = 1;
    resourceDesc.MipLevels = 1;
    resourceDesc.Format = DXGI_FORMAT_UNKNOWN;
    resourceDesc.SampleDesc.Count = 1;
    resourceDesc.SampleDesc.Quality = 0;
    resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    resourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;

    D3D12_RESOURCE_ALLOCATION_INFO1 allocInfo;
    gpu.device->GetResourceAllocationInfo1(0, 1, &resourceDesc, &allocInfo);

    D3D12MA::ALLOCATION_DESC allocationDesc = {};
    allocationDesc.HeapType = D3D12_HEAP_TYPE_DEFAULT;

    if (upload)
    {
        if (gpu.features.gpuUploadHeap)
        {
            allocationDesc.HeapType = D3D12_HEAP_TYPE_GPU_UPLOAD;
            initialState = D3D12_RESOURCE_STATE_COMMON;
        }
        else
        {
            allocationDesc.HeapType = D3D12_HEAP_TYPE_UPLOAD;
            initialState = D3D12_RESOURCE_STATE_GENERIC_READ;
        }
        resourceDesc.Flags = D3D12_RESOURCE_FLAG_NONE;
    }

    HRESULT hr = gpu.allocator->CreateResource(
        &allocationDesc,
        &resourceDesc,
        initialState,
        NULL,
        &allocation,
        IID_NULL, NULL);
    if (FAILED(hr) || allocation->GetResource() == nullptr)
    {
        IOs::Log("Buffer {} creation failed {}", name.c_str(), hr);
    }

    std::wstring wname = name.ToWString();
    allocation->SetName(wname.c_str());
    allocation->GetResource()->SetName(wname.c_str());
    lock.lock();
    allResources.push_back({ allocation, category, stride, name });
    lock.unlock();

    {
        D3D12_CPU_DESCRIPTOR_HANDLE handle = gpu.descriptorHeap.GetGlobalSlot(srv);

        auto desc = GetResource()->GetDesc();
        D3D12_SHADER_RESOURCE_VIEW_DESC SRVDesc = {};
        if (stride > 1)
        {
            SRVDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            SRVDesc.Buffer = {};
            SRVDesc.Buffer.FirstElement = 0;
            SRVDesc.Buffer.NumElements = (UINT)(desc.Width / stride);
            SRVDesc.Buffer.StructureByteStride = (UINT)stride;
            SRVDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
        }
        else
        {
            SRVDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            SRVDesc.Buffer = {};
            SRVDesc.Buffer.FirstElement = 0;
            SRVDesc.Buffer.NumElements = (UINT)(desc.Width / 4);
            SRVDesc.Buffer.StructureByteStride = 0;
            SRVDesc.Buffer.Flags = D3D12_BUFFER_SRV_FLAG_RAW;
            SRVDesc.Format = DXGI_FORMAT_R32_TYPELESS;
            SRVDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
        }
        gpu.device->CreateShaderResourceView(GetResource(), &SRVDesc, handle);
    }

    if (!upload)
    {
        D3D12_CPU_DESCRIPTOR_HANDLE handle = gpu.descriptorHeap.GetGlobalSlot(uav);

        auto desc = GetResource()->GetDesc();
        D3D12_UNORDERED_ACCESS_VIEW_DESC UAVDesc = {};
        if (stride >= 1)
        {
            UAVDesc.Buffer = {};
            UAVDesc.Buffer.FirstElement = 0;
            UAVDesc.Buffer.NumElements = (UINT)(desc.Width / stride);
            UAVDesc.Buffer.StructureByteStride = (UINT)stride;
            UAVDesc.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
        }
        else
        {
            UAVDesc.Buffer = {};
            UAVDesc.Buffer.FirstElement = 0;
            UAVDesc.Buffer.NumElements = (UINT)(desc.Width / 4);
            UAVDesc.Buffer.StructureByteStride = 0;
            UAVDesc.Buffer.Flags = D3D12_BUFFER_UAV_FLAG_RAW;
            UAVDesc.Format = DXGI_FORMAT_R32_TYPELESS;
            UAVDesc.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
        }
        gpu.device->CreateUnorderedAccessView(GetResource(), nullptr, &UAVDesc, handle);
    }
}
template <typename T>
void Resource::CreateBuffer(uint count, String name)
{
    uint stride = sizeof(T);
    CreateBuffer(stride * count, stride, false, name);
}
template <typename T>
void Resource::CreateUploadBuffer(uint count, String name)
{
    uint stride = sizeof(T);
    CreateBuffer(stride * count, stride, true, name);
}
template <typename T>
void Resource::CreateAppendBuffer(uint count, String name)
{
    uint size = AlignForUavCounter(sizeof(T) * count);
    CreateBuffer(size, sizeof(T), false, name);
}

void Resource::CreateReadBackBuffer(uint size, String name)
{
    //ZoneScoped;
    Release(true);
    category = ResourceCategory::ReadbackBuffer;
    D3D12_RESOURCE_DESC resourceDesc = {};
    resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    resourceDesc.Alignment = 0;
    resourceDesc.Width = size;
    resourceDesc.Height = 1;
    resourceDesc.DepthOrArraySize = 1;
    resourceDesc.MipLevels = 1;
    resourceDesc.Format = DXGI_FORMAT_UNKNOWN;
    resourceDesc.SampleDesc.Count = 1;
    resourceDesc.SampleDesc.Quality = 0;
    resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    resourceDesc.Flags = D3D12_RESOURCE_FLAG_NONE;

    D3D12MA::ALLOCATION_DESC allocationDesc = {};
    allocationDesc.HeapType = D3D12_HEAP_TYPE_READBACK;

    HRESULT hr = gpu.allocator->CreateResource(
        &allocationDesc,
        &resourceDesc,
        D3D12_RESOURCE_STATE_COPY_DEST,
        NULL,
        &allocation,
        IID_NULL, NULL);
    if (FAILED(hr) || allocation->GetResource() == nullptr)
    {
        IOs::Log("Buffer {} creation failed {}", name.c_str(), hr);
    }

    std::wstring wname = name.ToWString();
    allocation->SetName(wname.c_str());
    lock.lock();
    allResources.push_back({ allocation, category, stride, name });
    lock.unlock();

    /*
    {
        D3D12_CPU_DESCRIPTOR_HANDLE handle = gpu.descriptorHeap.GetGlobalSlot(srv);

        D3D12_SHADER_RESOURCE_VIEW_DESC SRVDesc = {};
        SRVDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        SRVDesc.Format = resourceDesc.Format;
        SRVDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
        SRVDesc.Texture2D.MipLevels = resourceDesc.MipLevels;
        gpu.device->CreateShaderResourceView(allocation->GetResource(), &SRVDesc, handle);
    }

    {
        D3D12_CPU_DESCRIPTOR_HANDLE handle = gpu.descriptorHeap.GetGlobalSlot(uav);

        D3D12_UNORDERED_ACCESS_VIEW_DESC UAVDesc = {};
        UAVDesc.Format = resourceDesc.Format;
        UAVDesc.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
        UAVDesc.Texture2D.MipSlice = 0;
        gpu.device->CreateUnorderedAccessView(allocation->GetResource(), nullptr, &UAVDesc, handle);
    }
    */
}

void Resource::CreateAccelerationStructure(uint size, String name)
{
    ZoneScoped;
    Release(true);
    category = ResourceCategory::AccelerationStructure;
    D3D12_RESOURCE_DESC resourceDesc = {};
    resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    resourceDesc.Alignment = 0;
    resourceDesc.Width = size;
    resourceDesc.Height = 1;
    resourceDesc.DepthOrArraySize = 1;
    resourceDesc.MipLevels = 1;
    resourceDesc.Format = DXGI_FORMAT_UNKNOWN;
    resourceDesc.SampleDesc.Count = 1;
    resourceDesc.SampleDesc.Quality = 0;
    resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    resourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS | D3D12_RESOURCE_FLAG_RAYTRACING_ACCELERATION_STRUCTURE;

    D3D12MA::ALLOCATION_DESC allocationDesc = {};
    allocationDesc.HeapType = D3D12_HEAP_TYPE_DEFAULT;

    HRESULT hr;
    {
        ZoneScopedN("CreateResource");
        hr = gpu.allocator->CreateResource(
            &allocationDesc,
            &resourceDesc,
            D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE,
            NULL,
            &allocation,
            IID_NULL, NULL);
    }
    if (FAILED(hr) || allocation->GetResource() == nullptr)
    {
        GPU::PrintDeviceRemovedReason(hr);
        return;
    }

    {
        ZoneScopedN("SetName");
        std::wstring wname = name.ToWString();
        allocation->SetName(wname.c_str());
    }
    {
        ZoneScopedN("allResources");
        lock.lock();
        allResources.push_back({ allocation, category, stride, name });
        lock.unlock();
    }
}

// Only the TLAS is read through a descriptor: a BLAS or an OMM array takes no heap slot.
void Resource::CreateAccelerationStructureView()
{
    D3D12_CPU_DESCRIPTOR_HANDLE handle = gpu.descriptorHeap.GetGlobalSlot(srv);
    D3D12_SHADER_RESOURCE_VIEW_DESC SRVDesc = {};
    SRVDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    SRVDesc.Format = DXGI_FORMAT_UNKNOWN;
    SRVDesc.ViewDimension = D3D12_SRV_DIMENSION_RAYTRACING_ACCELERATION_STRUCTURE;
    SRVDesc.RaytracingAccelerationStructure.Location = GetResource()->GetGPUVirtualAddress();
    gpu.device->CreateShaderResourceView(nullptr, &SRVDesc, handle);
}

void Resource::BackBuffer(ID3D12Resource* backBuffer)
{
    rtv.raw = backBuffer;

    {
        D3D12_CPU_DESCRIPTOR_HANDLE handle = gpu.descriptorHeap.GetGlobalSlot(srv);
        srv.handle.ptr = static_cast<SIZE_T>(gpu.descriptorHeap.globalDescriptorHeap->GetGPUDescriptorHandleForHeapStart().ptr + INT64(srv.offset) * UINT64(gpu.descriptorHeap.descriptorIncrementSize));

        auto desc = GetResource()->GetDesc();
        D3D12_SHADER_RESOURCE_VIEW_DESC SRVDesc = {};
        SRVDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        SRVDesc.Format = desc.Format;
        SRVDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        SRVDesc.Texture2D.MipLevels = desc.MipLevels;
        gpu.device->CreateShaderResourceView(GetResource(), &SRVDesc, handle);
    }

    /*
    {
        D3D12_CPU_DESCRIPTOR_HANDLE handle = gpu.descriptorHeap.GetGlobalSlot(uav);

        auto desc = GetResource()->GetDesc();
        D3D12_UNORDERED_ACCESS_VIEW_DESC UAVDesc = {};
        UAVDesc.Format = desc.Format;
        UAVDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
        UAVDesc.Texture2D.MipSlice = 0;
        gpu.device->CreateUnorderedAccessView(GetResource(), nullptr, &UAVDesc, handle);
    }
    */

    {
        rtv.handle = gpu.descriptorHeap.GetRTVSlot(rtv);

        auto desc = GetResource()->GetDesc();
        D3D12_RENDER_TARGET_VIEW_DESC RTVDesc = {};
        RTVDesc.Format = desc.Format;
        RTVDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
        gpu.device->CreateRenderTargetView(GetResource(), &RTVDesc, rtv.handle);
    }

}

void Resource::Release(bool deferred)
{
    if (allocation)
    {
        lock.lock();
        for (int j = (int)allResources.size() - 1; j >= 0; j--)
        {
            if (allResources[j].allocation == allocation)
                allResources.erase(allResources.begin() + j);
        }
        PendingRelease r{ gpu.frameNumber, allocation, srv, uav, rtv, dsv };
        if (deferred)
            releaseResources.push_back(r);
        lock.unlock();
        if (!deferred)
            FreeNow(r);
    }
    Forget();
}

void Resource::FreeNow(PendingRelease& r)
{
    if (r.allocation->GetResource() == nullptr)
        IOs::Log("Allocation resource is null");
    r.allocation->Release();
    gpu.descriptorHeap.FreeGlobalSlot(r.srv);
    gpu.descriptorHeap.FreeGlobalSlot(r.uav);
    gpu.descriptorHeap.FreeRTVSlot(r.rtv);
    gpu.descriptorHeap.FreeDSVSlot(r.dsv);
}

ID3D12Resource* Resource::GetResource()
{
    if (rtv.raw)
        return rtv.raw;
    if (allocation)
        return allocation->GetResource();
    return nullptr;
}

uint Resource::BufferSize()
{
    return (uint)GetResource()->GetDesc().Width;
}

void* Resource::Map()
{
    if (mapped == nullptr)
    {
        ID3D12Resource* res = GetResource();
        if (res == nullptr || FAILED(res->Map(0, nullptr, &mapped)))
            mapped = nullptr;
    }
    return mapped;
}

void Resource::Upload(void* data, uint dataSize, uint offset, CommandBuffer& cb)
{
    //ZoneScoped;
    if (gpu.stopBufferUpload)
        return;
    //ZoneScopedN("Resource::Upload");

    if (dataSize == 0)
        return;

    if (dataSize + offset > GetResource()->GetDesc().Width)
        IOs::Log("Resource {} full", WCharToString(allocation->GetName()));

    UploadBufferPool::Buffer up = gpu.uploadBufferPool.Acquire(dataSize);
    memcpy(up.mapped, data, dataSize);
    lock.lock();
    cb.cmd->CopyBufferRegion(allocation->GetResource(), offset, up.Get(), 0, dataSize);
    lock.unlock();
    gpu.uploadBufferPool.Retire(up, gpu.frameNumber);
}

void Resource::UploadElements(void* data, uint count, uint index, CommandBuffer& cb)
{
    ZoneScoped;
    Upload(data, count * stride, index * stride, cb);
}

void Resource::Transition(CommandBuffer& cb, D3D12_RESOURCE_STATES stateBefore, D3D12_RESOURCE_STATES stateAfter)
{
    Transition(cb, stateBefore, stateAfter, GetResource());
}

void Resource::Transition(CommandBuffer& cb, D3D12_RESOURCE_STATES stateBefore, D3D12_RESOURCE_STATES stateAfter, ID3D12Resource* resource)
{
    D3D12_RESOURCE_BARRIER trans{ D3D12_RESOURCE_BARRIER_TYPE_TRANSITION , D3D12_RESOURCE_BARRIER_FLAG_NONE , {resource, 0, stateBefore, stateAfter} };
    cb.cmd->ResourceBarrier(1, &trans);
}

void Resource::Barrier(CommandBuffer& cb)
{
    D3D12_RESOURCE_BARRIER trans{ D3D12_RESOURCE_BARRIER_TYPE_UAV , D3D12_RESOURCE_BARRIER_FLAG_NONE , {GetResource(), 0, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COMMON} };
    cb.cmd->ResourceBarrier(1, &trans);
}

void Resource::ReleaseResources(bool everything)
{
    uint frameNumberThreshold = gpu.frameNumber - 1;
    if (everything)
        frameNumberThreshold = UINT_MAX;
    std::vector<PendingRelease> ready;
    lock.lock();
    for (int i = (int)releaseResources.size() - 1; i >= 0; i--)
    {
        if (releaseResources[i].frame < frameNumberThreshold)
        {
            ready.push_back(releaseResources[i]);
            releaseResources.erase(releaseResources.begin() + i);
        }
    }
    lock.unlock();
    for (auto& r : ready)
        FreeNow(r);
}

std::mutex Resource::lock;
std::vector<ResourceInfo> Resource::allResources;
bool Resource::shutdown = false;
std::vector<Resource::PendingRelease> Resource::releaseResources;

//------------------------------
// end of definitions of Resource
//------------------------------

//------------------------------
// definitions of CommandBuffer 
//------------------------------
    
void CommandBuffer::SetCompute(Shader& shader)
{
    // SetDescriptorHeaps must be set before SetPipelineState because of dynamic indexing in descriptorHeap
    cmd->SetDescriptorHeaps(1, &gpu.descriptorHeap.globalDescriptorHeap);
    cmd->SetComputeRootSignature(shader.rootSignature);
    cmd->SetPipelineState(shader.pso);
    //cmd->SetGraphicsRootDescriptorTable();
}
void CommandBuffer::SetRaytracing(Shader& shader)
{
    // SetDescriptorHeaps must be set before SetPipelineState because of dynamic indexing in descriptorHeap
    cmd->SetDescriptorHeaps(1, &gpu.descriptorHeap.globalDescriptorHeap);
    cmd->SetComputeRootSignature(shader.rootSignature);
    cmd->SetPipelineState1(shader.rtStateObject);
}
void CommandBuffer::SetGraphic(Shader& shader)
{
    // SetDescriptorHeaps must be set before SetPipelineState because of dynamic indexing in descriptorHeap
    cmd->SetDescriptorHeaps(1, &gpu.descriptorHeap.globalDescriptorHeap);
    cmd->SetGraphicsRootSignature(shader.rootSignature);
    cmd->SetPipelineState(shader.pso);
    cmd->IASetPrimitiveTopology(shader.primitiveTopology);
#if _DEBUG
    if (!shader.targetMismatchReported && boundTargetCount > 0)
    {
        bool match = shader.outputs.size() == boundTargetCount;
        for (uint i = 0; match && i < boundTargetCount; i++)
            match = shader.outputs[i] == boundTargets[i];
        if (!match)
        {
            shader.targetMismatchReported = true;
            IOs::Log("PSO render target formats don't match the bound targets ({} outputs, {} bound): declare the format after SV_Target in the shader", (uint)shader.outputs.size(), boundTargetCount);
            seedAssert(false);
        }
    }
#endif
}
void CommandBuffer::On(ID3D12CommandQueue* _queue, String name)
{
    queue = _queue;
    D3D12_COMMAND_LIST_TYPE type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    if (queue == gpu.computeQueue && gpu.asyncCompute) type = D3D12_COMMAND_LIST_TYPE_COMPUTE;
    if (queue == gpu.copyQueue) type = D3D12_COMMAND_LIST_TYPE_COPY;
    HRESULT hr = gpu.device->CreateCommandAllocator(type, IID_PPV_ARGS(&cmdAlloc));
    if (FAILED(hr))
    {
        GPU::PrintDeviceRemovedReason(hr);
    }
    std::wstring wname = name.ToWString();
    hr = cmdAlloc->SetName(wname.c_str());
    if (FAILED(hr))
    {
        GPU::PrintDeviceRemovedReason(hr);
    }
    hr = gpu.device->CreateCommandList(0, type, cmdAlloc, NULL, IID_PPV_ARGS(&cmd));
    if (FAILED(hr))
    {
        GPU::PrintDeviceRemovedReason(hr);
    }
    hr = cmd->SetName(wname.c_str());
    if (FAILED(hr))
    {
        GPU::PrintDeviceRemovedReason(hr);
    }
    hr = cmd->Close();
    if (FAILED(hr))
    {
        GPU::PrintDeviceRemovedReason(hr);
    }
    hr = gpu.device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&passEnd.fence));

    passEnd.fenceValue = 0;
    passEnd.fence->SetName(wname.c_str());
    if (FAILED(hr))
    {
        GPU::PrintDeviceRemovedReason(hr);
    }
    passEnd.fenceEvent = CreateEvent(nullptr, FALSE, FALSE, wname.c_str());
    if (passEnd.fenceEvent == nullptr)
    {
        GPU::PrintDeviceRemovedReason(hr);
    }
}
void CommandBuffer::Off()
{
    cmd->Release();
    cmdAlloc->Release();
    passEnd.fence->Release();
    if (passEnd.fenceEvent)
    {
        CloseHandle(passEnd.fenceEvent);
        passEnd.fenceEvent = nullptr;
    }
}
//------------------------------
// end of definitions of CommandBuffer
//------------------------------

class ConstantBuffer
{
    std::mutex lock;
    PerFrame<std::vector<Resource>> pages;
    uint count;
    static constexpr uint ConstantBufferCountInPage = 128;
    static constexpr uint ConstantBufferStride = 512;

#if _DEBUG
    struct range
    {
        uint start;
        uint end;
    };
    std::vector<range> ranges;
    void DebugRanges(uint start, uint end)
    {
        for (uint i = 0; i < ranges.size(); i++)
        {
            if (start >= ranges[i].start && start <= ranges[i].end)
            {
                ios.Log("range overlap start {} end {}, range start {} end {}", start, end, ranges[i].start, ranges[i].end);
            }
        }
        ranges.push_back({ start, end });
    }
#endif

public:

    void On()
    {
        count = 0;
    }

    void Reset()
    {
        count = 0;
#if _DEBUG
        ranges.clear();
#endif
    }

    D3D12_GPU_VIRTUAL_ADDRESS PushConstantBuffer(void* data)
    {
        lock.lock();
        uint pageIndex = count / ConstantBufferCountInPage;
        uint indexInPage = count % ConstantBufferCountInPage;
        count++;
        if (pages->size() <= pageIndex)
        {
            auto& newPage = pages->emplace_back();
            newPage.CreateBuffer((ConstantBufferCountInPage + 1) * ConstantBufferStride, ConstantBufferStride, true, "constant buffer");
        }
        auto& pageBuff = pages.Get()[pageIndex];

        char* buf;
        D3D12_RANGE rangeRead = { 0 , 0 }; // dont read
        auto hr = pageBuff.GetResource()->Map(0, &rangeRead, (void**)&buf);
        if (SUCCEEDED(hr))
        {
            buf += indexInPage * ConstantBufferStride;
            memcpy(buf, data, ConstantBufferStride);
            D3D12_RANGE rangeWrite = { indexInPage * ConstantBufferStride, indexInPage * ConstantBufferStride + ConstantBufferStride };
            pageBuff.GetResource()->Unmap(0, &rangeWrite);
#if _DEBUG
            DebugRanges((uint)rangeWrite.Begin + (pageIndex << 16), (uint)rangeWrite.End + (pageIndex << 16) - 1);
#endif
        }
        lock.unlock();
        return pageBuff.GetResource()->GetGPUVirtualAddress() + (indexInPage * ConstantBufferStride);
    }
};
ConstantBuffer constantBuffer;

template <class T>
class StructuredBuffer
{
public:
    Resource gpuData;
    Resource readbackgpuData;

    void CreateBuffer(uint elementCount, D3D12_RESOURCE_STATES initialState = D3D12_RESOURCE_STATE_COMMON)
    {
        elementCount = max(uint1(1), uint1(elementCount));
        gpuData.CreateBuffer(sizeof(T) * elementCount, sizeof(T), false, typeid(T).name(), initialState);
    }

    void Release()
    {
        gpuData.Release();
        readbackgpuData.Release();
    }

    uint Size()
    {
        if (gpuData.GetResource() != nullptr)
        {
            return (uint)gpuData.GetResource()->GetDesc().Width / sizeof(T);
        }
        return 0;
    }

    void Resize(uint elementCount)
    {
        if (elementCount > 0 && Size() < elementCount)
        {
            CreateBuffer(elementCount);
        }
    }

    Resource& GetResource()
    {
        return gpuData;
    }
    ID3D12Resource* GetResourcePtr()
    {
        return gpuData.GetResource();
    }

    D3D12_GPU_VIRTUAL_ADDRESS GetGPUVirtualAddress(uint index = 0)
    {
        if (gpuData.GetResource() == 0)
            return 0;
        return gpuData.GetResource()->GetGPUVirtualAddress() + (index * sizeof(T));
    }

    uint ReadBack(CommandBuffer& cb) { return ReadBack(cb, readbackgpuData); }

    // Into a buffer of the caller's, for one read back several times per frame.
    uint ReadBack(CommandBuffer& cb, Resource& target)
    {
        ZoneScoped;
        auto descsource = gpuData.GetResource()->GetDesc();
        uint readbackSize = (uint)descsource.Width;
        if (target.GetResource() == nullptr || target.GetResource()->GetDesc().Width < readbackSize)
        {
            // can�t use resource.allocation->GetSize().... it give the entire DMA page size ?
            target.CreateReadBackBuffer(readbackSize);
        }
        gpuData.Transition(cb, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_SOURCE);
        cb.cmd->CopyBufferRegion(target.GetResource(), 0, gpuData.GetResource(), 0, readbackSize);
        gpuData.Transition(cb, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_COMMON);
        return readbackSize / sizeof(T);
    }

    void ReadBackMap(void** data)
    {
        if (readbackgpuData.GetResource() == nullptr)
            return;
        readbackgpuData.GetResource()->Map(0, nullptr, data);
    }

    void ReadBackUnMap()
    {
        if (readbackgpuData.GetResource() == nullptr)
            return;
        readbackgpuData.GetResource()->Unmap(0, nullptr);
    }

};

template <class T>
class StructuredUploadBuffer : public StructuredBuffer<T>
{
public:
    std::mutex lock;
    std::vector<T> cpuData;

    void Clear()
    {
        cpuData.clear();
    }
    uint Add(const T& value)
    {
        lock.lock();
        cpuData.push_back(value);
        uint index = (uint)cpuData.size() - 1;
        lock.unlock();
        return index;
    }
    void AddRange(T* data, uint count)
    {
        lock.lock();
        cpuData.reserve(cpuData.size() + count);
        for (uint i = 0; i < count; i++)
        {
            cpuData.push_back(data[i]);
        }
        lock.unlock();
    }
    uint Size()
    {
        return (uint)cpuData.size();
    }
    void Resize(uint size)
    {
        cpuData.resize(size);
    }
    void Reserve(uint size)
    {
        cpuData.reserve(size);
    }
    T& operator [] (uint index)
    {
        return cpuData[index];
    }
    T* Data()
    {
        return cpuData.data();
    }
    void Upload()
    {
        ZoneScoped;
        if (gpu.stopBufferUpload)
            return;
        if (cpuData.size() <= 0)
            return;
        if (this->gpuData.allocation == nullptr || this->gpuData.BufferSize() < (cpuData.size() * sizeof(T)))
        {
            ZoneScopedN("Creation");
            this->gpuData.CreateUploadBuffer<T>(max(uint1(cpuData.size()), uint1(1)), typeid(T).name());
        }
        {
            ZoneScopedN("Map");
            void* buf;
            auto hr = this->GetResourcePtr()->Map(0, nullptr, &buf);
            if (SUCCEEDED(hr))
            {
                memcpy(buf, cpuData.data(), sizeof(T) * cpuData.size());
                this->GetResourcePtr()->Unmap(0, nullptr);
            }
        }
    }
};

// A GPU-backed array where only modified/added entries are uploaded each frame.
// Instances are kept contiguous in memory. Removal does a swap-remove (order not preserved).
// Thread-safe Add/Modify/Remove with dirty tracking minimizes GPU copies.
// Template parameter K is a key type for identifying entries.
template <class K, class T>
class DirtyTrackingStructuredBuffer : public StructuredBuffer<T>
{
public:
    std::mutex lock;
    std::vector<T> cpuData;
    std::vector<uint> dirtyIndices;
    std::unordered_map<K, uint> keyToIndex;
    std::vector<K> indexToKey;      // the key of each cpuData slot: Remove moves the last slot without a search
    std::vector<uint> freeSlots;    // left by Free, reused by AddOrUpdate

    void Clear()
    {
        cpuData.clear();
        dirtyIndices.clear();
        keyToIndex.clear();
        indexToKey.clear();
        freeSlots.clear();
    }

    void Reserve(uint size)
    {
        cpuData.reserve(size);
    }

    uint Size()
    {
        return (uint)cpuData.size();
    }

    uint AddOrUpdate(const K& key, const T& value)
    {
        std::lock_guard<std::mutex> lk(lock);
        auto it = keyToIndex.find(key);
        if (it != keyToIndex.end())
        {
            uint index = it->second;
            cpuData[index] = value;
            dirtyIndices.push_back(index);
            return index;
        }
        uint index;
        if (!freeSlots.empty())
        {
            index = freeSlots.back();
            freeSlots.pop_back();
            cpuData[index] = value;
            indexToKey[index] = key;
        }
        else
        {
            index = (uint)cpuData.size();
            cpuData.push_back(value);
            indexToKey.push_back(key);
        }
        keyToIndex[key] = index;
        dirtyIndices.push_back(index);
        return index;
    }

    uint GetIndex(const K& key)
    {
        std::lock_guard<std::mutex> lk(lock);
        auto it = keyToIndex.find(key);
        return it != keyToIndex.end() ? it->second : UINT_MAX;
    }

    /*
    void Modify(const K& key, const T& value)
    {
        std::lock_guard<std::mutex> lk(lock);
        auto it = keyToIndex.find(key);
        if (it != keyToIndex.end())
        {
            uint index = it->second;
            cpuData[index] = value;
            dirtyIndices.push_back(index);
        }
    }
    */

    // Two ways out, one per buffer, never both. Remove keeps the data packed: the last slot moves
    // into the hole (instances: the GPU walks [0, Size())). Free leaves every other slot where it
    // is and the next AddOrUpdate reuses the hole: for data whose index is stored elsewhere
    // (an instance keeps its material's index).
    void Free(const K& key)
    {
        std::lock_guard<std::mutex> lk(lock);
        auto it = keyToIndex.find(key);
        if (it == keyToIndex.end())
            return;
        freeSlots.push_back(it->second);
        keyToIndex.erase(it);
    }

    void Remove(const K& key)
    {
        std::lock_guard<std::mutex> lk(lock);
        auto it = keyToIndex.find(key);
        if (it != keyToIndex.end())
        {
            uint index = it->second;
            keyToIndex.erase(it);

            uint lastIndex = (uint)cpuData.size() - 1;
            if (index != lastIndex)
            {
                cpuData[index] = cpuData[lastIndex];
                indexToKey[index] = indexToKey[lastIndex];
                keyToIndex[indexToKey[index]] = index;
                dirtyIndices.push_back(index);
            }
            cpuData.pop_back();
            indexToKey.pop_back();
        }
    }

    void Upload(CommandBuffer& cb)
    {
        ZoneScoped;
        if (gpu.stopBufferUpload)
            return;

        std::lock_guard<std::mutex> lk(lock);

        // no GPU buffer yet, or it was released (the views were rebuilt): every entry goes in, not only the dirty ones
        if (this->GetResource().GetResource() == nullptr && !cpuData.empty())
        {
            this->CreateBuffer((uint)this->cpuData.size());
            dirtyIndices.resize(cpuData.size());
            std::iota(dirtyIndices.begin(), dirtyIndices.end(), 0u);
        }

        if (dirtyIndices.empty())
            return;

        if (cpuData.empty())
        {
            dirtyIndices.clear();
            return;
        }

        if (this->GetResource().BufferSize() < this->cpuData.size() * sizeof(T))
        {
            ZoneScopedN("Creation");
            Resource previousGPUData = std::move(this->gpuData);
            uint size = previousGPUData.BufferSize();
            this->CreateBuffer((uint)this->cpuData.size());
            this->gpuData.Transition(cb, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_DEST);
            cb.cmd->CopyBufferRegion(this->gpuData.GetResource(), 0, previousGPUData.GetResource(), 0, size);
            this->gpuData.Transition(cb, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COMMON);
        }
        {
            ZoneScopedN("Upload");
            // Dirty entries sorted (in place: the list is cleared right after), packed into one
            // staging buffer, one copy per contiguous range.
            std::sort(dirtyIndices.begin(), dirtyIndices.end());
            dirtyIndices.erase(std::unique(dirtyIndices.begin(), dirtyIndices.end()), dirtyIndices.end());
            while (!dirtyIndices.empty() && dirtyIndices.back() >= cpuData.size())
                dirtyIndices.pop_back();
            if (dirtyIndices.empty())
                return;

            UploadBufferPool::Buffer up = gpu.uploadBufferPool.Acquire((uint)(dirtyIndices.size() * sizeof(T)));
            for (uint i = 0; i < dirtyIndices.size(); i++)
                memcpy(up.mapped + i * sizeof(T), &cpuData[dirtyIndices[i]], sizeof(T));

            Resource::lock.lock();
            uint rangeStart = 0;
            for (uint i = 1; i <= dirtyIndices.size(); i++)
            {
                if (i < dirtyIndices.size() && dirtyIndices[i] == dirtyIndices[i - 1] + 1)
                    continue;
                cb.cmd->CopyBufferRegion(this->gpuData.GetResource(), dirtyIndices[rangeStart] * sizeof(T),
                    up.Get(), rangeStart * sizeof(T), (i - rangeStart) * sizeof(T));
                rangeStart = i;
            }
            Resource::lock.unlock();
            gpu.uploadBufferPool.Retire(up, gpu.frameNumber);
        }

        dirtyIndices.clear();
    }
};

//github.com/TheRealMJP/DeferredTexturing/blob/experimental/SampleFramework12/v1.01/Graphics/Profiler.cpp
struct Profiler
{

    struct ProfileData
    {
        LPCSTR name = nullptr;

        bool QueryStarted = false;
        bool QueryFinished = false;
        bool Active = false;

        bool CPUProfile = false;
        INT64 StartTime = 0;
        INT64 EndTime = 0;

        static const UINT64 FilterSize = 64;
        double StartSamples[FilterSize] = { };
        double TimeSamples[FilterSize] = { };
        UINT64 CurrSample = 0;

        double lastStartMs = 0.0; // scratch between the two phases of EndProfilerFrame
        bool ranThisFrame = false;
        uint lastFrame = 0;       // gpu.frameNumber of its last StartProfile
    };

    struct QueueClock
    {
        UINT64 gpuFrequency = 0;
        UINT64 gpuRef = 0;
        double cpuRefMs = 0.0;
        bool valid = false;

        double ToCommonMs(UINT64 gpuTick) const
        {
            if (!valid)
                return 0.0;
            double deltaMs = (double)((INT64)gpuTick - (INT64)gpuRef) * 1000.0 / (double)gpuFrequency;
            return cpuRefMs + deltaMs;
        }
    };

    ID3D12QueryHeap* queryHeap = NULL;

    struct PerQueueData
    {
        static constexpr UINT64 queueCount = 3;
        static constexpr UINT64 maxProfiles = 128; // per queue, two timestamps each
        StructuredBuffer<UINT64> profileBuffer;
        std::vector<ProfileData> entries;
    };
    PerQueueData queueProfile[3];

    struct FrameData
    {
        uint instancesCount;
        uint meshletsCount;
        uint verticesCount;
        uint terrainReusedUnchanged;
        uint terrainReusedRewritten;
        uint terrainCreated;
        uint terrainReleased;
    };
    FrameData frameData;

    std::recursive_mutex lock;

    void On()
    {
        ZoneScoped;
        D3D12_QUERY_HEAP_DESC queryheapDesc = { };
        queryheapDesc.Count = (UINT)(PerQueueData::queueCount * PerQueueData::maxProfiles * 2); // each queue its own range
        queryheapDesc.NodeMask = 0;
        queryheapDesc.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
        gpu.device->CreateQueryHeap(&queryheapDesc, IID_PPV_ARGS(&queryHeap));

        for (uint i = 0; i < PerQueueData::queueCount; i++)
        {
            auto& prof = queueProfile[i];
            prof.entries.reserve(PerQueueData::maxProfiles);
            for (UINT64 i = 0; i < prof.entries.size(); ++i)
            {
                prof.entries[i].name = "";
            }
            prof.profileBuffer.CreateBuffer((UINT)(PerQueueData::maxProfiles * 2));
        }

    }

    static uint QueueIndex(CommandBuffer& cb)
    {
        if (cb.queue == gpu.graphicQueue)
            return 0;
        if (cb.queue == gpu.computeQueue)
            return 1;
        if (cb.queue == gpu.copyQueue)
            return 2;
        return 0;
    }

    // First timestamp slot of an entry in the query heap.
    static uint QuerySlot(uint queueIndex, UINT64 profileIdx)
    {
        return (uint)((queueIndex * PerQueueData::maxProfiles + profileIdx) * 2);
    }

    UINT64 StartProfile(CommandBuffer& cb, const LPCSTR name)
    {
        ZoneScoped;
        lock.lock();

        uint queueIndex = QueueIndex(cb);
        auto& prof = queueProfile[queueIndex];

        UINT64 profileIdx = UINT64(-1);
        for (UINT64 i = 0; i < prof.entries.size(); ++i)
        {
            if (prof.entries[i].name == name)
            {
                profileIdx = i;
                break;
            }
        }

        if (profileIdx == UINT64(-1))
        {
            profileIdx = prof.entries.size();
            ProfileData data = {};
            data.name = name;
            prof.entries.push_back(data);
        }

        seedAssert(profileIdx != UINT64(-1));
        seedAssert(profileIdx < PerQueueData::maxProfiles);

        ProfileData& profileData = prof.entries[profileIdx];
        profileData.Active = true;
        profileData.QueryStarted = true;
        profileData.lastFrame = gpu.frameNumber;

        // Insert the start timestamp
        cb.cmd->EndQuery(queryHeap, D3D12_QUERY_TYPE_TIMESTAMP, QuerySlot(queueIndex, profileIdx));
        cb.profileIdx = (uint)profileIdx;

        lock.unlock();

        return profileIdx;
    }

    void EndProfile(CommandBuffer& cb)
    {
        ZoneScoped;

        if (cb.profileIdx != UINT(-1))
        {
            uint queueIndex = QueueIndex(cb);
            auto& prof = queueProfile[queueIndex];
            uint slot = QuerySlot(queueIndex, cb.profileIdx);

            // Insert the end timestamp
            cb.cmd->EndQuery(queryHeap, D3D12_QUERY_TYPE_TIMESTAMP, slot + 1);

            // Resolve the data
            const UINT64 dstOffset = (cb.profileIdx * 2) * sizeof(UINT64);
            cb.cmd->ResolveQueryData(queryHeap, D3D12_QUERY_TYPE_TIMESTAMP, slot, 2, prof.profileBuffer.GetResource().GetResource(), dstOffset);
        }
    }

    // Phase 1 : the duration lands in TimeSamples, the start is only remembered. The frame origin is
    // not known until every queue has been read, so StartSamples is filled in phase 2 below.
    void UpdateProfile(ProfileData& profile, UINT64 profileIdx, const QueueClock& clock, const UINT64* frameQueryData)
    {
        ZoneScoped;
        profile.QueryFinished = false;

        double time = 0.0f;
        UINT64 startTime = 0;
        UINT64 endTime = 0;

        if (profile.CPUProfile)
        {
            time = double(profile.EndTime - profile.StartTime) / 1000.0;
        }
        else if (frameQueryData)
        {
            // Get the query data
            startTime = frameQueryData[profileIdx * 2 + 0];
            endTime = frameQueryData[profileIdx * 2 + 1];

            if (endTime > startTime)
            {
                UINT64 delta = endTime - startTime;
                double frequency = double(clock.gpuFrequency);
                time = (delta / frequency) * 1000.0;
            }
        }

        // The readback holds the last resolve of every entry, however old: a pass that ran once (an
        // upload, a load-time pass) would keep its start from seconds ago and drag the frame origin
        // back with it. Only entries started within the frames still in flight count.
        bool recent = gpu.frameNumber - profile.lastFrame <= FRAMEBUFFERING + 1;
        if (!recent)
            time = 0.0;
        profile.TimeSamples[profile.CurrSample] = time;
        profile.ranThisFrame = time > 0.0 && clock.valid;
        profile.lastStartMs = profile.ranThisFrame ? clock.ToCommonMs(startTime) : 0.0;
    }

    void EndProfilerFrame(CommandBuffer& cb)
    {
        ZoneScoped;

        UINT64 qpcFrequency = 1;
        QueryPerformanceFrequency((LARGE_INTEGER*)&qpcFrequency);

        ID3D12CommandQueue* queues[PerQueueData::queueCount] =
            { gpu.graphicQueue, gpu.computeQueue, gpu.copyQueue };

        for (uint i = 0; i < ARRAYSIZE(queueProfile); i++)
        {
            QueueClock clock;
            ID3D12CommandQueue* queue = queues[i];
            if (queue != nullptr && SUCCEEDED(queue->GetTimestampFrequency(&clock.gpuFrequency)) && clock.gpuFrequency != 0)
            {
                UINT64 cpuRef = 0;
                if (SUCCEEDED(queue->GetClockCalibration(&clock.gpuRef, &cpuRef)))
                {
                    clock.cpuRefMs = (double)cpuRef * 1000.0 / (double)qpcFrequency;
                    clock.valid = true;
                }
            }

            auto& prof = queueProfile[i];
            prof.profileBuffer.ReadBack(cb);

            UINT64* queryData = NULL;
            prof.profileBuffer.ReadBackMap((void**)&queryData);

            // Iterate over all of the profiles
            for (UINT64 profileIdx = 0; profileIdx < prof.entries.size(); ++profileIdx)
                UpdateProfile(prof.entries[profileIdx], profileIdx, clock, queryData);

            prof.profileBuffer.ReadBackUnMap();
        }

        double frameStartMs = DBL_MAX;
        for (uint i = 0; i < ARRAYSIZE(queueProfile); i++)
            for (auto& profile : queueProfile[i].entries)
                if (profile.ranThisFrame)
                    frameStartMs = std::min(frameStartMs, profile.lastStartMs);

        for (uint i = 0; i < ARRAYSIZE(queueProfile); i++)
        {
            for (auto& profile : queueProfile[i].entries)
            {
                profile.StartSamples[profile.CurrSample] = profile.ranThisFrame ? profile.lastStartMs - frameStartMs : 0.0;
                profile.CurrSample = (profile.CurrSample + 1) % ProfileData::FilterSize;
                profile.ranThisFrame = false;
                profile.Active = false;
            }
        }
    }

    // Clear the rolling timing history of every pass. Called when a shader hot-reloads
    // so the next averaged samples reflect the NEW shader, not a blend with the old one.
    void ResetSamples()
    {
        lock.lock();
        for (uint i = 0; i < ARRAYSIZE(queueProfile); i++)
        {
            for (auto& e : queueProfile[i].entries)
            {
                for (uint s = 0; s < ProfileData::FilterSize; s++)
                    e.TimeSamples[s] = 0.0;
                e.CurrSample = 0;
            }
        }
        lock.unlock();
    }

    void Off()
    {
        ZoneScoped;
        queryHeap->Release();
    }
};
Profiler profiler;

//------------------------------
// CommandBuffer recording / submission (after Profiler: Open/Close bracket a profile range)
//------------------------------
void CommandBuffer::Open(const char* name)
{
    ZoneScoped;
#if _DEBUG
    boundTargetCount = 0;
#endif
    auto hr = cmdAlloc->Reset();
    open = true;
    if (FAILED(hr))
        GPU::PrintDeviceRemovedReason(hr);
    hr = cmd->Reset(cmdAlloc, nullptr);
    if (FAILED(hr))
        GPU::PrintDeviceRemovedReason(hr);

#ifdef USE_PIX
    PIXBeginEvent(cmd, PIX_COLOR_INDEX((BYTE)(UINT64)name), name);
#endif
    profiler.StartProfile(*this, name);
}

void CommandBuffer::Close()
{
    ZoneScoped;
    profiler.EndProfile(*this);
#ifdef USE_PIX
    PIXEndEvent(cmd);
#endif
    auto hr = cmd->Close();
    if (FAILED(hr))
        GPU::PrintDeviceRemovedReason(hr);
    open = false;
}

void CommandBuffer::WaitFor(CommandBuffer& dependency)
{
    if (dependency.queue != queue)
        queue->Wait(dependency.passEnd.fence, dependency.passEnd.fenceValue);
}

void CommandBuffer::Execute(const char* name)
{
    ZoneScoped;
    if (open)
        IOs::Log("{} OPEN !!", name);
    CommandBuffer* batch = this;
    Execute(&batch, 1);
}

void CommandBuffer::Execute(CommandBuffer** batch, uint count)
{
    ID3D12CommandList* lists[maxBatch];
    seedAssert(count > 0 && count <= maxBatch);
    for (uint i = 0; i < count; i++)
        lists[i] = batch[i]->cmd;
    ID3D12CommandQueue* queue = batch[0]->queue;
    queue->ExecuteCommandLists(count, lists);
    for (uint i = 0; i < count; i++)
        queue->Signal(batch[i]->passEnd.fence, ++batch[i]->passEnd.fenceValue);
}

void CommandBuffer::WaitCPU(DWORD timeoutMs)
{
    ZoneScoped;
    if (passEnd.fence->GetCompletedValue() >= passEnd.fenceValue)
        return;
    HRESULT hr = passEnd.fence->SetEventOnCompletion(passEnd.fenceValue, passEnd.fenceEvent);
    if (FAILED(hr))
    {
        GPU::PrintDeviceRemovedReason(hr);
        return;
    }
    WaitForSingleObject(passEnd.fenceEvent, timeoutMs);
}

struct Vertex // full-precision CPU/disk vertex (MeshData / .mesh). NOT the GPU layout (see VertexPacked).
{
    float px, py, pz;
    float nx, ny, nz;
    float tx, ty, tz;
    float bx, by, bz;
    float u, v, u1, v1;
};

// GPU vertex actually stored in the 'vertices' buffer. Must match HLSL::Vertex (24 bytes, plain layout).
// packedPos holds SNORM16 x,y,z LOCAL to the mesh AABB at offset 0 so the BLAS can read it directly as
// R16G16B16A16_SNORM; the high 16 bits of packedPos1 (the BLAS-ignored w) carry the TBN handedness sign.
// normalOct/tangentOct are octahedral-packed unit vectors (decoded with i_octahedral_32(.,16)).
struct VertexPacked
{
    uint32_t packedPos0, packedPos1; // [x|y<<16], [z|handedness<<16]
    float u, v;
    uint32_t normalOct;
    uint32_t tangentOct;
};

// Row-major 3x4 affine handed to DXR Triangles.Transform3x4 to dequantize the SNORM16 positions while
// building the BLAS: objectPos = diag(halfExtent) * q + center, with q in [-1,1]. First 12 floats used.
struct BLASTransform
{
    float m[16];
};

// Quantize a value in [-1,1] to SNORM16 (matches hardware SNORM decode max(c/32767,-1)).
inline int16_t QuantizeSNorm16(float v)
{
    float c = v < -1.f ? -1.f : (v > 1.f ? 1.f : v);
    return (int16_t)lroundf(c * 32767.0f);
}

// Octahedral-encode a (near-)unit vector into a uint, 16 bits/axis. Inverse of the shader's
// i_octahedral_32(data, 16). Uses signNotZero (0 -> +1) so it round-trips cleanly.
inline uint32_t OctEncode32(float x, float y, float z)
{
    float l1 = fabsf(x) + fabsf(y) + fabsf(z);
    if (l1 < 1e-12f) { x = 0.f; y = 0.f; z = 1.f; l1 = 1.f; } // degenerate (e.g. mesh without normals)
    x /= l1; y /= l1; z /= l1;
    if (z < 0.f)
    {
        float ox = (1.f - fabsf(y)) * (x >= 0.f ? 1.f : -1.f);
        float oy = (1.f - fabsf(x)) * (y >= 0.f ? 1.f : -1.f);
        x = ox; y = oy;
    }
    uint32_t dx = (uint32_t)floorf((0.5f + 0.5f * x) * 65535.f + 0.5f);
    uint32_t dy = (uint32_t)floorf((0.5f + 0.5f * y) * 65535.f + 0.5f);
    return (dy << 16) | dx;
}

struct Meshlet : HLSL::Meshlet
{
};
// must match the HLSL StructuredBuffer<HLSL::Meshlet> stride (4 uints + boundingSphere + boxExtent + cone)
static_assert(sizeof(HLSL::Meshlet) == 64, "HLSL::Meshlet layout differs between C++ and HLSL");
// same for StructuredBuffer<HLSL::Mesh>: 2 float4 + 4 uints + 4 LODs (16 B each) + rtHighLod/pads + 2 BLAS addresses
static_assert(sizeof(HLSL::Mesh) == 144, "HLSL::Mesh layout differs between C++ and HLSL");
static_assert(sizeof(HLSL::Instance) == 160, "HLSL::Instance layout differs between C++ and HLSL");

struct OMMData
{
    DXGI_FORMAT indexFormat = DXGI_FORMAT_R32_UINT; // per-triangle OMM index buffer format
    std::vector<unsigned char> indices;
    std::vector<D3D12_RAYTRACING_OPACITY_MICROMAP_DESC> descs;
    std::vector<D3D12_RAYTRACING_OPACITY_MICROMAP_HISTOGRAM_ENTRY> histogram;
    std::vector<unsigned char> arrayData; // raw opacity bit data (OMM array build input)
    uint64_t textureHash = 0; // albedo texture assetID.hash the bake sampled
    float alphaThreshold = 0.5f;

    bool IsValid() const { return !arrayData.empty() && !descs.empty() && !indices.empty(); }
};

// Element ranges of one pool: freed ranges are reused first fit, the rest is taken at the end.
struct RangeAllocator
{
    struct Range { uint offset, count; };
    std::vector<Range> free;    // sorted by offset, never touching each other or `end`
    uint end = 0;               // past the last element in use: what the pool must hold
    uint used = 0;
    uint capacity = UINT_MAX;   // a pool that cannot grow
    uint version = 0;           // changes with every Allocate and Free

    static constexpr uint none = ~0u;

    uint Allocate(uint count)
    {
        if (count == 0)
            return end;
        version++;
        for (uint i = 0; i < free.size(); i++)
        {
            if (free[i].count < count)
                continue;
            uint offset = free[i].offset;
            free[i].offset += count;
            free[i].count -= count;
            if (free[i].count == 0)
                free.erase(free.begin() + i);
            used += count;
            return offset;
        }
        if (count > capacity - end)
            return none;
        uint offset = end;
        end += count;
        used += count;
        return offset;
    }

    void Free(uint offset, uint count)
    {
        if (count == 0)
            return;
        version++;
        used -= count;
        auto at = std::lower_bound(free.begin(), free.end(), offset, [](const Range& r, uint o) { return r.offset < o; });
        at = free.insert(at, { offset, count });
        if (at + 1 != free.end() && at->offset + at->count == (at + 1)->offset)
        {
            at->count += (at + 1)->count;
            free.erase(at + 1);
        }
        if (at != free.begin() && (at - 1)->offset + (at - 1)->count == at->offset)
        {
            (at - 1)->count += at->count;
            at = free.erase(at) - 1;
        }
        if (at->offset + at->count == end)
        {
            end = at->offset;
            free.erase(at);
        }
    }

    void Clear()
    {
        free.clear();
        end = used = 0;
        version++;
    }
};

// A BLAS or an OMM array: a range in one of MeshStorage's acceleration-structure pools.
struct ASRange
{
    ID3D12Resource* pool = nullptr;
    D3D12_GPU_VIRTUAL_ADDRESS address = 0;
    uint size = 0;
};

struct Mesh : HLSL::Mesh
{
    ASRange BLAS;
    ASRange BLASLow;
    struct OMM
    {
        ASRange array;
        Resource indices;
        DXGI_FORMAT indexFormat = DXGI_FORMAT_R32_UINT;
        uint64_t textureHash = 0; // != 0 means the BLAS carries OMM; used for the material-mismatch DISABLE_OMMS fallback

        bool IsValid() { return array.address != 0; }
    };
    OMM omm;
    // the size of its ranges in the meshlet vertex / triangle pools (the offsets are in the entry)
    uint meshletVertexCount = 0;
    uint meshletTriangleCount = 0;
};

struct MeshData
{
    struct LOD
    {
        std::vector<Meshlet> meshlets;
        std::vector<unsigned int> meshlet_vertices;
        std::vector<unsigned char> meshlet_triangles;
        std::vector<unsigned int> indices;
    };
    std::vector<LOD> LODs;
    std::vector<VertexPacked> vertices;
    float4 boundingSphere;
    float4 aabbMin;
    float4 aabbExtent;
};

inline void PackMeshVertices(const std::vector<Vertex>& source, MeshData& meshData)
{
    ZoneScoped;

    float mnx = FLT_MAX, mny = FLT_MAX, mnz = FLT_MAX, mxx = -FLT_MAX, mxy = -FLT_MAX, mxz = -FLT_MAX;
    for (const Vertex& sv : source)
    {
        mnx = min(mnx, sv.px); mny = min(mny, sv.py); mnz = min(mnz, sv.pz);
        mxx = max(mxx, sv.px); mxy = max(mxy, sv.py); mxz = max(mxz, sv.pz);
    }
    if (source.empty()) { mnx = mny = mnz = 0; mxx = mxy = mxz = 0; }

    float ex = mxx - mnx, ey = mxy - mny, ez = mxz - mnz;
    meshData.aabbMin = float4(mnx, mny, mnz, 0);
    meshData.aabbExtent = float4(ex, ey, ez, 0);

    float invx = ex > 0 ? 1.0f / ex : 0.0f;
    float invy = ey > 0 ? 1.0f / ey : 0.0f;
    float invz = ez > 0 ? 1.0f / ez : 0.0f;

    meshData.vertices.resize(source.size());
    for (size_t i = 0; i < source.size(); i++)
    {
        const Vertex& s = source[i];
        VertexPacked& d = meshData.vertices[i];
        int16_t qx = QuantizeSNorm16((s.px - mnx) * invx * 2.0f - 1.0f);
        int16_t qy = QuantizeSNorm16((s.py - mny) * invy * 2.0f - 1.0f);
        int16_t qz = QuantizeSNorm16((s.pz - mnz) * invz * 2.0f - 1.0f);

        // TBN handedness = sign(dot(cross(normal, tangent), binormal)); stored as the 4th SNORM16.
        float cx = s.ny * s.tz - s.nz * s.ty;
        float cy = s.nz * s.tx - s.nx * s.tz;
        float cz = s.nx * s.ty - s.ny * s.tx;
        float hdot = cx * s.bx + cy * s.by + cz * s.bz;
        int16_t hSnorm = hdot >= 0.0f ? (int16_t)32767 : (int16_t)-32767;

        d.packedPos0 = (uint32_t)(uint16_t)qx | ((uint32_t)(uint16_t)qy << 16);
        d.packedPos1 = (uint32_t)(uint16_t)qz | ((uint32_t)(uint16_t)hSnorm << 16);
        d.u = s.u; d.v = s.v;
        d.normalOct = OctEncode32(s.nx, s.ny, s.nz);
        d.tangentOct = OctEncode32(s.tx, s.ty, s.tz);
    }
}

// Bounding box and sphere of every meshlet, from the packed vertices: exactly the positions the GPU
// decodes (common.hlsl DecodeMeshVertexPosition).
inline void ComputeMeshletBounds(MeshData& mesh)
{
    ZoneScoped;
    float origin[3], size[3];
    store(float3(mesh.aabbMin.xyz), origin);
    store(float3(mesh.aabbExtent.xyz), size);
    auto position = [&](uint vertex, float* p)
    {
        const VertexPacked& v = mesh.vertices[vertex];
        int16_t q[3] = { (int16_t)(v.packedPos0 & 0xffff), (int16_t)(v.packedPos0 >> 16), (int16_t)(v.packedPos1 & 0xffff) };
        for (uint a = 0; a < 3; a++)
            p[a] = origin[a] + (std::max(q[a] / 32767.0f, -1.0f) * 0.5f + 0.5f) * size[a];
    };
    for (MeshData::LOD& lod : mesh.LODs)
        for (Meshlet& meshlet : lod.meshlets)
        {
            const unsigned int* vertices = &lod.meshlet_vertices[meshlet.vertexOffset];
            float low[3] = { FLT_MAX, FLT_MAX, FLT_MAX }, high[3] = { -FLT_MAX, -FLT_MAX, -FLT_MAX }, p[3];
            for (uint i = 0; i < meshlet.vertexCount; i++)
            {
                position(vertices[i], p);
                for (uint a = 0; a < 3; a++)
                {
                    low[a] = std::min(low[a], p[a]);
                    high[a] = std::max(high[a], p[a]);
                }
            }
            float center[3], squaredRadius = 0.0f;
            for (uint a = 0; a < 3; a++)
                center[a] = (low[a] + high[a]) * 0.5f;
            for (uint i = 0; i < meshlet.vertexCount; i++)
            {
                position(vertices[i], p);
                float x = p[0] - center[0], y = p[1] - center[1], z = p[2] - center[2];
                squaredRadius = std::max(squaredRadius, x * x + y * y + z * z);
            }
            meshlet.boundingSphere = float4(center[0], center[1], center[2], sqrtf(squaredRadius));
            meshlet.boxExtent = float4((high[0] - low[0]) * 0.5f, (high[1] - low[1]) * 0.5f, (high[2] - low[2]) * 0.5f, 0.0f);
        }
}

struct MeshStorage
{

    RangeAllocator meshSlots;       // meshes and meshTransforms, by storage index
    Resource meshes;
    RangeAllocator meshletRanges;
    Resource meshlets;
    RangeAllocator meshletVertexRanges;
    Resource meshletVertices;
    RangeAllocator meshletTriangleRanges;
    Resource meshletTriangles;
    RangeAllocator vertexRanges;
    Resource vertices;
    RangeAllocator indexRanges;
    Resource indices;

    // The CPU-side owner of every Mesh (BLAS Resources included), both regular AND override : keyed by the
    // SAME index namespace as HLSL::Mesh.storageIndex (both come from meshSlots, into the
    // same `meshes` GPU buffer), so `meshes[instance.meshIndex]` resolves identically either way.
    // unordered_map (not vector): element addresses stay stable across insertions, so a Mesh& handed
    // out by AssetLibrary::Get stays valid.
    std::unordered_map<uint, Mesh> allMeshes;
    // Free list of override slots PER SOURCE mesh storageIndex: a freed slot is only safe to
    // reuse for ANOTHER override of the SAME source (identical vertexCount -> its vertex range,
    // mesh-buffer slot, and BLAS/BLASLow buffers are already exactly sized). Freed for good with
    // their source (Evict).
    std::unordered_map<uint, std::vector<uint>> overrideFreeListBySource;

    // Every BLAS and OMM array is a range in one of these: one D3D12 resource per structure made
    // CreateResource half of a mesh's load. A deque: a pool's ranges never move (pendingFrees).
    struct ASPool
    {
        Resource resource;
        RangeAllocator ranges;  // bytes
    };
    std::deque<ASPool> asPools;
    static constexpr uint asPoolSize = 64 * 1024 * 1024;
    std::mutex asPoolLock;

    ASRange AllocateAS(uint size)
    {
        ZoneScoped;
        size = (uint)ROUND_UP(size, D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BYTE_ALIGNMENT);
        std::lock_guard<std::mutex> guard(asPoolLock);
        for (ASPool& pool : asPools)
        {
            ASRange range = AllocateASIn(pool, size);
            if (range.address != 0)
                return range;
        }
        ASPool* pool = nullptr;
        for (ASPool& released : asPools)
            if (released.resource.GetResource() == nullptr)
                pool = &released;
        if (pool == nullptr)
            pool = &asPools.emplace_back();
        pool->resource.CreateAccelerationStructure(std::max(asPoolSize, size), "ASPool");
        pool->ranges.Clear();
        pool->ranges.capacity = (uint)pool->resource.BufferSize();
        return AllocateASIn(*pool, size);
    }

    // An empty range when the pool is released or has no room.
    static ASRange AllocateASIn(ASPool& pool, uint size)
    {
        ID3D12Resource* resource = pool.resource.GetResource();
        if (resource == nullptr)
            return {};
        uint offset = pool.ranges.Allocate(size);
        if (offset == RangeAllocator::none)
            return {};
        return { resource, resource->GetGPUVirtualAddress() + offset, size };
    }

    // Ranges freed by Evict, given back once the frames in flight are done reading them.
    struct PendingFree
    {
        uint frame;
        RangeAllocator* ranges;
        uint offset;
        uint count;
    };
    std::vector<PendingFree> pendingFrees;

    void FreeLater(RangeAllocator& ranges, uint offset, uint count)
    {
        pendingFrees.push_back({ gpu.frameNumber, &ranges, offset, count });
    }

    void FreeLater(ASRange& range)
    {
        if (range.address == 0)
            return;
        for (ASPool& pool : asPools)
            if (pool.resource.GetResource() == range.pool)
                FreeLater(pool.ranges, (uint)(range.address - range.pool->GetGPUVirtualAddress()), range.size);
        range = {};
    }

    // Once a frame, at the sync point.
    void ReleasePendingFrees()
    {
        std::lock_guard<std::recursive_mutex> guard(lock);
        std::lock_guard<std::mutex> asGuard(asPoolLock);
        for (uint i = 0; i < pendingFrees.size(); i++)
        {
            PendingFree& pending = pendingFrees[i];
            if (gpu.frameNumber - pending.frame <= FRAMEBUFFERING)
                continue;
            pending.ranges->Free(pending.offset, pending.count);
            pendingFrees[i] = pendingFrees.back();
            pendingFrees.pop_back();
            i--;
        }

        // an emptied ray-tracing pool goes (DefragAS empties them), one is always kept
        uint live = 0;
        for (ASPool& pool : asPools)
            live += pool.resource.GetResource() != nullptr;
        for (ASPool& pool : asPools)
        {
            if (live <= 1 || pool.resource.GetResource() == nullptr || pool.ranges.used > 0)
                continue;
            pool.resource.Release(true);
            pool.ranges.Clear();
            live--;
#ifdef _DEBUG
            IOs::Log("MeshStorage: released an empty ray-tracing pool, {} left", live);
#endif
        }
    }

    // Frees a loaded mesh: its ranges in every pool, its BLAS and OMM, and the override slots kept for
    // it. False while an override made from it is still in use.
    bool Evict(uint storageIndex)
    {
        ZoneScoped;
        std::lock_guard<std::recursive_mutex> guard(lock);
        auto it = allMeshes.find(storageIndex);
        if (it == allMeshes.end())
            return true;

        if (!FreeOverrides(storageIndex))
            return false;
        Free(storageIndex);
        return true;
    }

    // The override slots kept for this source. False, freeing nothing, while one of them is in use:
    // they share the source's meshlets and indices.
    bool FreeOverrides(uint storageIndex)
    {
        std::vector<uint>& spare = overrideFreeListBySource[storageIndex];
        uint overrides = 0;
        for (auto& [overrideIndex, source] : overrideSourceByIndex)
            overrides += source == storageIndex;
        if (overrides > spare.size())
            return false;
        for (uint overrideIndex : spare)
            Free(overrideIndex);
        overrideFreeListBySource.erase(storageIndex);
        return true;
    }

    // An override owns its slot, vertices and BLAS; the rest is its source's.
    void Free(uint storageIndex)
    {
        FreeLater(meshSlots, storageIndex, 1);
        FreeRanges(storageIndex);
        allMeshes.erase(storageIndex);
    }

    // Everything but the slot, which a reload keeps.
    void FreeRanges(uint storageIndex)
    {
        Mesh& mesh = allMeshes[storageIndex];
        FreeLater(vertexRanges, mesh.vertexOffset, mesh.vertexCount);
        {
            std::lock_guard<std::mutex> asGuard(asPoolLock);
            FreeLater(mesh.BLAS);
            FreeLater(mesh.BLASLow);
            FreeLater(mesh.omm.array);
        }
        bool isOverride = overrideSourceByIndex.erase(storageIndex) > 0;
        if (!isOverride)
        {
            uint meshletCount = 0, indexCount = 0;
            for (uint i = 0; i < mesh.lodCount; i++)
            {
                meshletCount += mesh.LODs[i].meshletCount;
                indexCount += mesh.LODs[i].indexCount;
            }
            FreeLater(meshletRanges, mesh.LODs[0].meshletOffset, meshletCount);
            FreeLater(indexRanges, mesh.LODs[0].indexOffset, indexCount);
            FreeLater(meshletVertexRanges, mesh.meshletVertexOffset, mesh.meshletVertexCount);
            FreeLater(meshletTriangleRanges, mesh.meshletTriangleOffset, mesh.meshletTriangleCount);
        }
        std::lock_guard<std::mutex> rows(asBuildsLock);
        for (uint kind = 0; kind < AS_KindCount; kind++)
            asBuilds.erase(((uint64_t)kind << 32) | storageIndex);
    }

    // The slot a reload goes to: the mesh's own, its old ranges freed, so the instances drawing it
    // see the new geometry without being touched. A new slot while overrides made from it are in
    // use (they share its ranges): the old mesh stays for them.
    uint SlotFor(uint reloadIndex)
    {
        if (reloadIndex != ~0u && allMeshes.contains(reloadIndex) && FreeOverrides(reloadIndex))
        {
            FreeRanges(reloadIndex);
            allMeshes[reloadIndex] = {};
#ifdef _DEBUG
            IOs::Log("MeshStorage: mesh {} reloaded in its slot", reloadIndex);
#endif
            return reloadIndex;
        }
        if (reloadIndex != ~0u)
            IOs::Log("MeshStorage: mesh {} reloaded into a new slot, a terrain override still uses the old one", reloadIndex);
        return meshSlots.Allocate(1);
    }

    // ---- defrag: every frame, the highest ranges of a fragmented pool move down into its holes ----

    enum PoolKind : uint { POOL_Vertices, POOL_Meshlets, POOL_MeshletVertices, POOL_MeshletTriangles, POOL_Indices, POOL_Count };
    struct Pool
    {
        RangeAllocator& ranges;
        Resource& resource;
        uint& allocatedCount;
        uint initialCount;
        uint stride;
        const char* name;
    };
    Pool PoolOf(PoolKind kind)
    {
        switch (kind)
        {
        case POOL_Vertices:         return { vertexRanges, vertices, verticesAllocatedCount, vertexMaxCount, sizeof(VertexPacked), "vertices" };
        case POOL_Meshlets:         return { meshletRanges, meshlets, meshletsAllocatedCount, meshletMaxCount, sizeof(HLSL::Meshlet), "meshlets" };
        case POOL_MeshletVertices:  return { meshletVertexRanges, meshletVertices, meshletVerticesAllocatedCount, meshletVertexMaxCount, sizeof(unsigned int), "meshlet vertices" };
        case POOL_MeshletTriangles: return { meshletTriangleRanges, meshletTriangles, meshletTrianglesAllocatedCount, meshletTrianglesMaxCount, sizeof(unsigned char), "meshlet triangles" };
        default:                    return { indexRanges, indices, indicesAllocatedCount, indexMaxCount, sizeof(unsigned int), "indices" };
        }
    }

    static constexpr uint defragBudgetBytes = 8 * 1024 * 1024;  // moved per frame, and the scratch size
    static constexpr uint defragMinFreeBytes = 1024 * 1024;     // holes below a pool's end worth compacting
    Resource defragScratch;     // same-buffer copies go through it: a buffer can't be source and destination
    uint stuckVersion[POOL_Count] = { ~0u, ~0u, ~0u, ~0u, ~0u }; // the pool's version when MoveDown last found nothing to move

    // The mesh's range in that pool. An override owns only its vertices: the rest is its source's.
    bool RangeOf(Mesh& mesh, PoolKind kind, uint& offset, uint& count)
    {
        if (kind != POOL_Vertices && overrideSourceByIndex.contains(mesh.storageIndex))
            return false;
        offset = 0;
        count = 0;
        switch (kind)
        {
        case POOL_Vertices:         offset = mesh.vertexOffset; count = mesh.vertexCount; break;
        case POOL_MeshletVertices:  offset = mesh.meshletVertexOffset; count = mesh.meshletVertexCount; break;
        case POOL_MeshletTriangles: offset = mesh.meshletTriangleOffset; count = mesh.meshletTriangleCount; break;
        case POOL_Meshlets:
            offset = mesh.LODs[0].meshletOffset;
            for (uint i = 0; i < mesh.lodCount; i++)
                count += mesh.LODs[i].meshletCount;
            break;
        default:
            offset = mesh.LODs[0].indexOffset;
            for (uint i = 0; i < mesh.lodCount; i++)
                count += mesh.LODs[i].indexCount;
            break;
        }
        return count > 0;
    }

    // Points the entry at the range's new place (LODs keep their place within it).
    static void MoveRange(Mesh& mesh, PoolKind kind, uint from, uint to)
    {
        switch (kind)
        {
        case POOL_Vertices:         mesh.vertexOffset = to; break;
        case POOL_MeshletVertices:  mesh.meshletVertexOffset = to; break;
        case POOL_MeshletTriangles: mesh.meshletTriangleOffset = to; break;
        case POOL_Meshlets:
            for (uint i = 0; i < mesh.lodCount; i++)
                mesh.LODs[i].meshletOffset = to + (mesh.LODs[i].meshletOffset - from);
            break;
        default:
            for (uint i = 0; i < mesh.lodCount; i++)
                mesh.LODs[i].indexOffset = to + (mesh.LODs[i].indexOffset - from);
            break;
        }
    }

    // At the sync point, in the commit command list.
    void Defrag(CommandBuffer& commandBuffer)
    {
        ZoneScoped;
        std::lock_guard<std::recursive_mutex> guard(lock);
        std::vector<uint> rewritten;
        for (uint kind = 0; kind < POOL_Count; kind++)
            DefragPool((PoolKind)kind, rewritten, commandBuffer);
        DefragAS(rewritten, commandBuffer);

        if (rewritten.empty())
            return;
        std::sort(rewritten.begin(), rewritten.end());
        rewritten.erase(std::unique(rewritten.begin(), rewritten.end()), rewritten.end());
        // the moved entries, through one staging buffer
        const uint entrySize = sizeof(HLSL::Mesh);
        UploadBufferPool::Buffer staging = gpu.uploadBufferPool.Acquire((uint)rewritten.size() * entrySize);
        for (uint i = 0; i < rewritten.size(); i++)
        {
            memcpy(staging.mapped + i * entrySize, (HLSL::Mesh*)&allMeshes[rewritten[i]], entrySize);
            commandBuffer.cmd->CopyBufferRegion(meshes.GetResource(), (UINT64)rewritten[i] * entrySize, staging.Get(), (UINT64)i * entrySize, entrySize);
        }
        gpu.uploadBufferPool.Retire(staging, gpu.frameNumber);
        meshes.Transition(commandBuffer, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COMMON);
    }

    void DefragPool(PoolKind kind, std::vector<uint>& rewritten, CommandBuffer& commandBuffer)
    {
        Pool pool = PoolOf(kind);
        if ((pool.ranges.end - pool.ranges.used) * pool.stride >= defragMinFreeBytes && pool.ranges.version != stuckVersion[kind])
            MoveDown(kind, pool, rewritten, commandBuffer);
        // shrink once compacted; growing again keeps a margin (GROWTH_FACTOR), so this doesn't flip-flop
        uint shrunk = std::max(pool.initialCount, (uint)ceil(pool.ranges.end * GROWTH_FACTOR));
        if (pool.ranges.end * 3 < pool.allocatedCount && shrunk < pool.allocatedCount)
            ResizeBuffer(pool.resource, pool.allocatedCount, shrunk, pool.stride, pool.name, commandBuffer);
    }

    struct Move
    {
        uint storageIndex;
        uint from;
        uint to;
        uint count;
    };

    // The highest ranges first, each into the lowest hole that holds it, up to defragBudgetBytes.
    void MoveDown(PoolKind kind, Pool& pool, std::vector<uint>& rewritten, CommandBuffer& commandBuffer)
    {
        ZoneScoped;
        std::vector<Move> candidates;
        for (auto& [storageIndex, mesh] : allMeshes)
        {
            Move move = { storageIndex, 0, 0, 0 };
            if (RangeOf(mesh, kind, move.from, move.count))
                candidates.push_back(move);
        }
        std::sort(candidates.begin(), candidates.end(), [](const Move& a, const Move& b) { return a.from > b.from; });

        std::vector<Move> moves;
        uint bytes = 0;
        for (Move& move : candidates)
        {
            uint moveBytes = (uint)ROUND_UP(move.count * pool.stride, 16);
            if (bytes + moveBytes > defragBudgetBytes)
                continue;
            move.to = pool.ranges.Allocate(move.count);
            if (move.to == RangeAllocator::none)
                break;
            if (move.to > move.from)
            {
                pool.ranges.Free(move.to, move.count);
                break;
            }
            moves.push_back(move);
            bytes += moveBytes;
        }
        if (moves.empty())
        {
            stuckVersion[kind] = pool.ranges.version; // nothing fits lower: wait for the pool to change
            return;
        }

        if (defragScratch.GetResource() == nullptr)
            defragScratch.CreateBuffer(defragBudgetBytes, 4, false, "DefragScratch");
        ID3D12Resource* buffer = pool.resource.GetResource();
        ID3D12Resource* scratch = defragScratch.GetResource();
        pool.resource.Transition(commandBuffer, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_SOURCE);
        defragScratch.Transition(commandBuffer, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_DEST);
        uint at = 0;
        for (Move& move : moves)
        {
            commandBuffer.cmd->CopyBufferRegion(scratch, at, buffer, (UINT64)move.from * pool.stride, (UINT64)move.count * pool.stride);
            at += (uint)ROUND_UP(move.count * pool.stride, 16);
        }
        pool.resource.Transition(commandBuffer, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
        defragScratch.Transition(commandBuffer, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COPY_SOURCE);
        at = 0;
        for (Move& move : moves)
        {
            commandBuffer.cmd->CopyBufferRegion(buffer, (UINT64)move.to * pool.stride, scratch, at, (UINT64)move.count * pool.stride);
            at += (uint)ROUND_UP(move.count * pool.stride, 16);
        }
        pool.resource.Transition(commandBuffer, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COMMON);
        defragScratch.Transition(commandBuffer, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_COMMON);

        for (Move& move : moves)
        {
            MoveRange(allMeshes[move.storageIndex], kind, move.from, move.to);
            rewritten.push_back(move.storageIndex);
            if (kind != POOL_Vertices) // the overrides share their source's other ranges
                for (auto& [overrideIndex, source] : overrideSourceByIndex)
                    if (source == move.storageIndex)
                    {
                        MoveRange(allMeshes[overrideIndex], kind, move.from, move.to);
                        rewritten.push_back(overrideIndex);
                    }
            FreeLater(pool.ranges, move.from, move.count);
        }
#ifdef _DEBUG
        IOs::Log("MeshStorage: defrag moved {} {} ranges ({} KB)", moves.size(), pool.name, bytes / 1024);
#endif
    }

    // The emptiest ray-tracing pool's BLAS are cloned into the other pools' holes, until it is empty
    // and ReleasePendingFrees releases it. A pool holding an OMM array is never emptied: its BLAS
    // point at it.
    void DefragAS(std::vector<uint>& rewritten, CommandBuffer& commandBuffer)
    {
        ZoneScoped;
        std::lock_guard<std::mutex> guard(asPoolLock);
        uint live = 0;
        for (ASPool& pool : asPools)
            live += pool.resource.GetResource() != nullptr;
        if (live < 2)
            return;
        std::set<ID3D12Resource*> keepers;
        for (auto& [storageIndex, mesh] : allMeshes)
            if (mesh.omm.array.address != 0)
                keepers.insert(mesh.omm.array.pool);

        ASPool* emptiest = nullptr;
        uint freeBytes = 0;
        for (ASPool& pool : asPools)
        {
            if (pool.resource.GetResource() == nullptr)
                continue;
            freeBytes += pool.ranges.capacity - pool.ranges.used;
            if (!keepers.contains(pool.resource.GetResource()) && (emptiest == nullptr || pool.ranges.used < emptiest->ranges.used))
                emptiest = &pool;
        }
        if (emptiest == nullptr || emptiest->ranges.used == 0)
            return;
        uint freeElsewhere = freeBytes - (emptiest->ranges.capacity - emptiest->ranges.used);
        if (emptiest->ranges.used > freeElsewhere)
            return;

        // BLAS built by this frame's commits, earlier in this command list, are done before being cloned
        D3D12_RESOURCE_BARRIER uav = {};
        uav.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
        commandBuffer.cmd->ResourceBarrier(1, &uav);

        ID3D12Resource* from = emptiest->resource.GetResource();
        uint bytes = 0;
        uint moves = 0;
        for (auto& [storageIndex, mesh] : allMeshes)
        {
            ASRange* blasses[] = { &mesh.BLAS, &mesh.BLASLow };
            for (ASRange* blas : blasses)
            {
                if (blas->pool != from || bytes + blas->size > defragBudgetBytes)
                    continue;
                ASRange to = {};
                for (ASPool& pool : asPools)
                    if (&pool != emptiest && to.address == 0)
                        to = AllocateASIn(pool, blas->size);
                if (to.address == 0)
                    continue;
                commandBuffer.cmd->CopyRaytracingAccelerationStructure(to.address, blas->address, D3D12_RAYTRACING_ACCELERATION_STRUCTURE_COPY_MODE_CLONE);
                bytes += blas->size;
                moves++;
                FreeLater(*blas);
                *blas = to;
                SetBLASAddresses(mesh);
                rewritten.push_back(storageIndex);
            }
        }
        if (moves == 0)
            return;
        commandBuffer.cmd->ResourceBarrier(1, &uav);
#ifdef _DEBUG
        IOs::Log("MeshStorage: defrag moved {} BLAS ({} KB)", moves, bytes / 1024);
#endif
    }

    Resource scratchBLAS;
    uint maxScratchSizeInBytes = 64 * 1024 * 1024; // RC project peaks at ~2.3 MB; CheckScratch logs the size to set if a project needs more

    std::atomic<uint> scratchPeakThisFrame{ 0 };
    std::atomic<uint> scratchPeakLastFrame{ 0 };
    std::atomic<uint> scratchPeakEver{ 0 };
    std::atomic<uint> scratchBatchesThisFrame{ 0 };
    std::atomic<uint> scratchBatchesLastFrame{ 0 };

    void TrackScratchUsage(UINT64 endOffset)
    {
        uint used = (uint)endOffset;
        uint prev = scratchPeakThisFrame.load(std::memory_order_relaxed);
        while (used > prev && !scratchPeakThisFrame.compare_exchange_weak(prev, used, std::memory_order_relaxed)) {}
        prev = scratchPeakEver.load(std::memory_order_relaxed);
        while (used > prev && !scratchPeakEver.compare_exchange_weak(prev, used, std::memory_order_relaxed)) {}
    }

    void EndFrameScratchStats()
    {
        scratchPeakLastFrame.store(scratchPeakThisFrame.exchange(0, std::memory_order_relaxed), std::memory_order_relaxed);
        scratchBatchesLastFrame.store(scratchBatchesThisFrame.exchange(0, std::memory_order_relaxed), std::memory_order_relaxed);

        uint peak = scratchPeakEver.load(std::memory_order_relaxed);
        if (peak > scratchPeakLogged)
        {
            scratchPeakLogged = peak;
            IOs::Log("BLAS scratch peak {:.2f} MB / {:.2f} MB reserved", peak / (1024.0 * 1024.0), maxScratchSizeInBytes / (1024.0 * 1024.0));
        }
    }
    uint scratchPeakLogged = 0; // renderer thread only
    std::atomic<uint> scratchOverflowLogged{ 0 };

    void CheckScratch(UINT64 endOffset, const char* what)
    {
        TrackScratchUsage(endOffset);

        if (endOffset <= (UINT64)maxScratchSizeInBytes)
            return;

        uint needed = (uint)endOffset;
        uint prev = scratchOverflowLogged.load(std::memory_order_relaxed);
        bool worstSoFar = false;
        while (needed > prev)
        {
            if (scratchOverflowLogged.compare_exchange_weak(prev, needed, std::memory_order_relaxed))
            {
                worstSoFar = true;
                break;
            }
        }
        if (worstSoFar)
        {
            const double toMB = 1.0 / (1024.0 * 1024.0);
            uint suggestedMB = (uint)(((needed + (16u * 1024 * 1024) - 1) / (16u * 1024 * 1024)) * 16);
            IOs::Log("RAYTRACING SCRATCH TOO SMALL : this project needs {:.1f} MB to build its {}, but only {:.1f} MB is reserved."
                     " The build runs anyway and writes past the scratch buffer : expect corrupted geometry then a GPU crash."
                     " FIX : set MeshStorage::maxScratchSizeInBytes in SeeD/src/GPU.h to {} MB and restart.",
                     needed * toMB, what, maxScratchSizeInBytes * toMB, suggestedMB);
        }
        seedAssert(false);
    }

    enum ASKind : uint { AS_BLAS = 0, AS_BLASLow, AS_OMMArray, AS_TLAS, AS_KindCount };
    static const char* ASKindName(uint kind)
    {
        switch (kind)
        {
        case AS_BLAS:     return "BLAS";
        case AS_BLASLow:  return "BLAS low";
        case AS_OMMArray: return "OMM array";
        case AS_TLAS:     return "TLAS";
        default:          return "?";
        }
    }
    struct ASBuild
    {
        uint kind;
        uint index;         // mesh storage index, or the view slot for a TLAS
        uint scratchBytes;  // what this build alone asks of scratchBLAS
        uint scratchEnd;    // where it lands in the shared buffer : batched builds stack, and the
                            // largest value here across all rows IS what maxScratchSizeInBytes must cover
        uint resultBytes;   // the acceleration structure itself
        uint primitives;    // triangles for a BLAS, micromaps for an OMM array, instances for a TLAS
        uint builds;
        uint lastFrame;
    };
    std::unordered_map<uint64_t, ASBuild> asBuilds; // keyed by kind|index, rebuilds update in place
    std::mutex asBuildsLock;
    std::atomic<uint> nextTLASSlot{ 0 };
    // override mesh index -> the source mesh it was cloned from, so the table can name terrain nodes
    // after the asset they displace instead of leaving them as anonymous storage indices.
    std::unordered_map<uint, uint> overrideSourceByIndex;

    uint NextTLASSlot() { return nextTLASSlot.fetch_add(1, std::memory_order_relaxed); }

    void RecordASBuild(uint kind, uint index, UINT64 scratchEnd, UINT64 scratchBytes, UINT64 resultBytes, uint primitives)
    {
        CheckScratch(scratchEnd, ASKindName(kind));

        uint64_t key = ((uint64_t)kind << 32) | index;
        std::lock_guard<std::mutex> lk(asBuildsLock);
        ASBuild& row = asBuilds[key];
        row.kind = kind;
        row.index = index;
        row.scratchBytes = (uint)scratchBytes;
        row.scratchEnd = (uint)scratchEnd;
        row.resultBytes = (uint)resultBytes;
        row.primitives = primitives;
        row.builds++;
        row.lastFrame = gpu.frameNumber;
    }

    std::recursive_mutex lock;

    // Initial capacity (will grow dynamically as needed)
    uint meshesMaxCount = 512;
    uint meshletMaxCount = meshesMaxCount * 256;
    uint meshletVertexMaxCount = meshletMaxCount * HLSL::max_vertices;
    uint meshletTrianglesMaxCount = meshletMaxCount * HLSL::max_triangles * 2;
    // initial size only, both grow on demand (EnsureBufferCapacity): a quarter of what they used to
    // start at (~32 MB each)
    uint vertexMaxCount = (uint)(meshletVertexMaxCount / 1.5f * 0.25f);
    uint indexMaxCount = (uint)(meshletTrianglesMaxCount * 0.25f);

    // Current allocated sizes (may exceed initial max counts)
    uint meshesAllocatedCount = 0;
    uint meshletsAllocatedCount = 0;
    uint meshletVerticesAllocatedCount = 0;
    uint meshletTrianglesAllocatedCount = 0;
    uint verticesAllocatedCount = 0;
    uint indicesAllocatedCount = 0;

    static constexpr float GROWTH_FACTOR = 1.5f;

    uint meshTransformsAllocatedCount = 0;
    Resource meshTransforms;        // BLASTransform per storage index, read by the BLAS builds only

    void On()
    {
        meshes.CreateBuffer<HLSL::Mesh>(meshesMaxCount, "meshes");
        meshesAllocatedCount = meshesMaxCount;
        meshlets.CreateBuffer<HLSL::Meshlet>(meshletMaxCount, "meshlets");
        meshletsAllocatedCount = meshletMaxCount;
        meshletVertices.CreateBuffer<unsigned int>(meshletVertexMaxCount, "meshlet vertices");
        meshletVerticesAllocatedCount = meshletVertexMaxCount;
        meshletTriangles.CreateBuffer<unsigned char>(meshletTrianglesMaxCount, "meshlet triangles");
        meshletTrianglesAllocatedCount = meshletTrianglesMaxCount;
        vertices.CreateBuffer<VertexPacked>(vertexMaxCount, "vertices");
        verticesAllocatedCount = vertexMaxCount;
        indices.CreateBuffer<unsigned int>(indexMaxCount, "indices");
        indicesAllocatedCount = indexMaxCount;
        meshTransforms.CreateBuffer<BLASTransform>(meshesMaxCount, "mesh transforms");
        meshTransformsAllocatedCount = meshesMaxCount;
    }

    void Off()
    {
        allMeshes.clear();
        overrideFreeListBySource.clear();
        overrideSourceByIndex.clear();
        asPools.clear();
        pendingFrees.clear();
        RangeAllocator* pools[] = { &meshSlots, &meshletRanges, &meshletVertexRanges, &meshletTriangleRanges, &vertexRanges, &indexRanges };
        for (RangeAllocator* ranges : pools)
            ranges->Clear();
    }

    // The AS build scratch, created by the first BLAS/TLAS build: never allocated when nothing is
    // raytraced (non-RT GPU, albedo fallback)
    std::mutex scratchLock;
    void EnsureScratch()
    {
        std::lock_guard<std::mutex> guard(scratchLock);
        if (scratchBLAS.GetResource() == nullptr)
            scratchBLAS.CreateBuffer(maxScratchSizeInBytes, 4, false, "RayTracingScratch", D3D12_RESOURCE_STATE_COMMON);
    }

    void EnsureBufferCapacity(Resource& resource, uint& allocatedCount, uint requiredCount, uint elementStride, const String& bufferName, CommandBuffer& commandBuffer)
    {
        ZoneScoped;

        if (allocatedCount < requiredCount)
            ResizeBuffer(resource, allocatedCount, (uint)ceil(requiredCount * GROWTH_FACTOR), elementStride, bufferName, commandBuffer);
    }

    // A new buffer of newCount elements holding the old one's first elements; the old one is
    // released once the frames in flight are done with it.
    void ResizeBuffer(Resource& resource, uint& allocatedCount, uint newCount, uint elementStride, const String& bufferName, CommandBuffer& commandBuffer)
    {
        ZoneScoped;
        uint keptBytes = std::min(allocatedCount, newCount) * elementStride;
        IOs::Log("Resizing {} buffer from {} to {} elements ({} MB -> {} MB)",
                 bufferName.c_str(), allocatedCount, newCount,
                 allocatedCount * elementStride / (1024 * 1024), newCount * elementStride / (1024 * 1024));

        Resource oldResource = std::move(resource);
        resource.CreateBuffer(newCount * elementStride, elementStride, false, bufferName);
        if (oldResource.GetResource() != nullptr && keptBytes > 0)
        {
            oldResource.Transition(commandBuffer, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_SOURCE);
            resource.Transition(commandBuffer, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_DEST);
            commandBuffer.cmd->CopyBufferRegion(resource.GetResource(), 0, oldResource.GetResource(), 0, keptBytes);
            resource.Transition(commandBuffer, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COMMON);
        }
        allocatedCount = newCount;
    }

    // One mesh read and laid out by a loading worker, waiting for Commit. The staging buffer holds,
    // in this order: the HLSL::Mesh and the BLASTransform (written by Commit, once the offsets are
    // known), the vertices, then per LOD the meshlets (rebased by Commit), meshlet vertices,
    // meshlet triangles and indices.
    struct PreparedMesh
    {
        MeshData data;
        OMMData omm;
        bool hasOMM = false;
        uint reloadIndex = ~0u;             // the slot of the mesh it replaces (re-import)
        UploadBufferPool::Buffer staging;   // retired when the mesh is destroyed, after its copies are recorded
        ~PreparedMesh() { gpu.uploadBufferPool.Retire(staging, gpu.frameNumber); }
        uint meshletVertexBase[4] = {};     // where each LOD lands in the meshlet pools (Place)
        uint meshletTriangleBase[4] = {};
    };

    static constexpr uint stagingMeshOffset = 0;
    static constexpr uint stagingTransformOffset = (uint)ROUND_UP(sizeof(HLSL::Mesh), 16);
    static constexpr uint stagingVerticesOffset = stagingTransformOffset + (uint)ROUND_UP(sizeof(BLASTransform), 16);

    template<typename T>
    static uint StagingBytes(const std::vector<T>& v) { return (uint)ROUND_UP(v.size() * sizeof(T), 16); }

    // Loading worker, once prepared.data (and omm) are read: lays the mesh out in its staging
    // buffer. No MeshStorage state is touched.
    static void Prepare(PreparedMesh& prepared)
    {
        ZoneScoped;
        MeshData& data = prepared.data;

        uint bytes = stagingVerticesOffset + StagingBytes(data.vertices);
        for (auto& lod : data.LODs)
            bytes += StagingBytes(lod.meshlets) + StagingBytes(lod.meshlet_vertices) + StagingBytes(lod.meshlet_triangles) + StagingBytes(lod.indices);
        prepared.staging = gpu.uploadBufferPool.Acquire(bytes);

        uint8_t* out = prepared.staging.mapped + stagingVerticesOffset;
        auto put = [&out](auto& v)
        {
            memcpy(out, v.data(), v.size() * sizeof(v[0]));
            out += StagingBytes(v);
        };
        put(data.vertices);
        for (auto& lod : data.LODs)
        {
            out += StagingBytes(lod.meshlets); // rebased and written by Commit
            put(lod.meshlet_vertices);
            put(lod.meshlet_triangles);
            put(lod.indices);
        }
    }

    // Frame thread: places every prepared mesh in the pools and records its copies and its BLAS
    // builds, as one batch: the pools grow once, the BLAS builds stack in the scratch buffer.
    // Returns the storage index of each mesh, in order.
    std::vector<uint> Commit(std::vector<PreparedMesh*>& batch, CommandBuffer& commandBuffer)
    {
        ZoneScoped;
        std::vector<uint> storageIndices;
        if (batch.empty())
            return storageIndices;
        std::lock_guard<std::recursive_mutex> guard(lock);

        std::vector<Mesh*> placed;
        for (PreparedMesh* prepared : batch)
            placed.push_back(&Place(*prepared));

        EnsureBufferCapacity(meshes, meshesAllocatedCount, meshSlots.end, sizeof(HLSL::Mesh), "meshes", commandBuffer);
        EnsureBufferCapacity(meshTransforms, meshTransformsAllocatedCount, meshSlots.end, sizeof(BLASTransform), "mesh transforms", commandBuffer);
        EnsureBufferCapacity(vertices, verticesAllocatedCount, vertexRanges.end, sizeof(VertexPacked), "vertices", commandBuffer);
        EnsureBufferCapacity(meshlets, meshletsAllocatedCount, meshletRanges.end, sizeof(HLSL::Meshlet), "meshlets", commandBuffer);
        EnsureBufferCapacity(meshletVertices, meshletVerticesAllocatedCount, meshletVertexRanges.end, sizeof(unsigned int), "meshlet vertices", commandBuffer);
        EnsureBufferCapacity(meshletTriangles, meshletTrianglesAllocatedCount, meshletTriangleRanges.end, sizeof(unsigned char), "meshlet triangles", commandBuffer);
        EnsureBufferCapacity(indices, indicesAllocatedCount, indexRanges.end, sizeof(unsigned int), "indices", commandBuffer);

        for (uint i = 0; i < batch.size(); i++)
            RecordCopies(*batch[i], *placed[i], commandBuffer);

        Resource* copied[] = { &meshTransforms, &vertices, &meshlets, &meshletVertices, &meshletTriangles, &indices };
        for (Resource* resource : copied)
            resource->Transition(commandBuffer, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COMMON);

        if (gpu.features.raytracing)
        {
            BeginBLASBuilds(commandBuffer);
            UINT64 scratchOffset = 0;
            for (uint i = 0; i < batch.size(); i++)
                LoadBLAS(*placed[i], commandBuffer, batch[i]->hasOMM ? &batch[i]->omm : nullptr, scratchOffset);
            EndBLASBuilds(commandBuffer);
        }

        // the entries last: they carry the BLAS addresses
        for (uint i = 0; i < batch.size(); i++)
        {
            Mesh& mesh = *placed[i];
            SetBLASAddresses(mesh);
            memcpy(batch[i]->staging.mapped + stagingMeshOffset, (HLSL::Mesh*)&mesh, sizeof(HLSL::Mesh));
            commandBuffer.cmd->CopyBufferRegion(meshes.GetResource(), (UINT64)mesh.storageIndex * sizeof(HLSL::Mesh), batch[i]->staging.Get(), stagingMeshOffset, sizeof(HLSL::Mesh));
        }
        meshes.Transition(commandBuffer, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COMMON);

        for (Mesh* mesh : placed)
            storageIndices.push_back(mesh->storageIndex);
        return storageIndices;
    }

    // Claims the mesh's ranges in every pool and fills its Mesh entry (caller holds the lock).
    Mesh& Place(PreparedMesh& prepared)
    {
        ZoneScoped;
        MeshData& data = prepared.data;
        uint storageIndex = SlotFor(prepared.reloadIndex);
        Mesh& mesh = allMeshes[storageIndex];
        mesh.aabbMin = data.aabbMin;
        mesh.aabbExtent = data.aabbExtent;
        mesh.lodCount = (uint)min((int)data.LODs.size(), 4);
        mesh.storageIndex = storageIndex;
        mesh.vertexCount = (uint)data.vertices.size();
        mesh.vertexOffset = vertexRanges.Allocate(mesh.vertexCount);

        // High RT BLAS from LOD1 unless an OMM gets linked (same condition as LoadBLAS: the micromap
        // is indexed by LOD0 triangles). Uploaded with the mesh so GetRTSurfaceData can match it.
        bool linksOMM = prepared.hasOMM && prepared.omm.IsValid() && gpu.features.raytracingTier12;
        mesh.rtHighLod = (mesh.lodCount > 1 && !linksOMM) ? 1 : 0;
        mesh.rtPad0 = 0;

        // one range per pool for all LODs, laid out LOD after LOD
        uint meshletCount = 0, indexCount = 0;
        mesh.meshletVertexCount = mesh.meshletTriangleCount = 0;
        for (uint i = 0; i < mesh.lodCount; i++)
        {
            meshletCount += (uint)data.LODs[i].meshlets.size();
            indexCount += (uint)data.LODs[i].indices.size();
            mesh.meshletVertexCount += (uint)data.LODs[i].meshlet_vertices.size();
            mesh.meshletTriangleCount += (uint)data.LODs[i].meshlet_triangles.size();
        }
        uint meshletOffset = meshletRanges.Allocate(meshletCount);
        uint indexOffset = indexRanges.Allocate(indexCount);
        mesh.meshletVertexOffset = meshletVertexRanges.Allocate(mesh.meshletVertexCount);
        mesh.meshletTriangleOffset = meshletTriangleRanges.Allocate(mesh.meshletTriangleCount);

        // the meshlets' offsets are LOD-relative in the file, mesh-relative here
        uint meshletVertexStart = 0, meshletTriangleStart = 0;
        for (int i = 0; i < 4; i++) mesh.LODs[i] = {}; // unused LODs -> meshletCount 0 (culling fallback relies on this)
        for (uint i = 0; i < mesh.lodCount; i++)
        {
            auto& lod = data.LODs[i];
            mesh.LODs[i].meshletCount = (uint)lod.meshlets.size();
            mesh.LODs[i].meshletOffset = meshletOffset;
            mesh.LODs[i].indexCount = (uint)lod.indices.size();
            mesh.LODs[i].indexOffset = indexOffset;
            prepared.meshletVertexBase[i] = mesh.meshletVertexOffset + meshletVertexStart;
            prepared.meshletTriangleBase[i] = mesh.meshletTriangleOffset + meshletTriangleStart;
            for (auto& meshlet : lod.meshlets)
            {
                meshlet.triangleOffset += meshletTriangleStart;
                meshlet.vertexOffset += meshletVertexStart;
            }
            meshletOffset += (uint)lod.meshlets.size();
            meshletVertexStart += (uint)lod.meshlet_vertices.size();
            meshletTriangleStart += (uint)lod.meshlet_triangles.size();
            indexOffset += (uint)lod.indices.size();
        }
        return mesh;
    }

    // Writes what only Commit knows into the staging buffer, then copies each section to its pool.
    void RecordCopies(PreparedMesh& prepared, Mesh& mesh, CommandBuffer& commandBuffer)
    {
        ZoneScoped;
        MeshData& data = prepared.data;
        uint8_t* mapped = prepared.staging.mapped;
        ID3D12Resource* source = prepared.staging.Get();

        //objectPos = diag(halfExtent) * q + center, q in [-1,1].
        float hx = (float)data.aabbExtent.x * 0.5f, hy = (float)data.aabbExtent.y * 0.5f, hz = (float)data.aabbExtent.z * 0.5f;
        BLASTransform xf = {};
        xf.m[0] = hx;  xf.m[3]  = (float)data.aabbMin.x + hx;
        xf.m[5] = hy;  xf.m[7]  = (float)data.aabbMin.y + hy;
        xf.m[10] = hz; xf.m[11] = (float)data.aabbMin.z + hz;
        memcpy(mapped + stagingTransformOffset, &xf, sizeof(xf));

        auto copy = [&](Resource& pool, uint64_t elementIndex, uint64_t elementSize, uint stagingOffset, uint64_t bytes)
        {
            if (bytes > 0)
                commandBuffer.cmd->CopyBufferRegion(pool.GetResource(), elementIndex * elementSize, source, stagingOffset, bytes);
        };
        copy(meshTransforms, mesh.storageIndex, sizeof(BLASTransform), stagingTransformOffset, sizeof(BLASTransform));
        copy(vertices, mesh.vertexOffset, sizeof(VertexPacked), stagingVerticesOffset, data.vertices.size() * sizeof(VertexPacked));

        uint offset = stagingVerticesOffset + StagingBytes(data.vertices);
        for (uint i = 0; i < mesh.lodCount; i++)
        {
            auto& lod = data.LODs[i];
            memcpy(mapped + offset, lod.meshlets.data(), lod.meshlets.size() * sizeof(Meshlet));
            copy(meshlets, mesh.LODs[i].meshletOffset, sizeof(HLSL::Meshlet), offset, lod.meshlets.size() * sizeof(Meshlet));
            offset += StagingBytes(lod.meshlets);
            copy(meshletVertices, prepared.meshletVertexBase[i], sizeof(unsigned int), offset, lod.meshlet_vertices.size() * sizeof(unsigned int));
            offset += StagingBytes(lod.meshlet_vertices);
            copy(meshletTriangles, prepared.meshletTriangleBase[i], 1, offset, lod.meshlet_triangles.size());
            offset += StagingBytes(lod.meshlet_triangles);
            copy(indices, mesh.LODs[i].indexOffset, sizeof(unsigned int), offset, lod.indices.size() * sizeof(unsigned int));
            offset += StagingBytes(lod.indices);
        }
    }

    // BLAS builds read the geometry pools: they bracket every batch of LoadBLAS / BuildBLAS.
    // EndBLASBuilds also waits for the builds themselves (scratch reuse, results read by the TLAS).
    void BeginBLASBuilds(CommandBuffer& commandBuffer)
    {
        EnsureScratch();
        Resource* read[] = { &vertices, &indices, &meshTransforms };
        for (Resource* resource : read)
            resource->Transition(commandBuffer, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    }

    void EndBLASBuilds(CommandBuffer& commandBuffer)
    {
        Resource* read[] = { &vertices, &indices, &meshTransforms };
        for (Resource* resource : read)
            resource->Transition(commandBuffer, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COMMON);
        D3D12_RESOURCE_BARRIER all = {};
        all.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
        all.UAV.pResource = nullptr;
        commandBuffer.cmd->ResourceBarrier(1, &all);
    }

    // Where the next build lands in the scratch buffer. Builds stack until it is full, then wait for
    // the ones before and start over.
    UINT64 ClaimScratch(UINT64& scratchOffset, UINT64 bytes, CommandBuffer& commandBuffer)
    {
        if (scratchOffset != 0 && scratchOffset + bytes > (UINT64)maxScratchSizeInBytes)
        {
            D3D12_RESOURCE_BARRIER scratchBarrier = {};
            scratchBarrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
            scratchBarrier.UAV.pResource = scratchBLAS.GetResource();
            commandBuffer.cmd->ResourceBarrier(1, &scratchBarrier);

            scratchOffset = 0;
            scratchBatchesThisFrame.fetch_add(1, std::memory_order_relaxed);
        }
        UINT64 at = scratchOffset;
        scratchOffset += bytes;
        return at;
    }

    // The entry's copy of where its BLAS live; a single-LOD mesh has no low BLAS and uses the high one.
    static void SetBLASAddresses(Mesh& mesh)
    {
        mesh.rayTracingBLAS = mesh.BLAS.address;
        mesh.rayTracingBLASLow = mesh.BLASLow.address != 0 ? mesh.BLASLow.address : mesh.BLAS.address;
    }

    // A mesh's OMM array (if any), BLAS and BLASLow, inside a BeginBLASBuilds / EndBLASBuilds batch.
    void LoadBLAS(Mesh& mesh, CommandBuffer& commandBuffer, const OMMData* omm, UINT64& scratchOffset)
    {
        ZoneScoped;
        if (!gpu.features.raytracing)
            return; // no BLAS on a non-RT GPU: Mesh::BLAS stays empty (instance BLAS VAs are 0)

        if (omm != nullptr && omm->IsValid() && gpu.features.raytracingTier12)
        {
            ZoneScopedN("OMM");
            BuildOMMArray(*omm, mesh, scratchOffset, commandBuffer);

            D3D12_RESOURCE_BARRIER uavBarrier = {}; // the BLAS below reads the array
            uavBarrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
            uavBarrier.UAV.pResource = nullptr;
            commandBuffer.cmd->ResourceBarrier(1, &uavBarrier);
        }

        BuildBLAS(mesh, mesh.rtHighLod, mesh.BLAS, scratchOffset, commandBuffer);
        if (mesh.lodCount > 1)
            BuildBLAS(mesh, mesh.lodCount - 1, mesh.BLASLow, scratchOffset, commandBuffer);
    }

    void BuildOMMArray(const OMMData& ommData, Mesh& mesh, UINT64& scratchOffset, CommandBuffer& commandBuffer)
    {
        ZoneScoped;

        mesh.omm.textureHash = ommData.textureHash;
        mesh.omm.indexFormat = ommData.indexFormat;

        // one buffer for the two build inputs: [raw opacity bits][per-OMM descs].
        Resource inputs;
        uint descsOffset = (uint)ROUND_UP(ommData.arrayData.size(), D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);
        uint descsSize = (uint)(ommData.descs.size() * sizeof(D3D12_RAYTRACING_OPACITY_MICROMAP_DESC));
        inputs.CreateBuffer(descsOffset + descsSize, 1, false, "OMMInputs", D3D12_RESOURCE_STATE_COPY_DEST);
        inputs.UploadElements((void*)ommData.arrayData.data(), (uint)ommData.arrayData.size(), 0, commandBuffer);
        inputs.UploadElements((void*)ommData.descs.data(), descsSize, descsOffset, commandBuffer);
        inputs.Transition(commandBuffer, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);

        // a single triangle is one 16 bit index: a raw view needs 4 bytes, an empty one removes the device
        mesh.omm.indices.CreateBuffer((uint)ROUND_UP(ommData.indices.size(), 4), 1, false, "OMMIndices", D3D12_RESOURCE_STATE_COPY_DEST);
        mesh.omm.indices.UploadElements((void*)ommData.indices.data(), (uint)ommData.indices.size(), 0, commandBuffer);
        mesh.omm.indices.Transition(commandBuffer, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);

        D3D12_RAYTRACING_OPACITY_MICROMAP_ARRAY_DESC arrayDesc = {};
        arrayDesc.NumOmmHistogramEntries = (uint)ommData.histogram.size();
        arrayDesc.pOmmHistogram = ommData.histogram.data();
        arrayDesc.InputBuffer = inputs.GetResource()->GetGPUVirtualAddress();
        arrayDesc.PerOmmDescs.StartAddress = inputs.GetResource()->GetGPUVirtualAddress() + descsOffset;
        arrayDesc.PerOmmDescs.StrideInBytes = sizeof(D3D12_RAYTRACING_OPACITY_MICROMAP_DESC);

        D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS inputsDesc = {};
        inputsDesc.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_OPACITY_MICROMAP_ARRAY;
        inputsDesc.Flags = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
        inputsDesc.NumDescs = 1;
        inputsDesc.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
        inputsDesc.pOpacityMicromapArrayDesc = &arrayDesc;

        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO info = {};
        gpu.device->GetRaytracingAccelerationStructurePrebuildInfo(&inputsDesc, &info);
        if (info.ScratchDataSizeInBytes <= 0 || info.ResultDataMaxSizeInBytes <= 0)
        {
            IOs::Log("Raytracing OMM array Creation Error");
        }
        UINT64 ommScratchSize = ROUND_UP(info.ScratchDataSizeInBytes, D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);
        UINT64 ommResultSize = ROUND_UP(info.ResultDataMaxSizeInBytes, D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);
        UINT64 scratchAt = ClaimScratch(scratchOffset, ommScratchSize, commandBuffer);
        RecordASBuild(AS_OMMArray, mesh.storageIndex, scratchAt + ommScratchSize, ommScratchSize, ommResultSize, (uint)ommData.descs.size());

        mesh.omm.array = AllocateAS((uint)ommResultSize);

        D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC buildDesc;
        buildDesc.Inputs = inputsDesc;
        buildDesc.DestAccelerationStructureData = mesh.omm.array.address;
        buildDesc.ScratchAccelerationStructureData = scratchBLAS.GetResource()->GetGPUVirtualAddress() + scratchAt;
        buildDesc.SourceAccelerationStructureData = 0;

        commandBuffer.cmd->BuildRaytracingAccelerationStructure(&buildDesc, 0, nullptr);
    }

    // Inside a BeginBLASBuilds / EndBLASBuilds batch. A BLAS that already has memory is rebuilt in
    // place (stable VA, the TLAS instances keep pointing at it).
    void BuildBLAS(Mesh& mesh, uint lodIndex, ASRange& blas, UINT64& scratchOffset, CommandBuffer& commandBuffer)
    {
        ZoneScoped;
        if (!gpu.features.raytracing)
            return;
        seedAssert(mesh.LODs[lodIndex].indexCount > 0);

        bool isOpaque = false;
        // Position is the SNORM16 packedPos at offset 0 of VertexPacked; the per-mesh Transform3x4
        // below dequantizes it (q in [-1,1]) back to object space during the build.
        D3D12_RAYTRACING_GEOMETRY_TRIANGLES_DESC triangles = {};
        triangles.VertexBuffer.StartAddress = vertices.GetResource()->GetGPUVirtualAddress() + (UINT64)mesh.vertexOffset * vertices.stride;
        triangles.VertexBuffer.StrideInBytes = vertices.stride;
        triangles.VertexCount = mesh.vertexCount;
        triangles.VertexFormat = DXGI_FORMAT_R16G16B16A16_SNORM;
        triangles.IndexBuffer = indices.GetResource()->GetGPUVirtualAddress() + mesh.LODs[lodIndex].indexOffset * indices.stride;
        triangles.IndexFormat = DXGI_FORMAT_R32_UINT;
        triangles.IndexCount = mesh.LODs[lodIndex].indexCount;
        triangles.Transform3x4 = meshTransforms.GetResource()->GetGPUVirtualAddress() + (UINT64)mesh.storageIndex * sizeof(BLASTransform);

        // With an OMM array linked, the RT cores resolve known-opaque/transparent micro-triangles
        // in hardware and only invoke any-hit for the unknown border ones. Geometry stays
        // non-opaque so those unknowns still alpha-test. ALLOW_DISABLE_OMMS enables the
        // per-instance DISABLE_OMMS fallback culling.hlsl applies on material mismatch.
        D3D12_RAYTRACING_GEOMETRY_OMM_LINKAGE_DESC ommLinkage = {};
        D3D12_RAYTRACING_GEOMETRY_DESC descriptor = {};
        descriptor.Flags = isOpaque ? D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE : D3D12_RAYTRACING_GEOMETRY_FLAG_NONE;
        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAGS buildFlags = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
        if (lodIndex == 0 && mesh.omm.IsValid())
        {
            ommLinkage.OpacityMicromapIndexBuffer.StartAddress = mesh.omm.indices.GetResource()->GetGPUVirtualAddress();
            ommLinkage.OpacityMicromapIndexBuffer.StrideInBytes = mesh.omm.indexFormat == DXGI_FORMAT_R16_UINT ? 2 : 4;
            ommLinkage.OpacityMicromapIndexFormat = mesh.omm.indexFormat;
            ommLinkage.OpacityMicromapBaseLocation = 0;
            ommLinkage.OpacityMicromapArray = mesh.omm.array.address;
            descriptor.Type = D3D12_RAYTRACING_GEOMETRY_TYPE_OMM_TRIANGLES;
            descriptor.OmmTriangles.pTriangles = &triangles;
            descriptor.OmmTriangles.pOmmLinkage = &ommLinkage;
            buildFlags |= D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_ALLOW_DISABLE_OMMS;
        }
        else
        {
            descriptor.Type = D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;
            descriptor.Triangles = triangles;
        }

        D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS prebuildDesc;
        prebuildDesc.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
        prebuildDesc.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
        prebuildDesc.NumDescs = 1;
        prebuildDesc.pGeometryDescs = &descriptor;
        prebuildDesc.Flags = buildFlags;

        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO info = {};
        {
            ZoneScopedN("PrebuildInfo");
            gpu.device->GetRaytracingAccelerationStructurePrebuildInfo(&prebuildDesc, &info);
        }

        if (info.ScratchDataSizeInBytes <= 0 || info.ResultDataMaxSizeInBytes <= 0)// || info.UpdateScratchDataSizeInBytes <= 0)
        {
            IOs::Log("Raytracing BLAS Creation Error");
        }
        // Buffer sizes need to be 256-byte-aligned
        UINT64 scratchSizeInBytes = ROUND_UP(info.ScratchDataSizeInBytes, D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);
        UINT64 resultSizeInBytes = ROUND_UP(info.ResultDataMaxSizeInBytes, D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);

        UINT64 scratchAt = ClaimScratch(scratchOffset, scratchSizeInBytes, commandBuffer);
        {
            ZoneScopedN("RecordASBuild");
            RecordASBuild(lodIndex == 0 ? AS_BLAS : AS_BLASLow, mesh.storageIndex,
                          scratchAt + scratchSizeInBytes, scratchSizeInBytes, resultSizeInBytes,
                          mesh.LODs[lodIndex].indexCount / 3);
        }

        if (blas.address == 0)
            blas = AllocateAS((uint)resultSizeInBytes);

        D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC buildDesc;
        buildDesc.Inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
        buildDesc.Inputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
        buildDesc.Inputs.NumDescs = 1;
        buildDesc.Inputs.pGeometryDescs = &descriptor;
        buildDesc.DestAccelerationStructureData = blas.address;
        buildDesc.ScratchAccelerationStructureData = scratchBLAS.GetResource()->GetGPUVirtualAddress() + scratchAt;
        buildDesc.SourceAccelerationStructureData = 0;
        buildDesc.Inputs.Flags = buildFlags;

        {
            ZoneScopedN("BuildRaytracingAccelerationStructure");
            commandBuffer.cmd->BuildRaytracingAccelerationStructure(&buildDesc, 0, nullptr);
        }
    }

    // aabbMin/aabbExtent are the override's own encode domain for its SNORM16 positions -- callers
    // needing only some axes overridden (e.g. terrain: X/Z copied from source, only Y is real) pass
    // the source's own values through for the rest. Generic across future override drivers (terrain
    // displacement today, skinning later -- a skinned pose's AABB can differ from the rest pose's on
    // any axis, not just Y).
    uint CreateMeshOverride(Mesh& source, float3 aabbMin, float3 aabbExtent, CommandBuffer& commandBuffer)
    {
        ZoneScoped;
        lock.lock();

        uint overrideIndex;
        auto& freeList = overrideFreeListBySource[source.storageIndex];
        bool recycled = !freeList.empty();
        uint vertexOffset;
        if (recycled)
        {
            overrideIndex = freeList.back();
            freeList.pop_back();
            vertexOffset = allMeshes[overrideIndex].vertexOffset; // already sized for this source's vertexCount
        }
        else
        {
            overrideIndex = meshSlots.Allocate(1);
            EnsureBufferCapacity(meshes, meshesAllocatedCount, meshSlots.end, sizeof(HLSL::Mesh), "meshes", commandBuffer);
            EnsureBufferCapacity(meshTransforms, meshTransformsAllocatedCount, meshSlots.end, sizeof(BLASTransform), "mesh transforms", commandBuffer);

            vertexOffset = vertexRanges.Allocate(source.vertexCount);
            EnsureBufferCapacity(vertices, verticesAllocatedCount, vertexRanges.end, sizeof(VertexPacked), "vertices", commandBuffer);
        }

        overrideSourceByIndex[overrideIndex] = source.storageIndex;

        Mesh& ov = allMeshes[overrideIndex];
        (HLSL::Mesh&)ov = (HLSL::Mesh&)source; // copy of original buffers indices/offsets
        ov.vertexOffset = vertexOffset;
        ov.storageIndex = overrideIndex;
        ov.aabbMin.x = aabbMin.x;
        ov.aabbMin.y = aabbMin.y;
        ov.aabbMin.z = aabbMin.z;
        // avoid a truly-zero extent on any axis (degenerate SNORM16 decode)
        ov.aabbExtent.x = std::max((float)aabbExtent.x, 1e-4f);
        ov.aabbExtent.y = std::max((float)aabbExtent.y, 1e-4f);
        ov.aabbExtent.z = std::max((float)aabbExtent.z, 1e-4f);
        ov.aabbMin.w = 1.0f;

        float hx = ov.aabbExtent.x * 0.5f, hy = ov.aabbExtent.y * 0.5f, hz = ov.aabbExtent.z * 0.5f;
        BLASTransform xf = {};
        xf.m[0] = hx;  xf.m[3]  = ov.aabbMin.x + hx;
        xf.m[5] = hy;  xf.m[7]  = ov.aabbMin.y + hy;
        xf.m[10] = hz; xf.m[11] = ov.aabbMin.z + hz;
        meshTransforms.UploadElements(&xf, 1, overrideIndex, commandBuffer);
        meshTransforms.Transition(commandBuffer, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COMMON);

        if (!recycled && gpu.features.raytracing)
        {
            BeginBLASBuilds(commandBuffer);
            UINT64 scratchOffset = 0;
            LoadBLAS(ov, commandBuffer, nullptr, scratchOffset);
            EndBLASBuilds(commandBuffer);
        }

        // the entry last: it carries the BLAS addresses (the source's were copied in above)
        SetBLASAddresses(ov);
        meshes.UploadElements(&(HLSL::Mesh&)ov, 1, overrideIndex, commandBuffer);
        meshes.Transition(commandBuffer, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COMMON);

        lock.unlock();
        return overrideIndex;
    }

    // Returns an override slot to its source's free list for reuse by a future
    // CreateMeshOverride of the SAME source mesh (matching vertexCount). Does not release any GPU
    // resource -- the vertex range, mesh-buffer slot, and BLAS/BLASLow buffers stay allocated so
    // a future reuse needs no GPU allocation at all, only a metadata rewrite + re-bake.
    void FreeMeshOverride(uint overrideMeshIndex, uint sourceMeshIndex)
    {
        ZoneScoped;
        lock.lock();
        overrideFreeListBySource[sourceMeshIndex].push_back(overrideMeshIndex);
        lock.unlock();
    }
};

// The loaded objects of one asset type, by storage index (AssetCatalog::Asset::storageIndex). An
// unordered_map: an element never moves, so a T& handed out stays valid until Release.
template <class T>
struct AssetStore
{
    std::unordered_map<uint, T> items;
    uint nextIndex = 0;

    // A fresh slot (a texture, a first shader load).
    T& Claim(uint& outIndex)
    {
        outIndex = nextIndex++;
        return items[outIndex];
    }
    T* Find(uint index)
    {
        auto it = items.find(index);
        return it == items.end() ? nullptr : &it->second;
    }
    void Release(uint index)
    {
        auto it = items.find(index);
        if (it == items.end())
            return;
        it->second.Release();
        items.erase(it);
    }
    void Clear()
    {
        for (auto& kv : items)
            kv.second.Release();
        items.clear();
    }
};
