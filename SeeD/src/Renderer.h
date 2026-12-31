#pragma once

#include "Shaders/structs.hlsl"

namespace Components
{
    struct RenderSettingsVolume : ComponentBase<RenderSettingsVolume>
    {
        uint  shape = 2;             // Box: OBB from the Transform. Global: unbound @enum(Box, Sphere, Global)
        float radius = 10.0f;        // sphere radius @drag(0.1, 0, 100000) @showIf(shape==1)
        float blendDistance = 5.0f;  // outward falloff band in world units @drag(0.1, 0, 100000) @showIf(shape!=2)
        float priority = 0.0f;       // higher = applied last = wins on overlap @drag(0.1)
        // Every member after `overrides` can be overridden: its bit in `overrides` is its index after
        // `overrides` in the reflected member list (declaration order, see RenderSettingsOverrideBit).
        // The order below keeps the bits of files saved with the old hand-written enum: add new
        // settings at the END. 31 of the 32 bits are used.
        uint  overrides = 0; // @overrides
        // local fog (froxels), coefficients in 1/m at density 1 (fogAnisotropy/fogHeight/fogDensity are further down)
        // @group(Fog)
        float3 fogScattering = float3(0.002f, 0.002f, 0.002f); // 1/m @drag(0.0001, 0, 1) @format(%.6f)
        float3 fogAbsorption = float3(0.0f, 0.0f, 0.0f); // 1/m @drag(0.0001, 0, 1) @format(%.6f)
        float specialNear = 0.25f;   // view distance (m) of the first froxel slice @range(0.1, 1) @log @format(%.6f)
        float heightFalloff = 0.02f; // 1/m above fogHeight @range(0, 0.2) @log @format(%.6f)
        float noiseFrequency = 0.2f; // @range(0.001, 2) @log @format(%.6f)
        float noiseThresholdLow = 0.5f; // @range(0, 1) @format(%.6f)
        float noiseThresholdHigh = 0.6f; // @range(0, 1) @format(%.6f)
        float animationSpeed = 0.00000002f; // @range(0, 0.0001) @log @format(%.6f)
        // exposure / tonemapping @group(Exposition)
        float expoMul = 1.0f; // @range(0, 16) @format(%.6f)
        float expoAdd = 0.0f; // @range(-1, 1) @format(%.6f)
        float P = 1.0f; // Gran Turismo curve @range(0, 2) @format(%.6f) @showIf(tonemapper==1)
        float a = 1.0f; // Gran Turismo curve @range(0, 2) @format(%.6f) @showIf(tonemapper==1)
        float m = 0.22f; // Gran Turismo curve @range(0, 2) @format(%.6f) @showIf(tonemapper==1)
        float l = 0.4f; // Gran Turismo curve @range(0, 2) @format(%.6f) @showIf(tonemapper==1)
        float c = 1.33f; // Gran Turismo curve @range(0, 3) @format(%.6f) @showIf(tonemapper==1)
        float b = 0.0f; // Gran Turismo curve @range(0, 1) @format(%.6f) @showIf(tonemapper==1)
        uint  tonemapper = 3;        // HLSL::Tonemapper*, not blended: the strongest-weighted volume wins @enum(None (clamp), Gran Turismo, ACES (Narkowicz), AgX, AgX Punchy, Khronos PBR Neutral)
        // @group(Sky Atmosphere)
        // sky atmosphere (Hillaire 2020); lengths in km, coefficients in 1/km. Fitted to Blender 5.2's
        // default sky (Multiple Scattering, air/aerosol/ozone density 1): sun transmittance within 0.2%,
        // sky shape within ~5%. Hillaire's Earth values had a much clearer atmosphere (Mie 0.004, grey)
        float  planetRadius = 6360.0f; // km @range(100, 100000) @log @format(%.6f)
        float  atmosphereHeight = 100.0f; // km @range(1, 1000) @log @format(%.6f)
        float3 rayleighScattering = float3(0.005802f, 0.013558f, 0.0309f); // 1/km @drag(0.0001, 0, 1) @format(%.6f)
        float  rayleighScaleHeight = 8.0f; // km @range(0.1, 100) @log @format(%.6f)
        float3 mieScattering = float3(0.014f, 0.017f, 0.020f); // 1/km, Angstrom-like: haze scatters more in blue @drag(0.0001, 0, 1) @format(%.6f)
        float3 mieAbsorption = float3(0.0f, 0.0f, 0.0f); // 1/km @drag(0.0001, 0, 1) @format(%.6f)
        float  mieScaleHeight = 1.2f; // km @range(0.1, 100) @log @format(%.6f)
        float  mieAnisotropy = 0.8f; // @range(-0.99, 0.99) @format(%.6f)
        float3 ozoneAbsorption = float3(0.00179f, 0.00117f, 0.000085f); // 1/km @drag(0.0001, 0, 1) @format(%.6f)
        float3 groundAlbedo = float3(0.3f, 0.3f, 0.3f); // @drag(0.01, 0, 1) @format(%.6f)
        // more local fog, added after the sky settings @group(Fog)
        float fogAnisotropy = 0.6f;  // Henyey-Greenstein g @range(-0.99, 0.99) @format(%.6f)
        float fogHeight = 0.0f;      // world y (m) below which the density is full @range(-1000, 10000) @format(%.6f)
        float fogDensity = 0.0f;     // multiplies the height/noise density; 0: no local fog unless a volume asks for it @range(0, 100) @log @format(%.6f)
        float3 skyLuminanceFactor = float3(1.08f, 1.09f, 1.14f); // sky radiance gain; the defaults make up what 3 wavelengths miss against Blender's spectral sky @drag(0.01, 0, 10) @format(%.6f) @group(Sky Atmosphere)
    };
    // The overridable members of RenderSettingsVolume: every reflected member after `overrides`.
    // Member i of the returned range owns bit (1u << i) of `overrides`.
    static std::pair<const MemberInfo*, uint> RenderSettingsOverridables()
    {
        for (auto& kc : knownComponents)
        {
            if (kc.name != "RenderSettingsVolume")
                continue;
            for (uint i = 0; i < kc.members.size(); i++)
                if (kc.members[i].name == "overrides")
                    return { kc.members.data() + i + 1, (uint)kc.members.size() - i - 1 };
        }
        return { nullptr, 0 };
    }
    static uint RenderSettingsOverrideBit(const RenderSettingsVolume* v, const void* field)
    {
        int offset = int((const char*)field - (const char*)v);
        auto [members, count] = RenderSettingsOverridables();
        for (uint i = 0; i < count; i++)
            if (members[i].offset == offset)
                return 1u << i;
        seedAssert(false); // not an overridable member
        return 0;
    }
    // Soft sphere of fog added to the froxel fog (FogMedium in AtmosphericScattering.hlsl), centered on
    // the entity, radius scaled by its largest world axis. Density falls off as (1 - d^2/r^2)^2
    struct FogVolume : ComponentBase<FogVolume>
    {
        float3 color = float3(1.0f, 1.0f, 1.0f); // single-scattering albedo: scatters color, absorbs 1 - color @color
        float density = 0.05f;                   // extinction at the center, 1/m @drag(0.001, 0, 100) @log @format(%.4f)
        float radius = 5.0f;                     // m @drag(0.1, 0, 100000)
    };
    // A surface haze type (water vapor, dust, pollen...): materials whose haze layer index matches
    // `layer` splat their surfaces into the haze map, and FogMedium adds this medium above them
    struct HazeLayer : ComponentBase<HazeLayer>
    {
        uint layer = 1;                                  // matched by the material's haze layer (1 .. HLSL::HazeLayerCount - 1) @range(1, 15)
        float3 color = float3(0.9f, 0.9f, 0.9f);         // single-scattering albedo: scatters color, absorbs 1 - color @color
        float density = 0.2f;                            // extinction at the surface, 1/m @drag(0.001, 0, 100) @log @format(%.4f)
        float height = 0.5f;                             // m, falls off as exp(-h / height) above the surface @drag(0.01, 0.01, 100) @log
        float slab = 0.0f;                               // m below the top surface still inside the medium (canopy depth) @drag(0.01, 0, 100)
        float anisotropy = 0.7f;                         // Henyey-Greenstein g @range(-0.99, 0.99)
        float3 wind = float3(0.4f, 0.05f, 0.2f);         // noise scroll, m/s @drag(0.01)
        float noiseFrequency = 0.5f;                     // 1/m @drag(0.01, 0, 100) @log
        float noiseThresholdLow = 0.3f;                  // @range(0, 1)
        float noiseThresholdHigh = 0.8f;                 // @range(0, 1)
        uint resolution = 256;                           // haze map texels per side, per level (windows of 128 m and 1 km) @values(64, 128, 256, 512, 1024)
        float upThreshold = 0.5f;                        // minimum surface normal y to splat; 0 for foliage @range(0, 1)
        uint blurRadius = 1;                             // texels, averages the sparse splats when accumulated @range(0, 4)
        float coverage = 1.0f;                           // 0..1, multiplies each map texel's coverage @range(0, 1)
    };
}


// What the user tunes about rendering: written by the Rendering window and the project file, read
// by the renderer every frame. The renderer applies a change on its own: a new technique or DLSS
// preset recreates the NGX feature (DLSS::Render), a new DLSS quality rebuilds the views
// (Renderer::ApplyPendingViewChange).
struct RenderSettings
{
    // falls back to dlss, then taa, when the GPU lacks it (MainView::Reset)
    HLSL::Upscaling upscaling = HLSL::Upscaling::dlssd;
    NVSDK_NGX_PerfQuality_Value dlssQuality = NVSDK_NGX_PerfQuality_Value_Balanced;
    // the presets the live NGX feature was created with (renderSettings holds the wanted ones)
    NVSDK_NGX_DLSS_Hint_Render_Preset dlssPreset = NVSDK_NGX_DLSS_Hint_Render_Preset_Default;
    NVSDK_NGX_RayReconstruction_Hint_Render_Preset dlssdPreset = NVSDK_NGX_RayReconstruction_Hint_Render_Preset_F;

    bool rayHitTextures = true;         // ray hits read the material textures; false: their averages only, faster (RayShader)

    // ray tracing, copied into HLSL::RTParameters every frame (View::SetupRayTracingContextParams)
    float SHARCSceneScale = 20.0f;
    float SHARCRadianceScale = 1000.0f;     // SHARC's fixed-point accumulation factor (NVIDIA's suggested start): at 1, cached radiance below 1 truncates to 0
    float SHARCRoughnessThreshold = 0.33f;
    uint SHARCSamplesPerPixel = 1;
    uint SHARCAccumulationFrameNum = 32;
    float specularHitTRayRoughnessMax = 0.7f;
    bool specularHitTRayOpaque = true;      // RAY_FLAG_FORCE_OPAQUE on that ray: skip alpha-test any-hit
    bool responsivityMask = true;       // DLSS-RR pInResponsivityMask from moving-object shadows (DLSS::Render; Preset F only)
    bool responsivityFull = false;      // debug: that mask covers every pixel
    float responsivityStrength = 2.5f;  // mask value: [-1,1] nominal, beyond is stronger (never corrupted up to 16 in testing)
    float responsivityDecay = 0.5f;     // per-frame history kept: the mask lingers on the trail the shadow leaves
    uint responsivityRadius = 2;        // soft dilation of the raw mask, render pixels
};
RenderSettings renderSettings;

// Renderer debug switches and culling / sorting tunables (the editor's Rendering window; the
// culling and sorting ones are project settings, Project::Setup).
struct Options
{
    bool stopFrustumUpdate = false;
    bool occlusionCulling = true;
    bool cullingReadBack = false; // the culled lists, for CullingBench.h
    bool enableStructuredCommandBuffersReadback = false;
    bool frontToBackSort = false;
    float sortMaxDistance = 512.0f;
    float lodDistanceMultiplier = 0.25f;
    float distanceCullingValue = 6.0f;
    float distanceCullingValueRT = 6.0f;

    enum class DebugMode
    {
        none,
        boundingSphere,
        emissiveTriangles,
    };
    DebugMode debugMode = DebugMode::none;

    enum class DebugDraw
    {
        none,
        albedo,
        normals,
        clusters,
        triangles,
        lighting,
        GIprobes,
        GIBounces,
        GIAlbedo,
        GINormals,
        overdraw,
        hazeMap,
        motionVectors,
        responsivityMask,
    };
    DebugDraw debugDraw = DebugDraw::none;
    int debugHazeLayer = 1; // haze layer shown by DebugDraw::hazeMap
};
Options options;

class UI
{
    ID3D12DescriptorHeap* pd3dSrvDescHeap = NULL;
    D3D12_CPU_DESCRIPTOR_HANDLE  hFontSrvCpuDescHandle = {};
    D3D12_GPU_DESCRIPTOR_HANDLE  hFontSrvGpuDescHandle = {};
    ID3D12GraphicsCommandList* cmdList = nullptr;
    ID3D12CommandAllocator* cmdAlloc = nullptr;

public:

    D3D12_CPU_DESCRIPTOR_HANDLE  imgCPUHandle = {};
    D3D12_GPU_DESCRIPTOR_HANDLE  imgGPUHandle = {};
    String imguiIniPath;

    void On(IOs::WindowInformation* window, ID3D12Device9* device, IDXGISwapChain3* swapchain)
    {
        ZoneScoped;
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGui_ImplWin32_Init(window->windowHandle);
        ImGuiIO& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;         // IF using Docking Branch
        io.IniFilename = imguiIniPath.c_str();

        // Fonts[0] stays the default editor font; the HUD gets its own, bigger ones (GameStyle, UI.h).
        // Checked first: AddFontFromFileTTF asserts on a missing file. Missing -> GameStyle scales
        // the default font instead.
        io.Fonts->AddFontDefault();
        const char* hudFontPath = "C:\\Windows\\Fonts\\segoeuib.ttf";
        if (std::filesystem::exists(hudFontPath))
        {
            GameStyle::fontLarge = io.Fonts->AddFontFromFileTTF(hudFontPath, 40.0f);
            GameStyle::fontSmall = io.Fonts->AddFontFromFileTTF(hudFontPath, 20.0f);
        }

        DXGI_SWAP_CHAIN_DESC sc;
        swapchain->GetDesc(&sc);

        D3D12_DESCRIPTOR_HEAP_DESC desc = {};
        desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        desc.NumDescriptors = 100;
        desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        if (device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&pd3dSrvDescHeap)) != S_OK)
            return;

        hFontSrvCpuDescHandle = pd3dSrvDescHeap->GetCPUDescriptorHandleForHeapStart();
        hFontSrvGpuDescHandle = pd3dSrvDescHeap->GetGPUDescriptorHandleForHeapStart();

        imgCPUHandle.ptr = static_cast<SIZE_T>(pd3dSrvDescHeap->GetCPUDescriptorHandleForHeapStart().ptr + INT64(1) * UINT64(gpu.descriptorHeap.descriptorIncrementSize));
        imgGPUHandle.ptr = static_cast<SIZE_T>(pd3dSrvDescHeap->GetGPUDescriptorHandleForHeapStart().ptr + INT64(1) * UINT64(gpu.descriptorHeap.descriptorIncrementSize));

        ImGui_ImplDX12_Init(device, sc.BufferCount, sc.BufferDesc.Format, pd3dSrvDescHeap, hFontSrvCpuDescHandle, hFontSrvGpuDescHandle);

        SetupImGuiStyle();
    }

    void Off()
    {
        ZoneScoped;
        ImGui_ImplDX12_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
    }

    void FrameStart()
    {
        ZoneScoped;
        ImGui_ImplDX12_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        ImGuiViewport* viewport = ImGui::GetMainViewport();

        ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(viewport->WorkSize);
        ImGui::SetNextWindowViewport(viewport->ID);

        ImGuiWindowFlags host_window_flags = 0;
        host_window_flags |= ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;
        ImGuiDockNodeFlags dockspace_flags = ImGuiDockNodeFlags_PassthruCentralNode;
        if (dockspace_flags & ImGuiDockNodeFlags_PassthruCentralNode)
            host_window_flags |= ImGuiWindowFlags_NoBackground;


        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::Begin("SeeD", NULL, host_window_flags);
        ImGui::PopStyleVar(3);

        ImGuiID dockspace_id = ImGui::GetID("DockSpace");
        ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), dockspace_flags);
    }

    void FrameRender(ID3D12GraphicsCommandList4* cmdList)
    {
        ZoneScoped;
        ImGui::Render();
        cmdList->SetDescriptorHeaps(1, &pd3dSrvDescHeap);
        ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), cmdList);
    }

    void SetupImGuiStyle()
    {
        // Moonlight style by Madam-Herta from ImThemes
        ImGuiStyle& style = ImGui::GetStyle();

        style.Alpha = 1.0f;
        style.DisabledAlpha = 1.0f;
        style.WindowPadding = ImVec2(12.0f, 12.0f);
        style.WindowRounding = 11.5f;
        style.WindowBorderSize = 0.0f;
        style.WindowMinSize = ImVec2(20.0f, 20.0f);
        style.WindowTitleAlign = ImVec2(0.5f, 0.5f);
        style.WindowMenuButtonPosition = ImGuiDir_Right;
        style.ChildRounding = 0.0f;
        style.ChildBorderSize = 1.0f;
        style.PopupRounding = 0.0f;
        style.PopupBorderSize = 1.0f;
        style.FramePadding = ImVec2(20.0f, 3.4f);
        style.FrameRounding = 11.9f;
        style.FrameBorderSize = 0.0f;
        style.ItemSpacing = ImVec2(4.3f, 5.5f);
        style.ItemInnerSpacing = ImVec2(7.1f, 1.8f);
        style.CellPadding = ImVec2(12.1f, 9.2f);
        style.IndentSpacing = 0.0f;
        style.ColumnsMinSpacing = 4.9f;
        style.ScrollbarSize = 11.6f;
        style.ScrollbarRounding = 15.9f;
        style.GrabMinSize = 3.7f;
        style.GrabRounding = 20.0f;
        style.TabRounding = 0.0f;
        style.TabBorderSize = 0.0f;
        style.TabMinWidthForCloseButton = 0.0f;
        style.ColorButtonPosition = ImGuiDir_Right;
        style.ButtonTextAlign = ImVec2(0.5f, 0.5f);
        style.SelectableTextAlign = ImVec2(0.0f, 0.0f);

        style.Colors[ImGuiCol_Text] = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
        style.Colors[ImGuiCol_TextDisabled] = ImVec4(0.27450982f, 0.31764707f, 0.4509804f, 1.0f);
        style.Colors[ImGuiCol_WindowBg] = ImVec4(0.078431375f, 0.08627451f, 0.101960786f, 1.0f);
        style.Colors[ImGuiCol_ChildBg] = ImVec4(0.09411765f, 0.101960786f, 0.11764706f, 1.0f);
        style.Colors[ImGuiCol_PopupBg] = ImVec4(0.078431375f, 0.08627451f, 0.101960786f, 1.0f);
        style.Colors[ImGuiCol_Border] = ImVec4(0.15686275f, 0.16862746f, 0.19215687f, 1.0f);
        style.Colors[ImGuiCol_BorderShadow] = ImVec4(0.078431375f, 0.08627451f, 0.101960786f, 1.0f);
        style.Colors[ImGuiCol_FrameBg] = ImVec4(0.11372549f, 0.1254902f, 0.15294118f, 1.0f);
        style.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0.15686275f, 0.16862746f, 0.19215687f, 1.0f);
        style.Colors[ImGuiCol_FrameBgActive] = ImVec4(0.15686275f, 0.16862746f, 0.19215687f, 1.0f);
        style.Colors[ImGuiCol_TitleBg] = ImVec4(0.047058824f, 0.05490196f, 0.07058824f, 1.0f);
        style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.047058824f, 0.05490196f, 0.07058824f, 1.0f);
        style.Colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.078431375f, 0.08627451f, 0.101960786f, 1.0f);
        style.Colors[ImGuiCol_MenuBarBg] = ImVec4(0.09803922f, 0.105882354f, 0.12156863f, 1.0f);
        style.Colors[ImGuiCol_ScrollbarBg] = ImVec4(0.047058824f, 0.05490196f, 0.07058824f, 1.0f);
        style.Colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.972549f, 1.0f, 0.49803922f, 1.0f);
        style.Colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.972549f, 1.0f, 0.89803922f, 1.0f);
        style.Colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.472549f, 1.0f, 0.89803922f, 1.0f);
        style.Colors[ImGuiCol_CheckMark] = ImVec4(0.972549f, 1.0f, 0.49803922f, 1.0f);
        style.Colors[ImGuiCol_SliderGrab] = ImVec4(0.972549f, 1.0f, 0.49803922f, 1.0f);
        style.Colors[ImGuiCol_SliderGrabActive] = ImVec4(1.0f, 0.79607844f, 0.49803922f, 1.0f);
        style.Colors[ImGuiCol_Button] = ImVec4(0.11764706f, 0.13333334f, 0.14901961f, 1.0f);
        style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.18039216f, 0.1882353f, 0.19607843f, 1.0f);
        style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.15294118f, 0.15294118f, 0.15294118f, 1.0f);
        style.Colors[ImGuiCol_Header] = ImVec4(0.972549f * 0.75f, 1.0f * 0.75f, 0.49803922f * 0.75f, 1.0f);
        style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.972549f * 0.85f, 1.0f * 0.85f, 0.49803922f * 0.85f, 1.0f);
        style.Colors[ImGuiCol_HeaderActive] = ImVec4(0.078431375f, 0.08627451f, 0.101960786f, 1.0f);
        style.Colors[ImGuiCol_Separator] = ImVec4(0.12941177f, 0.14901961f, 0.19215687f, 1.0f);
        style.Colors[ImGuiCol_SeparatorHovered] = ImVec4(0.15686275f, 0.18431373f, 0.2509804f, 1.0f);
        style.Colors[ImGuiCol_SeparatorActive] = ImVec4(0.15686275f, 0.18431373f, 0.2509804f, 1.0f);
        style.Colors[ImGuiCol_ResizeGrip] = ImVec4(0.14509805f, 0.14509805f, 0.14509805f, 1.0f);
        style.Colors[ImGuiCol_ResizeGripHovered] = ImVec4(0.972549f, 1.0f, 0.49803922f, 1.0f);
        style.Colors[ImGuiCol_ResizeGripActive] = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
        style.Colors[ImGuiCol_Tab] = ImVec4(0.078431375f, 0.08627451f, 0.101960786f, 1.0f);
        style.Colors[ImGuiCol_TabHovered] = ImVec4(0.11764706f, 0.13333334f, 0.14901961f, 1.0f);
        style.Colors[ImGuiCol_TabActive] = ImVec4(0.11764706f, 0.13333334f, 0.14901961f, 1.0f);
        style.Colors[ImGuiCol_TabUnfocused] = ImVec4(0.078431375f, 0.08627451f, 0.101960786f, 1.0f);
        style.Colors[ImGuiCol_TabUnfocusedActive] = ImVec4(0.1254902f, 0.27450982f, 0.57254905f, 1.0f);
        style.Colors[ImGuiCol_PlotLines] = ImVec4(0.52156866f, 0.6f, 0.7019608f, 1.0f);
        style.Colors[ImGuiCol_PlotLinesHovered] = ImVec4(0.039215688f, 0.98039216f, 0.98039216f, 1.0f);
        style.Colors[ImGuiCol_PlotHistogram] = ImVec4(0.88235295f, 0.79607844f, 0.56078434f, 1.0f);
        style.Colors[ImGuiCol_PlotHistogramHovered] = ImVec4(0.95686275f, 0.95686275f, 0.95686275f, 1.0f);
        style.Colors[ImGuiCol_TableHeaderBg] = ImVec4(0.047058824f, 0.05490196f, 0.07058824f, 1.0f);
        style.Colors[ImGuiCol_TableBorderStrong] = ImVec4(0.047058824f, 0.05490196f, 0.07058824f, 1.0f);
        style.Colors[ImGuiCol_TableBorderLight] = ImVec4(0.0f, 0.0f, 0.0f, 1.0f);
        style.Colors[ImGuiCol_TableRowBg] = ImVec4(0.11764706f, 0.13333334f, 0.14901961f, 1.0f);
        style.Colors[ImGuiCol_TableRowBgAlt] = ImVec4(0.09803922f, 0.105882354f, 0.12156863f, 1.0f);
        style.Colors[ImGuiCol_TextSelectedBg] = ImVec4(0.9372549f, 0.9372549f, 0.9372549f, 1.0f);
        style.Colors[ImGuiCol_DragDropTarget] = ImVec4(0.49803922f, 0.5137255f, 1.0f, 1.0f);
        style.Colors[ImGuiCol_NavHighlight] = ImVec4(0.26666668f, 0.2901961f, 1.0f, 1.0f);
        style.Colors[ImGuiCol_NavWindowingHighlight] = ImVec4(0.49803922f, 0.5137255f, 1.0f, 1.0f);
        style.Colors[ImGuiCol_NavWindowingDimBg] = ImVec4(0.19607843f, 0.1764706f, 0.54509807f, 0.5019608f);
        style.Colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.19607843f, 0.1764706f, 0.54509807f, 0.5019608f);
    }
};
UI ui;

struct ShaderBucketInfo
{
    assetID shaderAssetId;
    bool doubleSided; // CULL_NONE + no meshlet cone culling; single-sided buckets draw with the shader's CULL_BACK PSO
    uint baseOffset;
    uint meshletCount;
};

// Debug-UI snapshot of one bucket's state; see ShaderBucketRegistry::GetDebugStats.
struct ShaderBucketDebugEntry
{
    assetID shaderAssetId;
    uint bucketIndex;
    uint meshletCount;
    uint instanceCount;
};

// Persistent (NOT rebuilt every frame) registry of the distinct Shader assets referenced by scene
// materials, backing the generic multi-shader GBuffer draw-indirect: one ExecuteIndirect per shader
// found (GBuffers::Render), routed GPU-side by a per-material shaderIndex (structs.hlsl
// HLSL::Material.shaderIndex / culling.hlsl) instead of per-shader bool flags.
//
// Bucket *indices* are stable for the life of the view: assigned once per distinct Shader assetID
// the first time a material references it (GetOrRegister), and never reassigned/reused -- because a
// material's shaderIndex, once written to the GPU materials buffer, is only re-touched when that
// material is dirty again (UpdateMaterials), so shifting index assignment across frames would leave
// untouched materials silently pointing at the wrong bucket.
//
// Bucket sizes are kept per (bucket, mesh) pair as an instance count, set each time UpdateInstances
// uploads an instance and cleared on release (SetInstanceContribution/ReleaseInstanceContribution),
// NOT recomputed from a per-frame instance scan: UpdateInstances skips loaded-and-not-dirty
// instances. The meshlet count is read from the mesh at snapshot time, so a mesh reloaded in its
// slot with more meshlets (a track rebuild rewrites its meshes under the same name) resizes the
// bucket at once; a count captured at first load would leave it short, and CullingMeshlets would
// drop the meshlets past the end.
class ShaderBucketRegistry
{
    std::mutex lock;
    std::unordered_map<assetID, uint> bucketIndex;         // assetID -> stable bucket index
    std::vector<assetID> bucketShaderAssetId;               // index -> assetID
    std::vector<bool> bucketDoubleSided;                    // index -> sidedness (same shader can back two buckets)
    std::vector<std::unordered_map<uint, uint>> bucketMeshes; // index -> mesh storage index -> instance count
    std::unordered_map<World::Entity, std::pair<uint, uint>> instanceContribution; // instance -> (bucket, mesh storage index)

    // Caller must hold lock. Shared by GetOrRegister and SetInstanceContribution so lookup-or-register
    // and any follow-up count change happen under a single critical section.
    // A bucket is one (shader, sidedness) pair: the sidedness picks the PSO cull mode and whether
    // culling.hlsl may cone-cull its meshlets, so the two can't share a draw.
    uint GetOrRegister_NoLock(assetID shaderId, bool doubleSided)
    {
        assetID key = shaderId;
        if (doubleSided)
            key.hash ^= 0x9E3779B97F4A7C15ull;
        auto it = bucketIndex.find(key);
        if (it != bucketIndex.end())
            return it->second;
        uint index = (uint)bucketShaderAssetId.size();
        bucketIndex[key] = index;
        bucketShaderAssetId.push_back(shaderId);
        bucketDoubleSided.push_back(doubleSided);
        bucketMeshes.emplace_back();
        return index;
    }

    // Caller must hold lock.
    void Remove_NoLock(uint bucket, uint meshIndex)
    {
        auto& meshes = bucketMeshes[bucket];
        auto it = meshes.find(meshIndex);
        if (it == meshes.end())
            return;
        if (--it->second == 0)
            meshes.erase(it);
    }

    // The most meshlets any LOD of the mesh can emit: CullingInstances may pick any of them.
    static uint MaxLodMeshlets(const std::unordered_map<uint, Mesh>& meshes, uint meshIndex)
    {
        auto it = meshes.find(meshIndex);
        if (it == meshes.end())
            return 0;
        uint count = 0;
        for (uint i = 0; i < it->second.lodCount; i++)
            count = std::max(count, it->second.LODs[i].meshletCount);
        return count;
    }

    // Caller must hold lock.
    uint BucketMeshlets_NoLock(uint bucket, const std::unordered_map<uint, Mesh>& meshes)
    {
        uint total = 0;
        for (auto& [meshIndex, instances] : bucketMeshes[bucket])
            total += instances * MaxLodMeshlets(meshes, meshIndex);
        return total;
    }

public:
    // Look up (or, if never seen before, register) the stable bucket index for a Shader asset.
    // Thread-safe; called from UpdateMaterials for every material processed this frame.
    uint GetOrRegister(assetID shaderId, bool doubleSided)
    {
        std::lock_guard<std::mutex> lk(lock);
        return GetOrRegister_NoLock(shaderId, doubleSided);
    }

    // Records which bucket and mesh this instance draws with, moving it if either changed since
    // its last upload (a mesh or material swap on a loaded instance).
    void SetInstanceContribution(World::Entity entity, assetID shaderId, bool doubleSided, uint meshIndex)
    {
        std::lock_guard<std::mutex> lk(lock);
        uint bucket = GetOrRegister_NoLock(shaderId, doubleSided);
        auto it = instanceContribution.find(entity);
        if (it != instanceContribution.end())
        {
            if (it->second == std::pair<uint, uint>{ bucket, meshIndex })
                return;
            Remove_NoLock(it->second.first, it->second.second);
        }
        bucketMeshes[bucket][meshIndex]++;
        instanceContribution[entity] = { bucket, meshIndex };
    }

    void ReleaseInstanceContribution(World::Entity entity)
    {
        std::lock_guard<std::mutex> lk(lock);
        auto it = instanceContribution.find(entity);
        if (it == instanceContribution.end())
            return;
        Remove_NoLock(it->second.first, it->second.second);
        instanceContribution.erase(it);
    }

    // Exclusive prefix-sum of the per-bucket meshlet counts into per-bucket base offsets for the
    // single shared meshletsCulledArgs buffer, and snapshot (shaderAssetId, baseOffset, meshletCount)
    // per bucket for GBuffers::Render to iterate. O(distinct (bucket, mesh) pairs), not O(instance
    // count). Returns the total meshlet count across every bucket.
    uint BuildFrameSnapshot(StructuredUploadBuffer<uint>& offsets, std::vector<ShaderBucketInfo>& buckets, const std::unordered_map<uint, Mesh>& meshes)
    {
        std::lock_guard<std::mutex> lk(lock);
        uint bucketCount = (uint)bucketMeshes.size();
        offsets.Clear();
        buckets.clear();
        uint totalMeshlets = 0;
        for (uint b = 0; b < bucketCount; b++)
        {
            uint count = BucketMeshlets_NoLock(b, meshes);
            offsets.Add(totalMeshlets); // exclusive prefix sum
            ShaderBucketInfo info;
            info.shaderAssetId = bucketShaderAssetId[b];
            info.doubleSided = bucketDoubleSided[b];
            info.baseOffset = totalMeshlets;
            info.meshletCount = count;
            buckets.push_back(info);
            totalMeshlets += count;
        }
        // one extra entry so the GPU can read every bucket's capacity as offsets[b+1] - offsets[b]
        offsets.Add(totalMeshlets);
        offsets.Upload();
        return totalMeshlets;
    }

    // Debug-UI-only snapshot of every bucket's live state.
    std::vector<ShaderBucketDebugEntry> GetDebugStats(const std::unordered_map<uint, Mesh>& meshes)
    {
        std::lock_guard<std::mutex> lk(lock);
        uint bucketCount = (uint)bucketMeshes.size();
        std::vector<ShaderBucketDebugEntry> result(bucketCount);
        for (uint b = 0; b < bucketCount; b++)
        {
            result[b].shaderAssetId = bucketShaderAssetId[b];
            result[b].bucketIndex = b;
            result[b].meshletCount = BucketMeshlets_NoLock(b, meshes);
            result[b].instanceCount = 0;
            for (auto& [meshIndex, instances] : bucketMeshes[b])
                result[b].instanceCount += instances;
        }
        return result;
    }
};

uint PackUnorm(float r, float g, float b, float a)
{
    auto unorm = [](float v) { return (uint)(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
    return unorm(r) | unorm(g) << 8 | unorm(b) << 16 | unorm(a) << 24;
}

// Unpacked by openpbr.hlsli's OpenPBRUnpackAverage: a color as its square root, and a value
uint PackAverage(const TextureAverage& color, float value)
{
    return PackUnorm(sqrtf(color.color[0]), sqrtf(color.color[1]), sqrtf(color.color[2]), value);
}

// life time : frame
struct ViewWorld
{
    HLSL::CommonResourcesIndices commonResourcesIndices;
    PerFrame<StructuredUploadBuffer<HLSL::Camera>> cameras;
    PerFrame<StructuredUploadBuffer<HLSL::Light>> lights;
    uint directionalLightCount = 0; // the last entries of lights
    PerFrame<StructuredUploadBuffer<HLSL::FogVolume>> fogVolumes;
    PerFrame<StructuredUploadBuffer<HLSL::HazeLayer>> hazeLayers; // always HLSL::HazeLayerCount entries, indexed by layer
    DirtyTrackingStructuredBuffer<World::Entity, HLSL::Material> materials;
    DirtyTrackingStructuredBuffer<World::Entity, HLSL::Instance> instances;

    ShaderBucketRegistry shaderBucketRegistry;
    PerFrame<StructuredUploadBuffer<uint>> shaderBucketOffsets;
    std::vector<ShaderBucketInfo> shaderBuckets; // this frame's snapshot, for GBuffers::Render to iterate
    std::vector<HLSL::Instance> instancesReadBackDebug;

    std::atomic<uint> meshletsCount;

    void On()
    {
        ZoneScoped;

        Components::RemoveCallback[Components::Instance::bucketIndex] = [this](EntityBase entity)
        {
            instances.Remove(World::Entity(entity));
            shaderBucketRegistry.ReleaseInstanceContribution(World::Entity(entity));
        };
        Components::RemoveCallback[Components::Material::bucketIndex] = [this](EntityBase entity)
        {
            materials.Free(World::Entity(entity));
        };
    }

    void Off()
    {
        for (uint i = 0; i < FRAMEBUFFERING; i++)
        {
            cameras.Get(i).Release();
            lights.Get(i).Release();
            fogVolumes.Get(i).Release();
            hazeLayers.Get(i).Release();
            shaderBucketOffsets.Get(i).Release();
        }
        materials.Release();
        instances.Release();
    }
};

// ConstantBuffer::PushConstantBuffer copies a fixed 512-byte stride
static_assert(sizeof(HLSL::ViewContext) <= 512, "HLSL::ViewContext outgrew the constant buffer stride");

// life time : view (only updated on GPU)
struct ViewContext
{
    HLSL::ViewContext viewContext; // to bind to rootSig

    StructuredBuffer<HLSL::Camera> camera;
    StructuredBuffer<HLSL::Light> lights;
    StructuredBuffer<HLSL::InstanceCullingDispatch> instancesCulledArgs;
    StructuredBuffer<HLSL::InstanceMeshletRange> instanceMeshletRanges; // per instance: culled-LOD meshlet count, scanned in place into a prefix (culling.hlsl)
    StructuredBuffer<HLSL::MeshletDraw> meshletsCulledArgs; // single shared culled-meshlet list: every shader bucket owns a region at its own prefix-sum base offset (see ViewWorld::shaderBuckets)
    StructuredBuffer<HLSL::MeshletDraw> meshletsCulledArgsSorted; // front-to-back ordered copy of bucket 0 only (the sort-eligible default opaque shader)
    StructuredBuffer<HLSL::MeshDispatchArgs> meshDispatchArgs; // one indirect DispatchMesh per shader bucket, built on GPU after culling
    StructuredBuffer<HLSL::MeshletDraw> occludedMeshlets; // what the early culling leaves to the late one
    StructuredBuffer<uint> sortHistogram; // depth-bucket counts / offsets for the draw sort
    StructuredBuffer<uint> meshletBuckets; // per-culled-meshlet depth bucket, filled during culling
    StructuredBuffer<uint> instancesCounter;
    StructuredBuffer<uint> meshletsCounter;

    // Sub-pixel sample offset of the current frame in render-resolution PIXEL space, x right / y down,
    // in [-0.5, 0.5] (Halton 2,3). This is exactly what DLSS expects as InJitterOffset; the shader-side
    // NDC offset is derived from it in SetupViewContextParams.
    float2 jitterPixel;
    uint jitterIndex;

    static float Halton(uint index, uint base)
    {
        float f = 1.0f;
        float r = 0.0f;
        while (index > 0)
        {
            f /= (float)base;
            r += f * (float)(index % base);
            index /= base;
        }
        return r;
    }

    void On()
    {
        instancesCulledArgs.CreateBuffer(10, D3D12_RESOURCE_STATE_COMMON);
        instanceMeshletRanges.CreateBuffer(100, D3D12_RESOURCE_STATE_COMMON);
        instancesCounter.CreateBuffer(2, D3D12_RESOURCE_STATE_COMMON);
        meshletsCulledArgs.CreateBuffer(100, D3D12_RESOURCE_STATE_COMMON);
        meshletsCulledArgsSorted.CreateBuffer(100, D3D12_RESOURCE_STATE_COMMON);
        occludedMeshlets.CreateBuffer(100, D3D12_RESOURCE_STATE_COMMON);
        sortHistogram.CreateBuffer(SORT_BUCKETS, D3D12_RESOURCE_STATE_COMMON);
        meshletBuckets.CreateBuffer(100, D3D12_RESOURCE_STATE_COMMON);
        meshletsCounter.CreateBuffer(1, D3D12_RESOURCE_STATE_COMMON);
        meshDispatchArgs.CreateBuffer(1, D3D12_RESOURCE_STATE_COMMON);
        jitterIndex = 0;
        jitterPixel = float2(0.0f, 0.0f);
    }

    void Off()
    {
        camera.Release();
        lights.Release();
        instancesCulledArgs.Release();
        instanceMeshletRanges.Release();
        meshletsCulledArgs.Release();
        meshletsCulledArgsSorted.Release();
        occludedMeshlets.Release();
        sortHistogram.Release();
        meshletBuckets.Release();
        instancesCounter.Release();
        meshletsCounter.Release();
        meshDispatchArgs.Release();
    }
};

struct EditorContext
{
    HLSL::EditorContext editorContext;
    StructuredBuffer<HLSL::IndirectCommand> indirectDebugBuffer;
    StructuredBuffer<HLSL::DebugVertex> indirectDebugVertices; // ~30 MB: created on demand (EnsureDebugVertices), only the ray / bounding sphere debug modes draw lines
    StructuredBuffer<uint> indirectDebugVerticesCount; // draw count, vertex index count
    StructuredUploadBuffer<PhysicsDebugVertex> cpuDebugVertices;

    StructuredBuffer<HLSL::SelectionResult> selectionResult;

    void On()
    {
        indirectDebugBuffer.CreateBuffer(100, D3D12_RESOURCE_STATE_COMMON);
        indirectDebugVerticesCount.CreateBuffer(100, D3D12_RESOURCE_STATE_COMMON);

        selectionResult.CreateBuffer(100, D3D12_RESOURCE_STATE_COMMON);
    }

    // true once the GPU debug line buffer exists, created the first time a mode that draws lines asks
    bool EnsureDebugVertices(bool create)
    {
        if (indirectDebugVertices.GetResource().GetResource() == nullptr && create)
            indirectDebugVertices.CreateBuffer(1000000, D3D12_RESOURCE_STATE_COMMON);
        return indirectDebugVertices.GetResource().GetResource() != nullptr;
    }

    void Off()
    {
        indirectDebugBuffer.Release();
        indirectDebugVertices.Release();
        indirectDebugVerticesCount.Release();
        cpuDebugVertices.Release();

        selectionResult.Release();
    }
};

struct RayTracingContext
{
    HLSL::RTParameters rtParameters;
    StructuredBuffer<D3D12_RAYTRACING_INSTANCE_DESC> instancesRayTracing;
    StructuredBuffer<uint> instancesRayTracingCount;
    Resource TLAS;

    // the light list (LightList pass), sized from the triangle count it reads back
    StructuredBuffer<HLSL::EmissiveInstance> emissiveInstances;
    StructuredBuffer<HLSL::EmissiveTriangle> emissiveTriangles;
    StructuredBuffer<uint> emissiveCounter;
    StructuredBuffer<float> lightWeights;
    StructuredBuffer<float> lightCdf;
    StructuredBuffer<uint> lightGuide;
    StructuredBuffer<uint> lightFeedbackCount;
    StructuredBuffer<uint> lightNextIndex;
    StructuredBuffer<HLSL::InstanceCullingDispatch> lightArgs;
    uint emissiveTriangleCount = 0; // triangles listed a few frames ago (the readback lags)

    Resource SHARCHash;
    Resource SHARCAccumulation;
    Resource SHARCResolved;

    uint seenClearCount = 0;      // World::clearCount last acted on
    uint resetHistoryFrames = 0;  // frames left with rtParameters.resetHistory set

    void On()
    {
        instancesRayTracing.CreateBuffer(1);
        instancesRayTracingCount.CreateBuffer(1, D3D12_RESOURCE_STATE_COMMON);
        EnsureTLASCapacity(1024);
        emissiveCounter.CreateBuffer(3);
        lightArgs.CreateBuffer(1);
        EnsureLightCapacity(1024);

        uint SHARCEntryCount = (uint)pow(2, 22);
        SHARCHash.CreateBuffer(SHARCEntryCount * 8, 8, false, "SHARCHash");
        SHARCAccumulation.CreateBuffer(SHARCEntryCount * 16, 16, false, "SHARCAccumulation");
        SHARCResolved.CreateBuffer(SHARCEntryCount * 16, 16, false, "SHARCResolved");

        rtParameters.SHARCEntriesNum = SHARCEntryCount;
        rtParameters.SHARCHashEntriesBufferIndex = SHARCHash.uav.offset;
        rtParameters.SHARCAccumulationBufferIndex = SHARCAccumulation.uav.offset;
        rtParameters.SHARCResolvedBufferIndex = SHARCResolved.uav.offset;
        rtParameters.SHARCStaleFrameNum = 256;
        rtParameters.SHARCEnableAntifirefly = true;

        rtParameters.enableBackFaceCull = true;
        rtParameters.enableLighting = true;
        rtParameters.enableTransmission = true;
        rtParameters.bouncesMax = 5;
        rtParameters.enableRussianRoulette = true;
        rtParameters.enableSoftShadows = true;
        rtParameters.directOnly = false;
        rtParameters.throughputThreshold = 0.0001f;
        rtParameters.probeDownsampling = 6.0f;
    }

    static constexpr D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAGS tlasFlags =
        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_ALLOW_UPDATE | D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;

    static D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO TLASPrebuildInfo(uint instanceCount)
    {
        D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS inputs = {};
        inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
        inputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
        inputs.NumDescs = instanceCount;
        inputs.Flags = tlasFlags;
        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO info = {};
        gpu.device->GetRaytracingAccelerationStructurePrebuildInfo(&inputs, &info);
        return info;
    }

    // Grows only: the old TLAS goes through the deferred release, frames in flight still trace it.
    // Called before the frame's RTParameters take the TLAS descriptor.
    void EnsureTLASCapacity(uint instanceCount)
    {
        uint resultBytes = (uint)ROUND_UP(TLASPrebuildInfo(instanceCount).ResultDataMaxSizeInBytes, D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);
        if (TLAS.GetResource() != nullptr && TLAS.BufferSize() >= resultBytes)
            return;
        uint size = (uint)(resultBytes * 1.5f);
        if (TLAS.GetResource() != nullptr)
            IOs::Log("Growing TLAS from {:.1f} MB to {:.1f} MB", TLAS.BufferSize() / (1024.0 * 1024.0), size / (1024.0 * 1024.0));
        TLAS.CreateAccelerationStructure(size, "TLAS");
        TLAS.CreateAccelerationStructureView();
    }

    // Grows only, to a power of two: the old buffers go through the deferred release.
    void EnsureLightCapacity(uint lightCount)
    {
        if (lightWeights.Size() >= lightCount)
            return;
        uint capacity = 1024;
        while (capacity < lightCount)
            capacity *= 2;
        if (lightWeights.Size() > 1)
            IOs::Log("Growing the light list from {} to {} lights", lightWeights.Size(), capacity);
        emissiveTriangles.CreateBuffer(capacity);
        lightWeights.CreateBuffer(capacity);
        lightCdf.CreateBuffer(capacity);
        lightGuide.CreateBuffer(capacity);
        lightFeedbackCount.CreateBuffer(capacity);
        lightNextIndex.CreateBuffer(capacity);
    }

    // Room for the scene's lights and for the emissive triangles. The GPU knows how many of those it
    // wanted to list: read back from an earlier frame (the copy may still be in flight, harmless for a size).
    void ResizeLightList(uint sceneLightCount)
    {
        uint wanted = 0;
        if (emissiveCounter.readbackgpuData.GetResource() != nullptr)
        {
            uint* counter = nullptr;
            emissiveCounter.ReadBackMap((void**)&counter);
            emissiveTriangleCount = counter[0];
            wanted = counter[1];
            emissiveCounter.ReadBackUnMap();
        }
        EnsureLightCapacity(sceneLightCount + wanted);
    }

    void Off()
    {
        instancesRayTracing.Release();
        instancesRayTracingCount.Release();
        TLAS.Release();
        emissiveInstances.Release();
        emissiveTriangles.Release();
        emissiveCounter.Release();
        lightWeights.Release();
        lightCdf.Release();
        lightGuide.Release();
        lightFeedbackCount.Release();
        lightNextIndex.Release();
        lightArgs.Release();
        SHARCHash.Release();
        SHARCAccumulation.Release();
        SHARCResolved.Release();
    }
};

// Every pass's submission, in On() order (= GPU submission order per queue), drained as the passes
// finish recording. Consecutive passes of a queue go in one ExecuteCommandLists, cut only where one
// queue waits for the other (WithNext).
// End-of-frame join: the frame's last GRAPHICS submission (the editor, Renderer::endOfLastFrame) first
// waits on the frame's last COMPUTE submission. The compute queue runs in submission order, so the
// CPU's single wait on the graphics end of frame (Renderer::WaitFrame) then covers every compute
// pass too -- whether or not some graphics pass happens to wait on it. Without it, a compute pass
// nothing waited on could still run when CommandBuffer::Open Reset its allocator two frames later
// (device hung, seen with skyAtmosphere in the albedo fallback). Consequence: no compute work may
// overlap the next frame's graphics.
struct SubmissionList
{
    struct Slot
    {
        std::function<void()> wait;             // the fence waits the pass starts with
        PerFrame<CommandBuffer>* commandBuffer; // its queue tells graphics from compute
        PerFrame<CommandBuffer>* dependencies[2];

        ID3D12CommandQueue* Queue() const { return commandBuffer->Get(0).queue; }
        bool WaitsFor(const Slot& other) const
        {
            return dependencies[0] == other.commandBuffer || dependencies[1] == other.commandBuffer;
        }
    };
    std::vector<Slot> slots;                    // submission action per slot, in order
    std::vector<bool> ready;                    // guarded by mutex
    std::vector<CommandBuffer*> batch;          // drained, not yet submitted
    size_t cursor = 0;
    int lastGraphic = -1;                       // slot that joins the compute queue
    int lastCompute = -1;
    std::mutex mutex;

    void Clear() // before each (re)build of the views
    {
        std::lock_guard lk(mutex);
        slots.clear();
        ready.clear();
        batch.clear();
        cursor = 0;
        lastGraphic = lastCompute = -1;
    }
    int Register(Slot slot) // at view (re)build, returns the slot index
    {
        int index = (int)slots.size();
        ID3D12CommandQueue* queue = slot.Queue();
        slots.push_back(std::move(slot));
        ready.push_back(false);
        if (queue == gpu.graphicQueue)
            lastGraphic = index;
        else if (queue == gpu.computeQueue)
            lastCompute = index;
        return index;
    }
    void Reset() // once per frame, before any drain
    {
        std::lock_guard lk(mutex);
        std::fill(ready.begin(), ready.end(), false);
        cursor = 0;
    }
    void MarkReadyAndDrain(int index) // called by whoever finishes a pass
    {
        std::lock_guard lk(mutex);
        ready[index] = true;
        while (cursor < slots.size() && ready[cursor])
            Submit(cursor++);
    }
    void DrainRemaining() // final safety net
    {
        std::lock_guard lk(mutex);
        while (cursor < slots.size() && ready[cursor])
            Submit(cursor++);
    }

private:
    // Whether a pass can be submitted with the one after it: not when the next one waits for the other
    // queue, nor when the other queue waits for this one.
    bool WithNext(size_t index) const
    {
        if (index + 1 == slots.size() || (int)index + 1 == lastGraphic) // the last one joins the compute queue
            return false;
        const Slot& slot = slots[index];
        const Slot& next = slots[index + 1];
        if (next.Queue() != slot.Queue())
            return false;
        for (const Slot& other : slots)
            if (other.Queue() != slot.Queue() && (other.WaitsFor(slot) || next.WaitsFor(other)))
                return false;
        return true;
    }

    void Submit(size_t index) // under mutex
    {
        if ((int)index == lastGraphic && lastCompute >= 0)
        {
            // a compute pass registered after every graphics one would escape the join
            seedAssert(lastCompute < lastGraphic);
            // the compute slot was submitted (and signalled) before this one: list order
            slots[index].commandBuffer->Get().WaitFor(slots[lastCompute].commandBuffer->Get());
        }
        slots[index].wait();
        batch.push_back(&slots[index].commandBuffer->Get());
        if (WithNext(index))
            return;
        CommandBuffer::Execute(batch.data(), (uint)batch.size());
        batch.clear();
    }
};

class View
{
public:
    uint frame;
    uint2 renderResolution;
    uint2 displayResolution;
    HLSL::Upscaling upscaling;
    // No raytracing or no DLSS on this GPU, or RT is resting (GPU::RestsRaytracing): the RT passes are neither created
    // nor scheduled, LightingFallback draws the material base color instead (set by MainView::On)
    bool albedoFallback = false;
    bool hasValidCamera = false;
    ViewWorld viewWorld;
    RayTracingContext raytracingContext;
    ViewContext viewContext;
    EditorContext editorContext;
    // Per-view resources shared by name between the passes that declare them (see ViewResource).
    // std::map: entries never move, so ViewResource keeps a plain pointer to its entry.
    struct SharedResource
    {
        Resource resource;
        uint users = 0;
    };
    std::map<UINT64, SharedResource> resources;
    SubmissionList* submissions = nullptr; // owned by Renderer, shared by every view so passes on the same queue stay strictly ordered
    // Copied into ViewContext every frame. Planet/medium from MainView::UpdateRenderSettings, sun from
    // MainView::UpdateLights, LUT slots from SkyAtmosphere::On (invalid in views without that pass).
    HLSL::Atmosphere atmosphere = {};

    virtual void On(uint2 _displayResolution, uint2 _renderResolution)
    {
        displayResolution = _displayResolution;
        renderResolution = _renderResolution;
        frame = 0;
        atmosphere.transmittanceLUT = HLSL::invalidUINT;
        atmosphere.multiScatteringLUT = HLSL::invalidUINT;
        atmosphere.skyViewLUT = HLSL::invalidUINT;
        atmosphere.aerialPerspectiveLUT = HLSL::invalidUINT;
        viewWorld.On();
        if (!albedoFallback) // no TLAS, SHARC... on the albedo-only path
            raytracingContext.On();
        viewContext.On();
        editorContext.On();
    }
    virtual void Off()
    {
        viewWorld.Off();
        if (!albedoFallback)
            raytracingContext.Off();
        viewContext.Off();
        editorContext.Off();

        resources.clear();
    }
    virtual tf::Task Schedule(World& world, tf::FlowBuilder& flow) = 0;

    Resource& GetRegisteredResource(String name)
    {
        UINT64 hash = std::hash<std::string>{}(name);
        return resources[hash].resource;
    }

    // The overdraw heatmap's per-pixel counter (debug only): GBuffers / GPUDebug declare it without
    // creating it, it is created the first frame the heatmap is shown and freed with the view (a
    // resolution change rebuilds the view). nullptr while it doesn't exist, or without GBuffers.
    Resource* OverdrawTarget(bool create)
    {
        auto it = resources.find(std::hash<std::string>{}("overdraw"));
        if (it == resources.end())
            return nullptr;
        Resource& overdraw = it->second.resource;
        if (overdraw.GetResource() == nullptr && create)
            overdraw.CreateRenderTarget(renderResolution, DXGI_FORMAT_R32_UINT, "overdraw"); // created in COMMON
        return overdraw.GetResource() != nullptr ? &overdraw : nullptr;
    }
    
    HLSL::CommonResourcesIndices SetupCommonResourcesParams()
    {
        HLSL::CommonResourcesIndices commonResourcesIndices;

        commonResourcesIndices.meshesHeapIndex = assetLibrary.meshLoader.storage.meshes.srv.offset;
        commonResourcesIndices.meshCount = assetLibrary.meshLoader.storage.meshSlots.end;
        commonResourcesIndices.meshletsHeapIndex = assetLibrary.meshLoader.storage.meshlets.srv.offset;
        commonResourcesIndices.meshletCount = assetLibrary.meshLoader.storage.meshletRanges.end;
        commonResourcesIndices.meshletVerticesHeapIndex = assetLibrary.meshLoader.storage.meshletVertices.srv.offset;
        commonResourcesIndices.meshletVertexCount = assetLibrary.meshLoader.storage.meshletVertexRanges.end;
        commonResourcesIndices.meshletTrianglesHeapIndex = assetLibrary.meshLoader.storage.meshletTriangles.srv.offset;
        commonResourcesIndices.meshletTriangleCount = assetLibrary.meshLoader.storage.meshletTriangleRanges.end;
        commonResourcesIndices.verticesHeapIndex = assetLibrary.meshLoader.storage.vertices.srv.offset;
        commonResourcesIndices.vertexCount = assetLibrary.meshLoader.storage.vertexRanges.end;
        commonResourcesIndices.indicesHeapIndex = assetLibrary.meshLoader.storage.indices.srv.offset;
        commonResourcesIndices.indexCount = assetLibrary.meshLoader.storage.indexRanges.end;
        commonResourcesIndices.camerasHeapIndex = viewWorld.cameras->gpuData.srv.offset;
        commonResourcesIndices.cameraCount = viewWorld.cameras->Size();
        commonResourcesIndices.lightsHeapIndex = viewWorld.lights->gpuData.srv.offset;
        commonResourcesIndices.lightCount = viewWorld.lights->Size();
        commonResourcesIndices.directionalLightCount = viewWorld.directionalLightCount;
        commonResourcesIndices.fogVolumesHeapIndex = viewWorld.fogVolumes->gpuData.srv.offset;
        commonResourcesIndices.fogVolumeCount = viewWorld.fogVolumes->Size();
        commonResourcesIndices.materialsHeapIndex = viewWorld.materials.GetResource().srv.offset;
        commonResourcesIndices.materialCount = viewWorld.materials.Size();
        commonResourcesIndices.instancesHeapIndex = viewWorld.instances.GetResource().srv.offset; // read-only StructuredBuffer<HLSL::Instance> everywhere it's bound, never RW
        commonResourcesIndices.instanceCount = viewWorld.instances.Size();


        return commonResourcesIndices;
    }
    
    HLSL::ViewContext SetupViewContextParams()
    {
        frame++;
        HLSL::ViewContext viewContextParams;

        viewContextParams.renderResolution = float4(float(renderResolution.x), float(renderResolution.y), 1.0f / renderResolution.x, 1.0f / renderResolution.y);
        viewContextParams.displayResolution = float4(float(displayResolution.x), float(displayResolution.y), 1.0f / displayResolution.x, 1.0f / displayResolution.y);
        viewContextParams.upscaling = upscaling;
        viewContextParams.frameNumber = frame;
        if (ios.keys.pressed[VK_R])
            viewContextParams.frameNumber = 0;
        viewContextParams.frameTime = (uint)(engineTime.currentTicks);
        viewContextParams.cameraIndex = options.stopFrustumUpdate ? 1 : 0;
        viewContextParams.lightsIndex = 0;
        viewContextParams.instancesCulledArgsIndex = viewContext.instancesCulledArgs.GetResource().uav.offset;
        viewContextParams.instanceMeshletRangesIndex = viewContext.instanceMeshletRanges.GetResource().uav.offset;
        viewContextParams.instancesCounterIndex = viewContext.instancesCounter.GetResource().uav.offset;
        viewContextParams.meshletsCulledArgsIndex = viewContext.meshletsCulledArgs.GetResource().uav.offset;
        viewContextParams.meshletsCulledArgsSortedIndex = viewContext.meshletsCulledArgsSorted.GetResource().uav.offset;
        viewContextParams.sortHistogramIndex = viewContext.sortHistogram.GetResource().uav.offset;
        viewContextParams.meshletBucketsIndex = viewContext.meshletBuckets.GetResource().uav.offset;
        viewContextParams.frontToBackSort = options.frontToBackSort ? 1 : 0;
        viewContextParams.meshletsCounterIndex = viewContext.meshletsCounter.GetResource().uav.offset;
        viewContextParams.shaderBucketOffsetsIndex = viewWorld.shaderBucketOffsets.Get().gpuData.srv.offset;
        viewContextParams.shaderBucketCount = (uint)viewWorld.shaderBuckets.size();
        viewContextParams.visibilityIndex = GetRegisteredResource("visibility").srv.offset; // read-only Texture2D<uint2>: every screen pass resolves its surface from it (common.hlsl GetVisibilityHit)
        viewContextParams.motionIndex = GetRegisteredResource("motion").srv.offset;
#ifdef SEED_DEPLOY
        Resource* overdrawTarget = nullptr;
#else
        // created here, the first frame the heatmap is asked for: SetupEditorParams (after this) only
        // sets EditorDebugOverdraw once it exists
        Resource* overdrawTarget = OverdrawTarget(options.debugDraw == Options::DebugDraw::overdraw);
#endif
        viewContextParams.overdrawIndex = overdrawTarget ? overdrawTarget->uav.offset : HLSL::invalidUINT;
        viewContextParams.depthIndex = GetRegisteredResource("depth").srv.offset;
        viewContextParams.occlusionCulling = options.occlusionCulling ? 1 : 0;
        viewContextParams.HZB = GetRegisteredResource("depthDownSample").srv.offset;
        viewContextParams.HZBMipCount = GetRegisteredResource("depthDownSample").GetResource()->GetDesc().MipLevels;
        viewContextParams.textureLODBias = -1.0f;
        viewContextParams.sortMaxDistance = options.sortMaxDistance;
        viewContextParams.lodDistanceMultiplier = options.lodDistanceMultiplier;
        viewContextParams.distanceCullingValue = options.distanceCullingValue;
        viewContextParams.meshletsCulledArgsSRVIndex = viewContext.meshletsCulledArgs.GetResource().srv.offset;
        viewContextParams.meshletsCulledArgsSortedSRVIndex = viewContext.meshletsCulledArgsSorted.GetResource().srv.offset;
        viewContextParams.cullingLate = 0; // set by the late Culling pass in its own copy
        viewContextParams.occludedMeshletsIndex = viewContext.occludedMeshlets.GetResource().uav.offset;
        viewContextParams.meshDispatchArgsIndex = viewContext.meshDispatchArgs.GetResource().uav.offset;
        viewContextParams.distanceCullingValueRT = options.distanceCullingValueRT;
        viewContextParams.mousePixel = int4(ios.mouse.mousePos[0], ios.mouse.mousePos[1], ios.mouse.mousePos[2], ios.mouse.mousePos[3]);
        // DLSS guide: phase count = 8 * (display/render)^2 so every output pixel gets enough distinct samples.
        float upscaleRatio = (float)displayResolution.x / (float)renderResolution.x;
        uint jitterPhases = max(8u, (uint)ceilf(8.0f * upscaleRatio * upscaleRatio));
        // pixel space -> NDC: one pixel is 2/res wide, and NDC y points up while pixel y points down
        auto pixelToNDC = [&](float2 p) { return float2(2.0f * (float)p.x / (float)renderResolution.x, -2.0f * (float)p.y / (float)renderResolution.y); };
        float2 previousJit = pixelToNDC(viewContext.jitterPixel);
        viewContext.jitterIndex = viewContextParams.frameNumber % jitterPhases;
        // +1: Halton index 0 is (0,0), skip it so the sequence is the usual one starting at (0.5, 0.333)
        viewContext.jitterPixel = float2(ViewContext::Halton(viewContext.jitterIndex + 1, 2), ViewContext::Halton(viewContext.jitterIndex + 1, 3)) - float2(0.5f, 0.5f);
        if (upscaling == HLSL::Upscaling::none) // nothing resolves it temporally (albedo fallback): a still image
            viewContext.jitterPixel = float2(0.0f, 0.0f);
        float2 jit = pixelToNDC(viewContext.jitterPixel);
        viewContextParams.jitter = float4(jit.x, jit.y, previousJit.x, previousJit.y);
        viewContextParams.atmosphere = atmosphere;
        // no haze maps unless the view's GBuffers pass fills them in (MainView::UploadAndSetup)
        viewContextParams.hazeMap = {};
        viewContextParams.hazeMap.layersIndex = HLSL::invalidUINT;

        return viewContextParams;
    }

    HLSL::RTParameters SetupRayTracingContextParams()
    {
        HLSL::RTParameters rayTracingContextParams = raytracingContext.rtParameters;

        const RenderSettings& s = renderSettings;
        rayTracingContextParams.SHARCSceneScale = s.SHARCSceneScale;
        rayTracingContextParams.SHARCRadianceScale = s.SHARCRadianceScale;
        rayTracingContextParams.SHARCRoughnessThreshold = s.SHARCRoughnessThreshold;
        rayTracingContextParams.SHARCSamplesPerPixel = s.SHARCSamplesPerPixel;
        rayTracingContextParams.SHARCAccumulationFrameNum = s.SHARCAccumulationFrameNum;
        rayTracingContextParams.specularHitTRayRoughnessMax = s.specularHitTRayRoughnessMax;
        rayTracingContextParams.specularHitTRayOpaque = s.specularHitTRayOpaque ? 1u : 0u;
        rayTracingContextParams.responsivityFull = s.responsivityFull ? 1u : 0u;
        rayTracingContextParams.responsivityStrength = s.responsivityStrength;
        rayTracingContextParams.responsivityDecay = s.responsivityDecay;
        rayTracingContextParams.responsivityRadius = s.responsivityRadius;

        rayTracingContextParams.BVH = raytracingContext.TLAS.srv.offset;
        if (!albedoFallback)
        {
            raytracingContext.ResizeLightList(viewWorld.lights->Size());
            rayTracingContextParams.emissiveInstancesIndex = raytracingContext.emissiveInstances.GetResource().uav.offset;
            rayTracingContextParams.emissiveTrianglesIndex = raytracingContext.emissiveTriangles.GetResource().uav.offset;
            rayTracingContextParams.emissiveCounterIndex = raytracingContext.emissiveCounter.GetResource().uav.offset;
            rayTracingContextParams.lightWeightsIndex = raytracingContext.lightWeights.GetResource().uav.offset;
            rayTracingContextParams.lightCdfIndex = raytracingContext.lightCdf.GetResource().uav.offset;
            rayTracingContextParams.lightGuideIndex = raytracingContext.lightGuide.GetResource().uav.offset;
            rayTracingContextParams.lightFeedbackCountIndex = raytracingContext.lightFeedbackCount.GetResource().uav.offset;
            rayTracingContextParams.lightNextIndexIndex = raytracingContext.lightNextIndex.GetResource().uav.offset;
            rayTracingContextParams.lightArgsIndex = raytracingContext.lightArgs.GetResource().uav.offset;
            rayTracingContextParams.lightCapacity = raytracingContext.lightWeights.Size();
        }
        rayTracingContextParams.lightedIndex = GetRegisteredResource("lighted").uav.offset;
        rayTracingContextParams.specularHitDistanceIndex = GetRegisteredResource("specularHitDistance").uav.offset;
        rayTracingContextParams.lightFeedbackIndex = GetRegisteredResource("lightFeedback").uav.offset;
        rayTracingContextParams.lightTilesIndex = GetRegisteredResource("lightTiles").uav.offset;
        rayTracingContextParams.responsivityMaskIndex = GetRegisteredResource("responsivityMask").uav.offset;
        rayTracingContextParams.responsivityRawIndex = GetRegisteredResource("responsivityRaw").uav.offset;
        rayTracingContextParams.responsivityHistoryIndex0 = GetRegisteredResource("responsivityHistory0").uav.offset;
        rayTracingContextParams.responsivityHistoryIndex1 = GetRegisteredResource("responsivityHistory1").uav.offset;
        rayTracingContextParams.instancesRaytracingHeapIndex = albedoFallback ? HLSL::invalidUINT : raytracingContext.instancesRayTracing.GetResource().uav.offset;
        rayTracingContextParams.instancesRaytracingCountHeapIndex = albedoFallback ? HLSL::invalidUINT : raytracingContext.instancesRayTracingCount.GetResource().uav.offset;

        // A cleared world invalidates the SHARC cache (its grid is keyed by position).
        // Reset for a few frames: the old scene can still be in the TLAS and in frames in flight
        if (world.clearCount != raytracingContext.seenClearCount)
        {
            raytracingContext.seenClearCount = world.clearCount;
            raytracingContext.resetHistoryFrames = FRAMEBUFFERING + 2;
        }
        rayTracingContextParams.resetHistory = raytracingContext.resetHistoryFrames > 0;
        if (raytracingContext.resetHistoryFrames > 0)
            raytracingContext.resetHistoryFrames--;

        return rayTracingContextParams;
    }

    HLSL::EditorContext SetupEditorParams()
    {
        HLSL::EditorContext editorContextParams;

#ifdef SEED_DEPLOY
        editorContextParams.debugFlags = 0; // no debug passes in a deployed game (MainView::On)
#else
        bool debugLines = editorContext.EnsureDebugVertices(options.debugMode == Options::DebugMode::boundingSphere);
        editorContextParams.debugFlags =
            (options.debugMode == Options::DebugMode::emissiveTriangles ? HLSL::EditorDebugEmissiveTriangles : 0)
            | (options.debugMode == Options::DebugMode::boundingSphere && debugLines ? HLSL::EditorDebugBoundingVolumes : 0)
            | (options.debugDraw == Options::DebugDraw::albedo ? HLSL::EditorDebugAlbedo : 0)
            | (options.debugDraw == Options::DebugDraw::normals ? HLSL::EditorDebugNormals : 0)
            | (options.debugDraw == Options::DebugDraw::clusters ? HLSL::EditorDebugClusters : 0)
            | (options.debugDraw == Options::DebugDraw::triangles ? HLSL::EditorDebugTriangles : 0)
            | (options.debugDraw == Options::DebugDraw::lighting ? HLSL::EditorDebugLighting : 0)
            | (options.debugDraw == Options::DebugDraw::GIprobes ? HLSL::EditorDebugGIprobes : 0)
            | (options.debugDraw == Options::DebugDraw::GIBounces ? HLSL::EditorDebugGIBounces : 0)
            | (options.debugDraw == Options::DebugDraw::GIAlbedo ? HLSL::EditorDebugGIAlbedo : 0)
            | (options.debugDraw == Options::DebugDraw::GINormals ? HLSL::EditorDebugGINormals : 0)
            | (options.debugDraw == Options::DebugDraw::overdraw && OverdrawTarget(false) ? HLSL::EditorDebugOverdraw : 0)
            | (options.debugDraw == Options::DebugDraw::hazeMap ? HLSL::EditorDebugHazeMap : 0)
            | (options.debugDraw == Options::DebugDraw::motionVectors ? HLSL::EditorDebugMotionVectors : 0)
            | (options.debugDraw == Options::DebugDraw::responsivityMask ? HLSL::EditorDebugResponsivityMask : 0);
#endif
        editorContextParams.debugBufferHeapIndex = editorContext.indirectDebugBuffer.GetResource().uav.offset;
        editorContextParams.debugVerticesHeapIndex = editorContext.EnsureDebugVertices(false) ? editorContext.indirectDebugVertices.GetResource().uav.offset : HLSL::invalidUINT;
        editorContextParams.debugVerticesCountHeapIndex = editorContext.indirectDebugVerticesCount.GetResource().uav.offset;
        editorContextParams.cpuDebugVerticesHeapIndex = editorContext.cpuDebugVertices.GetResource().GetResource() != nullptr
            ? editorContext.cpuDebugVertices.GetResource().srv.offset : 0;
        editorContextParams.selectionResultIndex = editorContext.selectionResult.GetResource().uav.offset;
        editorContextParams.debugHazeLayer = (uint)std::min(std::max(options.debugHazeLayer, 1), (int)HLSL::HazeLayerCount - 1);

        return editorContextParams;
    }

};

// How the declaring pass wants a view resource created (at the view's resolution, in Pass::On).
// Passes that only use a resource declare it without one.
struct ViewTexture
{
    enum class Kind { None, RenderTarget, Texture, Depth } kind = Kind::None;
    DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
    bool mips = false;
    bool displayResolution = false; // otherwise render resolution

    static ViewTexture RenderTarget(DXGI_FORMAT format) { return { Kind::RenderTarget, format }; }
    static ViewTexture DisplayRenderTarget(DXGI_FORMAT format) { return { Kind::RenderTarget, format, false, true }; }
    static ViewTexture Texture(DXGI_FORMAT format, bool mips = false) { return { Kind::Texture, format, mips }; }
    static ViewTexture Depth() { return { Kind::Depth, DXGI_FORMAT_D32_FLOAT }; }
};

class Pass;

// A resource of the view, shared by name between every pass that declares it as a member:
//     ViewResource lighted{ this, "lighted", ViewTexture::RenderTarget(DXGI_FORMAT_R16G16B16A16_FLOAT) };
//     ViewResource depth{ this, "depth" };
// Pass::On registers every declared one (the pass giving a ViewTexture also creates it) and Pass::Off
// unregisters them; the resource is freed when its last pass unregisters. A pass can still create
// a resource itself in On (custom size, buffers): declare it without a ViewTexture and Get().Create...
class ViewResource
{
    static std::mutex lock;
    View* view = nullptr;
    Resource* resource = nullptr;
    UINT64 hash = 0;
public:
    const char* name;
    ViewTexture desc;

    ViewResource(Pass* owner, const char* name, ViewTexture desc = {});
    ViewResource(const ViewResource&) = delete;
    ViewResource& operator=(const ViewResource&) = delete;

    void Register(View* _view)
    {
        view = _view;
        hash = std::hash<std::string>{}(name);
        lock.lock();
        View::SharedResource& entry = view->resources[hash];
        entry.users++;
        resource = &entry.resource;
        lock.unlock();

        uint2 resolution = desc.displayResolution ? view->displayResolution : view->renderResolution;
        switch (desc.kind)
        {
        case ViewTexture::Kind::RenderTarget: resource->CreateRenderTarget(resolution, desc.format, name); break;
        case ViewTexture::Kind::Texture: resource->CreateTexture(resolution, desc.format, desc.mips, name); break;
        case ViewTexture::Kind::Depth: resource->CreateDepthTarget(resolution, name); break;
        default: break;
        }
    }
    void Unregister()
    {
        if (view == nullptr)
            return;
        lock.lock();
        auto it = view->resources.find(hash); // the view may already have dropped everything (View::Off)
        if (it != view->resources.end() && --it->second.users == 0)
            view->resources.erase(it);
        lock.unlock();
        view = nullptr;
        resource = nullptr;
    }
    Resource& Get()
    {
        seedAssert(resource != nullptr); // declared, and its pass is On
        return *resource;
    }
};
std::mutex ViewResource::lock;


// Nested GPU marker for one step inside a pass, so GPU Trace (Nsight / PIX) reports the step as its
// own sub-range instead of folding it into the pass range opened in Pass::Open.
struct GPUMarker
{
    ID3D12GraphicsCommandList7* cmd;
    GPUMarker(CommandBuffer& cb, const char* name) : cmd(cb.cmd)
    {
#ifdef USE_PIX
        PIXBeginEvent(cmd, PIX_COLOR_INDEX((BYTE)(UINT64)name), name);
#endif
    }
    ~GPUMarker()
    {
#ifdef USE_PIX
        PIXEndEvent(cmd);
#endif
    }
};

class Pass
{
public:
    View* view;
    PerFrame<CommandBuffer> commandBuffer;
    PerFrame<CommandBuffer>* dependency = nullptr;
    PerFrame<CommandBuffer>* dependency2 = nullptr;

    // Slot in SubmissionList; the On() call order across the views defines the GPU submission order.
    int submitIndex = -1;

    // debug only ?
    String name;

    // filled by the ViewResource members' constructors
    std::vector<ViewResource*> viewResources;

    virtual void On(View* _view, ID3D12CommandQueue* queue, String _name, PerFrame<CommandBuffer>* _dependency, PerFrame<CommandBuffer>* _dependency2)
    {
        ZoneScoped;
        view = _view;
        dependency = _dependency;
        dependency2 = _dependency2;
        name = _name;
        //name = CharToWString(typeid(this).name()); // name = "class Pass * __ptr64"

        for (uint i = 0; i < FRAMEBUFFERING; i++)
        {
            commandBuffer.Get(i).On(queue, name);
        }

        for (ViewResource* resource : viewResources)
            resource->Register(view);

        submitIndex = view->submissions->Register({ [this] { this->Wait(); }, &commandBuffer, { dependency, dependency2 } });
    }

    virtual void Off()
    {
        for (uint i = 0; i < FRAMEBUFFERING; i++)
        {
            commandBuffer.Get(i).Off();
        }
        for (ViewResource* resource : viewResources)
            resource->Unregister();
    }

    void Open() { commandBuffer->Open(name.c_str()); }
    void Close() { commandBuffer->Close(); }

    // Before its submission (SubmissionList::Submit)
    void Wait()
    {
        ZoneScoped;
        ZoneName(name.c_str(), name.size()); // show the pass name (e.g. "culling") instead of "Wait"
        if (commandBuffer->open)
            IOs::Log("{} OPEN !!", name.c_str());

        // Only cross-queue dependencies get a fence Wait (see CommandBuffer::WaitFor); same-queue
        // ordering comes from SubmissionList keeping the On() order.
        if (dependency != nullptr)
        {
            commandBuffer->WaitFor(dependency->Get());
            if (dependency2 != nullptr)
                commandBuffer->WaitFor(dependency2->Get());
        }
        else if (endOfLastFrame != nullptr)
        {
            uint lastFrameIndex = gpu.frameIndex ? 0 : 1;
            commandBuffer->WaitFor(endOfLastFrame->Get(lastFrameIndex));
        }
    }

    void ExecuteNow() { commandBuffer->Execute(name.c_str()); }

    void SetupView(View* view, std::initializer_list<Resource*> RT, bool clearRT, Resource* depth, bool clearDepth, bool displayResolution)
    {
        ZoneScoped;
        UINT64 w = view->renderResolution.x;
        UINT64 h = view->renderResolution.y;

        if (displayResolution)
        {
            w = view->displayResolution.x;
            h = view->displayResolution.y;
        }

        float4 panScale(0.0f, 0.0f, 1.0f, 1.0f);

        D3D12_VIEWPORT vp = {};
        vp.TopLeftX = w * panScale.x;
        vp.TopLeftY = h * panScale.y;
        vp.Width = w * panScale.z;
        vp.Height = h * panScale.w;
        vp.MinDepth = 0.0f;
        vp.MaxDepth = 1.0f;
        commandBuffer->cmd->RSSetViewports(1, &vp);

        D3D12_RECT rect = {};
        rect.left = (LONG)vp.TopLeftX;
        rect.top = (LONG)vp.TopLeftY;
        rect.right = (LONG)(vp.TopLeftX + vp.Width);
        rect.bottom = (LONG)(vp.TopLeftY + vp.Height);
        commandBuffer->cmd->RSSetScissorRects(1, &rect);

        float4 clearColor(0.0f, 0.0f, 0.0f, 0.0f);
        // USE : commandBuffer->cmd->BeginRenderPass(); ?
        D3D12_CPU_DESCRIPTOR_HANDLE RTs[8] = {};
        uint RTCount = (uint)RT.size();
        for (uint i = 0; i < RTCount; i++)
        {
            RTs[i] = RT.begin()[i]->rtv.handle;
#if _DEBUG
            commandBuffer->boundTargets[i] = RT.begin()[i]->GetResource()->GetDesc().Format;
#endif
            if(clearRT)
                commandBuffer->cmd->ClearRenderTargetView(RTs[i], clearColor.f32, 1, &rect);
        }

        // RTsSingleHandleToDescriptorRange = FALSE: RTs is an array of independent handles. TRUE would
        // bind RTCount consecutive descriptors starting at RTs[0], which only happened to work while
        // every multi-target pass created its targets back to back.
        commandBuffer->cmd->OMSetRenderTargets(RTCount, RTs, false, depth ? &depth->dsv.handle : nullptr);
#if _DEBUG
        commandBuffer->boundTargetCount = RTCount;
#endif

        if (depth)
        {
            float clearDepthValue(1.0f);
            if (HLSL::reverseZ) clearDepthValue = 0;
            UINT8 clearStencilValue(0);
            if(clearDepth)
                commandBuffer->cmd->ClearDepthStencilView(depth->dsv.handle, D3D12_CLEAR_FLAG_DEPTH | D3D12_CLEAR_FLAG_STENCIL, clearDepthValue, clearStencilValue, 1, &rect);
        }
    }

    virtual void Render(View* view) = 0;
};

ViewResource::ViewResource(Pass* owner, const char* _name, ViewTexture _desc) : name(_name), desc(_desc)
{
    owner->viewResources.push_back(this);
}

class StructuredCommandBufferUpdate : public Pass
{

public:
    void On(View* view, ID3D12CommandQueue* queue, String _name, PerFrame<CommandBuffer>* _dependency, PerFrame<CommandBuffer>* _dependency2) override
    {
        Pass::On(view, queue, _name, _dependency, _dependency2);
        ZoneScoped;
    }
    void Render(View* view) override
    {
        ZoneScoped;
        Open();

        view->viewWorld.materials.Upload(commandBuffer.Get());
        view->viewWorld.instances.Upload(commandBuffer.Get());
        if (options.enableStructuredCommandBuffersReadback && view->viewWorld.instances.GetResource().GetResource() != nullptr)
        {
            uint elementCount = view->viewWorld.instances.ReadBack(commandBuffer.Get());

            HLSL::Instance* readBackInstances = nullptr;
            view->viewWorld.instances.ReadBackMap((void**)&readBackInstances);
            std::vector<HLSL::Instance> instances(readBackInstances, readBackInstances + elementCount);
            view->viewWorld.instancesReadBackDebug = instances;
            view->viewWorld.instances.ReadBackUnMap();
        }

        Close();
    }
};

class Skinning : public Pass
{
public:
    void Render(View* view) override
    {
        ZoneScoped;
        // no need for culling context
        // just loop on all meshes of the renderer world that need skinning
        Open();
        Close();
    }
};

class Particles : public Pass
{
public:
    void Render(View* view) override
    {
        ZoneScoped;

        Open();
        Close();
    }
};

class Spawning : public Pass
{
public:
    void Render(View* view) override
    {
        ZoneScoped;

        Open();
        Close();
    }
};

class AccelerationStructure : public Pass
{
public:
    uint tlasSlot = UINT32_MAX; // row this view's TLAS owns in the AS table, claimed on first build

    void Render(View* view) override
    {
        ZoneScoped;
        Open();
        uint instanceCount = view->viewWorld.instances.Size(); // an empty scene too: the passes after this one trace it

        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAGS flags = RayTracingContext::tlasFlags;
        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO info = RayTracingContext::TLASPrebuildInfo(instanceCount);
        uint scratchSizeInBytes = ROUND_UP(info.ScratchDataSizeInBytes, D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);
        uint resultSizeInBytes = ROUND_UP(info.ResultDataMaxSizeInBytes, D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);
        // this build borrows MeshStorage's scratchBLAS at offset 0, like the BLAS ones
        assetLibrary.meshLoader.storage.EnsureScratch();
        if (tlasSlot == UINT32_MAX)
            tlasSlot = assetLibrary.meshLoader.storage.NextTLASSlot();
        assetLibrary.meshLoader.storage.RecordASBuild(MeshStorage::AS_TLAS, tlasSlot, scratchSizeInBytes, scratchSizeInBytes, resultSizeInBytes, instanceCount);
        // grown by the view setup (View::UploadAndSetup), before this frame's BVH index was taken
        seedAssert(view->raytracingContext.TLAS.BufferSize() >= resultSizeInBytes);

        //GPU stuff ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

        bool updateOnly = false;
        // If this in an update operation we need to provide the source buffer
        D3D12_GPU_VIRTUAL_ADDRESS pSourceAS = updateOnly ? view->raytracingContext.TLAS.GetResource()->GetGPUVirtualAddress() : 0;

        // The stored flags represent whether the AS has been built for updates or
        // not. If yes and an update is requested, the builder is told to only update
        // the AS instead of fully rebuilding it
        if (flags == D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_ALLOW_UPDATE && updateOnly)
        {
            flags = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PERFORM_UPDATE;
        }

        // Create a descriptor of the requested builder work, to generate a top-level
        // AS from the input parameters
        D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC buildDesc = {};
        buildDesc.Inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
        buildDesc.Inputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
        buildDesc.Inputs.InstanceDescs = view->raytracingContext.instancesRayTracing.GetResourcePtr()->GetGPUVirtualAddress();
        buildDesc.Inputs.NumDescs = instanceCount;
        buildDesc.DestAccelerationStructureData = view->raytracingContext.TLAS.GetResource()->GetGPUVirtualAddress();
        buildDesc.ScratchAccelerationStructureData = assetLibrary.meshLoader.storage.scratchBLAS.GetResource()->GetGPUVirtualAddress();
        buildDesc.SourceAccelerationStructureData = pSourceAS;
        buildDesc.Inputs.Flags = flags;

        // Build the top-level AS
        commandBuffer->cmd->BuildRaytracingAccelerationStructure(&buildDesc, 0, nullptr);

        // Wait for the builder to complete by setting a barrier on the resulting
        // buffer. This can be important in case the rendering is triggered
        // immediately afterwards, without executing the command list
        D3D12_RESOURCE_BARRIER uavBarrier;
        uavBarrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
        uavBarrier.UAV.pResource = view->raytracingContext.TLAS.GetResource();
        uavBarrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
        commandBuffer->cmd->ResourceBarrier(1, &uavBarrier);

        Close();
    }
};

// A ray tracing shader in its two versions: hits read the material textures, or only their averages
// (RT_MATERIAL_AVERAGES, openpbr.hlsli). Each is compiled the first time it is asked for.
struct RayShader
{
    Components::Handle<Components::Shader> textures;
    Components::Handle<Components::Shader> averages;

    void On(const char* path)
    {
        textures.GetPermanent().id = assetLibrary.AddHardCoded(path);
        averages.GetPermanent().id = assetLibrary.AddHardCoded(std::format("{}Averages", path));
    }

    Shader& Get()
    {
        Components::Handle<Components::Shader>& shader = renderSettings.rayHitTextures ? textures : averages;
        return *assetLibrary.Get<Shader>(shader, 0, shader.Get().id, true);
    }
};

// The light list NEE samples (lightList.hlsl), built from the scene's lights and the TLAS instances
// culling wrote, on the compute queue after the TLAS build.
class LightList : public Pass
{
    Components::Handle<Components::Shader> countShader;
    Components::Handle<Components::Shader> prefixShader;
    Components::Handle<Components::Shader> feedbackShader;
    Components::Handle<Components::Shader> weightsShader;
    Components::Handle<Components::Shader> cdfShader;
    Components::Handle<Components::Shader> guideShader;

public:
    void On(View* view, ID3D12CommandQueue* queue, String _name, PerFrame<CommandBuffer>* _dependency, PerFrame<CommandBuffer>* _dependency2) override
    {
        Pass::On(view, queue, _name, _dependency, _dependency2);
        ZoneScoped;
        countShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\lightList.hlsl|Count");
        prefixShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\lightList.hlsl|Prefix");
        feedbackShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\lightList.hlsl|Feedback");
        weightsShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\lightList.hlsl|Weights");
        cdfShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\lightList.hlsl|Cdf");
        guideShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\lightList.hlsl|Guide");
    }

    void Render(View* view) override
    {
        ZoneScoped;
        Open();

        RayTracingContext& rt = view->raytracingContext;
        uint instanceCount = view->viewWorld.commonResourcesIndices.instanceCount;
        auto commonResourcesIndicesAddress = constantBuffer.PushConstantBuffer(&view->viewWorld.commonResourcesIndices);
        auto viewContextAddress = constantBuffer.PushConstantBuffer(&view->viewContext.viewContext);
        auto raytracingContextAddress = constantBuffer.PushConstantBuffer(&rt.rtParameters);

        {
            Shader& count = *assetLibrary.Get<Shader>(countShader, 0, countShader.Get().id, true);
            commandBuffer->SetCompute(count, commonResourcesIndicesAddress, viewContextAddress, 0, raytracingContextAddress);
            commandBuffer->cmd->Dispatch(count.DispatchX(instanceCount), 1, 1);
        }
        rt.emissiveInstances.GetResource().Barrier(commandBuffer.Get());

        {
            Shader& prefix = *assetLibrary.Get<Shader>(prefixShader, 0, prefixShader.Get().id, true);
            commandBuffer->SetCompute(prefix, commonResourcesIndicesAddress, viewContextAddress, 0, raytracingContextAddress);
            commandBuffer->cmd->Dispatch(1, 1, 1);
        }
        rt.emissiveInstances.GetResource().Barrier(commandBuffer.Get());
        rt.emissiveCounter.GetResource().Barrier(commandBuffer.Get());
        rt.lightArgs.GetResource().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT);

        {
            Shader& feedback = *assetLibrary.Get<Shader>(feedbackShader, 0, feedbackShader.Get().id, true);
            commandBuffer->SetCompute(feedback, commonResourcesIndicesAddress, viewContextAddress, 0, raytracingContextAddress);
            commandBuffer->cmd->Dispatch(feedback.DispatchX(view->renderResolution.x), feedback.DispatchY(view->renderResolution.y), 1);
        }
        rt.lightFeedbackCount.GetResource().Barrier(commandBuffer.Get());

        {
            Shader& weights = *assetLibrary.Get<Shader>(weightsShader, 0, weightsShader.Get().id, true);
            commandBuffer->SetCompute(weights, commonResourcesIndicesAddress, viewContextAddress, 0, raytracingContextAddress);
            commandBuffer->cmd->ExecuteIndirect(weights.commandSignature, 1, rt.lightArgs.GetResourcePtr(), 0, nullptr, 0);
        }
        rt.emissiveTriangles.GetResource().Barrier(commandBuffer.Get());
        rt.lightWeights.GetResource().Barrier(commandBuffer.Get());
        rt.lightCdf.GetResource().Barrier(commandBuffer.Get());
        rt.lightNextIndex.GetResource().Barrier(commandBuffer.Get());
        rt.lightFeedbackCount.GetResource().Barrier(commandBuffer.Get());

        {
            Shader& cdf = *assetLibrary.Get<Shader>(cdfShader, 0, cdfShader.Get().id, true);
            commandBuffer->SetCompute(cdf, commonResourcesIndicesAddress, viewContextAddress, 0, raytracingContextAddress);
            commandBuffer->cmd->Dispatch(1, 1, 1);
        }
        rt.lightWeights.GetResource().Barrier(commandBuffer.Get());
        rt.lightCdf.GetResource().Barrier(commandBuffer.Get());

        {
            Shader& guide = *assetLibrary.Get<Shader>(guideShader, 0, guideShader.Get().id, true);
            commandBuffer->SetCompute(guide, commonResourcesIndicesAddress, viewContextAddress, 0, raytracingContextAddress);
            commandBuffer->cmd->ExecuteIndirect(guide.commandSignature, 1, rt.lightArgs.GetResourcePtr(), 0, nullptr, 0);
        }
        rt.lightGuide.GetResource().Barrier(commandBuffer.Get());
        rt.lightFeedbackCount.GetResource().Barrier(commandBuffer.Get());
        rt.lightArgs.GetResource().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT, D3D12_RESOURCE_STATE_COMMON);

        rt.emissiveCounter.ReadBack(commandBuffer.Get());

        Close();
    }
};

class ProfileReadback : public Pass
{
public:
    void Render(View* view) override
    {
        ZoneScoped;
        Open();

        profiler.EndProfilerFrame(commandBuffer.Get());

        Close();
    }
};

// Depth and its farthest-depth mip chain, for the occlusion tests. Built twice per frame:
//   "depthDownSample"     at the start, from last frame's depth (also read as such by the fog and TAA)
//   "depthDownSampleLate" from the early GBuffer draw, for the late culling
class HZB : public Pass
{
    ViewResource depth{ this, "depth" };
    ViewResource depthDownSample;
    FfxSpdContextDescription initializationParameters = { 0 };
    FfxSpdContext            context;
public:
    HZB(const char* target) : depthDownSample{ this, target, ViewTexture::Texture(DXGI_FORMAT_R32_FLOAT, true) } {}

    virtual void On(View* view, ID3D12CommandQueue* queue, String _name, PerFrame<CommandBuffer>* _dependency, PerFrame<CommandBuffer>* _dependency2) override
    {
        Pass::On(view, queue, _name, _dependency, _dependency2);
        ZoneScoped;


        // create backend interface (DX12)
        size_t scratchBufferSize = ffxGetScratchMemorySizeDX12(1);
        void* scratchBuffer = malloc(scratchBufferSize);
        memset(scratchBuffer, 0, scratchBufferSize);
        ffxGetInterfaceDX12(&initializationParameters.backendInterface, ffxGetDeviceDX12(gpu.device), scratchBuffer, scratchBufferSize, 1);

        // Setup all the parameters for this SPD run
        initializationParameters.flags = 0;   // Reset
        initializationParameters.flags |= FFX_SPD_SAMPLER_LOAD;
        initializationParameters.flags |= FFX_SPD_WAVE_INTEROP_LDS;
        // not FFX_SPD_MATH_PACKED: 16-bit floats round the depth, the mips are then no longer its bounds
        initializationParameters.downsampleFilter = FFX_SPD_DOWNSAMPLE_FILTER_MAX;
        if (HLSL::reverseZ) initializationParameters.downsampleFilter = FFX_SPD_DOWNSAMPLE_FILTER_MIN;
        ffxSpdContextCreate(&context, &initializationParameters);

    }
    virtual void Off() override
    {
        Pass::Off();
        ZoneScoped;
        ffxSpdContextDestroy(&context);
    }
    void Render(View* view) override
    {
        ZoneScoped;
        Open();

        if (options.stopFrustumUpdate)
        {
            Close();
            return;
        }

        depth.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_COPY_SOURCE);
        depthDownSample.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
        D3D12_TEXTURE_COPY_LOCATION cpyLocSrc;
        cpyLocSrc.SubresourceIndex = 0;
        cpyLocSrc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        cpyLocSrc.pResource = depth.Get().GetResource();
        D3D12_TEXTURE_COPY_LOCATION cpyLocDst;
        cpyLocDst.SubresourceIndex = 0;
        cpyLocDst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        cpyLocDst.pResource = depthDownSample.Get().GetResource();
        commandBuffer->cmd->CopyTextureRegion(&cpyLocDst, 0,0,0, &cpyLocSrc, nullptr);
        depthDownSample.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COMMON);
        depth.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_DEPTH_WRITE);

        FfxResource zbuff = {};
        zbuff.description = ffxGetResourceDescriptionDX12(depthDownSample.Get().GetResource());
        zbuff.state = FFX_RESOURCE_STATE_PIXEL_COMPUTE_READ;
        zbuff.resource = depthDownSample.Get().GetResource();
        FfxSpdDispatchDescription dispatchParameters = {};
        dispatchParameters.commandList = commandBuffer->cmd;
        dispatchParameters.resource = zbuff;

        FfxErrorCode errorCode = ffxSpdContextDispatch(&context, &dispatchParameters);
        Close();
    }
};

// Two-phase culling (culling.hlsl): the early pass runs against last frame's depth, the late one against
// what the early one drew. Both fill the same lists, each drawn by the GBuffer pass that follows it.
class Culling : public Pass
{
    const bool late;
    ViewResource hzb;
    Components::Handle<Components::Shader> cullingResetShader;
    Components::Handle<Components::Shader> cullingInstancesShader;
    Components::Handle<Components::Shader> cullingCountMeshletsDispatchShader;
    Components::Handle<Components::Shader> cullingMeshletsShader;
    Components::Handle<Components::Shader> sortPrefixShader;
    Components::Handle<Components::Shader> sortScatterShader;
    Components::Handle<Components::Shader> buildMeshDispatchShader;
    Components::Handle<Components::Shader> instancePrefixShader;
public:
    Culling(bool late) : late(late), hzb{ this, late ? "depthDownSampleLate" : "depthDownSample" } {}

    virtual void On(View* view, ID3D12CommandQueue* queue, String _name, PerFrame<CommandBuffer>* _dependency, PerFrame<CommandBuffer>* _dependency2) override
    {
        Pass::On(view, queue, _name, _dependency, _dependency2);
        ZoneScoped;
        cullingResetShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\culling.hlsl|Reset");
        cullingInstancesShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\culling.hlsl|Instances");
        cullingCountMeshletsDispatchShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\culling.hlsl|Count");
        cullingMeshletsShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\culling.hlsl|Meshlets");
        sortPrefixShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\culling.hlsl|SortPrefix");
        sortScatterShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\culling.hlsl|SortScatter");
        buildMeshDispatchShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\culling.hlsl|BuildMeshDispatch");
        instancePrefixShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\culling.hlsl|InstancePrefix");
    }

#ifndef SEED_DEPLOY
    uint readBackBuckets = 0;
    uint droppedLogged = 0;
    // own copies: the other phase overwrites the lists in the same frame. The last three only for
    // CullingBench.h (options.cullingReadBack).
    Resource meshletsCounterReadBack;
    Resource meshDispatchArgsReadBack;
    Resource meshletsCulledArgsReadBack;
    Resource instanceMeshletRangesReadBack;
    Resource instancesCounterReadBack;

    template<typename T>
    static T* Map(Resource& readBack)
    {
        T* data = nullptr;
        if (readBack.GetResource() != nullptr)
            readBack.GetResource()->Map(0, nullptr, (void**)&data);
        return data;
    }
    static void Unmap(Resource& readBack) { readBack.GetResource()->Unmap(0, nullptr); }

    // Meshlets that passed culling but had no room left in their bucket (BuildMeshDispatchArgs clamps
    // each bucket's draw to its capacity): wanted (meshletsCounter) minus drawn (meshDispatchArgs),
    // read back from an earlier frame, logged when it changes.
    void LogDroppedMeshlets(View* view)
    {
        if (readBackBuckets == 0)
            return;
        uint* wanted = Map<uint>(meshletsCounterReadBack);
        HLSL::MeshDispatchArgs* drawn = Map<HLSL::MeshDispatchArgs>(meshDispatchArgsReadBack);
        uint dropped = 0;
        for (uint b = 0; b < readBackBuckets; b++)
            dropped += wanted[b] > drawn[b].meshletCount ? wanted[b] - drawn[b].meshletCount : 0;
        Unmap(meshDispatchArgsReadBack);
        Unmap(meshletsCounterReadBack);
        if (dropped != droppedLogged)
            IOs::Log("Culling: {} visible meshlets dropped, their shader bucket is too small", dropped);
        droppedLogged = dropped;
    }

    void ReadBackDrawCounts(View* view)
    {
        uint counters = view->viewContext.meshletsCounter.ReadBack(commandBuffer.Get(), meshletsCounterReadBack);
        uint args = view->viewContext.meshDispatchArgs.ReadBack(commandBuffer.Get(), meshDispatchArgsReadBack);
        readBackBuckets = std::min({ counters, args, (uint)view->viewWorld.shaderBuckets.size() });
        if (options.cullingReadBack)
        {
            view->viewContext.meshletsCulledArgs.ReadBack(commandBuffer.Get(), meshletsCulledArgsReadBack);
            view->viewContext.instanceMeshletRanges.ReadBack(commandBuffer.Get(), instanceMeshletRangesReadBack);
            view->viewContext.instancesCounter.ReadBack(commandBuffer.Get(), instancesCounterReadBack);
        }
    }

    void Off() override
    {
        Pass::Off();
        for (Resource* readBack : { &meshletsCounterReadBack, &meshDispatchArgsReadBack, &meshletsCulledArgsReadBack, &instanceMeshletRangesReadBack, &instancesCounterReadBack })
            readBack->Release();
        readBackBuckets = 0;
    }
#endif

    void Render(View* view) override
    {
        ZoneScoped;
        Open();
#ifndef SEED_DEPLOY
        LogDroppedMeshlets(view);
#endif

        view->viewContext.instancesCulledArgs.GetResource().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT, D3D12_RESOURCE_STATE_COMMON);
        // the culled lists are read by the GBuffer mesh shaders (SRV), only meshDispatchArgs is an indirect argument
        view->viewContext.meshletsCulledArgs.GetResource().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COMMON);
        view->viewContext.meshletsCulledArgsSorted.GetResource().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COMMON);
        view->viewContext.meshDispatchArgs.GetResource().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT, D3D12_RESOURCE_STATE_COMMON);

        auto commonResourcesIndicesAddress = constantBuffer.PushConstantBuffer(&view->viewWorld.commonResourcesIndices);
        const bool sort = options.frontToBackSort && !late; // the late list is short, most of its occluders are drawn
        HLSL::ViewContext viewContext = view->viewContext.viewContext;
        viewContext.cullingLate = late ? 1 : 0;
        viewContext.frontToBackSort = sort ? 1 : 0;
        viewContext.HZB = hzb.Get().srv.offset;
        auto viewContextAddress = constantBuffer.PushConstantBuffer(&viewContext);
        auto raytracingContextAddress = constantBuffer.PushConstantBuffer(&view->raytracingContext.rtParameters);

        { GPUMarker marker(commandBuffer.Get(), "cullingReset");
            Shader& reset = *assetLibrary.Get<Shader>(cullingResetShader, 0, cullingResetShader.Get().id, true);
            commandBuffer->SetCompute(reset, commonResourcesIndicesAddress, viewContextAddress, 0, raytracingContextAddress);
            commandBuffer->cmd->Dispatch(1, 1, 1);
        }

        view->viewContext.instancesCounter.GetResource().Barrier(commandBuffer.Get());

        { GPUMarker marker(commandBuffer.Get(), "cullingInstances");
            Shader& cullingInstances = *assetLibrary.Get<Shader>(cullingInstancesShader, 0, cullingInstancesShader.Get().id, true);
            commandBuffer->SetCompute(cullingInstances, commonResourcesIndicesAddress, viewContextAddress, 0, raytracingContextAddress);
            commandBuffer->cmd->Dispatch(cullingInstances.DispatchX(view->viewWorld.commonResourcesIndices.instanceCount), 1, 1);
        }

        view->viewContext.instanceMeshletRanges.GetResource().Barrier(commandBuffer.Get());

        // per-instance meshlet counts -> exclusive prefix (read by CullingMeshlets) + total in counter[0]
        { GPUMarker marker(commandBuffer.Get(), "instancePrefix");
            Shader& instancePrefix = *assetLibrary.Get<Shader>(instancePrefixShader, 0, instancePrefixShader.Get().id, true);
            commandBuffer->SetCompute(instancePrefix, commonResourcesIndicesAddress, viewContextAddress, 0, raytracingContextAddress);
            commandBuffer->cmd->Dispatch(1, 1, 1);
        }

        view->viewContext.instanceMeshletRanges.GetResource().Barrier(commandBuffer.Get());
        view->viewContext.instancesCounter.GetResource().Barrier(commandBuffer.Get());

        { GPUMarker marker(commandBuffer.Get(), "cullingCount");
            Shader& cullingCountMeshletsDispatch = *assetLibrary.Get<Shader>(cullingCountMeshletsDispatchShader, 0, cullingCountMeshletsDispatchShader.Get().id, true);
            commandBuffer->SetCompute(cullingCountMeshletsDispatch, commonResourcesIndicesAddress, viewContextAddress, 0, raytracingContextAddress);
            commandBuffer->cmd->Dispatch(1, 1, 1);
        }

        view->viewContext.instancesCulledArgs.GetResource().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT);

        { GPUMarker marker(commandBuffer.Get(), "cullingMeshlets");
            Shader& cullingMeshlets = *assetLibrary.Get<Shader>(cullingMeshletsShader, 0, cullingMeshletsShader.Get().id, true);
            commandBuffer->SetCompute(cullingMeshlets, commonResourcesIndicesAddress, viewContextAddress, 0, raytracingContextAddress);
            commandBuffer->cmd->ExecuteIndirect(cullingMeshlets.commandSignature, 1, view->viewContext.instancesCulledArgs.GetResourcePtr(), 0, nullptr, 0);
        }

        if (sort)
        {
            view->viewContext.meshletsCulledArgs.GetResource().Barrier(commandBuffer.Get());
            view->viewContext.meshletsCounter.GetResource().Barrier(commandBuffer.Get());
            view->viewContext.meshletBuckets.GetResource().Barrier(commandBuffer.Get());
            view->viewContext.sortHistogram.GetResource().Barrier(commandBuffer.Get());

            uint sortElements = view->viewContext.meshletsCulledArgs.Size();

            { GPUMarker marker(commandBuffer.Get(), "sortPrefix");
                Shader& sortPrefix = *assetLibrary.Get<Shader>(sortPrefixShader, 0, sortPrefixShader.Get().id, true);
                commandBuffer->SetCompute(sortPrefix, commonResourcesIndicesAddress, viewContextAddress);
                commandBuffer->cmd->Dispatch(1, 1, 1);
            }

            view->viewContext.sortHistogram.GetResource().Barrier(commandBuffer.Get());

            { GPUMarker marker(commandBuffer.Get(), "sortScatter");
                Shader& sortScatter = *assetLibrary.Get<Shader>(sortScatterShader, 0, sortScatterShader.Get().id, true);
                commandBuffer->SetCompute(sortScatter, commonResourcesIndicesAddress, viewContextAddress);
                commandBuffer->cmd->Dispatch(sortScatter.DispatchX(sortElements), 1, 1);
            }
        }

        // every bucket counter is final once CullingMeshlets is done (the sort doesn't touch them)
        view->viewContext.meshletsCounter.GetResource().Barrier(commandBuffer.Get());

        { GPUMarker marker(commandBuffer.Get(), "buildMeshDispatch");
            Shader& buildMeshDispatch = *assetLibrary.Get<Shader>(buildMeshDispatchShader, 0, buildMeshDispatchShader.Get().id, true);
            commandBuffer->SetCompute(buildMeshDispatch, commonResourcesIndicesAddress, viewContextAddress);
            commandBuffer->cmd->Dispatch(buildMeshDispatch.DispatchX((uint)view->viewWorld.shaderBuckets.size()), 1, 1);
        }

#ifndef SEED_DEPLOY
        ReadBackDrawCounts(view);
#endif

        // unconditional (was inside the sort branch): the frame-start transition above always assumes this state
        view->viewContext.meshletsCulledArgsSorted.GetResource().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        view->viewContext.meshletsCulledArgs.GetResource().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        view->viewContext.meshDispatchArgs.GetResource().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT);

        Close();
    }
};

class GBuffers : public Pass
{
    // Visibility buffer: the draws only write visibility (which triangle, common.hlsl PackVisibility)
    // and motion. Every screen pass resolves what it needs from it (GetVisibilityHit / GetPrimarySurface,
    // GetGBufferCameraData(pixel, true) for the vertex normal); DLSS-RR's guides (albedo,
    // specularAlbedo, normal) are owned and resolved by the DLSS pass, right before it evaluates.
    ViewResource visibility{ this, "visibility", ViewTexture::RenderTarget(DXGI_FORMAT_R32G32_UINT) };
    ViewResource depth{ this, "depth", ViewTexture::Depth() };
    // R16G16_FLOAT (DLSS / DLSS-RR accept it; uv-space values keep ~3 significant digits, ~0.5 px at
    // half a screen of motion). The PSO format comes from the `// DXGI_FORMAT_R16G16_FLOAT` declared
    // on meshCommon.hlsli's SV_Target1 (Loading.h ParseDeclaredTarget): reflection alone would say
    // R32G32_FLOAT for a float2, and a PSO / RTV format mismatch is undefined (it once lost every
    // motion vector). Change both together.
    ViewResource motion{ this, "motion", ViewTexture::RenderTarget(DXGI_FORMAT_R16G16_FLOAT) };
    ViewResource overdraw{ this, "overdraw" }; // per-pixel atomic counter for the overdraw heatmap, created on demand (View::OverdrawTarget)

    // Surface haze maps (structs.hlsl HazeLayer, hazeMap.hlsl), one set per active haze layer: the
    // GBuffer pixel shaders splat into splat, Render resolves it into maps[frame % 2] after the draws,
    // and FogMedium (compute queue, which never waits for this pass) reads the other one, last
    // frame's: the graphics queue only reaches the next frame's resolve after Forward, which waits
    // for AtmosphericScattering.
public:
    struct HazeLayerMaps
    {
        Resource splat;       // R32_UINT, the levels side by side
        Resource maps[2];     // R32G32_UINT
        uint resolution = 0;  // 0: no maps
        int4 origin = int4(0, 0, 0, 0);
        bool hasOrigin = false;
        bool cleared = false;
    };
    static constexpr float hazeCoverage[HLSL::HazeMapLevels] = { 128.0f, 1024.0f }; // m, window side per level
    HazeLayerMaps hazeLayerMaps[HLSL::HazeLayerCount];
    uint hazeActiveMask = 0;
private:
    Components::Handle<Components::Shader> hazeClearShader;

    void ReleaseHazeMaps(HazeLayerMaps& maps, bool deferred)
    {
        maps.splat.Release(deferred);
        maps.maps[0].Release(deferred);
        maps.maps[1].Release(deferred);
        maps.resolution = 0;
    }

public:
    // PushConstantBuffer copies its full 512-byte stride
    static D3D12_GPU_VIRTUAL_ADDRESS PushHazeParams(uint layerIndex, uint y = 0, uint z = 0)
    {
        uint params[512 / sizeof(uint)] = { layerIndex, y, z };
        return constantBuffer.PushConstantBuffer(params);
    }

    // Called once per frame after View::frame advanced (MainView::UploadAndSetup). layers: the
    // artistic fields per layer index, resolution 0 for a slot without a HazeLayer; fills the map
    // fields, (re)creates the maps of layers that appeared or changed resolution. Returns the active mask
    uint SetupHazeMaps(View* view, float3 cameraPos, HLSL::HazeLayer* layers)
    {
        uint activeMask = 0;
        for (uint i = 1; i < HLSL::HazeLayerCount; i++)
        {
            HLSL::HazeLayer& layer = layers[i];
            HazeLayerMaps& maps = hazeLayerMaps[i];
            layer.splatIndex = HLSL::invalidUINT;
            layer.writeIndex = HLSL::invalidUINT;
            layer.readIndex = HLSL::invalidUINT;
            layer.readable = 0;
            if (layer.resolution == 0)
            {
                if (maps.resolution != 0)
                    ReleaseHazeMaps(maps, true);
                continue;
            }
            if (maps.resolution != layer.resolution)
            {
                // CreateTexture defers the release of the previous texture
                uint2 size = uint2(layer.resolution * HLSL::HazeMapLevels, layer.resolution);
                maps.splat.CreateTexture(size, DXGI_FORMAT_R32_UINT, false, "hazeSplat");
                maps.maps[0].CreateTexture(size, DXGI_FORMAT_R32G32_UINT, false, "hazeMap0");
                maps.maps[1].CreateTexture(size, DXGI_FORMAT_R32G32_UINT, false, "hazeMap1");
                maps.resolution = layer.resolution;
                maps.hasOrigin = false;
                maps.cleared = false;
            }

            float texelSize[HLSL::HazeMapLevels];
            int origin[HLSL::HazeMapLevels * 2];
            for (uint level = 0; level < HLSL::HazeMapLevels; level++)
            {
                texelSize[level] = hazeCoverage[level] / (float)layer.resolution;
                origin[level * 2 + 0] = (int)floorf((float)cameraPos.x / texelSize[level]) - (int)layer.resolution / 2;
                origin[level * 2 + 1] = (int)floorf((float)cameraPos.z / texelSize[level]) - (int)layer.resolution / 2;
            }
            int4 currentOrigin = int4(origin[0], origin[1], origin[2], origin[3]);
            layer.origin = currentOrigin;
            layer.previousOrigin = maps.hasOrigin ? maps.origin : currentOrigin;
            layer.texelSize = float4(texelSize[0], texelSize[1], 0.0f, 0.0f);
            layer.splatIndex = maps.splat.uav.offset;
            layer.writeIndex = maps.maps[view->frame % 2].uav.offset;
            layer.readIndex = maps.maps[(view->frame + 1) % 2].srv.offset;
            layer.readable = maps.cleared ? 1 : 0;
            maps.origin = currentOrigin;
            maps.hasOrigin = true;
            activeMask |= 1u << i;
        }
        hazeActiveMask = activeMask;
        return activeMask;
    }

    void On(View* view, ID3D12CommandQueue* queue, String _name, PerFrame<CommandBuffer>* _dependency, PerFrame<CommandBuffer>* _dependency2) override
    {
        Pass::On(view, queue, _name, _dependency, _dependency2);
        ZoneScoped;
        hazeClearShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\hazeMap.hlsl|Clear");
        hazeActiveMask = 0;

        Open();
        visibility.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_RENDER_TARGET);
        motion.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_RENDER_TARGET);
        commandBuffer.Get().cmd->DiscardResource(visibility.Get().GetResource(), nullptr);
        commandBuffer.Get().cmd->DiscardResource(motion.Get().GetResource(), nullptr);
        commandBuffer.Get().cmd->DiscardResource(depth.Get().GetResource(), nullptr);
        visibility.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COMMON);
        motion.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COMMON);
        Close();
        ExecuteNow();
    }
    void Off() override
    {
        Pass::Off();
        ZoneScoped;
        for (HazeLayerMaps& maps : hazeLayerMaps)
            if (maps.resolution != 0)
                ReleaseHazeMaps(maps, false);
    }
    void Render(View* view) override
    {
        ZoneScoped;
        Open();

        visibility.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_RENDER_TARGET);
        motion.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_RENDER_TARGET);

        // the flag, not options: it is only set once the target exists (SetupEditorParams), and it is
        // what the pixel shaders test before writing the counter
        bool overdrawEnabled = (view->editorContext.editorContext.debugFlags & HLSL::EditorDebugOverdraw) != 0;
        if (overdrawEnabled)
        {
            float clearOverdraw[4] = { 0, 0, 0, 0 };
            overdraw.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_RENDER_TARGET);
            commandBuffer->cmd->ClearRenderTargetView(overdraw.Get().rtv.handle, clearOverdraw, 0, nullptr);
            overdraw.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        }

        auto commonResourcesIndicesAddress = constantBuffer.PushConstantBuffer(&view->viewWorld.commonResourcesIndices);
        auto viewContextAddress = constantBuffer.PushConstantBuffer(&view->viewContext.viewContext);
        auto editorContextAddress = constantBuffer.PushConstantBuffer(&view->editorContext.editorContext);

        // Haze maps: new maps are uninitialized, clear them first; then the splats go UAV for the draws
        auto bindHaze = [&](Components::Handle<Components::Shader>& shaderHandle)
        {
            Shader& shader = *assetLibrary.Get<Shader>(shaderHandle, 0, shaderHandle.Get().id, true);
            commandBuffer->SetCompute(shader, commonResourcesIndicesAddress, viewContextAddress);
        };
        for (uint i = 1; i < HLSL::HazeLayerCount; i++)
        {
            if (!(hazeActiveMask & (1u << i)))
                continue;
            HazeLayerMaps& maps = hazeLayerMaps[i];
            maps.splat.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            if (!maps.cleared)
            {
                bindHaze(hazeClearShader);
                commandBuffer->cmd->SetComputeRootConstantBufferView(Custom1Register, PushHazeParams(i, maps.maps[0].uav.offset, maps.maps[1].uav.offset));
                maps.maps[0].Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                maps.maps[1].Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                commandBuffer->cmd->Dispatch((maps.resolution * HLSL::HazeMapLevels + 7) / 8, (maps.resolution + 7) / 8, 1);
                maps.maps[0].Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
                maps.maps[1].Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
                maps.splat.Barrier(commandBuffer.Get());
                maps.cleared = true;
            }
        }

        // order = mesh.hlsl PS_OUTPUT (meshCommon.hlsli)
        SetupView(view, { &visibility.Get(), &motion.Get() }, true, &depth.Get(), true, false);

        DrawBuckets(commandBuffer.Get(), view, options.frontToBackSort);

        Close();
    }

    // The culled lists as they stand, one draw per shader bucket, into the targets SetupView bound.
    static void DrawBuckets(CommandBuffer& commandBuffer, View* view, bool sorted)
    {
        auto commonResourcesIndicesAddress = constantBuffer.PushConstantBuffer(&view->viewWorld.commonResourcesIndices);
        auto viewContextAddress = constantBuffer.PushConstantBuffer(&view->viewContext.viewContext);
        auto editorContextAddress = constantBuffer.PushConstantBuffer(&view->editorContext.editorContext);

        for (uint bucketIndex = 0; bucketIndex < view->viewWorld.shaderBuckets.size(); bucketIndex++)
        {
            ShaderBucketInfo& bucket = view->viewWorld.shaderBuckets[bucketIndex];
            if (bucket.meshletCount == 0)
                continue;

            Shader* shader = assetLibrary.Loaded<Shader>(bucket.shaderAssetId); // held by the bucket's materials
            if (!shader)
                continue;

            // one GPU Trace sub-range per bucket, named after its shader variation (e.g. "mesh.hlsl|DefaultG")
            std::string bucketName = "bucket" + std::to_string(bucketIndex);
            if (AssetCatalog::Asset* asset = assetLibrary.Find(bucket.shaderAssetId))
            {
                std::string path = asset->path.c_str();
                bucketName = path.substr(path.find_last_of("\\/") + 1);
            }
            GPUMarker marker(commandBuffer, bucketName.c_str());

            commandBuffer.SetGraphic(*shader, commonResourcesIndicesAddress, viewContextAddress, editorContextAddress);
            if (!bucket.doubleSided && shader->psoCullBack)
                commandBuffer.cmd->SetPipelineState(shader->psoCullBack); // same root signature: the CBVs stay bound

            // One DispatchMesh for the whole bucket (GPU-built by culling.hlsl BuildMeshDispatchArgs);
            // each mesh-shader group reads its meshlet at drawBase + flattened group id. The sorted
            // copy of bucket 0 starts at 0 in its own buffer, flagged by meshDrawSortedBit.
            uint drawBase = (bucketIndex == 0 && sorted) ? HLSL::meshDrawSortedBit : bucket.baseOffset;
            commandBuffer.cmd->SetGraphicsRoot32BitConstant(InstanceIndexIndirectRegister, drawBase, 0);
            commandBuffer.cmd->ExecuteIndirect(shader->commandSignature, 1, view->viewContext.meshDispatchArgs.GetResourcePtr(), (UINT64)bucketIndex * sizeof(HLSL::MeshDispatchArgs), nullptr, 0);
        }
    }
};

// The late phase: what the late culling found visible after all, on top of the early draw. The targets
// are final after it.
class GBuffersLate : public Pass
{
    GBuffers& gBuffers;
    ViewResource visibility{ this, "visibility" };
    ViewResource depth{ this, "depth" };
    ViewResource motion{ this, "motion" };
    ViewResource overdraw{ this, "overdraw" };
    Components::Handle<Components::Shader> hazeResolveShader;
    Components::Handle<Components::Shader> hazeClearSplatShader;
public:
    GBuffersLate(GBuffers& gBuffers) : gBuffers(gBuffers) {}

    void On(View* view, ID3D12CommandQueue* queue, String _name, PerFrame<CommandBuffer>* _dependency, PerFrame<CommandBuffer>* _dependency2) override
    {
        Pass::On(view, queue, _name, _dependency, _dependency2);
        ZoneScoped;
        hazeResolveShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\hazeMap.hlsl|Resolve");
        hazeClearSplatShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\hazeMap.hlsl|ClearSplat");
    }

    void Render(View* view) override
    {
        ZoneScoped;
        Open();

        SetupView(view, { &visibility.Get(), &motion.Get() }, false, &depth.Get(), false, false);
        GBuffers::DrawBuckets(commandBuffer.Get(), view, false);

        visibility.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COMMON);
        motion.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COMMON);

        if ((view->editorContext.editorContext.debugFlags & HLSL::EditorDebugOverdraw) != 0)
            overdraw.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);

        depth.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_COMMON);

        // Haze map resolve per layer: this frame's splats (blurred) + last frame's map -> this frame's
        // map, then the splats are cleared (after a barrier: the blur reads neighbouring splats)
        if (gBuffers.hazeActiveMask != 0)
        {
            GPUMarker marker(commandBuffer.Get(), "hazeMapResolve");
            auto commonResourcesIndicesAddress = constantBuffer.PushConstantBuffer(&view->viewWorld.commonResourcesIndices);
            auto viewContextAddress = constantBuffer.PushConstantBuffer(&view->viewContext.viewContext);
            auto bindHaze = [&](Components::Handle<Components::Shader>& shaderHandle)
            {
                Shader& shader = *assetLibrary.Get<Shader>(shaderHandle, 0, shaderHandle.Get().id, true);
                commandBuffer->SetCompute(shader, commonResourcesIndicesAddress, viewContextAddress);
            };
            for (uint i = 1; i < HLSL::HazeLayerCount; i++)
            {
                if (!(gBuffers.hazeActiveMask & (1u << i)))
                    continue;
                GBuffers::HazeLayerMaps& maps = gBuffers.hazeLayerMaps[i];
                Resource& hazeWrite = maps.maps[view->frame % 2];
                Resource& hazeRead = maps.maps[(view->frame + 1) % 2];
                uint dispatchX = (maps.resolution * HLSL::HazeMapLevels + 7) / 8;
                uint dispatchY = (maps.resolution + 7) / 8;
                auto hazeParamsAddress = GBuffers::PushHazeParams(i);

                maps.splat.Barrier(commandBuffer.Get());
                hazeRead.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                hazeWrite.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                bindHaze(hazeResolveShader);
                commandBuffer->cmd->SetComputeRootConstantBufferView(Custom1Register, hazeParamsAddress);
                commandBuffer->cmd->Dispatch(dispatchX, dispatchY, 1);
                hazeWrite.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
                hazeRead.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COMMON);

                maps.splat.Barrier(commandBuffer.Get());
                bindHaze(hazeClearSplatShader);
                commandBuffer->cmd->SetComputeRootConstantBufferView(Custom1Register, hazeParamsAddress);
                commandBuffer->cmd->Dispatch(dispatchX, dispatchY, 1);
                maps.splat.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
            }
        }

        Close();
    }
};

class LightingProbes : public Pass
{
    RayShader rayDispatchShader;
    Components::Handle<Components::Shader> resolveShader;
    Components::Handle<Components::Shader> lightTilesShader;
    ViewResource depth{ this, "depth" };
    ViewResource lightTiles{ this, "lightTiles" }; // read by the probes here, then by Lighting

public:
    void On(View* view, ID3D12CommandQueue* queue, String _name, PerFrame<CommandBuffer>* _dependency, PerFrame<CommandBuffer>* _dependency2) override
    {
        Pass::On(view, queue, _name, _dependency, _dependency2);
        ZoneScoped;

        lightTiles.Get().CreateBuffer<uint>(HLSL::LightTileCount(view->renderResolution.x) * HLSL::LightTileCount(view->renderResolution.y) * HLSL::LightTileEntries, "lightTiles");
        lightTilesShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\lightList.hlsl|Tiles");
        rayDispatchShader.On("src\\Shaders\\pathtracer.hlsl|Update");
        resolveShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\SHARCResolve.hlsl|sharcResolve");

    }
    void Render(View* view) override
    {
        ZoneScoped;
        Open();

        auto commonResourcesIndicesAddress = constantBuffer.PushConstantBuffer(&view->viewWorld.commonResourcesIndices);
        auto viewContextAddress = constantBuffer.PushConstantBuffer(&view->viewContext.viewContext);
        auto editorContextAddress = constantBuffer.PushConstantBuffer(&view->editorContext.editorContext);
        auto raytracingContextAddress = constantBuffer.PushConstantBuffer(&view->raytracingContext.rtParameters);

        // GBuffers::Render leaves depth in COMMON; this dispatch reads it (GetGBufferCameraData) as a
        // plain Texture2D SRV, which for a DEPTH_STENCIL-flagged resource is never implicitly promoted.
        // Returned to COMMON right after so Lighting::Render (next consumer) finds it where it expects.
        // NOTE: this pass runs on the COMPUTE queue -- DEPTH_READ/DEPTH_WRITE aren't legal resource
        // states on a compute command list (only DIRECT lists touch the depth-stencil pipeline stage),
        // so this is NON_PIXEL_SHADER_RESOURCE alone, unlike the DEPTH_READ-combined bracket used for
        // this same resource in the graphics-queue passes (Lighting, PostProcessHalfRes, GPUDebug, DLSS).
        depth.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);

        // The lights of each tile of the screen, from last frame's feedback, which Lighting then replaces
        {
            GPUMarker marker(commandBuffer.Get(), "lightTiles");
            Shader& tiles = *assetLibrary.Get<Shader>(lightTilesShader, 0, lightTilesShader.Get().id, true);
            commandBuffer->SetCompute(tiles, commonResourcesIndicesAddress, viewContextAddress, editorContextAddress, raytracingContextAddress);
            commandBuffer->cmd->Dispatch(HLSL::LightTileCount(view->renderResolution.x), HLSL::LightTileCount(view->renderResolution.y), 1);
        }
        lightTiles.Get().Barrier(commandBuffer.Get());

        // Trace rays with updatte defined (very low resolution, only for SHARC update)
        Shader& rayDispatch = rayDispatchShader.Get();
        // global root sig for ray tracing is the same as compute shaders
        commandBuffer->SetRaytracing(rayDispatch, commonResourcesIndicesAddress, viewContextAddress, editorContextAddress, raytracingContextAddress);

        D3D12_DISPATCH_RAYS_DESC drd = rayDispatch.GetRTDesc();
        drd.Width = (uint)((float)view->renderResolution.x / view->raytracingContext.rtParameters.probeDownsampling);
        drd.Height = (uint)((float)view->renderResolution.y / view->raytracingContext.rtParameters.probeDownsampling);

        {
            GPUMarker marker(commandBuffer.Get(), "probesTrace");
            commandBuffer->cmd->DispatchRays(&drd);
        }

        depth.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COMMON);

        view->raytracingContext.SHARCAccumulation.Barrier(commandBuffer.Get());

        // close the "lightingProbes" zone (SHARC update trace) and time the resolve separately
        profiler.EndProfile(commandBuffer.Get());
        profiler.StartProfile(commandBuffer.Get(), "sharcResolve");

        Shader& resolve = *assetLibrary.Get<Shader>(resolveShader, 0, resolveShader.Get().id, true);
        commandBuffer->SetCompute(resolve, commonResourcesIndicesAddress, viewContextAddress, editorContextAddress, raytracingContextAddress);

        {
            GPUMarker marker(commandBuffer.Get(), "sharcResolve");
            commandBuffer->cmd->Dispatch(resolve.DispatchX(view->raytracingContext.rtParameters.SHARCEntriesNum), 1, 1);
        }

        Close();
    }
};

class Lighting : public Pass
{
    ViewResource lighted{ this, "lighted", ViewTexture::RenderTarget(DXGI_FORMAT_R16G16B16A16_FLOAT) };
    ViewResource specularHitDistance{ this, "specularHitDistance", ViewTexture::Texture(DXGI_FORMAT_R16_FLOAT) };
    ViewResource responsivityMask{ this, "responsivityMask", ViewTexture::Texture(DXGI_FORMAT_R16_FLOAT) }; // DLSS-RR responsivity (R16F or R8_SNORM), > 0 = moving-object shadow
    // responsivity.hlsl inputs: pathtracer.hlsl's raw this-frame flags, and the ping-pong presence history
    ViewResource responsivityRaw{ this, "responsivityRaw", ViewTexture::Texture(DXGI_FORMAT_R8_UNORM) };
    ViewResource responsivityHistory0{ this, "responsivityHistory0", ViewTexture::Texture(DXGI_FORMAT_R16_FLOAT) }; // R16F: R8 decay would stall on rounding
    ViewResource responsivityHistory1{ this, "responsivityHistory1", ViewTexture::Texture(DXGI_FORMAT_R16_FLOAT) };
    ViewResource lightFeedback{ this, "lightFeedback", ViewTexture::Texture(DXGI_FORMAT_R32_UINT) }; // read by the next frame's LightList
    ViewResource depth{ this, "depth" };
    RayShader rayDispatchShader;
    Components::Handle<Components::Shader> responsivityShader;

public:
    void On(View* view, ID3D12CommandQueue* queue, String _name, PerFrame<CommandBuffer>* _dependency, PerFrame<CommandBuffer>* _dependency2) override
    {
        Pass::On(view, queue, _name, _dependency, _dependency2);
        ZoneScoped;
        rayDispatchShader.On("src\\Shaders\\pathtracer.hlsl|Query");
        responsivityShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\responsivity.hlsl|Responsivity");

        Open();
        // a render target heap resource is undefined until a Discard / Clear: the compute writes don't
        // count, and GPUDebug draws lines into lighted as a render target
        lighted.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_RENDER_TARGET);
        commandBuffer.Get().cmd->DiscardResource(lighted.Get().GetResource(), nullptr);
        lighted.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        specularHitDistance.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        responsivityMask.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        responsivityRaw.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        responsivityHistory0.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        responsivityHistory1.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        lightFeedback.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        Close();
        ExecuteNow();
    }
    void Render(View* view) override
    {
        ZoneScoped;
        Open();

        auto commonResourcesIndicesAddress = constantBuffer.PushConstantBuffer(&view->viewWorld.commonResourcesIndices);
        auto viewContextAddress = constantBuffer.PushConstantBuffer(&view->viewContext.viewContext);
        auto editorContextAddress = constantBuffer.PushConstantBuffer(&view->editorContext.editorContext);
        auto raytracingContextAddress = constantBuffer.PushConstantBuffer(&view->raytracingContext.rtParameters);

        depth.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_DEPTH_READ | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);

        lightFeedback.Get().Barrier(commandBuffer.Get()); // LightingProbes read it to build the light tiles

        // Path trace: direct + indirect light into lighted
        Shader& rayDispatch = rayDispatchShader.Get();
        // global root sig for ray tracing is the same as compute shaders
        commandBuffer->SetRaytracing(rayDispatch, commonResourcesIndicesAddress, viewContextAddress, editorContextAddress, raytracingContextAddress);
        D3D12_DISPATCH_RAYS_DESC drd = rayDispatch.GetRTDesc();
        drd.Width = view->renderResolution.x;
        drd.Height = view->renderResolution.y;
        {
            GPUMarker marker(commandBuffer.Get(), "lightingTrace");
            commandBuffer->cmd->DispatchRays(&drd);
        }

        lighted.Get().Barrier(commandBuffer.Get());
        specularHitDistance.Get().Barrier(commandBuffer.Get());
        responsivityRaw.Get().Barrier(commandBuffer.Get());
        lightFeedback.Get().Barrier(commandBuffer.Get());

        // DLSS-RR responsivity mask: dilate the raw shadow flags, add the reprojected decayed history
        {
            GPUMarker marker(commandBuffer.Get(), "responsivity");
            Shader& responsivity = *assetLibrary.Get<Shader>(responsivityShader, 0, responsivityShader.Get().id, true);
            commandBuffer->SetCompute(responsivity, commonResourcesIndicesAddress, viewContextAddress, editorContextAddress, raytracingContextAddress);
            commandBuffer->cmd->Dispatch(responsivity.DispatchX(view->renderResolution.x), responsivity.DispatchY(view->renderResolution.y), 1);
        }
        responsivityMask.Get().Barrier(commandBuffer.Get());
        responsivityHistory0.Get().Barrier(commandBuffer.Get());
        responsivityHistory1.Get().Barrier(commandBuffer.Get());

        depth.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_DEPTH_READ | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_DEPTH_WRITE);

        Close();
    }
};

class GPUDebugInit : public Pass
{
    Components::Handle<Components::Shader> indirectDebugInitShader;

public:
    void On(View* view, ID3D12CommandQueue* queue, String _name, PerFrame<CommandBuffer>* _dependency, PerFrame<CommandBuffer>* _dependency2) override
    {
        Pass::On(view, queue, _name, _dependency, _dependency2);
        ZoneScoped;
        indirectDebugInitShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\debug.hlsl|DebugInit");
    }
    void Render(View* view) override
    {
        ZoneScoped;
        Open();

        auto commonResourcesIndicesAddress = constantBuffer.PushConstantBuffer(&view->viewWorld.commonResourcesIndices);
        auto viewContextAddress = constantBuffer.PushConstantBuffer(&view->viewContext.viewContext);
        auto editorContextAddress = constantBuffer.PushConstantBuffer(&view->editorContext.editorContext);

        Shader& debugInit = *assetLibrary.Get<Shader>(indirectDebugInitShader, 0, indirectDebugInitShader.Get().id, true);
        commandBuffer->SetCompute(debugInit, commonResourcesIndicesAddress, viewContextAddress, editorContextAddress);
        commandBuffer->cmd->Dispatch(1, 1, 1);

        Close();
    }
};

class GPUDebug : public Pass
{
    ViewResource lighted{ this, "lighted" };
    ViewResource depth{ this, "depth" };
    ViewResource overdraw{ this, "overdraw" };
    Components::Handle<Components::Shader> indirectDebugShader;
    Components::Handle<Components::Shader> cpuDebugShader;
    Components::Handle<Components::Shader> selectionShader;
    Components::Handle<Components::Shader> debugBuffersShader;

public:
    void On(View* view, ID3D12CommandQueue* queue, String _name, PerFrame<CommandBuffer>* _dependency, PerFrame<CommandBuffer>* _dependency2) override
    {
        Pass::On(view, queue, _name, _dependency, _dependency2);
        ZoneScoped;
        indirectDebugShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\debug.hlsl|Debug");
        cpuDebugShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\debug.hlsl|DebugCPU");
        selectionShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\selection.hlsl|Selection");
        debugBuffersShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\debugBuffers.hlsl|Lighting");
    }
    void Render(View* view) override
    {
        ZoneScoped;
        Open();

        auto commonResourcesIndicesAddress = constantBuffer.PushConstantBuffer(&view->viewWorld.commonResourcesIndices);
        auto viewContextAddress = constantBuffer.PushConstantBuffer(&view->viewContext.viewContext);
        auto editorContextAddress = constantBuffer.PushConstantBuffer(&view->editorContext.editorContext);
        auto rtParametersAddress = constantBuffer.PushConstantBuffer(&view->raytracingContext.rtParameters);


        Shader& selection = *assetLibrary.Get<Shader>(selectionShader, 0, selectionShader.Get().id, true);
        commandBuffer->SetCompute(selection, commonResourcesIndicesAddress, viewContextAddress, editorContextAddress, rtParametersAddress);

        commandBuffer->cmd->Dispatch(1, 1, 1);

        view->editorContext.selectionResult.ReadBack(commandBuffer.Get());

        //move the reading of objectID outside graphic code ?
        if (ios.mouse.mouseButtonLeftUp && !ios.mouse.mouseDrag)
        {
            uint* selectionResult = nullptr;
            view->editorContext.selectionResult.ReadBackMap((void**)&selectionResult);
            mousePick.entity.FromUInt(selectionResult[0]);
            mousePick.count++;
            view->editorContext.selectionResult.ReadBackUnMap();
        }

        if (options.debugMode != Options::DebugMode::none
            || options.debugDraw != Options::DebugDraw::none)
        {
            // debugBuffers.hlsl's Lighting entry unconditionally calls GetGBufferCameraData, which
            // reads depth as SRV -- by this point in the frame Lighting::Render has already put it
            // back in DEPTH_WRITE for next frame's HZB, so it needs its own bracket here too.
            depth.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_DEPTH_READ | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            bool overdrawDebug = (view->editorContext.editorContext.debugFlags & HLSL::EditorDebugOverdraw) != 0;
            if (overdrawDebug)
                overdraw.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);

            Shader& debugBuffers = *assetLibrary.Get<Shader>(debugBuffersShader, 0, debugBuffersShader.Get().id, true);
            commandBuffer->SetCompute(debugBuffers, commonResourcesIndicesAddress, viewContextAddress, editorContextAddress, rtParametersAddress);
            commandBuffer->cmd->Dispatch(debugBuffers.DispatchX(view->renderResolution.x), debugBuffers.DispatchY(view->renderResolution.y), 1);

            if (overdrawDebug)
                overdraw.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
            depth.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_DEPTH_READ | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_DEPTH_WRITE);

            // the flags, not options: they are only set once the line buffer exists (SetupEditorParams)
            if (view->editorContext.editorContext.debugFlags & HLSL::EditorDebugBoundingVolumes)
            {
                SetupView(view, { &lighted.Get() }, false, nullptr, false, false); // debug.hlsl's line PSOs have no depth format (Loading.h lineList): no DSV may be bound

                lighted.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_RENDER_TARGET);

                Shader& indirectDebug = *assetLibrary.Get<Shader>(indirectDebugShader, 0, indirectDebugShader.Get().id, true);
                commandBuffer->SetGraphic(indirectDebug, commonResourcesIndicesAddress, viewContextAddress, editorContextAddress);

                uint maxDraw = 2;
                commandBuffer->cmd->ExecuteIndirect(indirectDebug.commandSignature, maxDraw, view->editorContext.indirectDebugBuffer.GetResourcePtr(), 0, view->editorContext.indirectDebugVerticesCount.GetResourcePtr(), 0);

                lighted.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            }
        }

        uint cpuDebugVertexCount = view->editorContext.cpuDebugVertices.Size();
        if (cpuDebugVertexCount > 0 && view->editorContext.cpuDebugVertices.GetResource().GetResource() != nullptr)
        {
            SetupView(view, { &lighted.Get() }, false, nullptr, false, false); // debug.hlsl's line PSOs have no depth format (Loading.h lineList): no DSV may be bound

            lighted.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_RENDER_TARGET);

            Shader& cpuDebug = *assetLibrary.Get<Shader>(cpuDebugShader, 0, cpuDebugShader.Get().id, true);
            commandBuffer->SetGraphic(cpuDebug, commonResourcesIndicesAddress, viewContextAddress, editorContextAddress);
            commandBuffer->cmd->DrawInstanced(cpuDebugVertexCount, 1, 0, 0);

            lighted.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        }

        Close();
    }
};

// Lighting replacement for GPUs without raytracing or DLSS (View::albedoFallback): the material base
// color, resolved in float from the visibility buffer, into lighted (albedoFallback.hlsl). PostProcess
// (albedoOnly) only sRGB-encodes it: no TAA, no upscale.
class LightingFallback : public Pass
{
    ViewResource lighted{ this, "lighted", ViewTexture::RenderTarget(DXGI_FORMAT_R16G16B16A16_FLOAT) };
    ViewResource depth{ this, "depth" };
    Components::Handle<Components::Shader> albedoFallbackShader;

public:
    void On(View* view, ID3D12CommandQueue* queue, String _name, PerFrame<CommandBuffer>* _dependency, PerFrame<CommandBuffer>* _dependency2) override
    {
        Pass::On(view, queue, _name, _dependency, _dependency2);
        ZoneScoped;
        albedoFallbackShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\albedoFallback.hlsl|AlbedoToLighted");

        // lighted lives in UNORDERED_ACCESS, as with Lighting (Discard: see Lighting::On)
        Open();
        lighted.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_RENDER_TARGET);
        commandBuffer.Get().cmd->DiscardResource(lighted.Get().GetResource(), nullptr);
        lighted.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        Close();
        ExecuteNow();
    }
    void Render(View* view) override
    {
        ZoneScoped;
        Open();

        HLSL::TAAParameters params = {};
        params.lightedIndex = lighted.Get().uav.offset;

        // GetVisibilityHit reads depth as an SRV; ends in DEPTH_WRITE like Lighting (next HZB)
        depth.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_DEPTH_READ | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);

        Shader& fallback = *assetLibrary.Get<Shader>(albedoFallbackShader, 0, albedoFallbackShader.Get().id, true);
        commandBuffer->SetCompute(fallback,
            constantBuffer.PushConstantBuffer(&view->viewWorld.commonResourcesIndices),
            constantBuffer.PushConstantBuffer(&view->viewContext.viewContext),
            constantBuffer.PushConstantBuffer(&view->editorContext.editorContext),
            constantBuffer.PushConstantBuffer(&params));
        commandBuffer->cmd->Dispatch(fallback.DispatchX(view->renderResolution.x), fallback.DispatchY(view->renderResolution.y), 1);

        lighted.Get().Barrier(commandBuffer.Get());
        depth.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_DEPTH_READ | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_DEPTH_WRITE);

        Close();
    }
};

class Forward : public Pass
{
    ViewResource lighted{ this, "lighted" };
    ViewResource depth{ this, "depth" };
public:
    void On(View* view, ID3D12CommandQueue* queue, String _name, PerFrame<CommandBuffer>* _dependency, PerFrame<CommandBuffer>* _dependency2) override
    {
        Pass::On(view, queue, _name, _dependency, _dependency2);
        ZoneScoped;
    }
    void Render(View* view) override
    {
        ZoneScoped;
        Open();

        Close();
    }
};

class TerrainErosion : public Pass
{
    Components::Handle<Components::Shader> erosionShader;
    Components::Handle<Components::Shader> bakeShader;
    Components::Handle<Components::Shader> noiseShader;
public:
    static constexpr uint ErodedResolution = 8192; // 8k R16_UNORM + R8_UNORM = 192 MiB of VRAM PER TERRAIN

    struct ErodedMaps
    {
        Resource height; // R16_UNORM eroded heightmap (mesh displacement)
        Resource diff;   // R8_UNORM difference vs the original map, 0.5 = untouched (albedo debug/blending)
        assetID bakedInput = assetID::Invalid; // input heightmap of the last completed bake, for the bake-once (erosionEnabled == 1) skip
        uint bakedProceduralGeneration = 0;    // same role as bakedInput when the base is procedural (no assetID to compare)
    };
    std::unordered_map<uint, ErodedMaps> erodedMaps;
    // Baking is dirty-triggered (footprint change, first attach, erosionEnabled==2), so editing
    // heightmapBlurRadius alone wouldn't re-bake already-baked nodes -- detect the change here and
    // force one full re-bake of every node of that terrain the frame it changes (see forceRebakeAll
    // below), so tuning it in the editor actually updates without needing another trigger.
    std::unordered_map<uint, uint> lastBlurRadius;

    // Procedural base heightmap (terrainErosion.hlsl's TerrainNoiseMain, an FBM sum of
    // PerlinNoise3 octaves), used in place of an imported heightmap texture when
    // Components::Terrain::useProceduralHeightmap is set. Regenerated only when its params
    // change (NoiseSnapshot), not every frame -- proceduralGeneration is bumped on each
    // regeneration so the erosion bake-once skip (below) knows to re-run when the base changes.
    struct NoiseSnapshot
    {
        float scale = 0, lacunarity = 0, gain = 0;
        uint octaves = 0, seed = 0;
        bool operator==(const NoiseSnapshot& o) const
        {
            return scale == o.scale && lacunarity == o.lacunarity && gain == o.gain && octaves == o.octaves && seed == o.seed;
        }
    };
    std::unordered_map<uint, Resource> proceduralHeightmaps;
    std::unordered_map<uint, NoiseSnapshot> lastNoiseParams;
    std::unordered_map<uint, uint> proceduralGeneration;

    virtual void On(View* view, ID3D12CommandQueue* queue, String _name, PerFrame<CommandBuffer>* _dependency, PerFrame<CommandBuffer>* _dependency2) override
    {
        Pass::On(view, queue, _name, _dependency, _dependency2);
        ZoneScoped;
        erosionShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\terrainErosion.hlsl|Erosion");
        bakeShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\terrainMeshBake.hlsl|Bake");
        noiseShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\terrainErosion.hlsl|Noise");
    }
    void Off() override
    {
        erodedMaps.clear();
        proceduralHeightmaps.clear();
        Pass::Off();
    }
    void Render(View* view) override
    {
        ZoneScoped;
        Open();

        std::vector<uint> aliveTerrains;    // terrains that keep their eroded map this frame
        std::vector<uint> aliveProcedural;  // terrains that keep their procedural base map this frame
        World::EntityList queryResult = world.Query(Components::Terrain::mask, 0, true);

        // Pushed once, reused by both the erosion dispatches below and the bake dispatches
        // further down (previously computed per-terrain, inside the eroding branch only).
        D3D12_GPU_VIRTUAL_ADDRESS commonResourcesIndicesAddress = constantBuffer.PushConstantBuffer(&view->viewWorld.commonResourcesIndices);
        D3D12_GPU_VIRTUAL_ADDRESS viewContextAddress = constantBuffer.PushConstantBuffer(&view->viewContext.viewContext);

        // Per-terrain heightmap to sample for baking (eroded if available, else raw -- same
        // fallback terrainmesh.hlsl's live path applies), collected while erosion runs and
        // consumed by the node-vertex-bake loop below.
        struct TerrainBakeContext
        {
            uint heightmapSRV = HLSL::invalidUINT;
            uint erosionEnabled = 0;
            bool forceRebakeAll = false;
        };
        std::unordered_map<uint, TerrainBakeContext> bakeContexts;

        for (auto& eb : queryResult)
        {
            World::Entity e = eb;
            auto& terrainCmp = e.Get<Components::Terrain>();
            if (!terrainCmp.material.IsValid())
                continue; // nothing can consume the maps -> also skip the dispatch, the scan below frees them

            // Resolve the BASE heightmap SRV: either the imported texture, or a procedurally
            // generated perlin-noise map (terrainErosion.hlsl's TerrainNoiseMain), regenerated only
            // when its params change so steady state costs nothing.
            uint baseHeightmapSRV = HLSL::invalidUINT;
            bool importedHeightmap = !terrainCmp.useProceduralHeightmap && terrainCmp.heightmap.IsValid();
            Resource* raw = assetLibrary.Get<Resource>(e, 0, importedHeightmap ? terrainCmp.heightmap.Get().id : assetID::Invalid);
            if (terrainCmp.useProceduralHeightmap)
            {
                aliveProcedural.push_back(e.id);
                NoiseSnapshot snap;
                snap.scale = terrainCmp.noiseScale;
                snap.octaves = terrainCmp.noiseOctaves;
                snap.lacunarity = terrainCmp.noiseLacunarity;
                snap.gain = terrainCmp.noiseGain;
                snap.seed = terrainCmp.noiseSeed;

                Resource& map = proceduralHeightmaps[e.id];
                auto snapIt = lastNoiseParams.find(e.id);
                bool needsGen = map.GetResource() == nullptr || snapIt == lastNoiseParams.end() || !(snapIt->second == snap);
                if (needsGen)
                {
                    if (map.GetResource() == nullptr)
                        map.CreateTexture(uint2(ErodedResolution, ErodedResolution), DXGI_FORMAT_R16_UNORM, false, "terrainNoise_" + std::to_string(e.id));

                    Shader* noise = assetLibrary.Get<Shader>(noiseShader, 0, noiseShader.Get().id, true);
                    HLSL::TerrainErosionParameters params = {};
                    params.outputResolution = ErodedResolution;
                    params.octaves = terrainCmp.noiseOctaves;
                    params.scale = terrainCmp.noiseScale;
                    params.lacunarity = terrainCmp.noiseLacunarity;
                    params.gain = terrainCmp.noiseGain;
                    params.seed = terrainCmp.noiseSeed;
                    params.outputHeightmapIndex = map.uav.offset;

                    map.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                    commandBuffer->SetCompute(*noise, commonResourcesIndicesAddress, viewContextAddress, 0, constantBuffer.PushConstantBuffer(&params));
                    commandBuffer->cmd->Dispatch(noise->DispatchX(ErodedResolution), noise->DispatchY(ErodedResolution), 1);
                    map.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);

                    lastNoiseParams[e.id] = snap;
                    proceduralGeneration[e.id]++;
                }
                if (map.GetResource() != nullptr)
                    baseHeightmapSRV = map.srv.offset;
            }
            else if (raw != nullptr)
                baseHeightmapSRV = raw->srv.offset;

            // erosionEnabled: 0 = off, 1 = bake once, 2 = bake continuously (see World.h)
            bool eroding = terrainCmp.erosionEnabled != 0 && baseHeightmapSRV != HLSL::invalidUINT;
            if (eroding)
            {
                aliveTerrains.push_back(e.id);
                ErodedMaps& maps = erodedMaps[e.id];

                // "Input changed" for the bake-once skip: an assetID swap for an imported
                // heightmap, or a fresh generation for a procedural one (no assetID to compare).
                bool inputIdentityChanged = terrainCmp.useProceduralHeightmap
                    ? (maps.bakedProceduralGeneration != proceduralGeneration[e.id])
                    : (maps.bakedInput != terrainCmp.heightmap.Get().id);

                if (!(terrainCmp.erosionEnabled == 1 && !inputIdentityChanged))
                {
                    Shader* erosion = assetLibrary.Get<Shader>(erosionShader, 0, erosionShader.Get().id, true);

                    if (maps.height.GetResource() == nullptr)
                        maps.height.CreateTexture(uint2(ErodedResolution, ErodedResolution), DXGI_FORMAT_R16_UNORM, false, "terrainEroded_" + std::to_string(e.id));
                    if (maps.diff.GetResource() == nullptr)
                        maps.diff.CreateTexture(uint2(ErodedResolution, ErodedResolution), DXGI_FORMAT_R8_UNORM, false, "terrainErosionDiff_" + std::to_string(e.id));

                    HLSL::TerrainErosionParameters params = {};
                    params.inputHeightmapIndex = baseHeightmapSRV;
                    params.outputResolution = ErodedResolution;
                    params.octaves = terrainCmp.erosionOctaves;
                    params.scale = terrainCmp.erosionScale;
                    params.strength = terrainCmp.erosionStrength;
                    params.gullyWeight = terrainCmp.erosionGullyWeight;
                    params.detail = terrainCmp.erosionDetail;
                    params.lacunarity = terrainCmp.erosionLacunarity;
                    params.gain = terrainCmp.erosionGain;
                    params.cellScale = terrainCmp.erosionCellScale;
                    params.normalization = terrainCmp.erosionNormalization;
                    params.ridgeRounding = terrainCmp.erosionRidgeRounding;
                    params.creaseRounding = terrainCmp.erosionCreaseRounding;
                    params.outputHeightmapIndex = maps.height.uav.offset;
                    params.outputDiffIndex = maps.diff.uav.offset;
                    params.seed = 0;

                    maps.height.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                    maps.diff.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                    commandBuffer->SetCompute(*erosion, commonResourcesIndicesAddress, viewContextAddress, 0, constantBuffer.PushConstantBuffer(&params));
                    commandBuffer->cmd->Dispatch(erosion->DispatchX(ErodedResolution), erosion->DispatchY(ErodedResolution), 1);
                    maps.height.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
                    maps.diff.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);

                    // Handle<T>::Get() auto-vivifies (creates a real entity and rewrites the
                    // handle in place) when called on an invalid handle -- never call it on
                    // terrainCmp.heightmap in procedural mode, where it's deliberately left unset.
                    if (!terrainCmp.useProceduralHeightmap)
                        maps.bakedInput = terrainCmp.heightmap.Get().id;
                    maps.bakedProceduralGeneration = proceduralGeneration[e.id];
                }
            }

            // Resolves to the eroded map's SRV if erosion ran, else the procedural/imported base --
            // ctx.heightmapSRV below is what the bake dispatch actually samples.
            float erodedParam = -1.0f;
            auto mapsIt = erodedMaps.find(e.id);
            if (eroding && mapsIt != erodedMaps.end())
            {
                if (mapsIt->second.height.GetResource() != nullptr)
                    erodedParam = (float)mapsIt->second.height.srv.offset;
            }
            else if (terrainCmp.useProceduralHeightmap && baseHeightmapSRV != HLSL::invalidUINT)
            {
                erodedParam = (float)baseHeightmapSRV;
            }

            TerrainBakeContext ctx;
            ctx.erosionEnabled = terrainCmp.erosionEnabled;
            {
                auto blurIt = lastBlurRadius.find(e.id);
                ctx.forceRebakeAll = blurIt == lastBlurRadius.end() || blurIt->second != terrainCmp.heightmapBlurRadius;
                lastBlurRadius[e.id] = terrainCmp.heightmapBlurRadius;
            }
            ctx.heightmapSRV = erodedParam >= 0.0f ? (uint)erodedParam : baseHeightmapSRV;
            bakeContexts[e.id] = ctx;
        }

        for (auto it = erodedMaps.begin(); it != erodedMaps.end();)
        {
            if (std::find(aliveTerrains.begin(), aliveTerrains.end(), it->first) == aliveTerrains.end())
            {
                it = erodedMaps.erase(it);
            }
            else
                ++it;
        }
        for (auto it = proceduralHeightmaps.begin(); it != proceduralHeightmaps.end();)
        {
            if (std::find(aliveProcedural.begin(), aliveProcedural.end(), it->first) == aliveProcedural.end())
            {
                it = proceduralHeightmaps.erase(it);
            }
            else
                ++it;
        }

        // Terrain node vertex bake (MeshStorage::CreateMeshOverride / terrainMeshBake.hlsl): one
        // dispatch per node whose MeshOverride.dirty is set, or every node of a continuously-
        // eroding (mode 2) terrain. Runs after the erosion loop above so every terrain's
        // bakeContexts entry already reflects this frame's eroded map (or the raw fallback).
        std::vector<Mesh*> justBaked;
        {
            Shader* bake = nullptr; // fetched lazily: nothing to bake -> shader never loads/compiles
            World::EntityList overrideQueryResult = world.Query(Components::MeshOverride::mask | Components::TerrainBaking::mask, 0, true);
            for (auto& oeb : overrideQueryResult)
            {
                World::Entity ent = oeb;
                auto& overrideCmp = ent.Get<Components::MeshOverride>();
                auto& bakingCmp = ent.Get<Components::TerrainBaking>();
                if (overrideCmp.overrideMeshIndex == ~0u || !bakingCmp.terrain.IsValid())
                    continue;

                auto ctxIt = bakeContexts.find(bakingCmp.terrain.id);
                if (ctxIt == bakeContexts.end() || ctxIt->second.heightmapSRV == HLSL::invalidUINT)
                    continue;

                bool needsBake = overrideCmp.dirty != 0 || ctxIt->second.erosionEnabled == 2 || ctxIt->second.forceRebakeAll;
                if (!needsBake)
                    continue;

                auto& instCmp = ent.Get<Components::Instance>();
                Components::Mesh& sourceMeshCmp = instCmp.mesh.Get();
                Mesh* sourceMesh = assetLibrary.Get<Mesh>(ent, 0, sourceMeshCmp.id); // the instance's own mesh slot (UpdateInstances)
                if (sourceMesh == nullptr)
                    continue;
                auto overrideIt = assetLibrary.meshLoader.storage.allMeshes.find(overrideCmp.overrideMeshIndex);
                if (overrideIt == assetLibrary.meshLoader.storage.allMeshes.end())
                    continue;
                Mesh& overrideMesh = overrideIt->second;

                Components::Terrain& terrainCmp = bakingCmp.terrain.Get();
                auto& tr = ent.Get<Components::Transform>();

                if (bake == nullptr)
                    bake = assetLibrary.Get<Shader>(bakeShader, 0, bakeShader.Get().id, true);

                HLSL::TerrainBakeParameters params;
                params.verticesUAVIndex = assetLibrary.meshLoader.storage.vertices.uav.offset;
                params.heightmapIndex = ctxIt->second.heightmapSRV;
                params.sourceVertexOffset = sourceMesh->vertexOffset;
                params.outputVertexOffset = overrideMesh.vertexOffset;
                params.vertexCount = sourceMesh->vertexCount;
                params.worldExtent = terrainCmp.worldExtent;
                params.heightScale = terrainCmp.heightScale;
                params.heightOffset = terrainCmp.heightOffset;
                params.sourceAabbMin = sourceMesh->aabbMin;
                params.sourceAabbExtent = sourceMesh->aabbExtent;
                params.outputAabbMin = overrideMesh.aabbMin;
                params.outputAabbExtent = overrideMesh.aabbExtent;
                // Node instances carry an identity Transform.scale now (the node's world footprint
                // is baked into the vertex positions/AABB instead -- see Terrain.h
                // TryAttachOverride), so the scale the bake shader needs for the heightmap UV
                // lookup and to bake into the output position is recovered from the override's own
                // AABB (set to source-AABB * scaleXZ at attach time) rather than tr.scale.
                float sourceExtentX = (float)sourceMesh->aabbExtent.x;
                float nodeScaleXZ = sourceExtentX > 1e-8f ? (float)overrideMesh.aabbExtent.x / sourceExtentX : 1.0f;
                params.nodeWorldPosScaleXZ = float4(tr.position, nodeScaleXZ);
                params.heightmapBlurRadius = terrainCmp.heightmapBlurRadius;

                assetLibrary.meshLoader.storage.vertices.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                commandBuffer->SetCompute(*bake, commonResourcesIndicesAddress, viewContextAddress, 0, constantBuffer.PushConstantBuffer(&params));
                commandBuffer->cmd->Dispatch(bake->DispatchX(sourceMesh->vertexCount), 1, 1);
                assetLibrary.meshLoader.storage.vertices.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);

                overrideCmp.dirty = 0;
                justBaked.push_back(&overrideMesh);
            }
        }

        // Same-frame BLAS rebuild for everything just baked, IN PLACE (stable VA -- see BuildBLAS).
        // This pass runs on the compute queue, ahead of the TLAS build on that same queue, so the TLAS built this frame already reflects the fresh geometry -- and sharing
        // MeshStorage's scratchBLAS with it (both from offset 0) is safe for the same reason. The
        // raster side gets there through culling, which waits on the last compute pass of the frame.
        if (!justBaked.empty())
        {
            // One batch as long as the scratch buffer holds : BuildBLAS splits it into several
            // GPU-serialized batches by itself when it runs out of room.
            assetLibrary.meshLoader.storage.BeginBLASBuilds(commandBuffer.Get());
            UINT64 scratchOffset = 0;
            for (Mesh* m : justBaked)
            {
                assetLibrary.meshLoader.storage.BuildBLAS(*m, m->rtHighLod, m->BLAS, scratchOffset, commandBuffer.Get());
                if (m->lodCount > 1) // terrain grids are single-LOD today, but stay correct if that changes
                    assetLibrary.meshLoader.storage.BuildBLAS(*m, m->lodCount - 1, m->BLASLow, scratchOffset, commandBuffer.Get());
            }
            assetLibrary.meshLoader.storage.EndBLASBuilds(commandBuffer.Get());
        }

        Close();
    }
};

// Hillaire 2020 sky LUTs (SkyAtmosphere.hlsl), rebuilt every frame from view->atmosphere. Submitted
// on the compute queue before lightingProbes/atmosphericScattering (in that order), which (and Lighting, through
// lightingProbes) read them via ViewContext::atmosphere.
class SkyAtmosphere : public Pass
{
    Resource transmittanceLUT;
    Resource multiScatteringLUT;
    Resource skyViewLUT;
    Resource aerialPerspectiveLUT;
    Components::Handle<Components::Shader> transmittanceShader;
    Components::Handle<Components::Shader> multiScatteringShader;
    Components::Handle<Components::Shader> skyViewShader;
    Components::Handle<Components::Shader> aerialPerspectiveShader;
    HLSL::SkyAtmosphereParameters skyParams = {};

public:
    void On(View* view, ID3D12CommandQueue* queue, String _name, PerFrame<CommandBuffer>* _dependency, PerFrame<CommandBuffer>* _dependency2) override
    {
        Pass::On(view, queue, _name, _dependency, _dependency2);
        ZoneScoped;
        // sizes must match atmosphere.hlsl's *_LUT_SIZE
        transmittanceLUT.CreateTexture(uint2(256, 64), DXGI_FORMAT_R16G16B16A16_FLOAT, false, "transmittanceLUT");
        multiScatteringLUT.CreateTexture(uint2(32, 32), DXGI_FORMAT_R16G16B16A16_FLOAT, false, "multiScatteringLUT");
        skyViewLUT.CreateTexture(uint2(192, 108), DXGI_FORMAT_R16G16B16A16_FLOAT, false, "skyViewLUT");
        aerialPerspectiveLUT.CreateTexture(uint3(32, 32, 32), DXGI_FORMAT_R16G16B16A16_FLOAT, false, "aerialPerspectiveLUT");
        transmittanceShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\SkyAtmosphere.hlsl|Transmittance");
        multiScatteringShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\SkyAtmosphere.hlsl|MultiScattering");
        skyViewShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\SkyAtmosphere.hlsl|SkyView");
        aerialPerspectiveShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\SkyAtmosphere.hlsl|AerialPerspective");

        skyParams.transmittanceLUTUAV = transmittanceLUT.uav.offset;
        skyParams.multiScatteringLUTUAV = multiScatteringLUT.uav.offset;
        skyParams.skyViewLUTUAV = skyViewLUT.uav.offset;
        skyParams.aerialPerspectiveLUTUAV = aerialPerspectiveLUT.uav.offset;
        view->atmosphere.transmittanceLUT = transmittanceLUT.srv.offset;
        view->atmosphere.multiScatteringLUT = multiScatteringLUT.srv.offset;
        view->atmosphere.skyViewLUT = skyViewLUT.srv.offset;
        view->atmosphere.aerialPerspectiveLUT = aerialPerspectiveLUT.srv.offset;
    }
    void Off() override
    {
        Pass::Off();
        ZoneScoped;
        transmittanceLUT.Release();
        multiScatteringLUT.Release();
        skyViewLUT.Release();
        aerialPerspectiveLUT.Release();
    }
    void Render(View* view) override
    {
        ZoneScoped;
        Open();

        auto commonResourcesIndicesAddress = constantBuffer.PushConstantBuffer(&view->viewWorld.commonResourcesIndices);
        auto viewContextAddress = constantBuffer.PushConstantBuffer(&view->viewContext.viewContext);
        auto skyParamsAddress = constantBuffer.PushConstantBuffer(&skyParams);
        auto bind = [&](Shader& shader)
        {
            commandBuffer->SetCompute(shader, commonResourcesIndicesAddress, viewContextAddress, 0, skyParamsAddress);
        };

        // Each LUT: COMMON -> UAV for its write, then -> SRV for the next LUT's reads. All end in
        // COMMON: the later passes only sample them, which implicit promotion from COMMON allows.
        Shader& transmittance = *assetLibrary.Get<Shader>(transmittanceShader, 0, transmittanceShader.Get().id, true);
        bind(transmittance);
        transmittanceLUT.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        commandBuffer->cmd->Dispatch(transmittance.DispatchX(256), transmittance.DispatchY(64), 1);
        transmittanceLUT.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);

        // one group per texel ([numthreads(1, 1, 64)], one thread per sphere direction)
        Shader& multiScattering = *assetLibrary.Get<Shader>(multiScatteringShader, 0, multiScatteringShader.Get().id, true);
        bind(multiScattering);
        multiScatteringLUT.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        commandBuffer->cmd->Dispatch(32, 32, 1);
        multiScatteringLUT.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);

        Shader& skyView = *assetLibrary.Get<Shader>(skyViewShader, 0, skyViewShader.Get().id, true);
        bind(skyView);
        skyViewLUT.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        commandBuffer->cmd->Dispatch(skyView.DispatchX(192), skyView.DispatchY(108), 1);
        skyViewLUT.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);

        // [numthreads(4, 4, 4)] over 32^3
        Shader& aerialPerspective = *assetLibrary.Get<Shader>(aerialPerspectiveShader, 0, aerialPerspectiveShader.Get().id, true);
        bind(aerialPerspective);
        aerialPerspectiveLUT.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        commandBuffer->cmd->Dispatch(8, 8, 8);
        aerialPerspectiveLUT.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);

        transmittanceLUT.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COMMON);
        multiScatteringLUT.Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COMMON);

        Close();
    }
};

class AtmosphericScattering : public Pass
{
    ViewResource froxelsBuffer{ this, "froxelsBuffer" };
    ViewResource atmosphericScatteringFroxels{ this, "atmosphericScatteringFroxels" };
    ViewResource atmosphericScatteringHistoryFroxels{ this, "atmosphericScatteringHistoryFroxels" };
    ViewResource depth{ this, "depth" };
    RayShader atmosphericScatteringShader;
    Components::Handle<Components::Shader> atmosphericScatteringReprojectionShader;
    Components::Handle<Components::Shader> atmosphericScatteringAccumulationShader;

    uint3 atmoSize = float3(160, 90, 128) * 0.5f;

public:
    HLSL::AtmosphericScatteringParameters asparams = {}; // artistic fields written every frame by MainView::UpdateRenderSettings

    void On(View* view, ID3D12CommandQueue* queue, String _name, PerFrame<CommandBuffer>* _dependency, PerFrame<CommandBuffer>* _dependency2) override
    {
        Pass::On(view, queue, _name, _dependency, _dependency2);
        ZoneScoped;
        froxelsBuffer.Get().CreateBuffer<HLSL::Froxels>(2, "froxelsBuffer");
        atmosphericScatteringFroxels.Get().CreateTexture(atmoSize, DXGI_FORMAT_R16G16B16A16_FLOAT, false, "atmosphericScatteringFroxels");
        atmosphericScatteringHistoryFroxels.Get().CreateTexture(atmoSize, DXGI_FORMAT_R16G16B16A16_FLOAT, false, "atmosphericScatteringHistoryFroxels");
        atmosphericScatteringShader.On("src\\Shaders\\AtmosphericScattering.hlsl|Update");
        atmosphericScatteringReprojectionShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\AtmosphericScattering.hlsl|Reprojection");
        atmosphericScatteringAccumulationShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\AtmosphericScattering.hlsl|Accumulation");

        Open();
        HLSL::Froxels froxelsData[2];
        froxelsData[0].resolution[0] = (uint)atmosphericScatteringFroxels.Get().GetResource()->GetDesc().Width;
        froxelsData[0].resolution[1] = (uint)atmosphericScatteringFroxels.Get().GetResource()->GetDesc().Height;
        froxelsData[0].resolution[2] = atmosphericScatteringFroxels.Get().GetResource()->GetDesc().DepthOrArraySize;
        froxelsData[0].index = atmosphericScatteringFroxels.Get().uav.offset;
        froxelsData[0].srvIndex = atmosphericScatteringFroxels.Get().srv.offset;
        froxelsData[1].resolution[0] = (uint)atmosphericScatteringHistoryFroxels.Get().GetResource()->GetDesc().Width;
        froxelsData[1].resolution[1] = (uint)atmosphericScatteringHistoryFroxels.Get().GetResource()->GetDesc().Height;
        froxelsData[1].resolution[2] = atmosphericScatteringHistoryFroxels.Get().GetResource()->GetDesc().DepthOrArraySize;
        froxelsData[1].index = atmosphericScatteringHistoryFroxels.Get().uav.offset;
        froxelsData[1].srvIndex = atmosphericScatteringHistoryFroxels.Get().srv.offset;
        froxelsBuffer.Get().UploadElements(froxelsData, ARRAYSIZE(froxelsData), 0, commandBuffer.Get());
        froxelsBuffer.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COMMON);
        Close();

        ExecuteNow();
    }
    void Render(View* view) override
    {
        ZoneScoped;
        Open();

        // Trace atmospheric scattering froxels
        Shader& atmosphericScattering = atmosphericScatteringShader.Get();

        auto commonResourcesIndicesAddress = constantBuffer.PushConstantBuffer(&view->viewWorld.commonResourcesIndices);
        auto viewContextAddress = constantBuffer.PushConstantBuffer(&view->viewContext.viewContext);
        auto raytracingContextAddress = constantBuffer.PushConstantBuffer(&view->raytracingContext.rtParameters);

        uint inputIndex = (gpu.frameIndex + 0) % 2;
        uint outputIndex = (gpu.frameIndex + 1) % 2;
        asparams.froxelsIndex = froxelsBuffer.Get().srv.offset; // read-only StructuredBuffer<HLSL::Froxels> in every shader that binds this (AtmosphericScattering.hlsl, postprocessHalfRes.hlsl)
        asparams.currentFroxelIndex = 0;
        asparams.historyFroxelIndex = 1;

        auto atmosphericScatteringAddress = constantBuffer.PushConstantBuffer(&asparams);
        commandBuffer->SetRaytracing(atmosphericScattering, commonResourcesIndicesAddress, viewContextAddress, 0, raytracingContextAddress, atmosphericScatteringAddress);

        D3D12_DISPATCH_RAYS_DESC drd = atmosphericScattering.GetRTDesc();
        drd.Width = (uint)atmosphericScatteringFroxels.Get().GetResource()->GetDesc().Width;
        drd.Height = (uint)atmosphericScatteringFroxels.Get().GetResource()->GetDesc().Height;
        drd.Depth = atmosphericScatteringFroxels.Get().GetResource()->GetDesc().DepthOrArraySize;

        // Both froxel volumes are created (and left, at the end of this function / PostProcessHalfRes)
        // in COMMON -- textures, unlike buffers, are never implicitly promoted into a UAV-writable
        // state, so every compute pass touching them needs an explicit transition first. .Barrier()
        // below is only a UAV hazard barrier (ordering read-after-write for a resource already in
        // UAV state) -- it does not perform this transition.
        atmosphericScatteringFroxels.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        // history: read-only (SRV) this frame in Reprojection below (last frame's blurred/accumulated
        // result) before the copy/Accumulation overwrite it.
        atmosphericScatteringHistoryFroxels.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);

        commandBuffer->cmd->DispatchRays(&drd);

        atmosphericScatteringFroxels.Get().Barrier(commandBuffer.Get());


        // Reproject atmospheric scattering froxels
        Shader& atmosphericScatteringReprojection = *assetLibrary.Get<Shader>(atmosphericScatteringReprojectionShader, 0, atmosphericScatteringReprojectionShader.Get().id, true);
        commandBuffer->SetCompute(atmosphericScatteringReprojection);
        commandBuffer->cmd->Dispatch(
            atmosphericScatteringReprojection.DispatchX((uint)atmosphericScatteringFroxels.Get().GetResource()->GetDesc().Width),
            atmosphericScatteringReprojection.DispatchY((uint)atmosphericScatteringFroxels.Get().GetResource()->GetDesc().Height),
            atmosphericScatteringReprojection.DispatchY(atmosphericScatteringFroxels.Get().GetResource()->GetDesc().DepthOrArraySize));

        // History = this frame's temporally accumulated injection, unfiltered: next frame reprojects it,
        // and the integration below reads it. (It used to be blurred here, which compounded every frame.)
        atmosphericScatteringFroxels.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
        atmosphericScatteringHistoryFroxels.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
        commandBuffer->cmd->CopyResource(atmosphericScatteringHistoryFroxels.Get().GetResource(), atmosphericScatteringFroxels.Get().GetResource());
        atmosphericScatteringHistoryFroxels.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        atmosphericScatteringFroxels.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);


        // Accumulate atmospheric scattering froxels
        Shader& atmosphericScatteringAccumulation = *assetLibrary.Get<Shader>(atmosphericScatteringAccumulationShader, 0, atmosphericScatteringAccumulationShader.Get().id, true);
        commandBuffer->SetCompute(atmosphericScatteringAccumulation);
        commandBuffer->cmd->Dispatch(
            atmosphericScatteringAccumulation.DispatchX((uint)atmosphericScatteringFroxels.Get().GetResource()->GetDesc().Width),
            atmosphericScatteringAccumulation.DispatchY((uint)atmosphericScatteringFroxels.Get().GetResource()->GetDesc().Height),
            1);

        // Back to COMMON on both: current is read as SRV by PostProcessHalfRes next (its own
        // transition brackets that), history goes back to SRV at the top of next frame's Reprojection.
        atmosphericScatteringFroxels.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
        atmosphericScatteringHistoryFroxels.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);

        Close();
    }
};

class PostProcessHalfRes : public Pass
{
    ViewResource lighted{ this, "lighted" };
    ViewResource motion{ this, "motion" };
    ViewResource depth{ this, "depth" };
    ViewResource transparencyLayer{ this, "transparencyLayer", ViewTexture::RenderTarget(DXGI_FORMAT_R16G16B16A16_FLOAT) }; // must be the same as Lighted input
    ViewResource atmosphericScatteringFroxelsBuffer{ this, "froxelsBuffer" };
    ViewResource atmosphericScatteringFroxels{ this, "atmosphericScatteringFroxels" };
    Components::Handle<Components::Shader> postProcessHalfResShader;

public:
    HLSL::PostProcessHalfResParameters pphrparams;
    // Copy of the blended AtmosphericScattering params, written by MainView::UpdateRenderSettings
    // (MainView is not declared yet at this point in the header). The shader samples the froxel
    // volume and must use the same specialNear the volume was built with.
    HLSL::AtmosphericScatteringParameters asparams = {};

    void On(View* view, ID3D12CommandQueue* queue, String _name, PerFrame<CommandBuffer>* _dependency, PerFrame<CommandBuffer>* _dependency2) override
    {
        Pass::On(view, queue, _name, _dependency, _dependency2);
        ZoneScoped;
        postProcessHalfResShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\PostProcessHalfRes.hlsl|PostProcessHalfRes");

        // Read+written via RWTexture2D every frame here and nowhere else needs it in any other
        // state (DLSS-RR reads it raw downstream) -- one-time transition, no per-frame bracket needed.
        Open();
        transparencyLayer.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        Close();
        ExecuteNow();
    }
    void Render(View* view) override
    {
        ZoneScoped;
        Open();

        auto commonResourcesIndicesAddress = constantBuffer.PushConstantBuffer(&view->viewWorld.commonResourcesIndices);
        auto viewContextAddress = constantBuffer.PushConstantBuffer(&view->viewContext.viewContext);
        auto editorContextAddress = constantBuffer.PushConstantBuffer(&view->editorContext.editorContext);

        pphrparams.froxelsIndex = atmosphericScatteringFroxelsBuffer.Get().srv.offset; // read-only StructuredBuffer<HLSL::Froxels> in postprocessHalfRes.hlsl
        pphrparams.atmosphericScatteringIndex = 0;
        pphrparams.lightedIndex = lighted.Get().uav.offset;
        pphrparams.transparencyLayerIndex = transparencyLayer.Get().uav.offset;

        Shader& postProcessHalfRes = *assetLibrary.Get<Shader>(postProcessHalfResShader, 0, postProcessHalfResShader.Get().id, true);
        commandBuffer->SetCompute(postProcessHalfRes, commonResourcesIndicesAddress, viewContextAddress, editorContextAddress, constantBuffer.PushConstantBuffer(&pphrparams), constantBuffer.PushConstantBuffer(&asparams));

        // AtmosphericScattering::Render leaves this in COMMON (see its own end-of-frame transition);
        // sampled here via Texture3D<>.Sample(), which needs an explicit SRV-compatible state.
        atmosphericScatteringFroxels.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        // Lighting::Render leaves depth in DEPTH_WRITE at the end of its frame (its own end-of-frame
        // transition) for next frame's HZB -- but common.hlsl's GetGBufferCameraData (called
        // here via viewContext.depthIndex) reads it as a plain Texture2D SRV, which for a
        // DEPTH_STENCIL-flagged resource needs the DEPTH_READ state combined with the shader-visible
        // read state, not DEPTH_WRITE.
        depth.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_DEPTH_READ | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        commandBuffer->cmd->Dispatch(postProcessHalfRes.DispatchX(view->renderResolution.x), postProcessHalfRes.DispatchY(view->renderResolution.y), 1);
        depth.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_DEPTH_READ | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_DEPTH_WRITE);
        atmosphericScatteringFroxels.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COMMON);

        Close();
    }
};

class PostProcess : public Pass
{
    ViewResource postProcessed{ this, "postProcessed", ViewTexture::DisplayRenderTarget(DXGI_FORMAT_R8G8B8A8_UNORM) }; // must be same as backbuffer for a resource copy at end of frame 
    ViewResource lighted{ this, "lighted" };
    ViewResource motion{ this, "motion" };
    ViewResource depth{ this, "depth" };
    ViewResource history{ this, "history", ViewTexture::Texture(DXGI_FORMAT_R16G16B16A16_FLOAT) }; // must be the same as Lighted input
    ViewResource upscaled{ this, "upscaled" };
    Components::Handle<Components::Shader> postProcessShader;
    Components::Handle<Components::Shader> TAAShader;

public:
    HLSL::PostProcessParameters ppparams;
    HLSL::TAAParameters taaparams;

    void On(View* view, ID3D12CommandQueue* queue, String _name, PerFrame<CommandBuffer>* _dependency, PerFrame<CommandBuffer>* _dependency2) override
    {
        Pass::On(view, queue, _name, _dependency, _dependency2);
        ZoneScoped;
        postProcessShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\PostProcess.hlsl|PostProcess");
        TAAShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\TAA.hlsl|TAA");

        ppparams.P = 1;
        ppparams.a = 1;
        ppparams.m = 0.22;
        ppparams.l = 0.4;
        ppparams.c = 1.33;
        ppparams.b = 0.0;
        ppparams.expoAdd = 0;
        ppparams.expoMul = 1;
        ppparams.tonemapper = HLSL::TonemapperAgX;


        Open();
        postProcessed.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_RENDER_TARGET);
        commandBuffer.Get().cmd->DiscardResource(postProcessed.Get().GetResource(), nullptr);
        postProcessed.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        Close();
        ExecuteNow();
    }
    void Render(View* view) override
    {
        ZoneScoped;
        Open();

        auto commonResourcesIndicesAddress = constantBuffer.PushConstantBuffer(&view->viewWorld.commonResourcesIndices);
        auto viewContextAddress = constantBuffer.PushConstantBuffer(&view->viewContext.viewContext);
        auto editorContextAddress = constantBuffer.PushConstantBuffer(&view->editorContext.editorContext);

        // TAA.hlsl and postprocess.hlsl read depth as an SRV; left in DEPTH_WRITE for next frame's HZB
        depth.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_DEPTH_READ | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);

        if (view->upscaling == HLSL::Upscaling::taa)
        {
            taaparams.lightedIndex = lighted.Get().uav.offset;
            taaparams.historyIndex = history.Get().srv.offset; // read-only Texture2D<>.SampleLevel() in TAA.hlsl, not RW

            // history sits at rest in COMMON; TAA.hlsl samples it as SRV, which -- unlike the implicit
            // promotion a read from COMMON would normally get -- we make explicit here so the COPY_DEST
            // transition below has an unambiguous, verified "before" state instead of relying on
            // mid-command-list implicit-promotion decay timing.
            history.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);

            Shader& TAA = *assetLibrary.Get<Shader>(TAAShader, 0, TAAShader.Get().id, true);
            commandBuffer->SetCompute(TAA, commonResourcesIndicesAddress, viewContextAddress, editorContextAddress, constantBuffer.PushConstantBuffer(&taaparams));
            commandBuffer->cmd->Dispatch(TAA.DispatchX(view->renderResolution.x), TAA.DispatchY(view->renderResolution.y), 1);

            history.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
            // lighted lives permanently in UNORDERED_ACCESS (see Lighting::On) -- CopyResource's
            // source needs COPY_SOURCE instead, restored right after for whatever reads it next.
            lighted.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
            commandBuffer->cmd->CopyResource(history.Get().GetResource(), lighted.Get().GetResource());
            lighted.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            history.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COMMON); // transition to present in the editor cmb
        }

        if (view->upscaling == HLSL::Upscaling::dlss || view->upscaling == HLSL::Upscaling::dlssd)
        {
            ppparams.inputIsFullResolution = 1;
            ppparams.lightedIndex = upscaled.Get().uav.offset;
        }
        else
        {
            ppparams.inputIsFullResolution = 0;
            ppparams.lightedIndex = lighted.Get().uav.offset;
        }
        ppparams.postProcessedIndex = postProcessed.Get().uav.offset;
        ppparams.backBufferIndex = gpu.backBuffer.Get().uav.offset;
        ppparams.albedoOnly = view->albedoFallback ? 1 : 0;

        Shader& postProcess = *assetLibrary.Get<Shader>(postProcessShader, 0, postProcessShader.Get().id, true);
        commandBuffer->SetCompute(postProcess, commonResourcesIndicesAddress, viewContextAddress, editorContextAddress, constantBuffer.PushConstantBuffer(&ppparams));
        commandBuffer->cmd->Dispatch(postProcess.DispatchX(view->displayResolution.x), postProcess.DispatchY(view->displayResolution.y), 1);

        depth.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_DEPTH_READ | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_DEPTH_WRITE);

        Close();
    }
};

// https://github.com/NVIDIA/DLSS/blob/main/doc/DLSS_Programming_Guide_Release.pdf
class DLSS : public Pass
{
    // DLSS-RR's guides, created and written only here (gbufferResolve.hlsl, right before the evaluate):
    // nothing else reads them, so they can later be aliased with the other passes' transient targets,
    // and the albedo fallback (no DLSS pass) never allocates them.
    ViewResource albedo{ this, "albedo", ViewTexture::RenderTarget(DXGI_FORMAT_R8G8B8A8_UNORM) };
    ViewResource specularAlbedo{ this, "specularAlbedo", ViewTexture::RenderTarget(DXGI_FORMAT_R8G8B8A8_UNORM) };
    ViewResource normal{ this, "normal", ViewTexture::RenderTarget(DXGI_FORMAT_R16G16B16A16_FLOAT) }; // a = roughness (DLSS-RR packed mode)
    Components::Handle<Components::Shader> resolveShader;
    ViewResource motion{ this, "motion" };
    ViewResource depth{ this, "depth" };
    ViewResource lighted{ this, "lighted" };
    ViewResource transparencyLayer{ this, "transparencyLayer" };
    ViewResource specularHitDistance{ this, "specularHitDistance" };
    ViewResource responsivityMask{ this, "responsivityMask" };
    ViewResource upscaled{ this, "upscaled", ViewTexture::DisplayRenderTarget(DXGI_FORMAT_R16G16B16A16_FLOAT) }; // must be the same as Lighted input

public:
    NVSDK_NGX_Parameter* ngx_parameters = nullptr;
    NVSDK_NGX_Handle* dlss_feature = nullptr;
    uint2 inputResolution;  // what DLSS wants rendered, for its quality (CreateDLSS)
    NVSDK_NGX_PerfQuality_Value perf_quality = NVSDK_NGX_PerfQuality_Value_Balanced;// NVSDK_NGX_PerfQuality_Value_MaxQuality;// NVSDK_NGX_PerfQuality_Value_MaxPerf;
    float sharpness = 0.0033f;
    bool initialized = false;
    bool created = false;
    HLSL::Upscaling upscalingPreviousSetting = HLSL::Upscaling::none;


    // the presets the live NGX feature was created with (renderSettings holds the wanted ones)
    NVSDK_NGX_DLSS_Hint_Render_Preset dlssPreset = NVSDK_NGX_DLSS_Hint_Render_Preset_Default;
    NVSDK_NGX_RayReconstruction_Hint_Render_Preset dlssdPreset = NVSDK_NGX_RayReconstruction_Hint_Render_Preset_F;
    bool dlssdAvailable = false;     // CreateDLSS: this GPU / driver can run ray reconstruction

    void On(View* view, ID3D12CommandQueue* queue, String _name, PerFrame<CommandBuffer>* _dependency, PerFrame<CommandBuffer>* _dependency2) override
    {
        Pass::On(view, queue, _name, _dependency, _dependency2);
        ZoneScoped;
        resolveShader.GetPermanent().id = assetLibrary.AddHardCoded("src\\Shaders\\gbufferResolve.hlsl|Resolve");

        // NGX Evaluate writes this as its output resource (raw pointer, DLSS/DLSS-RR convention:
        // UNORDERED_ACCESS); PostProcess::Render reads it back via UAV too (ppparams.lightedIndex =
        // upscaled.Get().uav.offset) -- nothing else needs it in any other state.
        Open();
        upscaled.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        Close();
        ExecuteNow();
    }

    // The live NGX feature; Render creates it again when it needs one. The GPU must be done with it.
    void ReleaseFeature()
    {
        if (dlss_feature)
            NVSDK_NGX_D3D12_ReleaseFeature(dlss_feature);
        dlss_feature = nullptr;
        upscalingPreviousSetting = HLSL::Upscaling::none;
    }

    // Undoes CreateDLSS. Not in Off: NGX outlives the pass when the views are rebuilt, starting it takes seconds.
    void DestroyDLSS()
    {
        ReleaseFeature();
        if (initialized)
            NVSDK_NGX_D3D12_Shutdown1(gpu.device);
        initialized = false;
    }

    void ApplyPresetHint(View* view)
    {
        if (!ngx_parameters)
            return;

        if (view->upscaling == HLSL::Upscaling::dlss)
        {
            const char* slot = nullptr;
            switch (perf_quality)
            {
            case NVSDK_NGX_PerfQuality_Value_MaxPerf:          slot = NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_Performance; break;
            case NVSDK_NGX_PerfQuality_Value_Balanced:         slot = NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_Balanced; break;
            case NVSDK_NGX_PerfQuality_Value_MaxQuality:       slot = NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_Quality; break;
            case NVSDK_NGX_PerfQuality_Value_UltraPerformance: slot = NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_UltraPerformance; break;
            case NVSDK_NGX_PerfQuality_Value_UltraQuality:     slot = NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_UltraQuality; break;
            case NVSDK_NGX_PerfQuality_Value_DLAA:             slot = NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_DLAA; break;
            }
            if (slot)
                ngx_parameters->Set(slot, (unsigned int)dlssPreset);
        }
        else if (view->upscaling == HLSL::Upscaling::dlssd)
        {
            const char* slot = nullptr;
            switch (perf_quality)
            {
            case NVSDK_NGX_PerfQuality_Value_MaxPerf:          slot = NVSDK_NGX_Parameter_RayReconstruction_Hint_Render_Preset_Performance; break;
            case NVSDK_NGX_PerfQuality_Value_Balanced:         slot = NVSDK_NGX_Parameter_RayReconstruction_Hint_Render_Preset_Balanced; break;
            case NVSDK_NGX_PerfQuality_Value_MaxQuality:       slot = NVSDK_NGX_Parameter_RayReconstruction_Hint_Render_Preset_Quality; break;
            case NVSDK_NGX_PerfQuality_Value_UltraPerformance: slot = NVSDK_NGX_Parameter_RayReconstruction_Hint_Render_Preset_UltraPerformance; break;
            case NVSDK_NGX_PerfQuality_Value_UltraQuality:     slot = NVSDK_NGX_Parameter_RayReconstruction_Hint_Render_Preset_UltraQuality; break;
            case NVSDK_NGX_PerfQuality_Value_DLAA:             slot = NVSDK_NGX_Parameter_RayReconstruction_Hint_Render_Preset_DLAA; break;
            }
            if (slot)
                ngx_parameters->Set(slot, (unsigned int)dlssdPreset);
        }
    }

    void CreateDLSS(uint2 displayResolution)
    {
        if (initialized)
            return;

        ZoneScoped;
        perf_quality = renderSettings.dlssQuality;
        dlssdAvailable = false;

        // Without RT the albedo fallback is certain, so DLSS isn't even created.
        if (gpu.forceNoDLSS || !gpu.isNvidia || !gpu.features.raytracing)
        {
            IOs::Log("DLSS {}: albedo-only fallback at display resolution",
                gpu.forceNoDLSS ? "disabled (-noDLSS)" : (!gpu.isNvidia ? "unavailable (not an NVIDIA GPU)" : "skipped (no raytracing)"));
            return;
        }

        // cant find _nvngx.dll or nvmgx.dll ... copied from some driver repo in the OS (do a global search)
        // in faact its not needed it is working fine on the laptop .... why not on the descktop ?
        // why does it work on the laptop 4050 ?!

        // Turns out we can simply ignore the exception ...

        // nvngx_dlss*.dll ship in <exe>\bin\ with the other runtime DLLs (SeeD.vcxproj)
        static const std::wstring binDir = std::filesystem::path((std::string)(ExeDir() + "bin")).wstring();
        static const wchar_t* dll_paths[] =
        {
            binDir.c_str(),
        };

        NVSDK_NGX_FeatureCommonInfo feature_common_info{};
        feature_common_info.LoggingInfo.LoggingCallback = [](const char* msg, NVSDK_NGX_Logging_Level level, NVSDK_NGX_Feature source) {
            IOs::Log("{}", msg);
            };
#ifdef _DEBUG
        feature_common_info.LoggingInfo.MinimumLoggingLevel = NVSDK_NGX_LOGGING_LEVEL_OFF;
#else
        feature_common_info.LoggingInfo.MinimumLoggingLevel = NVSDK_NGX_LOGGING_LEVEL_OFF;
#endif
        feature_common_info.LoggingInfo.DisableOtherLoggingSinks = true;
        feature_common_info.PathListInfo.Path = dll_paths;
        feature_common_info.PathListInfo.Length = NVSDK_NGX_ARRAY_LEN(dll_paths);

        NVSDK_NGX_Application_Identifier ngx_app_id = {};
        ngx_app_id.IdentifierType = NVSDK_NGX_Application_Identifier_Type_Application_Id;
        ngx_app_id.v.ApplicationId = 0xdeadbeef;

        const std::wstring applicationDataPath = std::filesystem::temp_directory_path().wstring();
        NVSDK_NGX_Result result = NVSDK_NGX_D3D12_Init(
            ngx_app_id.v.ApplicationId,
            applicationDataPath.c_str(),
            gpu.device,
            &feature_common_info);
        if (NVSDK_NGX_FAILED(result)) return;

        result = NVSDK_NGX_D3D12_GetCapabilityParameters(&ngx_parameters);
        if (NVSDK_NGX_FAILED(result)) return;

        int needs_updated_driver = 0;
        uint min_driver_version_major = 0;
        uint min_driver_version_minor = 0;
        NVSDK_NGX_Result result_updated_driver = ngx_parameters->Get(NVSDK_NGX_Parameter_SuperSampling_NeedsUpdatedDriver, &needs_updated_driver);
        NVSDK_NGX_Result result_min_driver_version_major = ngx_parameters->Get(NVSDK_NGX_Parameter_SuperSampling_MinDriverVersionMajor, &min_driver_version_major);
        NVSDK_NGX_Result result_min_driver_version_minor = ngx_parameters->Get(NVSDK_NGX_Parameter_SuperSampling_MinDriverVersionMinor, &min_driver_version_minor);
        if (NVSDK_NGX_SUCCEED(result_updated_driver))
        {
            if (needs_updated_driver)
            {
                if (NVSDK_NGX_SUCCEED(result_min_driver_version_major) &&
                    NVSDK_NGX_SUCCEED(result_min_driver_version_minor))
                {
                    IOs::Log("Nvidia DLSS cannot be loaded due to outdated driver, min driver version: %ul.%ul", min_driver_version_major, min_driver_version_minor);
                    return;
                }
                IOs::Log("Nvidia DLSS cannot be loaded due to outdated driver");
            }
        }

        int dlss_available = 0;
        result = ngx_parameters->Get(NVSDK_NGX_Parameter_SuperSampling_Available, &dlss_available);
        if (NVSDK_NGX_FAILED(result) || !dlss_available) return;

        uint renderWidth, renderHeight;
        uint renderMaxWidth, renderMaxHeight;
        uint renderMinWidth, renderMinHeight;
        result = NGX_DLSS_GET_OPTIMAL_SETTINGS(ngx_parameters, displayResolution.x, displayResolution.y, perf_quality, &renderWidth, &renderHeight, &renderMaxWidth, &renderMaxHeight, &renderMinWidth, &renderMinHeight, &sharpness);

        if (NVSDK_NGX_FAILED(result)) 
            return;

        inputResolution = uint2(renderWidth, renderHeight);

        initialized = true;
        created = false;
        // read from the capability parameters: NVSDK_NGX_D3D12_GetFeatureRequirements says the same, ~0.6 s slower at startup
        int dlssdSupported = 0;
        dlssdAvailable = NVSDK_NGX_SUCCEED(ngx_parameters->Get(NVSDK_NGX_Parameter_SuperSamplingDenoising_Available, &dlssdSupported)) && dlssdSupported;

        upscalingPreviousSetting = HLSL::Upscaling::none;
    }

    void Render(View* view) override
    {
        ZoneScoped;
        Open();

        if ((view->upscaling == HLSL::Upscaling::dlss || view->upscaling == HLSL::Upscaling::dlssd) && view->hasValidCamera)
        {
            lighted.Get().Barrier(commandBuffer.Get());

            // NGX Evaluate reads every input resource by raw ID3D12Resource*, no descriptor involved,
            // but D3D12 barrier tracking still applies. Per NVIDIA's DLSS/DLSS-RR programming guide,
            // color/vector inputs and the output are expected in UNORDERED_ACCESS; depth is the
            // exception (depth-stencil-format resources can't even have a UAV -- CreateDepthTarget
            // never creates one -- so it goes in via the same SRV-combo read state used elsewhere in
            // this file). lighted/transparencyLayer/specularHitDistance/upscaled already live in
            // UNORDERED_ACCESS at rest (see their one-time init transitions), so only the resources
            // that sit in COMMON between GBuffers and here need a bracket.
            depth.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_DEPTH_READ | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            motion.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            if (view->upscaling == HLSL::Upscaling::dlssd)
            {
                normal.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                albedo.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                specularAlbedo.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);

                // Material resolve of the guides: one OpenPBR evaluation per pixel from the visibility
                // buffer (depth is SRV-readable from here, visibility promotes from COMMON)
                GPUMarker marker(commandBuffer.Get(), "gBufferResolve");
                auto commonResourcesIndicesAddress = constantBuffer.PushConstantBuffer(&view->viewWorld.commonResourcesIndices);
                auto viewContextAddress = constantBuffer.PushConstantBuffer(&view->viewContext.viewContext);
                auto editorContextAddress = constantBuffer.PushConstantBuffer(&view->editorContext.editorContext);
                Shader& resolve = *assetLibrary.Get<Shader>(resolveShader, 0, resolveShader.Get().id, true);
                uint targets[512 / sizeof(uint)] = { albedo.Get().uav.offset, specularAlbedo.Get().uav.offset, normal.Get().uav.offset }; // PushConstantBuffer copies a full 512-byte stride
                commandBuffer->SetCompute(resolve, commonResourcesIndicesAddress, viewContextAddress, editorContextAddress, constantBuffer.PushConstantBuffer(targets));
                commandBuffer->cmd->Dispatch(resolve.DispatchX(view->renderResolution.x), resolve.DispatchY(view->renderResolution.y), 1);
                albedo.Get().Barrier(commandBuffer.Get());
                specularAlbedo.Get().Barrier(commandBuffer.Get());
                normal.Get().Barrier(commandBuffer.Get());
            }

            if (upscalingPreviousSetting != view->upscaling
                || dlssPreset != renderSettings.dlssPreset || dlssdPreset != renderSettings.dlssdPreset)
            {
                dlssPreset = renderSettings.dlssPreset;
                dlssdPreset = renderSettings.dlssdPreset;
                if (dlss_feature)
                {
                    NVSDK_NGX_D3D12_ReleaseFeature(dlss_feature);
                    dlss_feature = nullptr;
                }

                ApplyPresetHint(view); // must precede the create call below

                if (view->upscaling == HLSL::Upscaling::dlss)
                {
                    NVSDK_NGX_DLSS_Create_Params dlss_create_params{};
                    dlss_create_params.Feature.InWidth = view->renderResolution.x;
                    dlss_create_params.Feature.InHeight = view->renderResolution.y;
                    dlss_create_params.Feature.InTargetWidth = view->displayResolution.x;
                    dlss_create_params.Feature.InTargetHeight = view->displayResolution.y;
                    dlss_create_params.Feature.InPerfQualityValue = perf_quality;
                    dlss_create_params.InFeatureCreateFlags = NVSDK_NGX_DLSS_Feature_Flags_IsHDR |
                        NVSDK_NGX_DLSS_Feature_Flags_MVLowRes |
                        //NVSDK_NGX_DLSS_Feature_Flags_MVJittered | // our MVs are built from unjittered clip positions (meshCommon.hlsli)
                        //NVSDK_NGX_DLSS_Feature_Flags_AutoExposure |
                        //NVSDK_NGX_DLSS_Feature_Flags_DoSharpening |
                        NVSDK_NGX_DLSS_Feature_Flags_DepthInverted;
                    dlss_create_params.InEnableOutputSubrects = false;

                    NVSDK_NGX_Result result = NGX_D3D12_CREATE_DLSS_EXT(commandBuffer->cmd, 0, 0, &dlss_feature, ngx_parameters, &dlss_create_params);
                    seedAssert(NVSDK_NGX_SUCCEED(result));
                }
                else if (view->upscaling == HLSL::Upscaling::dlssd)
                {
                    NVSDK_NGX_DLSSD_Create_Params dlssd_create_params{};
                    dlssd_create_params.InWidth = view->renderResolution.x;
                    dlssd_create_params.InHeight = view->renderResolution.y;
                    dlssd_create_params.InTargetWidth = view->displayResolution.x;
                    dlssd_create_params.InTargetHeight = view->displayResolution.y;
                    dlssd_create_params.InPerfQualityValue = perf_quality;
                    dlssd_create_params.InRoughnessMode = NVSDK_NGX_DLSS_Roughness_Mode::NVSDK_NGX_DLSS_Roughness_Mode_Packed; // roughness lives in normals.w (one less gbuffer target)
                    dlssd_create_params.InUseHWDepth = NVSDK_NGX_DLSS_Depth_Type::NVSDK_NGX_DLSS_Depth_Type_HW;
                    dlssd_create_params.InDenoiseMode = NVSDK_NGX_DLSS_Denoise_Mode::NVSDK_NGX_DLSS_Denoise_Mode_DLUnified;
                    dlssd_create_params.InFeatureCreateFlags = NVSDK_NGX_DLSS_Feature_Flags_IsHDR |
                        NVSDK_NGX_DLSS_Feature_Flags_MVLowRes |
                        //NVSDK_NGX_DLSS_Feature_Flags_MVJittered |
                        //NVSDK_NGX_DLSS_Feature_Flags_AutoExposure |
                        //NVSDK_NGX_DLSS_Feature_Flags_DoSharpening |
                        NVSDK_NGX_DLSS_Feature_Flags_DepthInverted;

                    NVSDK_NGX_Result result = NGX_D3D12_CREATE_DLSSD_EXT(commandBuffer->cmd, 0, 0, &dlss_feature, ngx_parameters, &dlssd_create_params);
                    seedAssert(NVSDK_NGX_SUCCEED(result));
                }

                created = true;
                upscalingPreviousSetting = view->upscaling;
            }

            if (view->upscaling == HLSL::Upscaling::dlss)
            {
                NVSDK_NGX_D3D12_DLSS_Eval_Params dlss_eval_params{};
                dlss_eval_params.Feature.pInColor = lighted.Get().GetResource();
                dlss_eval_params.Feature.pInOutput = upscaled.Get().GetResource();
                dlss_eval_params.pInDepth = depth.Get().GetResource();
                dlss_eval_params.pInMotionVectors = motion.Get().GetResource();
                dlss_eval_params.InMVScaleX = (float)view->renderResolution.x; // because my MotionVectors are in uv space
                dlss_eval_params.InMVScaleY = (float)view->renderResolution.y;

                dlss_eval_params.Feature.InSharpness = sharpness;

                dlss_eval_params.pInExposureTexture = nullptr;
                dlss_eval_params.InExposureScale = 1.0f;

                // Jitter offset must ALWAYS be supplied (independent of MVJittered). jitterPixel is the
                // pixel-space (y down) offset the projection applies, see SetupViewContextParams.
                dlss_eval_params.InJitterOffsetX = view->viewContext.jitterPixel.x;
                dlss_eval_params.InJitterOffsetY = view->viewContext.jitterPixel.y;

                dlss_eval_params.InReset = false;
                dlss_eval_params.InRenderSubrectDimensions = { view->renderResolution.x, view->renderResolution.y };

                NVSDK_NGX_Result result = NGX_D3D12_EVALUATE_DLSS_EXT(commandBuffer->cmd, dlss_feature, ngx_parameters, &dlss_eval_params);
                seedAssert(NVSDK_NGX_SUCCEED(result));
            }
            else if (view->upscaling == HLSL::Upscaling::dlssd)
            {
                NVSDK_NGX_D3D12_DLSSD_Eval_Params dlss_eval_params{};
                dlss_eval_params.InReset = 0;
                dlss_eval_params.InRenderSubrectDimensions = { view->renderResolution.x, view->renderResolution.y };
                dlss_eval_params.pInColor = lighted.Get().GetResource();
                dlss_eval_params.pInOutput = upscaled.Get().GetResource();
                dlss_eval_params.pInNormals = normal.Get().GetResource(); // .w = roughness (packed mode)
                dlss_eval_params.pInDiffuseAlbedo = albedo.Get().GetResource();
                dlss_eval_params.pInSpecularAlbedo = specularAlbedo.Get().GetResource();
                dlss_eval_params.pInDepth = depth.Get().GetResource();
                dlss_eval_params.pInMotionVectors = motion.Get().GetResource();
                dlss_eval_params.pInSpecularHitDistance = specularHitDistance.Get().GetResource();
                if (renderSettings.responsivityMask)
                    dlss_eval_params.pInResponsivityMask = responsivityMask.Get().GetResource(); // UAV at rest, like specularHitDistance. Not pInBiasCurrentColorMask: the DLSS guide (3.15) says the latest models ignore it
                dlss_eval_params.pInTransparencyLayer = transparencyLayer.Get().GetResource();
                dlss_eval_params.InFrameTimeDeltaInMsec = engineTime.deltaSeconds * 1000.0f;
                dlss_eval_params.InMVScaleX = (float)view->renderResolution.x; // because my MotionVectors are in uv space
                dlss_eval_params.InMVScaleY = (float)view->renderResolution.y;
                dlss_eval_params.pInWorldToViewMatrix = reinterpret_cast<float*>(&view->viewWorld.cameras.Get()[0].view);
                dlss_eval_params.pInViewToClipMatrix = reinterpret_cast<float*>(&view->viewWorld.cameras.Get()[0].proj);

                //dlss_eval_params.pInExposureTexture = nullptr; // not supported
                dlss_eval_params.InExposureScale = 1.0f;
                //dlss_eval_params.pInAlpha = albedo.Get().GetResource();

                // Jitter offset must ALWAYS be supplied (independent of MVJittered, which only
                // describes whether the MVs already contain jitter). jitterPixel is the pixel-space
                // (y down) offset the projection applies, see SetupViewContextParams.
                dlss_eval_params.InJitterOffsetX = view->viewContext.jitterPixel.x;
                dlss_eval_params.InJitterOffsetY = view->viewContext.jitterPixel.y;

                NVSDK_NGX_Result result = NGX_D3D12_EVALUATE_DLSSD_EXT(commandBuffer->cmd, dlss_feature, ngx_parameters, &dlss_eval_params);
                seedAssert(NVSDK_NGX_SUCCEED(result));

                normal.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
                albedo.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
                specularAlbedo.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
            }

            motion.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
            depth.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_DEPTH_READ | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_DEPTH_WRITE);
        }

        Close();
    }
};

class Present : public Pass
{
    ViewResource postProcessed{ this, "postProcessed" };
    ViewResource depth{ this, "depth" };
public:
    void On(View* view, ID3D12CommandQueue* queue, String _name, PerFrame<CommandBuffer>* _dependency, PerFrame<CommandBuffer>* _dependency2) override
    {
        Pass::On(view, queue, _name, _dependency, _dependency2);
        ZoneScoped;
    }
    void Render(View* view) override
    {
        ZoneScoped;
        Open();
        gpu.backBuffer->Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_COPY_DEST);
        postProcessed.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
        commandBuffer->cmd->CopyResource(gpu.backBuffer.Get().GetResource(), postProcessed.Get().GetResource());
        postProcessed.Get().Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        gpu.backBuffer->Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_RENDER_TARGET); // transition to present in the editor cmb
        Close();
    }
};


// After recording, mark this pass ready and submit every now-contiguous-ready pass from the cursor.
// Whichever worker unblocks the cursor performs the submission inline -- no dedicated submit thread.
#define SUBTASKVIEWPASS(pass) tf::Task pass##Task = flow.emplace([this](){this->pass.Render(this); this->submissions->MarkReadyAndDrain(this->pass.submitIndex);}).name(#pass)
#define SUBTASKPASS(pass) tf::Task pass##Task = flow.emplace([this](){this->pass.Render(nullptr); this->submissions->MarkReadyAndDrain(this->pass.submitIndex);}).name(#pass)
#define SUBTASKRENDERERWORLD(pass) tf::Task pass = flow.emplace([this, world](){this->pass(world);}).name(#pass)
#define SUBTASKRENDERER(pass) tf::Task pass = flow.emplace([this](){this->pass();}).name(#pass)

// a view per type of render ? one for main view, one for cubemap, one for minimap ?
// main view render should always be the last one to render ?\

class MainView : public View
{
public:
    std::mutex InstanceRTSync;
    ProfileReadback profileReadback;
    GPUDebugInit gpuDebugInit;
    StructuredCommandBufferUpdate structuredCommandBufferUpdate;
    HZB hzb{ "depthDownSample" };
    Skinning skinning;
    Particles particles;
    Spawning spawning;
    TerrainErosion terrain;
    Culling culling{ false };
    AccelerationStructure accelerationStructure;
    LightList lightList;
    SkyAtmosphere skyAtmosphere;
    AtmosphericScattering atmospehricScattering;
    GBuffers gBuffers;
    HZB hzbLate{ "depthDownSampleLate" };
    Culling cullingLate{ true };
    GBuffersLate gBuffersLate{ gBuffers };
    LightingProbes lightingProbes;
    Lighting lighting;
    LightingFallback lightingFallback; // replaces the RT passes when albedoFallback
    Forward forward;
    PostProcessHalfRes postProcessHalfRes;
    GPUDebug gpuDebug;
    DLSS dlss;
    PostProcess postProcess;
    Present present;


    Components::RenderSettingsVolume baseSettings;
    bool baseSettingsCaptured = false;

    std::vector<World::Entity> previousLights; // last frame's viewWorld.lights, in order (UpdateLights)
    HLSL::HazeLayer hazeLayerData[HLSL::HazeLayerCount] = {}; // UpdateHazeLayers -> UploadAndSetup

    // PrepareFrameQueries -> UpdateMaterials/UpdateInstances (the graph is built once, see SysCommonIncludes.h:
    // the per-frame ranges live here, read by the for_each tasks through std::ref)
    std::vector<World::Entity> frameMaterials;
    uint frameMaterialCount = 0;
    std::vector<World::Entity> frameInstances;
    uint frameInstanceCount = 0;

    void On(uint2 _displayResolution, uint2 _renderResolution) override
    {
        ZoneScoped;

        dlss.CreateDLSS(_displayResolution);
        // RT lighting is only usable denoised by DLSS-RR / DLSS: without either, albedo only. Decided
        // here, before any pass is created: the RT passes are then neither created nor scheduled.
        if (!dlss.initialized)
            gpu.features.raytracing = gpu.features.raytracingTier12 = false; // RT never used: no BLAS builds, no RT state objects
        albedoFallback = !gpu.features.raytracing || gpu.RestsRaytracing();
        if (!albedoFallback)
            _renderResolution = dlss.inputResolution; // the fallback has no upscaler: display resolution
        IOs::Log("Main view: {}", albedoFallback ? (gpu.features.raytracing ? "albedo only, raytracing rests" : "albedo only") : "raytraced");

        View::On(_displayResolution, _renderResolution);

        profileReadback.On(this, gpu.graphicQueue, "profileReadback", nullptr, nullptr);
        hzb.On(this, gpu.graphicQueue, "hzb", nullptr, nullptr);
        // Frame-start passes all on the graphics queue (with AssetLibraryUpload, see Loading.h): on
        // compute, culling (graphics) waited for this chain, which itself waited for the previous
        // frame's graphics end -> a graphics -> compute -> graphics handoff stalled ~8% of the frame.
        structuredCommandBufferUpdate.On(this, gpu.graphicQueue, "structuredCommandBufferUpdate", nullptr, nullptr);
#ifndef SEED_DEPLOY // debug draws, debug views and editor picking: none of it in a deployed game
        gpuDebugInit.On(this, gpu.graphicQueue, "gpuDebugInit", &hzb.commandBuffer, nullptr);
#endif
        terrain.On(this, gpu.graphicQueue, "terrain", &assetLibrary.commandBuffer, nullptr);
        skinning.On(this, gpu.graphicQueue, "skinning", &assetLibrary.commandBuffer, &structuredCommandBufferUpdate.commandBuffer);
        particles.On(this, gpu.graphicQueue, "particles", &assetLibrary.commandBuffer, nullptr);
        spawning.On(this, gpu.graphicQueue, "spawning", &assetLibrary.commandBuffer, nullptr);
        culling.On(this, gpu.graphicQueue, "culling", &spawning.commandBuffer , &hzb.commandBuffer);
        gBuffers.On(this, gpu.graphicQueue, "gBuffers", &culling.commandBuffer, nullptr);
        hzbLate.On(this, gpu.graphicQueue, "hzbLate", &gBuffers.commandBuffer, nullptr);
        cullingLate.On(this, gpu.graphicQueue, "cullingLate", &hzbLate.commandBuffer, nullptr);
        gBuffersLate.On(this, gpu.graphicQueue, "gBuffersLate", &cullingLate.commandBuffer, nullptr);
        if (albedoFallback)
        {
            // Graphics queue only. Not even skyAtmosphere (compute, nothing reads it here): the CPU's
            // end-of-frame wait (Renderer::WaitFrame) is on the last GRAPHICS list, so a compute pass no
            // graphics pass waits on can still run when its allocator is Reset two frames later -> hang.
            // graphics queue only: gBuffers -> lightingFallback -> forward -> gpuDebug -> postProcess -> present
            lightingFallback.On(this, gpu.graphicQueue, "lightingFallback", &gBuffersLate.commandBuffer, nullptr);
            forward.On(this, gpu.graphicQueue, "forward", &lightingFallback.commandBuffer, nullptr);
#ifndef SEED_DEPLOY
            gpuDebug.On(this, gpu.graphicQueue, "gpuDebug", &forward.commandBuffer, nullptr);
#endif
            postProcess.On(this, gpu.graphicQueue, "postProcess", &forward.commandBuffer, nullptr);
        }
        else
        {
            skyAtmosphere.On(this, gpu.computeQueue, "skyAtmosphere", nullptr, nullptr); // before lightingProbes/atmospehricScattering on the same queue, see SkyAtmosphere
            accelerationStructure.On(this, gpu.computeQueue, "accelerationStructure", &culling.commandBuffer, nullptr);
            lightList.On(this, gpu.computeQueue, "lightList", &culling.commandBuffer, nullptr);
            // lightingProbes ahead of atmospehricScattering on the compute queue: graphics lighting waits on
            // lightingProbes, and the froxel fog is only read from forward/postProcessHalfRes onward, so it
            // runs alongside lighting instead of delaying it.
            lightingProbes.On(this, gpu.computeQueue, "lightingProbes", &gBuffersLate.commandBuffer, &accelerationStructure.commandBuffer);
            atmospehricScattering.On(this, gpu.computeQueue, "atmospehricScattering", &accelerationStructure.commandBuffer, nullptr);
            lighting.On(this, gpu.graphicQueue, "lighting", &gBuffersLate.commandBuffer, &lightingProbes.commandBuffer);
            forward.On(this, gpu.graphicQueue, "forward", &lighting.commandBuffer, &atmospehricScattering.commandBuffer);
            postProcessHalfRes.On(this, gpu.graphicQueue, "postProcessHalfRes", &forward.commandBuffer, nullptr);
#ifndef SEED_DEPLOY
            gpuDebug.On(this, gpu.graphicQueue, "gpuDebug", &forward.commandBuffer, nullptr);
#endif
            dlss.On(this, gpu.graphicQueue, "dlss", &forward.commandBuffer, nullptr);
            postProcess.On(this, gpu.graphicQueue, "postProcess", &dlss.commandBuffer, nullptr);
        }
#ifndef SEED_DEPLOY
        present.On(this, gpu.graphicQueue, "present", &gpuDebug.commandBuffer, nullptr);
#else
        present.On(this, gpu.graphicQueue, "present", &postProcess.commandBuffer, nullptr);
#endif
    }

    void Off() override
    {
        ZoneScoped;
        profileReadback.Off();
#ifndef SEED_DEPLOY
        gpuDebugInit.Off();
#endif
        structuredCommandBufferUpdate.Off();
        hzb.Off();
        hzbLate.Off();
        skinning.Off();
        particles.Off();
        spawning.Off();
        terrain.Off();
        culling.Off();
        cullingLate.Off();
        gBuffers.Off();
        gBuffersLate.Off();
        if (albedoFallback)
        {
            lightingFallback.Off();
        }
        else
        {
            skyAtmosphere.Off();
            accelerationStructure.Off();
            lightList.Off();
            atmospehricScattering.Off();
            lightingProbes.Off();
            lighting.Off();
            postProcessHalfRes.Off();
            dlss.Off();
        }
        forward.Off();
#ifndef SEED_DEPLOY
        gpuDebug.Off();
#endif
        postProcess.Off();
        present.Off();

        View::Off();
    }

    tf::Task Schedule(World& world, tf::FlowBuilder& flow) override
    {
        ZoneScoped;

        tf::Task reset = Reset(world, flow);
        tf::Task prepareFrameQueries = flow.emplace([this, &world]() { this->PrepareFrameQueries(world); }).name("PrepareFrameQueries");
        tf::Task updateMaterials = UpdateMaterials(world, flow);
        tf::Task updateInstances = UpdateInstances(world, flow);
        tf::Task updateLights = UpdateLights(world, flow);
        tf::Task updateFogVolumes = UpdateFogVolumes(world, flow);
        tf::Task updateHazeLayers = UpdateHazeLayers(world, flow);
        tf::Task updateCameras = UpdateCameras(world, flow);
        tf::Task updateRenderSettings = UpdateRenderSettings(world, flow);

        tf::Task uploadAndSetup = UploadAndSetup(world, flow);

        SUBTASKVIEWPASS(profileReadback);
        SUBTASKVIEWPASS(structuredCommandBufferUpdate);
        SUBTASKVIEWPASS(hzb);
        SUBTASKVIEWPASS(hzbLate);
        SUBTASKVIEWPASS(skinning);
        SUBTASKVIEWPASS(particles);
        SUBTASKVIEWPASS(spawning);
        SUBTASKVIEWPASS(terrain);
        SUBTASKVIEWPASS(culling);
        SUBTASKVIEWPASS(cullingLate);
        SUBTASKVIEWPASS(gBuffers);
        SUBTASKVIEWPASS(gBuffersLate);
        SUBTASKVIEWPASS(forward);
        SUBTASKVIEWPASS(postProcess);
        SUBTASKVIEWPASS(present);

        // passes that push the view's constant buffers: they wait for uploadAndSetup. gpuDebugInit/gpuDebug
        // included: without that edge Taskflow could run them concurrently with (or before)
        // uploadAndSetup's write, a genuine data race on view->editorContext.editorContext etc. (GBV
        // caught it as debug.hlsl reading a garbage descriptor heap index out of
        // editorContext.debugVerticesCountHeapIndex). The ordering between passes is the GPU's
        // (SubmissionList keeps the On() order), not Taskflow's.
        std::vector<tf::Task> afterSetup = { skinningTask, terrainTask, cullingTask, gBuffersTask, cullingLateTask, gBuffersLateTask, forwardTask, postProcessTask };
        // passes using the blended render settings
        std::vector<tf::Task> afterRenderSettings = { postProcessTask };
        std::vector<tf::Task> beforePresent = { uploadAndSetup, profileReadbackTask, structuredCommandBufferUpdateTask, hzbTask, skinningTask, particlesTask,
            spawningTask, terrainTask, cullingTask, gBuffersTask, hzbLateTask, cullingLateTask, gBuffersLateTask, forwardTask, postProcessTask };
#ifndef SEED_DEPLOY
        {
            SUBTASKVIEWPASS(gpuDebugInit);
            SUBTASKVIEWPASS(gpuDebug);
            for (tf::Task t : { gpuDebugInitTask, gpuDebugTask })
            {
                afterSetup.push_back(t);
                beforePresent.push_back(t);
            }
        }
#endif

        // the lighting part of the frame: the RT passes, or only LightingFallback (no RT / no DLSS GPU)
        if (albedoFallback)
        {
            SUBTASKVIEWPASS(lightingFallback);
            afterSetup.push_back(lightingFallbackTask);
            beforePresent.push_back(lightingFallbackTask);
        }
        else
        {
            SUBTASKVIEWPASS(skyAtmosphere);
            SUBTASKVIEWPASS(accelerationStructure);
            SUBTASKVIEWPASS(lightList);
            SUBTASKVIEWPASS(atmospehricScattering);
            SUBTASKVIEWPASS(lightingProbes);
            SUBTASKVIEWPASS(lighting);
            SUBTASKVIEWPASS(postProcessHalfRes);
            SUBTASKVIEWPASS(dlss);
            for (tf::Task t : { skyAtmosphereTask, accelerationStructureTask, lightListTask, lightingProbesTask, lightingTask, atmospehricScatteringTask, postProcessHalfResTask, dlssTask })
            {
                afterSetup.push_back(t);
                beforePresent.push_back(t);
            }
            afterRenderSettings.push_back(atmospehricScatteringTask);
            afterRenderSettings.push_back(postProcessHalfResTask);
        }

        reset.precede(updateInstances, updateMaterials, updateLights, updateFogVolumes, updateHazeLayers, updateCameras); // should precede all, user need to check that
        prepareFrameQueries.precede(updateMaterials, updateInstances);
        updateInstances.succeed(updateMaterials);
        structuredCommandBufferUpdateTask.succeed(updateInstances);
        uploadAndSetup.succeed(structuredCommandBufferUpdateTask, updateLights, updateFogVolumes, updateHazeLayers, updateCameras, updateRenderSettings); // ViewContext::atmosphere needs the blended settings
        for (tf::Task& t : afterRenderSettings)
            updateRenderSettings.precede(t);
        for (tf::Task& t : afterSetup)
            uploadAndSetup.precede(t);
        for (tf::Task& t : beforePresent)
            presentTask.succeed(t);

        return presentTask;
    }


    tf::Task Reset(World& world, tf::FlowBuilder& flow)
    {
        ZoneScoped;

        tf::Task task = flow.emplace(
            [this]()
            {
                ZoneScoped;
                // the technique the user picked, as far as this GPU allows (DLSS::CreateDLSS found out)
                upscaling = renderSettings.upscaling;
                if (upscaling == HLSL::Upscaling::dlssd && !dlss.dlssdAvailable)
                    upscaling = HLSL::Upscaling::dlss;
                if (upscaling == HLSL::Upscaling::dlss && !dlss.initialized)
                    upscaling = HLSL::Upscaling::taa;
                if (albedoFallback) // decided in On
                    upscaling = HLSL::Upscaling::none; // render = display resolution, no temporal pass (and no jitter)
                // should call a view method with all that ?
                //viewWorld.meshletsCount = 0;
                //viewWorld.instances->Clear();
                //raytracingContext.instancesRayTracing->Clear();
                viewWorld.lights->Clear();
                viewWorld.fogVolumes->Clear();
                viewWorld.hazeLayers->Clear();
                viewWorld.cameras->Clear();
            }
        ).name("Reset");
        return task;
    }

    // Per-frame setup of UpdateMaterials and UpdateInstances: their query and the Reserve calls
    // must land before either one's loop starts.
    void PrepareFrameQueries(World& world)
    {
        ZoneScoped;

        world.Query(frameMaterials, Components::Material::mask);
        frameMaterialCount = (uint)frameMaterials.size();

        viewWorld.meshletsCount = 0;

        world.Query(frameInstances, Components::Instance::mask | Components::WorldMatrix::mask);
        frameInstanceCount = (uint)frameInstances.size();
        viewWorld.instances.Reserve(frameInstanceCount);

        viewWorld.materials.Reserve(frameMaterialCount);
    }

    tf::Task UpdateInstances(World& world, tf::FlowBuilder& flow)
    {
        ZoneScoped;

#define UpdateInstancesStepSize 512

        tf::Task task = flow.for_each_index(uint(0), std::ref(frameInstanceCount), uint(UpdateInstancesStepSize),
            [this, &world](int i)
            {
                ZoneScopedN("UpdateInstance");

                uint localMeshletCount = 0;
                uint instanceCount = 0;
                uint instanceRayTracingCount = 0;
                for (uint subQuery = 0; subQuery < UpdateInstancesStepSize; subQuery++)
                {
                    auto& queryResult = frameInstances;
                    if ((i + subQuery) > (queryResult.size() - 1)) 
                        break;

                    auto& slot = queryResult[i + subQuery];

                    Components::State& state = slot.Get<Components::State>();
                    bool loaded = state.flags & Components::State::Flags::loaded;
                    bool dirty = state.flags & Components::State::Flags::instanceDirty;

                    // Catches the case dirty can't: this instance itself wasn't touched, but an
                    // ancestor's Transform was (e.g. moving a parent in the editor) -- see
                    // ComputeTransformVersion (World.h). Walking to the root here is O(depth) and
                    // piggybacks on a query this loop already runs every frame, so it's cheap even
                    // though it (unlike `dirty`) can't be short-circuited by the loaded check below.
                    World::Entity ent = World::Entity(slot.Get<Components::Entity>());
                    Components::WorldMatrix& matrixCmp = slot.Get<Components::WorldMatrix>();
                    uint transformVersion = ComputeTransformVersion(ent);
                    bool ancestryMoved = matrixCmp.versionCache != transformVersion;

                    if (loaded && !dirty && !ancestryMoved)
                        continue;

                    Components::Instance& instanceCmp = slot.Get<Components::Instance>();

                    // an Instance can be created (e.g. by the terrain quadtree, or a not-yet-fully
                    // set-up material) before its mesh/material/shader handles are assigned -- skip
                    // it for now rather than dereferencing an invalid entity below.
                    if (!instanceCmp.mesh.IsValid() || !instanceCmp.material.IsValid())
                        continue;
                    Components::Material& materialCmp = instanceCmp.material.Get();
                    if (!materialCmp.shader.IsValid())
                        continue;

                    Components::Mesh& meshCmp = instanceCmp.mesh.Get();
                    Components::Shader& shaderCmp = materialCmp.shader.Get();

                    World::Entity meshEnt = instanceCmp.mesh;
                    int meshPriority = meshEnt.Has<Components::AssetPriority>() ? meshEnt.Get<Components::AssetPriority>().value : 0;
                    Mesh* mesh = assetLibrary.Get<Mesh>(ent, 0, meshCmp.id, false, meshPriority);
                    Shader* shader = mesh ? assetLibrary.Get<Shader>(ent, 1, shaderCmp.id) : nullptr;
                    if (!shader)
                        continue;
                    // No slot: the material is not uploaded yet, or is gone (a released instance seen
                    // before DeferredRelease frees it). Not drawn; the flag stays, so it is retried.
                    uint materialIndex = viewWorld.materials.GetIndex(World::Entity(instanceCmp.material));
                    if (materialIndex == UINT_MAX)
                        continue;

                    // Terrain node displacement baking (MeshStorage::CreateMeshOverride): an
                    // instance with a MeshOverride component is redirected to a MeshStorage-owned
                    // override Mesh (its own vertex range + AABB + BLAS, sharing the source's
                    // meshlet/index/LOD data) instead of the component's own mesh -- meshIndex
                    // (gbuffer/RT vertex fetch) and the BLAS VAs below must always point at the
                    // SAME mesh, or raster and RT would disagree.
                    Mesh* effectiveMesh = mesh;
                    if (ent.Has<Components::MeshOverride>())
                    {
                        auto& overrideCmp = ent.Get<Components::MeshOverride>();
                        auto overrideIt = assetLibrary.meshLoader.storage.allMeshes.find(overrideCmp.overrideMeshIndex);
                        if (overrideIt != assetLibrary.meshLoader.storage.allMeshes.end())
                            effectiveMesh = &overrideIt->second;
                    }

                    state.flags |= Components::State::Flags::loaded;

                    // everything should be loaded to be able to draw the instance

                    float4x4 previousWorldMatrix = matrixCmp.matrix;
                    matrixCmp.matrix = ComputeWorldMatrix(ent);
                    matrixCmp.versionCache = transformVersion;
                    // Bitwise: hlslpp's float4x4 has no component-wise !=, and erring towards
                    // "changed" only ever costs the one extra settle pass set up below.
                    bool matrixChanged = memcmp(&previousWorldMatrix, &matrixCmp.matrix, sizeof(float4x4)) != 0;

                    HLSL::Instance instance;
                    instance.meshIndex = effectiveMesh->storageIndex;
                    instance.materialIndex = materialIndex;
                    instance.current = instance.pack(matrixCmp.matrix);
                    instance.previous = instance.pack(previousWorldMatrix);
                    instance.objectID = ent.ToUInt();
                    instance.flags = 0;
                    instance.boundingSphereOverride = instanceCmp.boundingSphereOverride;
                    // the mesh's OMM was baked against one albedo: if the instance uses a
                    // different texture the baked opacity states are wrong, fall back to pure any-hit
                    // (an override mesh never carries OMM -- omm.textureHash stays 0 -- so this is
                    // naturally a no-op for overridden instances)
                    if (effectiveMesh->omm.textureHash != 0
                        && (!materialCmp.baseColorTexture.IsValid() || materialCmp.baseColorTexture.Get().id.hash != effectiveMesh->omm.textureHash))
                        instance.flags |= HLSL::RTInstanceFlagDisableOMMs;
                    if (meshCmp.noRayTracing)
                        instance.flags |= HLSL::RTInstanceFlagNoRayTracing;
                    if (instanceCmp.hidden)
                        instance.flags |= HLSL::InstanceFlagHidden;

                    viewWorld.instances.AddOrUpdate(ent, instance);
                    localMeshletCount += effectiveMesh->LODs[0].meshletCount;

                    viewWorld.shaderBucketRegistry.SetInstanceContribution(ent, shaderCmp.id, materialCmp.doubleSided, effectiveMesh->storageIndex);

                    // instanceDirty is consumed exactly here (this is its only reader): clear it so
                    // an instance edited once (gizmo, terrain node pool reuse) is re-uploaded once,
                    // not every frame forever. Cleared only when actually processed -- the
                    // early-continues above (mesh/material/shader not ready) keep the flag so the
                    // pending change isn't lost. Physics has its own bit (State::Flags) precisely
                    // so it doesn't have to share this one's lifetime.
                    state.flags.Unset(Components::State::Flags::instanceDirty);

                    // Settle frame. The record just uploaded has previous != current, and the
                    // loaded-and-clean check at the top of this loop never revisits it -- so an
                    // instance that stops moving would keep emitting its last frame of velocity
                    // forever (smearing under TAA/DLSS on a now-static object). Re-arm for one
                    // more pass: next frame recomputes the same matrix, uploads previous ==
                    // current, and leaves matrixChanged false so it doesn't re-arm again. Free in
                    // the steady state -- only instances that actually moved pay for it.
                    if (matrixChanged)
                        state.flags.Set(Components::State::Flags::instanceDirty);

                    // count instances with shader
                    instanceCount++;

                }

                viewWorld.meshletsCount += localMeshletCount;
            }
        );

        return task;
    }

    tf::Task UpdateMaterials(World& world, tf::FlowBuilder& flow)
    {
        ZoneScoped;
        // parallel for materials in frameworld
            // add textures in globalResources
            // load textures from disk
            // upload textures
            // upload materials

#define UpdateMaterialsStepSize 1024
        ViewWorld& frameWorld = viewWorld;

        tf::Task task = flow.for_each_index(uint(0), std::ref(frameMaterialCount), uint(UpdateMaterialsStepSize),
            [this, &world, &frameWorld](int i)
            {
                ZoneScopedN("UpdateMaterials");
                for (uint subQuery = 0; subQuery < UpdateMaterialsStepSize; subQuery++)
                {
                    auto& queryResult = frameMaterials;
                    if (i + subQuery > queryResult.size() - 1)
                        return;

                    HLSL::Material material;
                    memset(&material, 0, sizeof(material)); // DirtyTrackingStructuredBuffer compares bytes: no garbage in the padding
                    {
                        Components::Material& materialCmp = queryResult[i + subQuery].Get<Components::Material>();
                        World::Entity materialEnt = World::Entity(queryResult[i + subQuery].Get<Components::Entity>());

                        // Stable per-shader-bucket index (generic multi-shader GBuffer draw
                        // indirect): culling.hlsl routes this material's meshlets by this index
                        // instead of the old cutout/terrain bool flags. ~0 (same "not assigned"
                        // convention as the texture slots below) means no shader -- culling.hlsl
                        // skips drawing that meshlet entirely rather than falling back to a default.
                        material.shaderIndex = ~0;
                        if (materialCmp.shader.IsValid())
                        {
                            // The Shader entity carries its own path (set wherever it's created --
                            // CreateMaterials, the "New Terrain" menu, ...), so it self-registers in
                            // AssetLibrary from saved data alone: no pass needs to hardcode it ahead
                            // of time. AddIfMissing, not Add: Add rebuilds the path Strings every
                            // call, which for every material every frame was a stream of allocations.
                            Components::Shader& shaderCmp = materialCmp.shader.Get();
                            if (shaderCmp.path[0] != 0)
                                assetLibrary.AddIfMissing(shaderCmp.path, shaderCmp.id);
                            assetLibrary.Get<Shader>(materialEnt, 0, shaderCmp.id); // streams it in with the meshes, not after them (UpdateInstances asks only once a mesh is in)
                            material.shaderIndex = frameWorld.shaderBucketRegistry.GetOrRegister(shaderCmp.id, materialCmp.doubleSided);
                        }
                        else
                            assetLibrary.Get<Shader>(materialEnt, 0, assetID::Invalid);
                        // OpenPBR (one field per spec parameter) -> the GPU packing of structs.hlsl, unpacked by openpbr.hlsli's ResolveOpenPBR
                        material.baseColorWeight = float4(materialCmp.baseColor, materialCmp.baseWeight);
                        material.specularColorWeight = float4(materialCmp.specularColor, materialCmp.specularWeight);
                        material.transmissionColorWeight = float4(materialCmp.transmissionColor, materialCmp.transmissionWeight);
                        material.transmissionScatter = float4(materialCmp.transmissionScatter, materialCmp.transmissionScatterAnisotropy);
                        material.subsurfaceColorWeight = float4(materialCmp.subsurfaceColor, materialCmp.subsurfaceWeight);
                        material.subsurfaceRadius = float4(materialCmp.subsurfaceRadiusScale, materialCmp.subsurfaceRadius);
                        material.coatColorWeight = float4(materialCmp.coatColor, materialCmp.coatWeight);
                        material.fuzzColorWeight = float4(materialCmp.fuzzColor, materialCmp.fuzzWeight);
                        material.emissionColorLuminance = float4(materialCmp.emissionColor, materialCmp.emissionLuminance);
                        material.base = float4(materialCmp.baseDiffuseRoughness, materialCmp.baseMetalness, materialCmp.geometryOpacity, materialCmp.normalScale);
                        material.specular = float4(materialCmp.specularRoughness, materialCmp.specularRoughnessAnisotropy, materialCmp.specularIor, materialCmp.subsurfaceScatterAnisotropy);
                        material.transmission = float4(materialCmp.transmissionDepth, materialCmp.transmissionDispersionScale, materialCmp.transmissionDispersionAbbeNumber, 0.0f);
                        material.coat = float4(materialCmp.coatRoughness, materialCmp.coatRoughnessAnisotropy, materialCmp.coatIor, materialCmp.coatDarkening);
                        material.fuzzThinFilm = float4(materialCmp.fuzzRoughness, materialCmp.thinFilmWeight, materialCmp.thinFilmThickness, materialCmp.thinFilmIor);

                        material.alphaCutoff = materialCmp.alphaCutoff;
                        material.flags = (materialCmp.doubleSided ? HLSL::MaterialFlagDoubleSided : 0u)
                                | (materialCmp.noRayTracing ? HLSL::MaterialFlagNoRayTracing : 0u)
                                | (materialCmp.geometryThinWalled ? HLSL::MaterialFlagThinWalled : 0u);
                        material.hazeLayer = materialCmp.hazeLayer;

                        // bindless SRV index of a texture slot; ~0 when unset or not streamed in yet.
                        // The material holds its texture of slot s in its holder slot s (0 is the shader).
                        TextureAverage averages[12];
                        auto textureIndex = [materialEnt, &averages](Components::Handle<Components::Texture> handle, uint slot) -> uint
                        {
                            assetID id = assetID::Invalid;
                            int priority = 0;
                            if (handle.IsValid())
                            {
                                World::Entity ent = handle;
                                id = handle.Get().id;
                                priority = ent.Has<Components::AssetPriority>() ? ent.Get<Components::AssetPriority>().value : 0;
                            }
                            LoadedTexture* texture = assetLibrary.Get<LoadedTexture>(materialEnt, slot, id, false, priority);
                            if (texture == nullptr)
                                return ~0u;
                            averages[slot] = texture->average;
                            return texture->srv.offset;
                        };
                        material.baseColorTexture = textureIndex(materialCmp.baseColorTexture, 1);
                        material.specularRoughnessTexture = textureIndex(materialCmp.specularRoughnessTexture, 2);
                        material.baseMetalnessTexture = textureIndex(materialCmp.baseMetalnessTexture, 3);
                        material.normalTexture = textureIndex(materialCmp.normalTexture, 4);
                        material.emissionTexture = textureIndex(materialCmp.emissionTexture, 5);
                        material.coatWeightTexture = textureIndex(materialCmp.coatWeightTexture, 6);
                        material.coatColorTexture = textureIndex(materialCmp.coatColorTexture, 7);
                        material.coatRoughnessTexture = textureIndex(materialCmp.coatRoughnessTexture, 8);
                        material.fuzzWeightTexture = textureIndex(materialCmp.fuzzWeightTexture, 9);
                        material.fuzzColorTexture = textureIndex(materialCmp.fuzzColorTexture, 10);
                        material.fuzzRoughnessTexture = textureIndex(materialCmp.fuzzRoughnessTexture, 11);
                        material.textureScaleU = materialCmp.textureScale.x;
                        material.textureScaleV = materialCmp.textureScale.y;

                        material.baseAverage = PackAverage(averages[1], averages[2].value);
                        material.emissionAverage = PackAverage(averages[5], averages[3].value);
                        material.coatAverage = PackAverage(averages[7], averages[6].value);
                        material.fuzzAverage = PackAverage(averages[10], averages[9].value);
                        float opacity = materialCmp.alphaCutoff == 0.0f ? averages[1].alpha : 1.0f; // where a ray hits a cutout, it is solid
                        material.otherAverage = PackUnorm(averages[8].value, averages[11].value, opacity, 1.0f);
                    }
                    frameWorld.materials.AddOrUpdate(World::Entity(queryResult[i + subQuery].Get<Components::Entity>()), material);
                }
            }
        );
        return task;
    }

    // The light's index in last frame's lights: the same one unless a light came or went
    uint PreviousLightIndex(World::Entity light, uint index)
    {
        if (index < previousLights.size() && previousLights[index] == light)
            return index;
        auto found = std::find(previousLights.begin(), previousLights.end(), light);
        return found != previousLights.end() ? (uint)(found - previousLights.begin()) : HLSL::invalidUINT;
    }

    tf::Task UpdateLights(World& world, tf::FlowBuilder& flow)
    {
        ZoneScoped;
        // upload lights :no need to schedule that before all other passes for the moment because
        // the proj and the planes are not used on the CPU
        // we will need to make the task preced watherver pass needs to have up to date camera data

        tf::Task task = flow.emplace(
            [this, &world]()
            {
                ZoneScoped;
                World::EntityList queryResult = world.Query(Components::Light::mask, 0, true);

                // directional lights last, as the light list wants them (lightList.hlsl)
                std::vector<World::Entity>& entities = queryResult.Vector();
                auto directional = std::stable_partition(entities.begin(), entities.end(),
                    [](World::Entity& ent) { return ent.Get<Components::Light>().type != HLSL::LightType::Directional; });
                this->viewWorld.directionalLightCount = (uint)(entities.end() - directional);

                uint entityCount = (uint)queryResult.size();
                uint entityStep = 1;
                ViewWorld& frameWorld = viewWorld;

                // The first directional light is the sun: it drives the sky atmosphere (no sun = black sky)
                this->atmosphere.sunIlluminance.w = 0.0f;

                for (uint i = 0; i < entityCount; i++)
                {
                    auto& light = queryResult[i].Get<Components::Light>();
                    //auto& trans = queryResult[i].Get<Components::WorldMatrix>();

                    World::Entity ent = queryResult[i].Get<Components::Entity>();
                    float4x4 worldMatrix = ComputeWorldMatrix(ent);

                    if (light.type == HLSL::LightType::Directional && this->atmosphere.sunIlluminance.w == 0.0f)
                    {
                        // dir is the direction the light travels, the atmosphere wants the one toward the sun
                        float3 toSun = -normalize(worldMatrix[2].xyz);
                        this->atmosphere.sunDirection = float4(toSun, light.size);
                        this->atmosphere.sunIlluminance = float4(light.color.xyz * light.color.w, 1.0f);
                    }

                    HLSL::Light hlsllight;

                    hlsllight.pos = float4(worldMatrix[3].xyz, 1);
                    hlsllight.dir = float4(normalize(worldMatrix[2].xyz), 1);
                    hlsllight.color = float4(light.color.xyz, light.color.w);
                    hlsllight.angle = light.angle;
                    hlsllight.range = light.range;
                    hlsllight.type = light.type;
                    hlsllight.size = light.size;
                    hlsllight.castShadow = light.castShadow ? 1u : 0u;
                    hlsllight.previousIndex = this->PreviousLightIndex(ent, i);

                    this->viewWorld.lights.Get().Add(hlsllight);
                }

                this->previousLights.assign(entities.begin(), entities.end());
            }
        ).name("Update lights");
        return task;
    }

    // FogVolume components -> viewWorld.fogVolumes (sampled by FogMedium in AtmosphericScattering.hlsl)
    tf::Task UpdateFogVolumes(World& world, tf::FlowBuilder& flow)
    {
        ZoneScoped;
        tf::Task task = flow.emplace(
            [this, &world]()
            {
                ZoneScoped;
                world.ForEach<Components::FogVolume>([this](World::Entity e, Components::FogVolume& volume)
                {
                    if (volume.density <= 0.0f || volume.radius <= 0.0f)
                        return;
                    float4x4 worldMatrix = ComputeWorldMatrix(e);
                    float scale = std::max(std::max((float)length(worldMatrix[0].xyz), (float)length(worldMatrix[1].xyz)), (float)length(worldMatrix[2].xyz));

                    HLSL::FogVolume gpuVolume;
                    gpuVolume.sphere = float4(worldMatrix[3].xyz, volume.radius * scale);
                    gpuVolume.colorDensity = float4(saturate(volume.color), volume.density);
                    this->viewWorld.fogVolumes.Get().Add(gpuVolume);
                });
            }
        ).name("Update fog volumes");
        return task;
    }

    // HazeLayer components -> hazeLayerData, one slot per layer index; UploadAndSetup adds the map
    // fields (GBuffers::SetupHazeMaps) and uploads it to viewWorld.hazeLayers (sampled by SurfaceHaze in
    // AtmosphericScattering.hlsl). Unused slots keep resolution 0 (no maps); layer 0 is "no haze"
    tf::Task UpdateHazeLayers(World& world, tf::FlowBuilder& flow)
    {
        ZoneScoped;
        tf::Task task = flow.emplace(
            [this, &world]()
            {
                ZoneScoped;
                HLSL::HazeLayer* layers = this->hazeLayerData;
                for (uint i = 0; i < HLSL::HazeLayerCount; i++)
                    layers[i] = {};
                world.ForEach<Components::HazeLayer>([layers](World::Entity, Components::HazeLayer& haze)
                {
                    if (haze.layer == 0 || haze.layer >= HLSL::HazeLayerCount)
                        return;
                    // absurd authored values: a huge height or slab puts haze in the sky
                    auto clampf = [](float v, float lo, float hi) { return std::min(std::max(v, lo), hi); };
                    HLSL::HazeLayer& layer = layers[haze.layer];
                    layer.albedoDensity = float4(saturate(haze.color), clampf(haze.density, 0.0f, 100.0f));
                    layer.windG = float4(haze.wind, clampf(haze.anisotropy, -0.999f, 0.999f));
                    layer.height = clampf(haze.height, 0.001f, 100.0f);
                    layer.slab = clampf(haze.slab, 0.0f, 100.0f);
                    layer.noiseFrequency = clampf(haze.noiseFrequency, 0.0f, 100.0f);
                    layer.noiseThresholdLow = clampf(haze.noiseThresholdLow, 0.0f, 1.0f);
                    layer.noiseThresholdHigh = clampf(haze.noiseThresholdHigh, 0.0f, 1.0f);
                    layer.upThreshold = clampf(haze.upThreshold, 0.0f, 1.0f);
                    layer.coverage = clampf(haze.coverage, 0.0f, 1.0f);
                    layer.blurRadius = std::min(haze.blurRadius, 8u);
                    layer.resolution = std::min(std::max(haze.resolution, 16u), 2048u);
                });
            }
        ).name("Update haze layers");
        return task;
    }

    tf::Task UpdateCameras(World& world, tf::FlowBuilder& flow)
    {
        ZoneScoped;
        // upload camera : no need to schedule that before all other passes for the moment because
        // the proj and the planes are not used on the CPU
        // we will need to make the task preced watherver pass needs to have up to date camera data

        tf::Task task = flow.emplace(
            [this, &world]()
            {
                ZoneScoped;
                World::EntityList queryResult = world.Query(Components::Camera::mask, 0, true);

                uint entityCount = (uint)queryResult.size();
                this->hasValidCamera = entityCount > 0;
                uint entityStep = 1;
                ViewWorld& frameWorld = viewWorld;

                static HLSL::Camera hlslcamPrevious = {};
                if (!options.stopFrustumUpdate)
                {
                    if (this->viewWorld.cameras.GetPrevious().Size() > 0)
                    {
                        hlslcamPrevious = this->viewWorld.cameras.GetPrevious()[0];
                    }
                }

                for (uint i = 0; i < entityCount; i++)
                {
                    auto& cam = queryResult[i].Get<Components::Camera>();
                    auto& mat = queryResult[i].Get<Components::WorldMatrix>();
                    float4x4 previousMat = mat.matrix;
                    // a camera sees in metres whatever its parents' scale (a scene imported in inches)
                    float4x4 world = ComputeWorldMatrix(queryResult[i]);
                    mat.matrix = float4x4(float4(normalize(world[0].xyz), 0.0f), float4(normalize(world[1].xyz), 0.0f),
                                          float4(normalize(world[2].xyz), 0.0f), world[3]);

                    float4x4 proj = MatrixPerspectiveFovLH(cam.fovY * (3.14159265358979f / 180.0f), float(this->renderResolution.x) / float(this->renderResolution.y), cam.nearClip, cam.farClip, HLSL::reverseZ);
                    float4x4 viewProj = mul(inverse(mat.matrix), proj);
                    float4 worldPos = float4(mat.matrix[3].xyz, 1);
                    // Same pattern as previousMat: Camera::proj still holds last frame's projection until
                    // overwritten here. Reprojecting with this frame's proj was wrong as soon as fovY (or
                    // aspect/near/far) changed. A camera never rendered (proj zero: _34 is 1 for any
                    // perspective proj, so row 2 is never 0) has no history, so it uses its current one.
                    float4x4 previousProj = any(cam.proj[2] != float4(0.0f, 0.0f, 0.0f, 0.0f)) ? cam.proj : proj;
                    cam.proj = proj;
                    float4x4 previousViewProj = mul(inverse(previousMat), previousProj);
                    float4 previousWorldPos = float4(previousMat[3].xyz, 1);

                    float4 planes[6];
                    float3 worldCorners[8];

                    // compute planes
                    float4x4 matProj = mul(inverse(MatrixPerspectiveFovLH(cam.fovY * (3.14159265358979f / 180.0f), float(this->renderResolution.x) / float(this->renderResolution.y), cam.nearClip, cam.farClip, false)), mat.matrix);

                    //create the 8 points of a cube in unit-space
                    float4 cube[8];
                    cube[0] = float4(-1.0f, -1.0f, 0.0f, 1.0f); // xyz
                    cube[1] = float4(1.0f, -1.0f, 0.0f, 1.0f); // Xyz
                    cube[2] = float4(-1.0f, 1.0f, 0.0f, 1.0f); // xYz
                    cube[3] = float4(1.0f, 1.0f, 0.0f, 1.0f); // XYz
                    cube[4] = float4(-1.0f, -1.0f, 1.0f, 1.0f); // xyZ
                    cube[5] = float4(1.0f, -1.0f, 1.0f, 1.0f); // XyZ
                    cube[6] = float4(-1.0f, 1.0f, 1.0f, 1.0f); // xYZ
                    cube[7] = float4(1.0f, 1.0f, 1.0f, 1.0f); // XYZ

                    //transform all 8 points by the view/proj matrix. Doing this
                    //gives us that ACTUAL 8 corners of the frustum area.
                    float4 tmp;
                    for (int i = 0; i < 8; i++)
                    {
                        tmp = float4(mul(cube[i], matProj).vec);
                        worldCorners[i] = float3((tmp / tmp.w).vec);
                    }

                    //4. generate and store the 6 planes that make up the frustum
                    planes[0] = PlaneFromPoints(worldCorners[0], worldCorners[1], worldCorners[2]); // Near
                    planes[1] = PlaneFromPoints(worldCorners[6], worldCorners[7], worldCorners[5]); // Far
                    planes[2] = PlaneFromPoints(worldCorners[2], worldCorners[6], worldCorners[4]); // Left
                    planes[3] = PlaneFromPoints(worldCorners[7], worldCorners[3], worldCorners[5]); // Right
                    planes[5] = PlaneFromPoints(worldCorners[1], worldCorners[0], worldCorners[4]); // Bottom
                    planes[4] = PlaneFromPoints(worldCorners[2], worldCorners[3], worldCorners[6]); // Top

                    HLSL::Camera hlslcam;

                    hlslcam.view = inverse(mat.matrix);
                    hlslcam.view_inv = mat.matrix;
                    hlslcam.proj = proj;
                    hlslcam.proj_inv = inverse(proj);
                    hlslcam.viewProj = viewProj;
                    // inverse(view*proj) built analytically as proj_inv * camWorldMatrix: a general
                    // fp32 inverse of the composed matrix degrades with the camera translation magnitude.
                    hlslcam.viewProj_inv = mul(hlslcam.proj_inv, mat.matrix);
                    hlslcam.planes[0] = planes[0];
                    hlslcam.planes[1] = planes[1];
                    hlslcam.planes[2] = planes[2];
                    hlslcam.planes[3] = planes[3];
                    hlslcam.planes[4] = planes[4];
                    hlslcam.planes[5] = planes[5];
                    hlslcam.worldPos = worldPos;

                    hlslcam.previousViewProj = previousViewProj;
                    hlslcam.previousViewProj_inv = mul(inverse(previousProj), previousMat);
                    hlslcam.previousWorldPos = previousWorldPos;

                    hlslcam.sizeCulling = 1;
                    hlslcam.fovY = cam.fovY;
                    hlslcam.nearClip = cam.nearClip;
                    hlslcam.farClip = cam.farClip;
                    /*
                    hlslcam.camClipsExt.x = 1.0f - cam.farClip / cam.nearClip;
                    hlslcam.camClipsExt.y = cam.farClip / cam.nearClip;
                    hlslcam.camClipsExt.z = (ATMO_VOLUME_SIZE_Z - 1) / log2(ATMO_VOLUME_SPECIAL_NEAR / farClip);
                    hlslcam.camClipsExt.w = ATMO_VOLUME_SIZE_Z;
                    */

                    this->viewWorld.cameras.Get().Add(hlslcam);

                    // The gizmos must use the camera we actually render with, cameras.Get()[0]:
                    // loaded scenes can contain extra camera entities, so only the first one counts.
                    if (i == 0)
                        mainViewCamera = hlslcam;
                }
                this->viewWorld.cameras.Get().Add(hlslcamPrevious);

            }
        ).name("Update cameras");

        return task;
    }

    tf::Task UpdateRenderSettings(World& world, tf::FlowBuilder& flow)
    {
        ZoneScoped;
        tf::Task task = flow.emplace(
            [this, &world]()
            {
                ZoneScoped;

                HLSL::AtmosphericScatteringParameters& as = atmospehricScattering.asparams;
                HLSL::PostProcessParameters& pp = postProcess.ppparams;

                // Atmosphere and fog defaults are the component's own initializers
                if (!baseSettingsCaptured)
                {
                    baseSettings.expoMul = pp.expoMul;
                    baseSettings.expoAdd = pp.expoAdd;
                    baseSettings.P = pp.P;
                    baseSettings.a = pp.a;
                    baseSettings.m = pp.m;
                    baseSettings.l = pp.l;
                    baseSettings.c = pp.c;
                    baseSettings.b = pp.b;
                    baseSettings.tonemapper = pp.tonemapper;
                    baseSettingsCaptured = true;
                }

                // TODO : when multiple camera switch will work. Get the currently 'main camera' instead of 0
                World::Entity camEnt = world.First(Components::Camera::mask);
                if (!camEnt.IsValid())
                    return;
                float3 cameraPos = ComputeWorldMatrix(camEnt)[3].xyz;

                // Gather volumes and blend low -> high priority so higher priority wins on overlap.
                World::EntityList volumes = world.Query(Components::RenderSettingsVolume::mask, 0, true);
                std::sort(volumes.begin(), volumes.end(),
                    [](World::Entity x, World::Entity y)
                    {
                        return x.Get<Components::RenderSettingsVolume>().priority
                             < y.Get<Components::RenderSettingsVolume>().priority;
                    });

                Components::RenderSettingsVolume result = baseSettings;
                auto [overridables, overridableCount] = Components::RenderSettingsOverridables();
                for (World::Entity e : volumes)
                {
                    auto& v = e.Get<Components::RenderSettingsVolume>();

                    float w = 0.0f;
                    if (v.shape == 2) // Global / unbound
                    {
                        w = 1.0f;
                    }
                    else
                    {
                        float4x4 wm = ComputeWorldMatrix(e);
                        float3 center = wm[3].xyz;
                        float distOutside = 0.0f;
                        if (v.shape == 1) // Sphere
                        {
                            float dist = length(cameraPos - center);
                            distOutside = std::max(dist - v.radius, 0.0f);
                        }
                        else // Box (OBB): half-extent along each axis = length(scaled axis) * 0.5
                        {
                            float3 d = cameraPos - center;
                            float3 ax0 = wm[0].xyz, ax1 = wm[1].xyz, ax2 = wm[2].xyz;
                            float over0 = std::max(fabsf((float)dot(d, normalize(ax0))) - (float)length(ax0) * 0.5f, 0.0f);
                            float over1 = std::max(fabsf((float)dot(d, normalize(ax1))) - (float)length(ax1) * 0.5f, 0.0f);
                            float over2 = std::max(fabsf((float)dot(d, normalize(ax2))) - (float)length(ax2) * 0.5f, 0.0f);
                            distOutside = length(float3(over0, over1, over2));
                        }
                        if (v.blendDistance > 0.0f)
                            w = std::min(std::max(1.0f - distOutside / v.blendDistance, 0.0f), 1.0f);
                        else
                            w = distOutside <= 0.0f ? 1.0f : 0.0f;
                    }
                    if (w <= 0.0f)
                        continue;

                    // every overridden member: floats lerp toward the volume, anything else (the
                    // tonemapper choice) can't be interpolated and switches once the volume dominates
                    for (uint i = 0; i < overridableCount; i++)
                    {
                        if (!(v.overrides & (1u << i)))
                            continue;
                        const MemberInfo& f = overridables[i];
                        char* dst = (char*)&result + f.offset;
                        const char* src = (const char*)&v + f.offset;
                        uint floats = f.dataType == PropertyTypes::_float ? 1 : f.dataType == PropertyTypes::_float3 ? 3 : 0;
                        for (uint k = 0; k < floats; k++)
                            ((float*)dst)[k] += (((const float*)src)[k] - ((float*)dst)[k]) * w;
                        if (floats == 0 && w >= 0.5f)
                            memcpy(dst, src, f.size);
                    }
                }

                // Write the blended artistic fields back; leave the GPU-index fields to the passes.
                as.fogScattering = float4(max(result.fogScattering, float3(0.0f)), std::min(std::max(result.fogAnisotropy, -0.999f), 0.999f));
                as.fogAbsorption = float4(max(result.fogAbsorption, float3(0.0f)), result.fogHeight);
                as.fogDensity = std::max(result.fogDensity, 0.0f);
                as.specialNear = std::max(result.specialNear, 0.01f);
                as.heightFalloff = result.heightFalloff;
                as.noiseFrequency = result.noiseFrequency;
                as.noiseThresholdLow = result.noiseThresholdLow;
                as.noiseThresholdHigh = result.noiseThresholdHigh;
                as.animationSpeed = result.animationSpeed;
                // The composite pass samples the froxel volume and needs the same specialNear
                // it was built with; copied here (single-threaded update phase) to avoid racing
                // the AtmosphericScattering pass's writes to its own asparams during render.
                postProcessHalfRes.asparams = as;

                // Sky atmosphere: LUT slots and sun are owned by SkyAtmosphere::On / UpdateLights
                HLSL::Atmosphere& atmo = this->atmosphere;
                atmo.bottomRadius = std::max(result.planetRadius, 1.0f);
                atmo.topRadius = atmo.bottomRadius + std::max(result.atmosphereHeight, 0.1f);
                atmo.rayleighScattering = float4(result.rayleighScattering, std::max(result.rayleighScaleHeight, 0.01f));
                atmo.mieScattering = float4(result.mieScattering, std::max(result.mieScaleHeight, 0.01f));
                atmo.mieAbsorption = float4(result.mieAbsorption, std::min(std::max(result.mieAnisotropy, -0.999f), 0.999f));
                atmo.ozoneAbsorption = float4(result.ozoneAbsorption, 0.0f);
                atmo.groundAlbedo = float4(result.groundAlbedo, 0.0f);
                atmo.skyLuminanceFactor = float4(max(result.skyLuminanceFactor, float3(0.0f)), 0.0f);

                pp.expoMul = result.expoMul;
                pp.expoAdd = result.expoAdd;
                pp.P = result.P;
                pp.a = result.a;
                pp.m = result.m;
                pp.l = result.l;
                pp.c = result.c;
                pp.b = result.b;
                pp.tonemapper = result.tonemapper;
            }
        ).name("Update render settings");

        return task;
    }

    tf::Task UploadAndSetup(World& world, tf::FlowBuilder& flow)
    {
        tf::Task task = flow.emplace(
            [this, &world]()
            {
                ZoneScoped;
                this->viewWorld.cameras.Get().Upload();
                this->viewWorld.lights.Get().Upload();
                this->viewWorld.fogVolumes.Get().Upload();
                this->viewContext.instancesCulledArgs.Resize(this->viewWorld.instances.Size());

                // See ShaderBucketRegistry::BuildFrameSnapshot: NOT viewWorld.meshletsCount, which
                // only sums instances touched *this* frame and would silently undercount once
                // instances settle into the loaded-and-not-dirty steady state.
                uint totalMeshlets = this->viewWorld.shaderBucketRegistry.BuildFrameSnapshot(this->viewWorld.shaderBucketOffsets.Get(), this->viewWorld.shaderBuckets, assetLibrary.meshLoader.storage.allMeshes);

                this->viewContext.meshletsCulledArgs.Resize(totalMeshlets);
                this->viewContext.meshletsCulledArgsSorted.Resize(totalMeshlets);
                this->viewContext.meshletBuckets.Resize(totalMeshlets);
                this->viewContext.occludedMeshlets.Resize(totalMeshlets);
                // one entry per instance (CullingInstances writes every in-range instance, culled ones
                // with 0 meshlets), so it scales with the instance count, not the meshlet count
                this->viewContext.instanceMeshletRanges.Resize(this->viewWorld.instances.Size());
                this->viewContext.meshletsCounter.Resize((uint)this->viewWorld.shaderBuckets.size());
                this->viewContext.meshDispatchArgs.Resize((uint)this->viewWorld.shaderBuckets.size());
                if (!this->albedoFallback)
                {
                    this->raytracingContext.instancesRayTracing.Resize(this->viewWorld.instances.Size());
                    this->raytracingContext.emissiveInstances.Resize(this->viewWorld.instances.Size());
                    this->raytracingContext.EnsureTLASCapacity(this->viewWorld.instances.Size());
                }

                Physics& physics = world.GetSystem<Physics>();
                this->editorContext.cpuDebugVertices.Clear();
                if (physics.debugRenderer != nullptr && !physics.debugRenderer->lines.empty())
                {
                    auto& lines = physics.debugRenderer->lines;
                    this->editorContext.cpuDebugVertices.AddRange(lines.data(), (uint)lines.size());
                }
                this->editorContext.cpuDebugVertices.Upload();

                this->viewWorld.commonResourcesIndices = SetupCommonResourcesParams();
                this->viewContext.viewContext = SetupViewContextParams();
                // after SetupViewContextParams: the haze maps alternate on View::frame
                HLSL::HazeLayer hazeLayers[HLSL::HazeLayerCount];
                for (uint i = 0; i < HLSL::HazeLayerCount; i++)
                    hazeLayers[i] = this->hazeLayerData[i];
                uint hazeActiveMask = gBuffers.SetupHazeMaps(this, mainViewCamera.worldPos.xyz, hazeLayers);
                this->viewWorld.hazeLayers->AddRange(hazeLayers, HLSL::HazeLayerCount);
                this->viewWorld.hazeLayers->Upload();
                HLSL::HazeMap& hazeMap = this->viewContext.viewContext.hazeMap;
                hazeMap.layersIndex = this->viewWorld.hazeLayers->gpuData.srv.offset;
                hazeMap.activeMask = hazeActiveMask;
                hazeMap.time = engineTime.seconds;
                this->raytracingContext.rtParameters = SetupRayTracingContextParams();
                this->editorContext.editorContext = SetupEditorParams();
            }
        ).name("upload instances buffer");

        return task;
    }
};

class Editor : public Pass
{
public:
    void Render(View* view) override
    {
        ZoneScoped;
        Open();

        commandBuffer->cmd->OMSetRenderTargets(1, &gpu.backBuffer->rtv.handle, false, nullptr);

        ui.FrameRender(commandBuffer->cmd);

        gpu.backBuffer->Transition(commandBuffer.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);

        Close();
    }
};

class EditorView : public View
{
public:
    Editor editor;

    void On(uint2 _displayResolution, uint2 _renderResolution) override
    {
        ZoneScoped;
        // avoid creating rt and context buffers for this view
        //View::On(_displayResolution, _renderResolution);
        renderResolution = _renderResolution;
        displayResolution = _displayResolution;

        editor.On(this, gpu.graphicQueue, "editor", nullptr, nullptr);
    }

    void Off() override
    {
        ZoneScoped;
        editor.Off();
    }

    tf::Task Schedule(World& world, tf::FlowBuilder& flow) override
    {
        ZoneScoped;
        SUBTASKVIEWPASS(editor);
        return editorTask;
    }

};



// https://www.youtube.com/watch?v=cGB3wT0U5Ao&ab_channel=CppCon
// use DAG
class Renderer
{
public:
    MainView mainView;
    EditorView editorView;
    tf::Taskflow mainViewFlow;   // built once with the frame graph (see SysCommonIncludes.h), run as modules of the renderer's flow
    tf::Taskflow editorViewFlow;
    SubmissionList submissions; // shared by every view; passes reach it through view->submissions, not a global
    bool scheduleOutdated = true; // the views were rebuilt and may schedule other passes: Schedule must run again

    void BuildSubmissions()
    {
        submissions.Clear();
        mainView.submissions = &submissions;
        editorView.submissions = &submissions;
    }

    void On(uint2 _displayResolution)
    {
        ZoneScoped;

        constantBuffer.On();
        BuildSubmissions();
        mainView.On(_displayResolution, float2(_displayResolution) * 1.f);
        editorView.On(_displayResolution, _displayResolution);

        endOfLastFrame = &editorView.editor.commandBuffer;
    }

    void Off()
    {
        ZoneScoped;
        editorView.Off();
        mainView.Off();
        mainView.dlss.DestroyDLSS();
    }

    // Called once per build of the frame graph, not per frame (see SysCommonIncludes.h): the caller clears
    // flow, the view flows are cleared here.
    void Schedule(World& world, tf::FlowBuilder& flow)
    {
        ZoneScoped;

        mainViewFlow.clear();
        editorViewFlow.clear();
        mainView.Schedule(world, mainViewFlow);
        editorView.Schedule(world, editorViewFlow);
        scheduleOutdated = false;

        SUBTASKRENDERER(BeginFrame);
        tf::Task mainViewTask = flow.composed_of(mainViewFlow).name("MainView");
        tf::Task editorViewTask = flow.composed_of(editorViewFlow).name("EditorView");
        SUBTASKRENDERER(ExecuteFrame);
        SUBTASKRENDERER(Cleanup);
        SUBTASKRENDERER(WaitFrame);
        SUBTASKRENDERER(PresentFrame);

        SUBTASKRENDERER(ApplyPendingViewChange);
        tf::Task streamAssets = flow.emplace([]() { assetLibrary.StreamAssets(); }).name("StreamAssets");

        BeginFrame.precede(mainViewTask, editorViewTask);
        ExecuteFrame.succeed(mainViewTask, editorViewTask);
        ExecuteFrame.precede(Cleanup);
        // streamed assets go in once the frame is submitted, in the time the CPU waits for the GPU
        streamAssets.succeed(ExecuteFrame);
        streamAssets.precede(WaitFrame);
        // the GPU has the whole frame: systems that only need the CPU use the wait (physics step)
        world.ScheduleAfterRender(flow, ExecuteFrame);
        Cleanup.precede(WaitFrame);
        WaitFrame.precede(PresentFrame);
        PresentFrame.precede(ApplyPendingViewChange);
    }

    void BeginFrame()
    {
        ZoneScoped;

        submissions.Reset();
        assetLibrary.Close();
        assetLibrary.Execute();

        profiler.frameData.instancesCount = mainView.viewWorld.instances.Size();
        profiler.frameData.meshletsCount = mainView.viewWorld.meshletsCount;
        profiler.frameData.verticesCount = 0;

        constantBuffer.Reset();
    }

    void ExecuteFrame()
    {
        ZoneScoped;
        submissions.DrainRemaining();
    }

    void Cleanup()
    {
        ZoneScoped;
        Resource::ReleaseResources();
        // Recycle pooled upload buffers on the same schedule as the deferred frees above: up to the
        // frame WaitFrame already waited for (frameNumber - 2), not the one the GPU may still run.
        gpu.uploadBufferPool.Recycle(gpu.frameNumber - 1);
        assetLibrary.meshLoader.storage.EndFrameScratchStats();
    }

    void WaitFrame()
    {
        ZoneScoped;

        // the graphics end of the previous frame, which also covers its compute queue (SubmissionList's
        // end-of-frame join)
        uint previous = gpu.frameIndex ? 0 : 1;
        endOfLastFrame->Get(previous).WaitCPU(10000);
        assetLibrary.commitCommandBuffer.Get(previous).WaitCPU(10000); // submitted after it
    }

    void Flush()
    {
        ZoneScoped;
        for (uint i = 0; i < FRAMEBUFFERING; i++)
        {
            gpu.FrameStart();
            WaitFrame();
            PresentFrame();
        }
    }

    void PresentFrame()
    {
        ZoneScoped;
        HRESULT hr;

        if (gpu.swapChain != nullptr)
        {
            // present the current backbuffer
            if (gpu.features.vSync)
            {
                // Lock to screen refresh rate.
                hr = gpu.swapChain->Present(1, 0);
            }
            else
            {
                // Present as fast as possible.
                // DXGI_PRESENT_ALLOW_TEARING is not compatible with fullscreen exclusive
                hr = gpu.swapChain->Present(0, gpu.features.fullscreen ? 0 : DXGI_PRESENT_ALLOW_TEARING);
            }
        }
        else
            IOs::Log("NO SWAPCHAIN");
        if (FAILED(hr))
        {
            GPU::PrintDeviceRemovedReason(hr);
        }
    }

    // The DLSS quality was edited, or raytracing starts or stops resting (the power cable came or went): the views are rebuilt. Without
    // DLSS neither changes anything.
    void ApplyPendingViewChange()
    {
        DLSS& dlss = mainView.dlss;
        if (!dlss.initialized || (renderSettings.dlssQuality == dlss.perf_quality && gpu.RestsRaytracing() == mainView.albedoFallback))
            return;

        Flush();

        if (renderSettings.dlssQuality == dlss.perf_quality)
            dlss.ReleaseFeature();
        else
            dlss.DestroyDLSS();       // CreateDLSS (mainView.On below) starts NGX with the new quality

        uint2 disp = mainView.displayResolution;

        editorView.Off();
        mainView.Off();

        Resource::ReleaseResources(true);
        gpu.uploadBufferPool.Recycle(gpu.frameNumber);

        BuildSubmissions(); // rebuild from scratch: the views' Off()/On() below re-register the passes
        mainView.On(disp, disp);
        editorView.On(disp, disp);
        endOfLastFrame = &editorView.editor.commandBuffer;
        scheduleOutdated = true;

        gpu.descriptorHeap.CheckSlotsValidity();

    }
};
Renderer renderer;

// The renderer's debug views, hosted by the editor like any window.
class InstancesWindow : public EditorWindow
{
public:
    InstancesWindow() : EditorWindow("Instances") {}
    void Update() override final
    {
        ZoneScoped;
        if (!ImGui::Begin("InstancesWindow", &isOpen, ImGuiWindowFlags_None))
        {
            ImGui::End();
            return;
        }

        float width = ImGui::GetContentRegionAvail().x * 0.5f - ImGui::GetStyle().ItemSpacing.x * 0.5f;

        if (ImGui::BeginTable("cpuTable", 6, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_HighlightHoveredColumn, ImVec2(width, 0)))
        {
            ImGui::TableHeader("CPU Data");
            ImGui::TableSetupColumn("meshIndex");
            ImGui::TableSetupColumn("materialIndex");
            ImGui::TableSetupColumn("objectID");
            ImGui::TableSetupColumn("flags");
            ImGui::TableSetupColumn("current");
            ImGui::TableSetupColumn("previous");
            ImGui::TableHeadersRow();
            for (auto& item : renderer.mainView.viewWorld.instances.cpuData)
            {
                ImGui::TableNextRow();
                uint col = 0;
                ImGui::TableSetColumnIndex(col++);
                ImGui::Text("%u", item.meshIndex);
                ImGui::TableSetColumnIndex(col++);
                ImGui::Text("%u", item.materialIndex);
                ImGui::TableSetColumnIndex(col++);
                ImGui::Text("%u", item.objectID);
                ImGui::TableSetColumnIndex(col++);
                ImGui::Text("%u", item.flags);
                ImGui::TableSetColumnIndex(col++);
                ImGui::Text("%4.1f %4.1f %4.1f", item.current[3][0], item.current[3][1], item.current[3][2]);
                ImGui::TableSetColumnIndex(col++);
                ImGui::Text("%4.1f %4.1f %4.1f", item.previous[3][0], item.previous[3][1], item.previous[3][2]);
            }
            ImGui::EndTable();
        }
        ImGui::SameLine();
        if (ImGui::BeginTable("readbackTable", 6, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_HighlightHoveredColumn, ImVec2(width, 0)))
        {
            ImGui::TableHeader("GPU Readback");
            ImGui::TableSetupColumn("meshIndex");
            ImGui::TableSetupColumn("materialIndex");
            ImGui::TableSetupColumn("objectID");
            ImGui::TableSetupColumn("flags");
            ImGui::TableSetupColumn("current");
            ImGui::TableSetupColumn("previous");
            ImGui::TableHeadersRow();
            for (auto& item : renderer.mainView.viewWorld.instancesReadBackDebug)
            {
                ImGui::TableNextRow();
                uint col = 0;
                ImGui::TableSetColumnIndex(col++);
                ImGui::Text("%u", item.meshIndex);
                ImGui::TableSetColumnIndex(col++);
                ImGui::Text("%u", item.materialIndex);
                ImGui::TableSetColumnIndex(col++);
                ImGui::Text("%u", item.objectID);
                ImGui::TableSetColumnIndex(col++);
                ImGui::Text("%u", item.flags);
                ImGui::TableSetColumnIndex(col++);
                ImGui::Text("%4.1f %4.1f %4.1f", item.current[3][0], item.current[3][1], item.current[3][2]);
                ImGui::TableSetColumnIndex(col++);
                ImGui::Text("%4.1f %4.1f %4.1f", item.previous[3][0], item.previous[3][1], item.previous[3][2]);
            }
            ImGui::EndTable();
        }

        ImGui::End();
    }
};
InstancesWindow instancesWindow;

class ShaderBucketsWindow : public EditorWindow
{
public:
    ShaderBucketsWindow() : EditorWindow("ShaderBuckets") {}
    void Update() override final
    {
        ZoneScoped;
        if (!ImGui::Begin("ShaderBucketsWindow", &isOpen, ImGuiWindowFlags_None))
        {
            ImGui::End();
            return;
        }


        // Snapshot under the registry's own lock (see ShaderBucketRegistry::GetDebugStats) --
        // separate from BuildFrameSnapshot, which the render loop uses every frame and must
        // stay minimal, so this window carries its own (slightly heavier) per-bucket walk.
        std::vector<ShaderBucketDebugEntry> stats = renderer.mainView.viewWorld.shaderBucketRegistry.GetDebugStats(assetLibrary.meshLoader.storage.allMeshes);

        uint totalMeshlets = 0;
        uint totalInstances = 0;
        for (auto& s : stats)
        {
            totalMeshlets += s.meshletCount;
            totalInstances += s.instanceCount;
        }
        ImGui::Text("%zu buckets, %u meshlets, %u instances", stats.size(), totalMeshlets, totalInstances);
        ImGui::Separator();

        if (ImGui::BeginTable("##ShaderBuckets", 4,
            ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingStretchProp))
        {
            ImGui::TableSetupColumn("Bucket", ImGuiTableColumnFlags_WidthFixed, 50.0f);
            ImGui::TableSetupColumn("Shader");
            ImGui::TableSetupColumn("Meshlets", ImGuiTableColumnFlags_WidthFixed, 90.0f);
            ImGui::TableSetupColumn("Instances", ImGuiTableColumnFlags_WidthFixed, 90.0f);
            ImGui::TableHeadersRow();

            for (auto& s : stats)
            {
                ImGui::TableNextRow();

                ImGui::TableNextColumn();
                ImGui::Text("%u", s.bucketIndex);

                ImGui::TableNextColumn();
                if (AssetCatalog::Asset* asset = assetLibrary.Find(s.shaderAssetId))
                    ImGui::TextUnformatted(asset->path.c_str());
                else
                    ImGui::TextDisabled("<unknown %llu>", (unsigned long long)s.shaderAssetId.hash);

                ImGui::TableNextColumn();
                ImGui::Text("%u", s.meshletCount);

                ImGui::TableNextColumn();
                ImGui::Text("%u", s.instanceCount);
            }

            ImGui::EndTable();
        }

        ImGui::End();
    }
};
ShaderBucketsWindow shaderBucketsWindow;
