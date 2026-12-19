#pragma once

struct assetID
{
    static const assetID Invalid;
    UINT64 hash;
    bool operator==(const assetID& other) const
    {
        return hash == other.hash;
    }
};
const assetID assetID::Invalid = { (UINT64)~0 };
namespace std
{
    template<>
    struct hash<assetID>
    {
        inline size_t operator()(const assetID& x) const
        {
            return x.hash;
        }
    };
}

struct EntityBase
{
    uint rev : 4 = 0b1111; // sync bit count with entitySlot rev
    uint id : 28 = 0b1111111111111111111111111111; // sync bit count with invalidEntity

    bool operator==(const EntityBase& other) const
    {
        return id == other.id && rev == other.rev;
    }
    bool IsValid();

    void FromUInt(uint obj)
    {
        *this = *(EntityBase*)&obj;
    }
    uint ToUInt()
    {
        uint res = *(uint*)this;
        return res;
    }
};
static constexpr EntityBase entityInvalid = { 0b1111, 0b1111111111111111111111111111 };

namespace Components
{
    static constexpr uint componentMaxCount = 64;
    typedef std::bitset<componentMaxCount> Mask;

    static uint masksIndex = 0;
    static std::array<String, componentMaxCount> names;
    static std::array<uint, componentMaxCount> strides;
    static std::array<bool, componentMaxCount> transient;

    using CallbackT = std::function<void(EntityBase)>;
    static std::array<CallbackT, componentMaxCount> AddCallback;
    static std::array<CallbackT, componentMaxCount> RemoveCallback;
    // Default-constructs a component in place: run by World on every component of a new row, so a
    // component's default member initializers are its defaults. Components are memcpy'd around and
    // never destroyed, so they must stay trivially copyable / destructible in spirit.
    using ConstructT = void(*)(void*);
    static std::array<ConstructT, componentMaxCount> construct;

    template<typename T>
    static uint InitComponentStaticData()
    {
        AddCallback[masksIndex] = nullptr;
        RemoveCallback[masksIndex] = nullptr;
        if constexpr (std::is_default_constructible_v<T>)
            construct[masksIndex] = [](void* p) { new (p) T{}; };
        else
            construct[masksIndex] = [](void* p) { memset(p, 0, sizeof(T)); }; // Components::Entity: set by CreateEntity
        transient[masksIndex] = T::transient;
        strides[masksIndex] = sizeof(T);
        String name = typeid(T).name();
        names[masksIndex] = name.substr(name.find_last_of("::") + 1);
        std::stringstream ss;
        ss << names[masksIndex] << " " << masksIndex << " " << sizeof(T) << "\n";
        std::string debugInfo(ss.str());
        OutputDebugStringA(debugInfo.c_str());
        masksIndex++;
        return masksIndex - 1;
    }

    static uint MaskToBucket(Mask mask)
    {
        unsigned long index;
        _BitScanForward64(&index, mask.to_ullong());
        return index;
    }

    template<typename T>
    struct ComponentBase
    {
        static uint bucketIndex;
        static Mask mask;
        static uint stride;
        static bool transient;
    };
    template<typename T>
    uint ComponentBase<T>::bucketIndex = InitComponentStaticData<T>();
    template<typename T>
    Mask ComponentBase<T>::mask = (unsigned long long) 1 << ComponentBase<T>::bucketIndex;
    template<typename T>
    uint ComponentBase<T>::stride = sizeof(T);
    template<typename T>
    bool ComponentBase<T>::transient = false;

    template<typename T>
    concept IsComponent = std::is_base_of<Components::ComponentBase<T>, T>::value;

    template<Components::IsComponent T>
    struct Handle : EntityBase
    {
        T& Get();
        T& GetPermanent();
        void Set(const EntityBase& other)
        {
            id = other.id;
            rev = other.rev;
        }
        bool IsValid() { return id != entityInvalid.id; }
    };

    // Be able to get the entity index from the entitySlot
    struct Entity : ComponentBase<Entity>, EntityBase
    {
        Entity(const EntityBase& other)
        {
            id = other.id;
            rev = other.rev;
        }
    };
}

// Reflection metadata types + generator (needs Components::Mask, defined above).
#include "ComponentMetaTypes.h"

#include "UIHelpers.h"

namespace Components
{
    struct Name : ComponentBase<Name>
    {
        #define ECS_NAME_LENGTH 256
        char name[ECS_NAME_LENGTH] = {};
    };

    struct Shader : ComponentBase<Shader>
    {
        assetID id;
        #define ECS_SHADER_PATH 256
        char path[ECS_SHADER_PATH] = {};
    };

    struct Mesh : ComponentBase<Mesh>
    {
        assetID id;
        bool noRayTracing; // instances of this mesh are left out of the TLAS (see also Material::noRayTracing)
    };

    struct Texture : ComponentBase<Texture>
    {
        assetID id;
    };

    // On a Mesh or Texture entity: streaming order, larger first (shaders always go first).
    // Import sets it to the mesh's bounding radius in millimetres; a texture takes the largest of its material's meshes.
    struct AssetPriority : ComponentBase<AssetPriority>
    {
        int value = 0;
    };

    // OpenPBR Surface 1.1 (https://academysoftwarefoundation.github.io/OpenPBR/): every spec
    // parameter, camelCase of the spec's snake_case name, so Blender (OpenPBR from its next release)
    // round-trips losslessly. The renderer may not use them all yet: see Shaders/openpbr.hlsli.
    // The initializers are the spec's defaults. One field per line: the metadata generator parses this.
    struct Material : ComponentBase<Material>
    {
        Handle<Shader> shader;
        // texture slots, each multiplies its parameter @group(Textures)
        Handle<Texture> baseColorTexture;         // rgb base_color (sRGB), a geometry_opacity
        Handle<Texture> specularRoughnessTexture; // r
        Handle<Texture> baseMetalnessTexture;     // r
        Handle<Texture> normalTexture;            // tangent space
        Handle<Texture> emissionTexture;          // rgb emission_color (sRGB)
        Handle<Texture> coatWeightTexture;        // r
        Handle<Texture> coatColorTexture;         // rgb coat_color (sRGB)
        Handle<Texture> coatRoughnessTexture;     // r
        Handle<Texture> fuzzWeightTexture;        // r
        Handle<Texture> fuzzColorTexture;         // rgb fuzz_color (sRGB)
        Handle<Texture> fuzzRoughnessTexture;     // r
        float2 textureScale = float2(1.0f, 1.0f); // every slot reads uv * textureScale. Opacity micromaps are not baked when it is not 1
        // @group(Base)
        float baseWeight = 1.0f; // @range(0, 1)
        float3 baseColor = float3(0.8f, 0.8f, 0.8f); // @color
        float baseDiffuseRoughness = 0.0f; // @range(0, 1)
        float baseMetalness = 0.0f; // @range(0, 1)
        // @group(Specular)
        float specularWeight = 1.0f; // @range(0, 1)
        float3 specularColor = float3(1.0f, 1.0f, 1.0f); // @color
        float specularRoughness = 0.3f; // @range(0, 1)
        float specularRoughnessAnisotropy = 0.0f; // @range(0, 1)
        float specularIor = 1.5f; // @range(1, 3)
        // @group(Transmission, closed)
        float transmissionWeight = 0.0f; // @range(0, 1)
        float3 transmissionColor = float3(1.0f, 1.0f, 1.0f); // @color
        float transmissionDepth = 0.0f; // @range(0, 1)
        float3 transmissionScatter = float3(0.0f, 0.0f, 0.0f); // @color
        float transmissionScatterAnisotropy = 0.0f; // @range(-1, 1)
        float transmissionDispersionScale = 0.0f; // @range(0, 1)
        float transmissionDispersionAbbeNumber = 20.0f; // @range(9, 91)
        // @group(Subsurface, closed)
        float subsurfaceWeight = 0.0f; // @range(0, 1)
        float3 subsurfaceColor = float3(0.8f, 0.8f, 0.8f); // @color
        float subsurfaceRadius = 1.0f; // @range(0, 1)
        float3 subsurfaceRadiusScale = float3(1.0f, 0.5f, 0.25f); // @color
        float subsurfaceScatterAnisotropy = 0.0f; // @range(-1, 1)
        // @group(Coat, closed)
        float coatWeight = 0.0f; // @range(0, 1)
        float3 coatColor = float3(1.0f, 1.0f, 1.0f); // @color
        float coatRoughness = 0.0f; // @range(0, 1)
        float coatRoughnessAnisotropy = 0.0f; // @range(0, 1)
        float coatIor = 1.6f; // @range(1, 3)
        float coatDarkening = 1.0f; // @range(0, 1)
        // @group(Fuzz, closed)
        float fuzzWeight = 0.0f; // @range(0, 1)
        float3 fuzzColor = float3(1.0f, 1.0f, 1.0f); // @color
        float fuzzRoughness = 0.5f; // @range(0, 1)
        // @group(Thin film, closed)
        float thinFilmWeight = 0.0f; // @range(0, 1)
        float thinFilmThickness = 0.5f; // micrometers @range(0, 1)
        float thinFilmIor = 1.4f; // @range(1, 3)
        // @group(Emission, closed)
        float emissionLuminance = 0.0f; // nits (cd/m^2) @drag(1, 0, 1000000)
        float3 emissionColor = float3(1.0f, 1.0f, 1.0f); // @hdr
        // @group(Geometry)
        float geometryOpacity = 1.0f; // @range(0, 1)
        bool geometryThinWalled = false;
        // engine
        float normalScale = 1.0f; // @range(0, 2)
        float alphaCutoff = 0.0f;  // 0 = opaque; else alpha-tested (cutout shader, discard below it). The cutout shader is picked at import: changing this alone does not switch the PSO @range(0, 1)
        bool doubleSided = false;   // CULL_NONE + no meshlet cone culling. Re-buckets the meshlets: instances already loaded draw correctly only after a reload
        bool noRayTracing = false;  // instances using this material are left out of the TLAS (culling.hlsl)
        uint hazeLayer = 0;     // HazeLayer index splatted into the haze map, 0 = none @range(0, 15)
    };
    // Pre-OpenPBR materials stored "parameters[24]" + "textures[7]", by index:
    // 0,1,2 albedo | 3 roughness | 4 metalness | 5 normal scale | 6 cutout | 7,8,9 emissive RGB |
    // 10 double sided | 11 haze layer | 12 no ray tracing; textures albedo, roughness, metalness,
    // normal, occlusion, emissive. Called by World::Load's by-name migration with those two old
    // fields' raw bytes, after the fields matched by name (shader) were copied. Texture handles are
    // still saved ids here and get remapped afterwards like any other handle.
    static void MaterialMigrateLegacy(Material& m, const float* parameters, const EntityBase* textures)
    {
        Handle<Shader> shader = m.shader;
        m = Material{};
        m.shader = shader;
        m.baseColorTexture = Handle<Texture>{ textures[0] };
        m.specularRoughnessTexture = Handle<Texture>{ textures[1] };
        m.baseMetalnessTexture = Handle<Texture>{ textures[2] };
        m.normalTexture = Handle<Texture>{ textures[3] };
        m.emissionTexture = Handle<Texture>{ textures[5] }; // [4] occlusion: dropped, a path tracer has no use for it
        m.baseColor = float3(parameters[0], parameters[1], parameters[2]);
        m.specularRoughness = parameters[3];
        // the old shader REPLACED the metalness factor with the texture (roughness multiplied)
        m.baseMetalness = (textures[2].id != entityInvalid.id) ? 1.0f : parameters[4];
        m.normalScale = parameters[5];
        m.alphaCutoff = parameters[6];
        // the old emissive was radiance: OpenPBRNitsToRadiance (openpbr.hlsli) maps 683 nits to 1
        m.emissionColor = float3(parameters[7], parameters[8], parameters[9]);
        m.emissionLuminance = 683.0f;
        m.doubleSided = parameters[10] != 0.0f;
        m.hazeLayer = (uint)parameters[11];
        m.noRayTracing = parameters[12] != 0.0f;
    }
    struct Transform : ComponentBase<Transform>
    {
        float3 position = float3(0.0f, 0.0f, 0.0f);
        quaternion rotation = quaternion::identity();
        float3 scale = float3(1.0f, 1.0f, 1.0f);
        uint version;
    };

    struct WorldMatrix : ComponentBase<WorldMatrix>
    {
        float4x4 matrix;
        uint versionCache;
    };

    struct Instance : ComponentBase<Instance>
    {
        Handle<Mesh> mesh;
        Handle<Material> material;
        float4 boundingSphereOverride;
    };

    struct State : ComponentBase<State>
    {
        enum class Flags : uint
        {
            loaded = 1 << 0,
            // Each dirty bit names the consumer that clears it -- they are NOT interchangeable, and
            // sharing one between two consumers means whichever runs first steals it from the other.
            // instanceDirty : cleared by MainView::UpdateInstances (Renderer.h)
            // physicsDirty  : cleared by Physics::Sync (Physic.h)
            // constraintDirty : cleared by Physics::SyncConstraints, which runs AFTER Sync -- it
            //   cannot share physicsDirty for exactly that reason.
            // All are set together when the property window edits an entity (Editor.h).
            instanceDirty = 1 << 1,
            BLAS = 1 << 2,
            transient = 1 << 3,
            physicsDirty = 1 << 4,
            constraintDirty = 1 << 5,
            vehicleDirty = 1 << 6,
        };
        BitFlags<Flags> flags;
    };
    bool State::transient = true;
    struct Parent : ComponentBase<Parent>
    {
        Handle<Entity> entity;
    };

    struct Light : ComponentBase<Light>
    {
        float4 color;
        float size;
        float range;
        float angle;
        HLSL::LightType type;
        bool castShadow;
    };

    struct Camera : ComponentBase<Camera>
    {
        float fovY;
        float nearClip;
        float farClip;
        // Output, written by the renderer's UpdateCameras every frame (like WorldMatrix::matrix):
        // until it is overwritten it holds LAST frame's projection, which reprojection needs when
        // fovY/near/far/aspect change. Zero = never rendered yet.
        float4x4 proj;
    };

    // Chase rig, on a camera entity. While playing, Systems::Player (further down) drives the camera
    // from it toward the car Systems::Driver is steering; without one -- or with nothing to drive --
    // the camera is the free-fly one. Removing the component is how you turn following off.
    // The three distances are multiples of the followed car's chassis half length, not metres, so
    // one set of numbers frames a 4 m road car and a 400 mm buggy without touching anything.
    struct FollowCamera : ComponentBase<FollowCamera>
    {
        enum class Mode : uint
        {
            follow = 0,      // the camera and its aim both follow the car
            targetOnly = 1,  // the camera stays where it is (WASD still moves it), only its aim follows the car
            cameraOnly = 2,  // the camera follows the car, its aim stays on the point it had when the mode began
            onboard = 3,     // the camera rides on the car, at the car's mount (OnboardCameraMount); WASD and the mouse move the mount
            count
        };
        Mode mode = Mode::targetOnly; // follow: the camera and its aim both follow the car. targetOnly: the camera stays where it is (WASD still moves it), only its aim follows the car. cameraOnly: the camera follows the car, its aim stays on the point it had when the mode began. onboard: the camera rides on the car's mount; WASD and left drag move the mount, in the car's frame. Delete the component to get the free-fly camera back. @enum(follow, targetOnly, cameraOnly, onboard)
        float distance = 3.0f;      // behind the car, in chassis half lengths @drag(0.05, 0.5, 20) @enableIf(mode!=1)
        float height = 2.0f;        // above it, in chassis half lengths @drag(0.05, -2, 20) @enableIf(mode!=1)
        float lookAtHeight = 0.75f; // where on the car the rig aims, above its origin, in chassis half lengths @drag(0.05, -2, 20) @enableIf(mode!=2)
        float smoothTime = 0.05f;   // seconds for the spring to close the gap: 0 welds the camera to the car, 0.25 is a normal chase lag @drag(0.01, 0, 2)
        // Zoom: while following, the Camera's fovY is driven from the camera-to-car distance, in
        // METRES (not chassis multiples -- this is mostly for targetOnly, where that distance is
        // the camera's placement in the level). fovMin at distanceMin and closer, fovMax at
        // distanceMax and beyond, linear between: the car keeps roughly its size on screen as it
        // drives away. The Camera's own fovY comes back when following stops.
        bool fovByDistance = true;  // drive the Camera's fovY from the camera-to-car distance while following
        float distanceMin = 0.0f;   // camera-to-car distance where the fov reaches fovMin @drag(0.1, 0, 10000) @format(%.1f m) @enableIf(fovByDistance)
        float distanceMax = 15.0f;  // camera-to-car distance where the fov reaches fovMax @drag(0.1, 0, 10000) @format(%.1f m) @enableIf(fovByDistance)
        float fovMin = 90.0f;       // vertical fov when the car is near @drag(0.25, 1, 170) @format(%.1f deg) @enableIf(fovByDistance)
        float fovMax = 30.0f;       // vertical fov when the car is far @drag(0.25, 1, 170) @format(%.1f deg) @enableIf(fovByDistance)
        // On board: the camera's position is welded to the car; its orientation follows the car's
        // through a spring, like a gimbal on the mount, and can keep the horizon level.
        float onboardSmoothTime = 0.08f; // seconds for the camera's orientation to catch up with the car's: 0 welds it @drag(0.005, 0, 1) @showIf(mode==3)
        float onboardLevel = 0.5f;       // how much of the car's roll the camera ignores: 0 rolls with the car, 1 keeps the horizon level @drag(0.01, 0, 1) @showIf(mode==3)
        // targetOnly: the aim leads the car by its velocity, and the fov opens by the angle that
        // lead takes from the camera, so a fast car still has room ahead of it on screen.
        float leadTime = 0.3f;  // seconds of the car's velocity the aim is put ahead of it @drag(0.01, 0, 2) @format(%.2f s) @showIf(mode==1)
        float leadZoom = 1.0f;  // how much of the lead's angle opens the fov: 0 keeps it, 1 keeps the car about where it was on screen @drag(0.01, 0, 3) @showIf(mode==1)
        float leadSmoothTime = 0.15f; // seconds the car's speed is smoothed over before it moves the lead and the zoom @drag(0.01, 0, 2) @format(%.2f s) @showIf(mode==1)
    };
    struct Prefab : ComponentBase<Prefab>
    {
        #define ECS_PREFAB_PATH 256
        char file[ECS_PREFAB_PATH] = {}; // @text
        float loadDistance = 50.0f; // @drag(0.5, 0, 100000)
    };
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
    struct MeshOverride : ComponentBase<MeshOverride>
    {
        uint overrideMeshIndex; // MeshStorage meshIndex namespace (shared with normal Mesh::storageIndex)
        uint sourceMeshIndex;   // the override's source mesh's storageIndex -- needed to free it back into MeshStorage's per-source recycling list
        uint dirty;             // needs a vertex re-bake; the owning baking system sets/clears this
    };
}

// The terrain components (Terrain / TerrainBaking) live in Terrain.h, next to the systems that
// drive them -- the metadata generator picks up components from any header.

// The autogenerated InitKnownComponents() is NOT included here: components may be declared in any
// header (next to the system that owns them), so the generated table needs every one of them
// declared first and is included once from Main.cpp, after the last engine header. The forward
// declaration in ComponentMetaTypes.h covers the callers below.

class World;
extern World world; // the one world, defined after the class: World::Entity and friends reach it

namespace Systems
{
    // A small id per system type, so World::GetSystem<T> works without RTTI (off in this build).
    inline uint systemTypeCount = 0;
    template <class T>
    uint SystemTypeId()
    {
        static const uint id = systemTypeCount++;
        return id;
    }

    // Owned by Engine, registered with World::Register (Engine::On), which calls On(); Unregister
    // calls Off(). Systems find each other through World::GetSystem<T>.
    struct SystemBase
    {
        uint typeId = ~0u;      // set by World::Register
        // Explicit ordering: this system's task succeeds the task of every system listed here (one
        // that is not registered is ignored). Without an entry, parallel systems run in no defined
        // order. Fill it in On().
        std::vector<SystemBase*> runAfter;
        enum class Phase
        {
            // Changes the world's structure (Make / Add / Remove / Release): runs single-threaded, in
            // one chain with the other exclusive systems (registration order, so its runAfter can only
            // name exclusive systems registered before it), before DeferredRelease.
            exclusive,
            // The default: after DeferredRelease, in parallel, ordered only by runAfter.
            parallel,
            // Once the renderer has submitted the frame's GPU work, alongside the GPU wait and Present:
            // CPU time that is otherwise idle. Everything that reads the world this frame (systems,
            // game UI, editor, renderer) is done by then, so only touch the system's own state.
            afterRender,
        };
        Phase phase = Phase::parallel;
        virtual void On() {}
        virtual void Off() {}
        virtual void Update(World* world) = 0;
        // World::Clear just released every non-permanent entity: drop or rebuild what referred to them.
        virtual void OnWorldCleared() {}
    };
}

// Just one world. keep it simple.
static constexpr uint poolMaxSlots = 65535;
static constexpr uint poolInvalid = 0b11111111111;
class World
{
public:
    // A Pool holds every entity of one archetype (one exact component mask), as a table stored
    // column by column (structure of arrays):
    //  - a COLUMN is one component type: data[bucketIndex] is a contiguous array of that component,
    //    one element per entity (stride Components::strides[bucketIndex]); null for the component
    //    types the archetype does not have.
    //  - a ROW is one entity: the same index in every column. EntitySlot::index is the row, and the
    //    Components::Entity column of a row says which entity lives there.
    // Rows are packed in [0, count): NewRow appends one, FreeRow fills the hole with the last row
    // (swap-remove), so a row index is only stable until the next structural change of its pool.
    struct Pool
    {
    public:
        Components::Mask mask;
        uint count; // rows in use
        std::array<void*, Components::componentMaxCount> data; // one column per component type

        void On()
        {
            count = 0;
            for (uint i = 0; i < data.size(); i++)
            {
                data[i] = nullptr;
                if(mask[i])
                    data[i] = (void*)malloc(poolMaxSlots * Components::strides[i]);
            }
        }

        uint GetSlot()
        {
            return count++;
        }

        inline bool Satisfy(Components::Mask include, Components::Mask exclude)
        {
            return ((mask & include) == include) && (mask & exclude) == 0;
        }
    };

    struct EntitySlot
    {
        uint permanent : 1;
        uint rev : 4; // sync bit count with EntityBase rev
        uint pool : 11; // sync bit count with the assert in GetOrCreatePoolIndex
        uint index : 16;

        template <Components::IsComponent T>
        bool Has()
        {
            auto& poolpool = world.components[pool];
            return (poolpool.mask & T::mask) != 0;
        }

        char* Get(uint bucketIndex)
        {
            auto& poolpool = world.components[pool];
            seedAssert(bucketIndex < Components::componentMaxCount);
            seedAssert(poolpool.data[bucketIndex] != nullptr);
            char* data = (char*)poolpool.data[bucketIndex];
            return &data[index * Components::strides[bucketIndex]];
        }

        template <Components::IsComponent T>
        T& Get()
        {
            auto& poolpool = world.components[pool];
            seedAssert((poolpool.mask & T::mask) == T::mask); // the pool must own the whole component mask
            T* data = (T*)Get(T::bucketIndex);
            return *data;
        }
    };

    struct Entity : EntityBase
    {
        Entity()
        {
            id = entityInvalid.id;
            rev = entityInvalid.rev;
        }

        Entity(const EntityBase& other)
        {
            id = other.id;
            rev = other.rev;
        }

        bool operator==(const Entity& other) const
        {
            return id == other.id && rev == other.rev;
        }

        bool operator==(const EntityBase& other) const
        {
            return id == other.id && rev == other.rev;
        }

        // Every component of `mask` is default-constructed (Components::construct): the default
        // member initializers of a component struct ARE that component's defaults.
        Entity Make(Components::Mask mask, String name = "", bool permanent = false)
        {
            *this = world.CreateEntity(mask, name, permanent);
            return *this;
        }

        Entity Clone(String name = "", bool permanent = false)
        {
            Entity newEntity = world.CreateEntity(GetMask(), "", permanent);
            CopyComponents(world.entitySlots[id], world.entitySlots[newEntity.id]);
            newEntity.Get<Components::Entity>() = newEntity; // the copy brought this entity's self id along
            if (!name.empty())
                strcpy(newEntity.Get<Components::Name>().name, name.c_str());
            return newEntity;
        }

        // Removed at the next World::DeferredRelease; the remove callbacks run now.
        void Release()
        {
            seedAssert(IsValid());
            world.deferredRelease.push_back(*this);
            CallRemoveCallbacks();
        }

        void ReleaseImmediately()
        {
            seedAssert(IsValid());
            CallRemoveCallbacks();
            world.FreeEntity(id);
        }

        Components::Mask GetMask()
        {
            seedAssert(IsValid());
            auto& slot = world.entitySlots[id];
            return world.components[slot.pool].mask;
        }

        template <Components::IsComponent T>
        bool Has()
        {
            seedAssert(IsValid());
            auto& slot = world.entitySlots[id];
            return slot.Has<T>();
        }

        char* Get(uint bucketIndex)
        {
            seedAssert(IsValid());
            auto& slot = world.entitySlots[id];
            return slot.Get(bucketIndex);
        }

        template <Components::IsComponent T>
        T& Get()
        {
            seedAssert(IsValid());
            auto& slot = world.entitySlots[id];
            return slot.Get<T>();
        }

        // The added components are default-constructed, the others keep their values.
        void Add(Components::Mask mask)
        {
            seedAssert(IsValid());
            world.Relocate(id, GetMask() | mask);
        }

        void Remove(Components::Mask mask)
        {
            seedAssert(IsValid());
            world.Relocate(id, GetMask() & ~mask);
        }

        template <Components::IsComponent T>
        void Set(T value)
        {
            seedAssert(IsValid());
            if ((GetMask() & T::mask) == 0)
            {
                IOs::Log("Auto add of compoenent via .Set<T>()");
                Add(T::mask);
            }
            Get<T>() = value;
        }

        // Copies every component the two rows' pools have in common.
        static void CopyComponents(EntitySlot from, EntitySlot to)
        {
            Components::Mask common = world.components[from.pool].mask & world.components[to.pool].mask;
            for (uint i = 0; i < Components::componentMaxCount; i++)
                if (common[i])
                    memcpy(to.Get(i), from.Get(i), Components::strides[i]);
        }

        // if found set the calling entity to the found entity
        bool Find(String name)
        {
            for (uint i = 0; i < world.components.size(); i++)
            {
                Pool& pool = world.components[i];
                if (pool.Satisfy(Components::Name::mask, 0))
                {
                    for (uint j = 0; j < pool.count; j++)
                    {
                        EntitySlot slot{ 0, 0, i, j };
                        if (name == slot.Get<Components::Name>().name)
                        {
                            *this = slot.Get<Components::Entity>();
                            return true;
                        }
                    }
                }
            }
            return false;
        }

        // Release() runs these at once AND DeferredRelease runs them again just before the free:
        // until then the entity is still in the world, and a system that touches it later in the
        // same frame re-registers it (a spinning wheel is dirty every frame -> the renderer's
        // AddOrUpdate put a released Load-visual mesh back in the instance list, drawn forever).
        // Every callback must therefore be idempotent (find, erase if present).
        void CallRemoveCallbacks()
        {
            Components::Mask mask = GetMask();
            for (uint i = 0; i < Components::componentMaxCount; i++)
                if (mask[i] && Components::RemoveCallback[i])
                    Components::RemoveCallback[i](*this);
        }
    };

    // ---- entity storage: the only code that moves rows around ----

    // A new row in the pool of `mask`, every component default-constructed.
    EntitySlot NewRow(Components::Mask mask)
    {
        EntitySlot row{ 0, 0, 0, 0 };
        row.pool = GetOrCreatePoolIndex(mask);
        row.index = components[row.pool].GetSlot();
        Components::Mask poolMask = components[row.pool].mask;
        for (uint i = 0; i < Components::componentMaxCount; i++)
            if (poolMask[i])
                Components::construct[i](row.Get(i));
        return row;
    }

    // Swap-remove: the pool's last row moves into `row`, and only the entity that owned that last
    // row has its slot updated -- its index, never its rev or permanent bit.
    void FreeRow(EntitySlot row)
    {
        Pool& pool = components[row.pool];
        uint last = pool.count - 1;
        if (row.index != last)
        {
            EntitySlot lastRow{ 0, 0, row.pool, last };
            EntityBase moved = lastRow.Get<Components::Entity>();
            Entity::CopyComponents(lastRow, row);
            entitySlots[moved.id].index = row.index;
        }
        pool.count--;
    }

    Entity CreateEntity(Components::Mask mask, String name, bool permanent)
    {
        mask |= Components::Entity::mask | Components::State::mask; // remove this mandatory state ?
        if (!name.empty())
            mask |= Components::Name::mask;

        EntitySlot slot = NewRow(mask);
        slot.permanent = permanent;

        Entity entity;
        if (entityFreeSlots.size())
        {
            entity.id = entityFreeSlots.back();
            entityFreeSlots.pop_back();
            // 15 is entityInvalid's rev. A reused id gets a new rev so handles to its previous owner go invalid.
            slot.rev = (entitySlots[entity.id].rev + 1) % 15;
            entitySlots[entity.id] = slot;
        }
        else
        {
            slot.rev = 0;
            entitySlots.push_back(slot);
            entity.id = (uint)entitySlots.size() - 1;
        }
        entity.rev = slot.rev;

        entity.Get<Components::Entity>() = entity;
        if (!name.empty())
            strcpy(entity.Get<Components::Name>().name, name.c_str());
        return entity;
    }

    // Moves entity `id` to the pool of `newMask`: shared components are copied, new ones constructed.
    void Relocate(uint id, Components::Mask newMask)
    {
        if ((newMask | Components::Entity::mask) == components[entitySlots[id].pool].mask)
            return; // nothing added or removed
        EntitySlot newRow = NewRow(newMask);
        EntitySlot& slot = entitySlots[id];
        Entity::CopyComponents(slot, newRow);
        FreeRow(slot);
        slot.pool = newRow.pool;
        slot.index = newRow.index;
    }

    void FreeEntity(uint id)
    {
        EntitySlot& slot = entitySlots[id];
        FreeRow(slot);
        slot.pool = poolInvalid;
        entityFreeSlots.push_back(id);
    }


    std::vector<EntitySlot> entitySlots;
    std::vector<uint> entityFreeSlots;
    std::vector<Pool> components;

    std::vector<Entity> deferredRelease;


    std::vector<Systems::SystemBase*> systems;

    // Bumped by code that adds or removes entities the user should see (scene loads, prefab
    // streaming, track pieces, new cars): the hierarchy window rebuilds when it changes. Transient
    // churn (terrain quadtree nodes) deliberately does not bump it.
    uint structureVersion = 0;
    void StructureChanged() { structureVersion++; }

    void On()
    {
        entitySlots.reserve(1024 * 1024);
        entityFreeSlots.reserve(entitySlots.size());
    }

    void Off()
    {
    }

    void ClearImmediate()
    {
        for (auto& pool : components)
            for (uint i = 0; i < Components::componentMaxCount; i++)
                if (pool.data[i] != nullptr) { free(pool.data[i]); pool.data[i] = nullptr; }
        components.clear();
        entitySlots.clear();
        entityFreeSlots.clear();
        deferredRelease.clear();
    }

    struct LoadResult
    {
        std::vector<EntityBase> created;  // every entity freshly created by this load
        EntityBase root = entityInvalid;  // the prefab root, resolved to its new entity (SavePrefab files only); for an import, the file's root node
        bool imported = false;            // went through the asset importer, so `created` is not filled
    };

    // Called at the end of every successful .seed Load (scene or streamed prefab), with what it created.
    // Set by the AssetLibrary (World stays asset-agnostic): it rebuilds missing texture cache files there.
    void (*afterLoad)(const LoadResult&) = nullptr;

    // .seed is the native snapshot; anything else (gltf/glb/fbx/...) is a source
    // asset for the importer.
    static bool IsWorldFile(String name)
    {
        std::string s = (std::string)name;
        size_t dot = s.find_last_of('.');
        if (dot == std::string::npos) return false;
        std::string ext = s.substr(dot + 1);
        for (auto& c : ext) c = (char)tolower((unsigned char)c);
        return ext == "seed";
    }

    LoadResult Load(String name)
    {
        //TODO : try to have the fewer allocations possible

        ZoneScoped;

        LoadResult result;

        InitKnownComponents();
        VerifyKnownComponents();

        std::ifstream fin((std::string)name, std::ios::binary);
        if (!fin.is_open()) { IOs::Log("Fail to open {}", name.c_str()); return result; }

        char magic[4] = {};
        fin.read(magic, sizeof(magic));
        uint32_t version = 0;
        fin.read((char*)&version, sizeof(version));
        if (std::string(magic, 4) != "SEED" || version < 2 || version > 5)
        {
            IOs::Log("Unsupported world file {} (version {})", name.c_str(), version);
            return result;
        }

        // v3+ stores an explicit prefab-root id right after the version (SavePrefab writes the
        // real root; whole-world Save writes invalid). v2 files have none -> root stays invalid.
        uint32_t rootRaw = 0; bool haveRoot = false;
        if (version >= 3) { fin.read((char*)&rootRaw, sizeof(rootRaw)); haveRoot = true; }

        // v4+ stores a schema GUID (fingerprint of knownComponents). If it matches this build the
        // file layout is byte-identical to ours -> skip schema verification and migration-plan
        // building (fastpath). Older files / a changed schema fall through to by-name migration.
        uint64_t fileGUID = 0; bool haveGUID = false;
        if (version >= 4) { fin.read((char*)&fileGUID, sizeof(fileGUID)); haveGUID = true; }
        bool schemaMatches = haveGUID && (fileGUID == SchemaGUID());
        if (haveGUID && !schemaMatches)
            IOs::Log("Schema GUID mismatch for {} -- saved by a different build, migrating by field name", name.c_str());

        auto readU32 = [&]() { uint32_t v = 0; fin.read((char*)&v, sizeof(v)); return v; };
        auto readStr = [&]() { uint32_t n = readU32(); std::string s; s.resize(n); if (n) fin.read(s.data(), n); return s; };

        // ---- file schema ----
        struct FField { std::string name; uint type; uint count; uint offset; uint size; };
        struct FComp { std::string name; uint stride; std::vector<FField> fields; };
        uint32_t schemaCount = readU32();
        std::vector<FComp> schema((size_t)schemaCount);
        for (auto& c : schema)
        {
            c.name = readStr();
            c.stride = readU32();
            uint32_t fc = readU32();
            c.fields.resize(fc);
            for (auto& f : c.fields) { f.name = readStr(); f.type = readU32(); f.count = readU32(); f.offset = readU32(); f.size = 0; }

            // Field sizes are only needed by the by-name migration path (the fastpath copies whole
            // strides). SaveEntities writes fields in declaration / ascending-offset order, so
            // derive each size from the next field's offset (last = stride - offset). The debug
            // assert traps a malformed/foreign unsorted file.
            if (!schemaMatches)
                for (size_t i = 0; i < c.fields.size(); i++)
                {
                    seedAssert(i == 0 || c.fields[i].offset > c.fields[i - 1].offset);
                    uint end = (i + 1 < c.fields.size()) ? c.fields[i + 1].offset : c.stride;
                    c.fields[i].size = end - c.fields[i].offset;
                }
        }

        // ---- per-file-component migration plan against the current build ----
        struct FieldCopy { uint srcOffset, dstOffset, size; };
        struct HandleField { uint dstOffset, count; };
        struct Plan
        {
            int kcIndex = -1;       // current knownComponents index, -1 if component removed in this build
            uint bucket = 0;
            uint curStride = 0;
            bool bulkCopy = false;  // file layout == current layout -> single memcpy
            bool isEntity = false;  // self-id component, never copied (set by Make)
            std::vector<FieldCopy> copies;     // matched fields
            std::vector<HandleField> handles;  // ALL current handle fields (for remap + invalidation)
            // pre-OpenPBR Material ("parameters" + "textures" arrays): file offsets of the two
            // fields, fed to Components::MaterialMigrateLegacy. -1 when the file isn't one.
            int legacyMaterialParameters = -1;
            int legacyMaterialTextures = -1;
        };
        std::vector<Plan> plans((size_t)schemaCount);
        for (uint si = 0; si < schemaCount; si++)
        {
            FComp& sc = schema[si];
            Plan& pl = plans[si];
            pl.isEntity = (sc.name == "Entity");
            for (uint k = 0; k < knownComponents.size(); k++)
                if (knownComponents[k].name == sc.name) { pl.kcIndex = (int)k; break; }
            if (pl.kcIndex < 0) continue;       // component removed in this build -> skipped on load

            pl.bucket = Components::MaskToBucket(knownComponents[pl.kcIndex].mask);
            pl.curStride = Components::strides[pl.bucket];

            // Handle fields come from the CURRENT schema on both paths (needed for handle remap).
            for (auto& m : knownComponents[pl.kcIndex].members)
                if (m.dataType == PropertyTypes::_Handle)
                    pl.handles.push_back({ (uint)m.offset, (uint)m.dataCount });

            // Fastpath: GUID matched, so this component's file layout == current layout. No field
            // matching, just copy the whole stride.
            if (schemaMatches) { pl.bulkCopy = true; continue; }

            // ---- by-name migration: match each current field to a file field, derive copies ----
            // Current member sizes come straight from the metadata (the generator emits sizeof per
            // member), so a field the table happens to be missing can no longer be swallowed by
            // the size of the one before it. VerifyKnownComponents catches such a gap.
            struct CF { std::string name; uint offset; uint size; };
            std::vector<CF> cf;
            for (auto& m : knownComponents[pl.kcIndex].members) cf.push_back({ (std::string)m.name, (uint)m.offset, (uint)m.size });

            bool identical = (sc.stride == pl.curStride) && (sc.fields.size() == cf.size());
            for (auto& c : cf)
            {
                FField* sf = nullptr;
                for (auto& f : sc.fields) if (f.name == c.name) { sf = &f; break; }
                if (sf)
                {
                    uint sz = std::min(sf->size, c.size);
                    pl.copies.push_back({ sf->offset, c.offset, sz });
                    if (sf->offset != c.offset || sf->size != c.size) identical = false;
                }
                else identical = false; // a current field is absent from the file
            }
            pl.bulkCopy = identical;

            if (sc.name == "Material")
                for (auto& f : sc.fields)
                {
                    if (f.name == "parameters" && f.size >= 13 * sizeof(float)) pl.legacyMaterialParameters = (int)f.offset;
                    if (f.name == "textures" && f.size >= 6 * sizeof(EntityBase)) pl.legacyMaterialTextures = (int)f.offset;
                }
            if (pl.legacyMaterialParameters < 0 || pl.legacyMaterialTextures < 0)
                pl.legacyMaterialParameters = pl.legacyMaterialTextures = -1;
            else
                IOs::Log("  pre-OpenPBR materials in {}: converting", name.c_str());
        }

        // ---- read pools, create entities, build savedId -> new entity map ----
        // v5 stores the total entity count up front so the containers below reserve exactly
        // (older files just grow). result.created doubles as the created-entity list.
        uint32_t totalEntities = (version >= 5) ? readU32() : 0;

        std::unordered_map<uint, EntityBase> idMap;
        if (totalEntities) { idMap.reserve(totalEntities); result.created.reserve(totalEntities); }

        struct PoolBatch { uint createdBegin; uint count; uint archetypeRef; };
        std::vector<PoolBatch> batches;
        std::vector<std::vector<int>> archetypes; // per file-pool: list of schema indices
        std::vector<char> staging;                // ONE reusable buffer, holds the current component array

        uint32_t poolCount = readU32();
        batches.reserve(poolCount);
        archetypes.reserve(poolCount);             // reserved so the `arche` refs below stay valid
        for (uint p = 0; p < poolCount; p++)
        {
            uint32_t compCount = readU32();
            std::vector<int> archetype((size_t)compCount);
            for (auto& a : archetype) a = (int)readU32();
            uint32_t entityCount = readU32();

            Components::Mask mask = 0;
            for (uint c = 0; c < compCount; c++)
            {
                Plan& pl = plans[archetype[c]];
                if (pl.kcIndex >= 0) mask |= knownComponents[pl.kcIndex].mask;
            }

            uint archetypeRef = (uint)archetypes.size();
            archetypes.push_back(std::move(archetype));
            std::vector<int>& arche = archetypes.back();  // archetype was moved-from; use arche below

            // Make every entity for this pool up front so the file can be processed COMPONENT-major:
            // read one component's whole array into the single reusable `staging` buffer and scatter
            // it across the rows, then reuse that same buffer for the next component. (The old code
            // allocated a separate blob per component and held them all at once.)
            uint createdBegin = (uint)result.created.size();
            for (uint s = 0; s < entityCount; s++) { Entity e; e.Make(mask); result.created.push_back(e); }
            batches.push_back({ createdBegin, entityCount, archetypeRef });

            for (uint c = 0; c < compCount; c++)
            {
                FComp& sc = schema[arche[c]];
                size_t arraySize = (size_t)entityCount * sc.stride;
                if (staging.size() < arraySize) staging.resize(arraySize);
                if (arraySize) fin.read(staging.data(), arraySize); // consume even when skipped below

                Plan& pl = plans[arche[c]];
                if (pl.isEntity)
                {
                    // not scattered (Make set new ids) -- the saved ids only feed the remap map
                    for (uint s = 0; s < entityCount; s++)
                    {
                        EntityBase saved = *(EntityBase*)(staging.data() + (size_t)s * sc.stride);
                        if (saved.id != entityInvalid.id)
                            idMap[saved.id] = result.created[createdBegin + s];
                    }
                    continue;
                }
                if (pl.kcIndex < 0 || Components::transient[pl.bucket]) continue; // removed/transient: consumed, not scattered

                for (uint s = 0; s < entityCount; s++)
                {
                    Entity e = result.created[createdBegin + s];
                    char* dst = e.Get(pl.bucket);
                    char* src = staging.data() + (size_t)s * sc.stride;
                    if (pl.bulkCopy)
                    {
                        memcpy(dst, src, pl.curStride);
                    }
                    else
                    {
                        // migrated layout: the row is default-constructed (Make), copy the matched fields over it
                        for (auto& fc : pl.copies)
                            memcpy(dst + fc.dstOffset, src + fc.srcOffset, fc.size);
                        if (pl.legacyMaterialParameters >= 0)
                            Components::MaterialMigrateLegacy(*(Components::Material*)dst,
                                (const float*)(src + pl.legacyMaterialParameters),
                                (const EntityBase*)(src + pl.legacyMaterialTextures));
                    }
                }
            }
        }

        fin.close();

        // ---- remap handles in freshly created entities (forward refs now resolvable) ----
        for (auto& b : batches)
        {
            std::vector<int>& arche = archetypes[b.archetypeRef];
            for (uint c = 0; c < arche.size(); c++)
            {
                Plan& pl = plans[arche[c]];
                if (pl.kcIndex < 0 || pl.handles.empty()) continue;
                for (uint s = 0; s < b.count; s++)
                {
                    Entity e = result.created[b.createdBegin + s];
                    char* data = e.Get(pl.bucket);
                    for (auto& hf : pl.handles)
                        for (uint k = 0; k < hf.count; k++)
                        {
                            EntityBase* h = (EntityBase*)(data + hf.dstOffset + (size_t)k * sizeof(EntityBase));
                            if (h->id == entityInvalid.id) continue;
                            auto it = idMap.find(h->id);
                            if (it != idMap.end()) *h = it->second;
                            else { h->id = entityInvalid.id; h->rev = entityInvalid.rev; }
                        }
                }
            }
        }

        if (haveRoot)
        {
            EntityBase rb; rb.FromUInt(rootRaw);
            if (rb.id != entityInvalid.id)
            {
                auto it = idMap.find(rb.id);
                if (it != idMap.end()) result.root = it->second;
            }
        }

        IOs::Log("World loaded from {} [{}]", name.c_str(), schemaMatches ? "schema fastpath" : "migration");
        if (afterLoad)
            afterLoad(result);
        return result;
    }

    // Releases what a Load created and is still alive, asset entities included: Load does not
    // dedup, so a load owns its Mesh / Material / Texture / Shader entities (the GPU assets stay
    // with the AssetLibrary, keyed by assetID). Whoever loads a prefab keeps its LoadResult to
    // remove it this way; releasing only the root's hierarchy would leave the assets behind.
    void Unload(LoadResult& loaded)
    {
        for (EntityBase& eb : loaded.created)
        {
            Entity e = eb;
            if (e.IsValid())
                e.Release();
        }
        loaded = {};
        StructureChanged();
    }

    void SaveEntities(String name, const std::vector<EntityBase>& entities, EntityBase root = entityInvalid)
    {
        ZoneScoped;
        InitKnownComponents();
        VerifyKnownComponents();

        std::ofstream fout((std::string)name, std::ios::binary);
        if (!fout.is_open()) { IOs::Log("Fail to open {}", name.c_str()); return; }

        auto writeU32 = [&](uint32_t v) { fout.write((char*)&v, sizeof(v)); };
        auto writeStr = [&](const std::string& s) { writeU32((uint32_t)s.size()); if (!s.empty()) fout.write(s.data(), s.size()); };

        const char magic[4] = { 'S','E','E','D' };
        fout.write(magic, sizeof(magic));
        writeU32(5);
        writeU32(root.ToUInt()); // explicit prefab root (invalid for whole-world saves)
        uint64_t guid = SchemaGUID(); // schema fingerprint -> Load fastpath when it matches the loading build
        fout.write((char*)&guid, sizeof(guid));

        // ---- schema table = all knownComponents ----
        writeU32((uint32_t)knownComponents.size());
        for (auto& kc : knownComponents)
        {
            uint bucket = Components::MaskToBucket(kc.mask);
            writeStr((std::string)kc.name);
            writeU32(Components::strides[bucket]);
            writeU32((uint32_t)kc.members.size());
            for (auto& m : kc.members)
            {
                writeStr((std::string)m.name);
                writeU32((uint32_t)m.dataType);
                writeU32((uint32_t)m.dataCount);
                writeU32((uint32_t)m.offset);
            }
        }

        // bucket -> schema (knownComponents) index
        int bucketToKC[Components::componentMaxCount];
        for (uint i = 0; i < Components::componentMaxCount; i++) bucketToKC[i] = -1;
        for (uint k = 0; k < knownComponents.size(); k++) bucketToKC[Components::MaskToBucket(knownComponents[k].mask)] = (int)k;

        // ---- group requested entities by their pool (order preserved within a pool) ----
        std::vector<uint> poolOrder;                        // pools that contain >=1 requested entity
        std::unordered_map<uint, std::vector<uint>> byPool; // pool -> entity slot indices
        uint32_t totalEntities = 0;                         // valid entities actually written
        for (auto& eb : entities)
        {
            Entity e = eb;
            if (!e.IsValid()) continue;
            EntitySlot& slot = entitySlots[eb.id];
            if (byPool.find(slot.pool) == byPool.end()) poolOrder.push_back(slot.pool);
            byPool[slot.pool].push_back(slot.index);
            totalEntities++;
        }

        writeU32(totalEntities);                            // v5: total entity count -> exact reserves on Load
        writeU32((uint32_t)poolOrder.size());
        for (uint p : poolOrder)
        {
            Pool& pool = components[p];
            std::vector<uint>& indices = byPool[p];
            std::vector<int> comps; // non-transient present buckets, as schema indices
            for (uint i = 0; i < Components::componentMaxCount; i++)
                if (pool.mask[i] && !Components::transient[i] && bucketToKC[i] >= 0) comps.push_back(bucketToKC[i]);

            writeU32((uint32_t)comps.size());
            for (int k : comps) writeU32((uint32_t)k);
            writeU32((uint32_t)indices.size());
            for (int k : comps)
            {
                uint bucket = Components::MaskToBucket(knownComponents[k].mask);
                uint stride = Components::strides[bucket];
                char* base = (char*)pool.data[bucket];
                for (uint idx : indices) fout.write(base + (size_t)idx * stride, stride);
            }
        }

        fout.close();
        IOs::Log("Saved {} entities to {}", (uint)entities.size(), name.c_str());
    }

    // Whole-world save: every live entity.
    void Save(String name)
    {
        ZoneScoped;
        InitKnownComponents();
        uint entityBucket = Components::MaskToBucket(Components::Entity::mask);
        std::unordered_set<uint> releasing;     // released this frame, still in their pools until DeferredRelease
        for (Entity& e : deferredRelease)
            releasing.insert(e.id);
        std::vector<EntityBase> all;
        for (uint p = 0; p < components.size(); p++)
        {
            Pool& pool = components[p];
            if (!pool.mask[entityBucket]) continue;
            for (uint j = 0; j < pool.count; j++)
            {
                EntitySlot slot{ 0, 0, p, j };
                if (releasing.count(slot.Get<Components::Entity>().id))
                    continue;
                // skip entities regenerated every frame by a system (e.g. TerrainStreaming's
                // quadtree instances) -- they carry nothing worth persisting, they're rebuilt from
                // their owning Terrain component on load.
                if (pool.mask[Components::State::bucketIndex]
                    && (slot.Get<Components::State>().flags & Components::State::Flags::transient))
                    continue;
                all.push_back(slot.Get<Components::Entity>());
            }
        }
        SaveEntities(name, all);
    }

    // Root plus every descendant at any depth (root first). There is no children list, so the hierarchy is
    // rebuilt from one Parent query. Returns handles, not slots: callers that Add/Remove components move
    // entities between pools, which would invalidate the query's slots.
    std::vector<EntityBase> CollectHierarchy(Entity root)
    {
        std::vector<EntityBase> order;
        if (!root.IsValid())
            return order;

        EntityList result = Query(Components::Parent::mask, 0, false);
        std::vector<std::pair<uint, EntityBase>> parentToChild; // (parent id, child)
        parentToChild.reserve(result.size());
        for (uint i = 0; i < result.size(); i++)
        {
            uint parentId = result[i].Get<Components::Parent>().entity.id;
            if (parentId != entityInvalid.id)
                parentToChild.push_back({ parentId, result[i].Get<Components::Entity>() });
        }
        // grouped by parent, each parent's children in query order
        std::stable_sort(parentToChild.begin(), parentToChild.end(), [](const auto& a, const auto& b) { return a.first < b.first; });

        std::unordered_set<uint> visited;
        std::vector<EntityBase> stack;
        stack.push_back(root.Get<Components::Entity>());
        while (!stack.empty())
        {
            EntityBase e = stack.back(); stack.pop_back();
            if (!visited.insert(e.id).second)
                continue;
            order.push_back(e);
            auto children = std::equal_range(parentToChild.begin(), parentToChild.end(), std::pair<uint, EntityBase>{ e.id, {} },
                [](const auto& a, const auto& b) { return a.first < b.first; });
            for (auto child = children.first; child != children.second; ++child)
                stack.push_back(child->second);
        }
        return order;
    }

    std::vector<EntityBase> CollectClosure(Entity root)
    {
        InitKnownComponents();

        int bucketToKC[Components::componentMaxCount];
        for (uint i = 0; i < Components::componentMaxCount; i++) bucketToKC[i] = -1;
        for (uint k = 0; k < knownComponents.size(); k++) bucketToKC[Components::MaskToBucket(knownComponents[k].mask)] = (int)k;

        uint parentBucket = Components::MaskToBucket(Components::Parent::mask);

        // released this frame but still in their pools until DeferredRelease: not part of the prefab
        std::unordered_set<uint> visited;
        for (Entity& released : deferredRelease)
            visited.insert(released.id);
        std::vector<EntityBase> order;
        std::vector<EntityBase> stack;
        stack.push_back(root);

        while (!stack.empty())
        {
            Entity e = stack.back(); stack.pop_back();
            if (!e.IsValid() || visited.count(e.id)) continue;
            visited.insert(e.id);
            order.push_back(e);

            Components::Mask mask = e.GetMask();
            // forward deps: follow every Handle field EXCEPT Parent (Parent points UP)
            for (uint b = 0; b < Components::componentMaxCount; b++)
            {
                if (!mask[b] || bucketToKC[b] < 0 || b == parentBucket) continue;
                char* data = e.Get(b);
                for (auto& m : knownComponents[bucketToKC[b]].members)
                {
                    if (m.dataType != PropertyTypes::_Handle) continue;
                    for (int k = 0; k < m.dataCount; k++)
                    {
                        EntityBase h = *(EntityBase*)(data + m.offset + (size_t)k * sizeof(EntityBase));
                        if (h.id != entityInvalid.id) stack.push_back(h);
                    }
                }
            }

            // children: reverse Parent scan (walk DOWN the hierarchy)
            for (uint pi = 0; pi < components.size(); pi++)
            {
                Pool& pool = components[pi];
                if (!pool.mask[parentBucket]) continue;
                for (uint j = 0; j < pool.count; j++)
                {
                    EntitySlot slot{ 0, 0, pi, j };
                    if (slot.Get<Components::Parent>().entity.id == e.id)
                        stack.push_back(slot.Get<Components::Entity>());
                }
            }
        }
        return order;
    }

    // Save one entity (and its whole dependency closure) as a standalone prefab .seed.
    void SavePrefab(Entity root, String name)
    {
        SaveEntities(name, CollectClosure(root), root);
    }

    // Releases every entity of the asset types in `types` (Material, Texture, Mesh, Shader) that no
    // other entity points to through a Handle field. Iterates to a fixpoint: dropping an unused
    // material can orphan its textures and shader. Permanent entities are kept (engine-owned, like
    // Clear()). Any Handle counts as a use, Parent included. Returns how many it released.
    // It scans the whole world: an editor tool, never for the game loop (World::Unload is).
    uint CleanUnusedAssets(Components::Mask types)
    {
        ZoneScoped;
        InitKnownComponents();

        int bucketToKC[Components::componentMaxCount];
        for (uint i = 0; i < Components::componentMaxCount; i++) bucketToKC[i] = -1;
        for (uint k = 0; k < knownComponents.size(); k++) bucketToKC[Components::MaskToBucket(knownComponents[k].mask)] = (int)k;

        std::unordered_set<uint> removed; // entity ids released so far (their handles no longer count)
        for (Entity& e : deferredRelease)
            removed.insert(e.id);
        uint released = 0;
        while (true)
        {
            // every entity id referenced by a live, not-yet-removed entity (self-references ignored)
            std::unordered_set<uint> referenced;
            for (uint p = 0; p < components.size(); p++)
            {
                Pool& pool = components[p];
                for (uint j = 0; j < pool.count; j++)
                {
                    EntitySlot slot{ 0, 0, p, j };
                    uint selfId = slot.Get<Components::Entity>().id;
                    if (removed.count(selfId)) continue;
                    for (uint b = 0; b < Components::componentMaxCount; b++)
                    {
                        if (!pool.mask[b] || bucketToKC[b] < 0) continue;
                        char* data = (char*)pool.data[b] + (size_t)j * Components::strides[b];
                        for (auto& m : knownComponents[bucketToKC[b]].members)
                        {
                            if (m.dataType != PropertyTypes::_Handle) continue;
                            for (int k = 0; k < m.dataCount; k++)
                            {
                                EntityBase h = *(EntityBase*)(data + m.offset + (size_t)k * sizeof(EntityBase));
                                if (h.id != entityInvalid.id && h.id != selfId) referenced.insert(h.id);
                            }
                        }
                    }
                }
            }

            std::vector<Entity> toRelease;
            for (uint p = 0; p < components.size(); p++)
            {
                Pool& pool = components[p];
                if ((pool.mask & types).none()) continue;
                for (uint j = 0; j < pool.count; j++)
                {
                    EntitySlot slot{ 0, 0, p, j };
                    Entity e = slot.Get<Components::Entity>();
                    if (!e.IsValid() || removed.count(e.id) || referenced.count(e.id)) continue;
                    if (entitySlots[e.id].permanent) continue;
                    toRelease.push_back(e);
                }
            }
            if (toRelease.empty()) break;
            for (auto& e : toRelease)
            {
                removed.insert(e.id);
                e.Release(); // deferred: slot freed in DeferredRelease
            }
            released += (uint)toRelease.size();
        }
        IOs::Log("Clean world: released {} unused asset entities", released);
        return released;
    }

    // Bumped by Clear(): the renderer drops what it cached about the old scene (GI history)
    uint clearCount = 0;

    template <class T>
    void Register(T& system)
    {
        seedAssert(!HasSystem<T>());     // one system per type: that is what GetSystem relies on
        system.typeId = Systems::SystemTypeId<T>();
        system.On();
        systems.push_back(&system);
    }

    template <class T>
    bool HasSystem()
    {
        uint id = Systems::SystemTypeId<T>();
        for (Systems::SystemBase* system : systems)
            if (system->typeId == id)
                return true;
        return false;
    }

    // The registered system of type T. It has to be registered: HasSystem tells for an optional one.
    template <class T>
    T& GetSystem()
    {
        uint id = Systems::SystemTypeId<T>();
        for (Systems::SystemBase* system : systems)
            if (system->typeId == id)
                return static_cast<T&>(*system);
        IOs::Log("World::GetSystem: system not registered");
        seedAssert(false);
        std::abort();
    }

    void Unregister(Systems::SystemBase* system)
    {
        auto item = std::find(systems.begin(), systems.end(), system);
        if (item == systems.end())
            return;
        systems.erase(item);
        system->Off();
    }

    // Releases every non-permanent entity, then tells every system (OnWorldCleared).
    void Clear()
    {
        clearCount++;
        for (uint i = 0; i < entitySlots.size(); i++)
        {
            if (!entitySlots[i].permanent && entitySlots[i].pool != poolInvalid)
            {
                Entity ent;
                ent.rev = entitySlots[i].rev;
                ent.id = i;
                ent.Release();
            }
        }
        for (auto sys : systems)
            sys->OnWorldCleared();
    }

    // Built once, re-run every frame (see Tasks.h): one task per system, so the graph is rebuilt
    // when systems.size() changes (Engine::ScheduleKey).
    // The exclusive systems form one chain (registration order) whose last task is returned, so the
    // caller can follow it with its own single-threaded work. The parallel systems all succeed
    // `parallelAfter`, plus their runAfter edges. The afterRender ones are left to ScheduleAfterRender.
    tf::Task Schedule(tf::FlowBuilder& flow, tf::Task parallelAfter)
    {
        ZoneScoped;
        using Phase = Systems::SystemBase::Phase;
        std::vector<tf::Task> tasks(systems.size());
        tf::Task last;
        for (uint i = 0; i < systems.size(); i++)
        {
            Systems::SystemBase* system = systems[i];
            if (system->phase == Phase::afterRender)
                continue;
            // no RTTI in this build: typeid(*system) would crash, hence the generic names
            tasks[i] = flow.emplace([this, system]() { system->Update(this); }).name(system->phase == Phase::exclusive ? "ExclusiveSystem" : "System");
            if (system->phase == Phase::exclusive)
            {
                if (!last.empty())
                    tasks[i].succeed(last);
                last = tasks[i];
            }
            else if (!parallelAfter.empty())
                tasks[i].succeed(parallelAfter);
        }
        for (uint i = 0; i < systems.size(); i++)
        {
            if (systems[i]->phase != Phase::parallel)
            {
                // an exclusive system is ordered by the chain: it can only wait on an exclusive one before it
                for (Systems::SystemBase* before : systems[i]->runAfter)
                    seedAssert(systems[i]->phase == Phase::exclusive && before->phase == Phase::exclusive
                        && std::find(systems.begin(), systems.begin() + i, before) != systems.begin() + i);
                continue;
            }
            for (Systems::SystemBase* before : systems[i]->runAfter)
            {
                auto found = std::find(systems.begin(), systems.end(), before);
                if (found == systems.end() || *found == systems[i] || (*found)->phase == Phase::afterRender)
                    continue;
                tasks[i].succeed(tasks[found - systems.begin()]);
            }
        }
        return last;
    }

    // The afterRender systems, each succeeding `submitted` (the renderer's last GPU submission of the
    // frame, Renderer::Schedule). They run in parallel with each other.
    void ScheduleAfterRender(tf::FlowBuilder& flow, tf::Task submitted)
    {
        for (Systems::SystemBase* system : systems)
            if (system->phase == Systems::SystemBase::Phase::afterRender)
                flow.emplace([this, system]() { system->Update(this); }).name("AfterRenderSystem").succeed(submitted);
    }

    // not thread safe when need to create
    uint GetOrCreatePoolIndex(Components::Mask mask)
    {
        mask |= Components::Entity::mask;

        for (uint i = 0; i < components.size(); i++)
        {
            auto& pool = components[i];
            if (pool.mask == mask && pool.count < poolMaxSlots)
                return i;
        }
        seedAssert(components.size() < (1 << 11)); //sync with entitySlot.pool bit count
        Pool newPool;
        newPool.mask = mask;
        newPool.On();
        components.push_back(newPool);
        return (uint)components.size() - 1;
    }

    Pool& GetOrCreatePool(Components::Mask mask)
    {
        return components[GetOrCreatePoolIndex(mask)];
    }

    void DeferredRelease()
    {
        ZoneScoped;
        for (Entity& ent : deferredRelease)
            if (entitySlots[ent.id].pool != poolInvalid && entitySlots[ent.id].rev == ent.rev) // released twice in the frame
            {
                ent.CallRemoveCallbacks();      // again: see CallRemoveCallbacks
                FreeEntity(ent.id);
            }
        deferredRelease.clear();
    }

    // A query result: a vector borrowed from a per-thread pool and handed back to the pool of the
    // thread that destroys it. Once each thread's pool holds as many vectors as it has lists alive at
    // the same time, and they have grown to the largest result, queries allocate nothing.
    class EntityList
    {
        std::unique_ptr<std::vector<Entity>> list;

        static std::vector<std::unique_ptr<std::vector<Entity>>>& ThreadPool()
        {
            thread_local std::vector<std::unique_ptr<std::vector<Entity>>> pool;
            return pool;
        }

    public:
        EntityList()
        {
            auto& pool = ThreadPool();
            if (pool.empty())
                list = std::make_unique<std::vector<Entity>>();
            else
            {
                list = std::move(pool.back());
                pool.pop_back();
            }
        }
        ~EntityList()
        {
            if (!list)
                return; // moved from
            list->clear(); // keeps the capacity
            ThreadPool().push_back(std::move(list));
        }
        EntityList(EntityList&&) = default;
        EntityList& operator=(EntityList&& other) { std::swap(list, other.list); return *this; } // `other` returns our old vector to the pool
        EntityList(const EntityList&) = delete;
        EntityList& operator=(const EntityList&) = delete;

        std::vector<Entity>& Vector() { return *list; }
        auto begin() { return list->begin(); }
        auto end() { return list->end(); }
        size_t size() const { return list->size(); }
        bool empty() const { return list->empty(); }
        Entity& operator[](size_t i) { return (*list)[i]; }
    };

    // Snapshot of the entities having every component of `include` and none of `exclude`: safe to
    // iterate while creating, adding to or releasing entities. For a plain loop over components that
    // changes no structure, ForEach is cheaper (no list, no per-entity slot lookup).
    EntityList Query(Components::Mask include, Components::Mask exclude = 0, bool includeTransient = true)
    {
        EntityList result;
        Query(result.Vector(), include, exclude, includeTransient);
        return result;
    }

    // Same, into a vector the caller keeps (cleared first): for a list that has to outlive the
    // function, e.g. one read by tasks later in the frame.
    void Query(std::vector<Entity>& out, Components::Mask include, Components::Mask exclude = 0, bool includeTransient = true)
    {
        ZoneScoped;
        out.clear();
        out.reserve(CountQuery(include, exclude)); // no-op once the capacity is there
        for (uint i = 0; i < components.size(); i++)
        {
            Pool& pool = components[i];
            if (!pool.Satisfy(include, exclude))
                continue;
            for (uint j = 0; j < pool.count; j++)
            {
                EntitySlot slot{ 0, 0, i, j };
                if (!includeTransient && slot.Get<Components::State>().flags & Components::State::Flags::transient)
                    continue;
                out.push_back(slot.Get<Components::Entity>());
            }
        }
    }

    // The first entity having every component of `include` and none of `exclude` (pool order), or an
    // invalid one.
    Entity First(Components::Mask include, Components::Mask exclude = 0)
    {
        for (uint i = 0; i < components.size(); i++)
        {
            Pool& pool = components[i];
            if (pool.Satisfy(include, exclude) && pool.count > 0)
                return EntitySlot{ 0, 0, i, 0 }.Get<Components::Entity>();
        }
        return Entity();
    }

    // fn(Entity, Ts&...) for every entity having all of Ts and none of `exclude`, straight from the
    // pools. fn must not change the world's structure (Make / Add / Remove / ReleaseImmediately move
    // rows around); Release is fine, it is deferred. Use Query for those loops.
    template <Components::IsComponent... Ts, typename F>
    void ForEach(F&& fn, Components::Mask exclude = 0)
    {
        Components::Mask include = (Ts::mask | ... | Components::Mask(0));
        for (uint i = 0; i < components.size(); i++)
        {
            Pool& pool = components[i];
            if (!pool.Satisfy(include, exclude))
                continue;
            Components::Entity* entities = (Components::Entity*)pool.data[Components::Entity::bucketIndex];
            std::tuple<Ts*...> arrays{ (Ts*)pool.data[Ts::bucketIndex]... };
            uint count = pool.count;
            for (uint j = 0; j < count; j++)
                fn(Entity(entities[j]), std::get<Ts*>(arrays)[j]...);
            seedAssert(pool.count == count && components.size() > i); // structure changed inside ForEach
        }
    }

    uint CountQuery(Components::Mask include, Components::Mask exclude)
    {
        ZoneScoped;
        uint countQuery = 0;
        for (uint i = 0; i < components.size(); i++)
        {
            Pool& pool = components[i];
            if (pool.Satisfy(include, exclude))
            {
                countQuery += pool.count;
            }
        }
        return countQuery;
    }
};
World world;
namespace std 
{
    template<>
    struct hash<World::Entity> 
    {
        inline size_t operator()(const World::Entity& x) const 
        {
            return x.id;
        }
    };
}


bool EntityBase::IsValid()
{
    return id != entityInvalid.id && rev == world.entitySlots[id].rev && world.entitySlots[id].pool != poolInvalid;
}

namespace Components
{
    template<Components::IsComponent T>
    T& Handle<T>::Get()
    {
        World::Entity entity = *this;
        if (!entity.IsValid())
        {
            IOs::Log("Should not be adding something if in multitrhead");
            entity.Make(T::mask, "", false);
            id = entity.id;
            rev = entity.rev;
        }
        return entity.Get<T>();
    }
    template<Components::IsComponent T>
    T& Handle<T>::GetPermanent()
    {
        World::Entity entity = *this;
        if (!entity.IsValid())
        {
            IOs::Log("Should not be adding something if in multitrhead");
            entity.Make(T::mask, "", true);
            id = entity.id;
            rev = entity.rev;
        }
        return entity.Get<T>();
    }
}

float4x4 ComputeLocalMatrix(World::Entity ent)
{
    if (ent.Has<Components::Transform>())
    {
        auto& trans = ent.Get<Components::Transform>();

        float4x4 rotationMat;
        float4x4 translationMat;
        float4x4 scaleMat;

        rotationMat = float4x4(trans.rotation);
        translationMat = float4x4(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, trans.position.x, trans.position.y, trans.position.z, 1);
        scaleMat = float4x4(trans.scale.x, 0, 0, 0, 0, trans.scale.y, 0, 0, 0, 0, trans.scale.z, 0, 0, 0, 0, 1);

        float4x4 matrix = mul(scaleMat, mul(rotationMat, translationMat));
        return matrix;
    }
    return float4x4::identity();
}

float4x4 ComputeWorldMatrix(World::Entity ent)
{
    float4x4 matrix = ComputeLocalMatrix(ent);

    if (ent.Has<Components::Parent>())
    {
        auto& parentCmp = ent.Get<Components::Parent>();
        auto parentEnt = World::Entity(parentCmp.entity.Get());
        if (parentEnt != entityInvalid)
        {
            float4x4 parentMatrix = ComputeWorldMatrix(parentEnt);
            matrix = mul(matrix, parentMatrix);
        }
    }

    return matrix;
}

uint ComputeTransformVersion(World::Entity ent)
{
    uint version = ent.Has<Components::Transform>() ? ent.Get<Components::Transform>().version : 0;

    if (ent.Has<Components::Parent>())
    {
        auto& parentCmp = ent.Get<Components::Parent>();
        auto parentEnt = World::Entity(parentCmp.entity.Get());
        if (parentEnt != entityInvalid)
            version += ComputeTransformVersion(parentEnt);
    }

    return version;
}

uint Rand(uint max)
{
    return uint((float(std::rand()) / float(RAND_MAX)) * max * 0.99999f);
}

float Rand01()
{
    return float(std::rand()) / float(RAND_MAX);
}

// The main view's camera as the renderer last computed it (MainView::UpdateCameras): what the player
// sees, for the systems that care (terrain streaming LOD, the physics debug draw's shape LOD).
HLSL::Camera mainViewCamera = {};

// The entity under the mouse at the last left click (GPU picking in the renderer's GPUDebug pass).
// `count` goes up on every pick, so a consumer (the editor's selection) can tell a new one.
struct MousePick
{
    EntityBase entity = entityInvalid;
    uint count = 0;
};
MousePick mousePick;

// What Systems::Driver (Driver.h) hands to Systems::Player's chase camera. It is the only state
// that crosses between two ECS systems, and World::Schedule emplaces them as independent tasks with
// no edges between them -- they run in parallel, in no defined order -- so it is atomic. Reading a
// value one frame old is fine here: it only ever names WHICH car to follow, never where it is. The
// car's pose is read from its Transform, which the physics sync wrote before Driver and Player run
// (both runAfter it, Engine::On).
static constexpr uint chaseCameraNoTarget = 0xFFFFFFFFu;   // entityInvalid, packed as ToUInt packs it
struct ChaseCameraTarget
{
    std::atomic<uint> entity{ chaseCameraNoTarget };
    std::atomic<float> scale{ 1.0f };   // chassis half length; the rig's distances are multiples of it
};
static ChaseCameraTarget chaseCameraTarget;

// Where the on-board camera sits on a car, in the car's frame: position in metres, angles = pitch,
// yaw, roll in degrees (pitch + looks down). Both writable: the onboard mode moves the mount.
// False when the car has none. RCBuggy.h keeps it on RCBuggyGeometry, so it is saved in the .rcsetup.
bool OnboardCameraMount(World::Entity car, float3*& position, float3*& angles);

namespace Systems
{
    struct Player : SystemBase
    {
        World::Entity camera;
        float sensibility = 1.0f;
        float sensibilityLook = 0.003f;

        float3 position = float3(0, 1, -2);
        quaternion rotation = quaternion::identity();
        // The camera's chase rig as the project saved it (Project.h fills both before On). The
        // camera entity is transient -- never written to a .seed -- so this is where it persists.
        bool hasFollowCamera = true;
        Components::FollowCamera followCamera;

        void On() override
        {
            // Named, so the hierarchy lists it (it skips transient entities that have no name: the
            // terrain quadtree nodes) and its FollowCamera can be edited in the property window.
            Components::Mask mask = Components::Transform::mask | Components::WorldMatrix::mask | Components::Camera::mask;
            if (hasFollowCamera)
                mask |= Components::FollowCamera::mask;
            auto& cam = camera.Make(mask, "Camera").Get<Components::Camera>();
            cam.fovY = 90;
            cam.nearClip = 0.02;
            cam.farClip = 8000.0f;
            cam.proj = float4x4(0.0f);   // no previous projection yet
            auto& trans = camera.Get<Components::Transform>();
            trans.position = position;
            trans.rotation = rotation;
            trans.scale = 1;
            camera.Get<Components::State>().flags |= Components::State::Flags::transient;
            if (hasFollowCamera)
                camera.Get<Components::FollowCamera>() = followCamera;
        }

        // Clear released the camera with everything else: make a new one
        void OnWorldCleared() override { On(); }

        // Chase rig state, in world space. The velocities belong to the springs, not to the camera.
        float3 chasePosition = float3(0);
        float3 chasePositionVelocity = float3(0);
        float3 chaseLookAt = float3(0);
        float3 chaseLookAtVelocity = float3(0);
        uint chaseEntity = chaseCameraNoTarget;   // what the rig is locked onto, to know when to snap
        Components::FollowCamera::Mode chaseMode = Components::FollowCamera::Mode::follow;
        // The driver's spot: where the camera stood when it last left targetOnly (or when a follow
        // rig first locked on), put back when targetOnly comes again -- so follow and back returns
        // to a plausible driver point of view instead of leaving the camera wherever the chase did.
        // Runtime only for now; gym-authored driver stands could feed it later.
        float3 driverSpot = float3(0);
        bool hasDriverSpot = false;
        float3 chaseCarPosition = float3(0);      // the followed car's origin this frame, for the zoom
        // The car's velocity, from its position frame to frame through a spring
        // (FollowCamera::leadSmoothTime): the physics step and the frame do not line up, so the raw
        // difference jitters. Feeds FollowCamera::leadTime.
        float3 chaseCarVelocity = float3(0);
        float3 chaseCarVelocityRate = float3(0);
        float3 chaseCarLastPosition = float3(0);
        float chaseLeadAngle = 0.0f;              // radians between the car and the led aim, seen from the camera
        // FollowCamera::fovByDistance overwrites Camera::fovY while it drives it; the authored value
        // is kept here and put back the frame it stops, so the zoom never sticks to the free camera.
        bool fovDriven = false;
        float fovSaved = 90.0f;
        // On board: the car's axes as the camera's orientation spring sees them, world space.
        float3 onboardForward = float3(0, 0, 1);
        float3 onboardForwardVelocity = float3(0);
        float3 onboardUp = float3(0, 1, 0);
        float3 onboardUpVelocity = float3(0);

        // Orbit: while `orbit` is set (the car picker, CarPicker.h) the camera circles the followed
        // car instead: left drag turns it, the wheel zooms. Angles in radians, distance in chassis
        // half lengths like FollowCamera's. It starts on the camera's side of the car, at the last
        // orbit's distance, and the chase takes over again from where it leaves the camera.
        bool orbit = false;
        bool orbiting = false;
        float orbitYaw = 0.0f;
        float orbitPitch = 0.3f;
        float orbitDistance = 4.0f;
        float3 orbitSavedPosition = float3(0);      // targetOnly: the driver's spot, put back afterwards

        // Critically damped spring: closes most of the gap in `smoothTime` seconds and never
        // overshoots, so the camera lags into a corner and settles instead of ringing. The rational
        // approximation of exp(-x) is what keeps it stable at any frame time -- integrating a spring
        // as `velocity += -k * offset * dt` blows up the moment k * dt approaches 1, which on a
        // camera means a hitch throws you across the level.
        static void SmoothDamp(float3& current, float3& velocity, float3 target, float smoothTime, float dt)
        {
            smoothTime = smoothTime > 1.0e-4f ? smoothTime : 1.0e-4f;
            float omega = 2.0f / smoothTime;
            float x = omega * dt;
            float decay = 1.0f / (1.0f + x + 0.48f * x * x + 0.235f * x * x * x);
            float3 offset = current - target;
            float3 temp = (velocity + offset * omega) * dt;
            velocity = (velocity - temp * omega) * decay;
            current = target + (offset + temp) * decay;
        }

        // The car Systems::Driver published, or an invalid entity.
        static World::Entity FollowedCar(World* world)
        {
            uint packed = chaseCameraTarget.entity.load(std::memory_order_relaxed);
            World::Entity target;
            target.FromUInt(packed);
            if (packed == chaseCameraNoTarget || target.id >= (uint)world->entitySlots.size()
                || !target.IsValid() || !target.Has<Components::Transform>())
                return World::Entity();
            return target;
        }

        // Rows are right / up / forward, the same left-handed basis the free camera rebuilds at the
        // end of Update, so right = up x forward and up = forward x right. forward is unit length.
        static quaternion LookRotation(float3 forward)
        {
            float3 right = cross(float3(0, 1, 0), forward);
            float rightLength = (float)length(right);
            right = rightLength > 1.0e-4f ? right * (1.0f / rightLength) : float3(1, 0, 0);
            float3 up = cross(forward, right);
            float4x4 basis = float4x4(
                (float)right.x, (float)right.y, (float)right.z, 0,
                (float)up.x, (float)up.y, (float)up.z, 0,
                (float)forward.x, (float)forward.y, (float)forward.z, 0,
                0, 0, 0, 1);
            return MatrixToQuaternion(float3x3(basis));
        }

        // Circles the followed car (see `orbit`). Returns false when there is no car to circle.
        bool UpdateOrbitCamera(World* world)
        {
            World::Entity target = FollowedCar(world);
            if (!orbit || !engineState.playing || !target.IsValid())
            {
                EndOrbit();
                return false;
            }

            auto& trans = camera.Get<Components::Transform>();
            float scale = chaseCameraTarget.scale.load(std::memory_order_relaxed);
            float lookAtHeight = camera.Has<Components::FollowCamera>() ? camera.Get<Components::FollowCamera>().lookAtHeight : 0.75f;
            float3 lookAt = float3(ComputeWorldMatrix(target)[3].xyz) + float3(0, lookAtHeight * scale, 0);

            if (!orbiting)
            {
                orbiting = true;
                orbitSavedPosition = trans.position;
                float3 offset = trans.position - lookAt;
                float offsetLength = (float)length(offset);
                if (offsetLength > 1.0e-4f)
                {
                    orbitYaw = atan2f((float)offset.x, (float)offset.z);
                    orbitPitch = asinf(clamp(float1((float)offset.y / offsetLength), -1.0f, 1.0f));
                }
            }

            if (ios.mouse.mouseButtonLeft)
            {
                orbitYaw += (float)ios.mouse.mouseDelta.x * sensibilityLook;
                orbitPitch += (float)ios.mouse.mouseDelta.y * sensibilityLook;
            }
            orbitDistance *= expf(-ios.mouse.mouseWheel * 0.001f);
            orbitPitch = clamp(float1(orbitPitch), -0.2f, 1.5f);
            orbitDistance = clamp(float1(orbitDistance), 1.5f, 40.0f);

            float3 direction = float3(cosf(orbitPitch) * sinf(orbitYaw), sinf(orbitPitch), cosf(orbitPitch) * cosf(orbitYaw));
            trans.position = lookAt + direction * (orbitDistance * scale);
            trans.rotation = LookRotation(-direction);
            trans.scale = float3(1);
            return true;
        }

        // The chase picks up from the orbit's position (follow glides back behind the car); the
        // targetOnly camera goes back to the driver's spot.
        void EndOrbit()
        {
            if (!orbiting)
                return;
            orbiting = false;
            auto& trans = camera.Get<Components::Transform>();
            if (camera.Has<Components::FollowCamera>() && camera.Get<Components::FollowCamera>().mode == Components::FollowCamera::Mode::targetOnly)
                trans.position = orbitSavedPosition;
            chasePosition = trans.position;
            chasePositionVelocity = float3(0);
            chaseLookAtVelocity = float3(0);
        }

        // Drives the camera from its FollowCamera toward the car Systems::Driver published, on the
        // springs above. Returns false when there is nothing to follow (no component, not playing, no
        // car), which is what hands the camera back to the free-fly controls in Update.
        bool UpdateChaseCamera(World* world)
        {
            if (!engineState.playing || !camera.Has<Components::FollowCamera>())
            {
                chaseEntity = chaseCameraNoTarget;
                return false;
            }
            const Components::FollowCamera& follow = camera.Get<Components::FollowCamera>();
            Components::FollowCamera::Mode mode = (uint)follow.mode < (uint)Components::FollowCamera::Mode::count
                ? follow.mode : Components::FollowCamera::Mode::follow;

            World::Entity target = FollowedCar(world);
            if (!target.IsValid())
            {
                chaseEntity = chaseCameraNoTarget;
                return false;
            }
            uint packed = target.ToUInt();

            auto& trans = camera.Get<Components::Transform>();

            float4x4 carMatrix = ComputeWorldMatrix(target);
            float3 carPosition = carMatrix[3].xyz;
            chaseCarPosition = carPosition;
            UpdateCarVelocity(carPosition, chaseEntity != packed, follow.leadSmoothTime);
            chaseLeadAngle = 0.0f;

            // Yaw only. Letting the rig inherit the car's pitch and roll is what turns a chase
            // camera into a washing machine the first time the car lands on its side.
            float3 flat = float3((float)carMatrix[2].x, 0.0f, (float)carMatrix[2].z);
            float flatLength = (float)length(flat);
            float3 carForward = flatLength > 1.0e-4f ? flat * (1.0f / flatLength) : float3(0, 0, 1);

            float scale = chaseCameraTarget.scale.load(std::memory_order_relaxed);
            float3 desiredPosition = carPosition - carForward * (follow.distance * scale)
                                                 + float3(0, follow.height * scale, 0);
            float3 carLookAt = carPosition + float3(0, follow.lookAtHeight * scale, 0);
            float3 desiredLookAt = mode == Components::FollowCamera::Mode::targetOnly
                ? carLookAt + chaseCarVelocity * follow.leadTime : carLookAt;

            if (mode == Components::FollowCamera::Mode::onboard)
            {
                bool cut = chaseEntity != packed;
                if ((cut && !hasDriverSpot) || (!cut && chaseMode == Components::FollowCamera::Mode::targetOnly))
                {
                    driverSpot = trans.position;
                    hasDriverSpot = true;
                }
                if (!UpdateOnboardCamera(target, carMatrix, cut || chaseMode != mode))
                {
                    chaseEntity = chaseCameraNoTarget;
                    return false;
                }
                chaseEntity = packed;
                chaseMode = mode;
                // leaving the mode is then a move from the car, like any other mode switch
                chasePosition = trans.position;
                chaseLookAt = desiredLookAt;
                return true;
            }

            // A different car (or the first frame of following one) is a cut, not a move: springing
            // across the level from wherever the free camera was left would take seconds.
            if (chaseEntity != packed)
            {
                chaseEntity = packed;
                chaseMode = mode;
                if (mode != Components::FollowCamera::Mode::targetOnly && !hasDriverSpot)
                {
                    driverSpot = trans.position;     // the free camera's place: the best guess there is
                    hasDriverSpot = true;
                }
                else if (mode == Components::FollowCamera::Mode::targetOnly && hasDriverSpot)
                    trans.position = driverSpot;
                chasePosition = mode == Components::FollowCamera::Mode::targetOnly ? trans.position : desiredPosition;
                chaseLookAt = desiredLookAt;
                chasePositionVelocity = float3(0);
                chaseLookAtVelocity = float3(0);
            }
            else
            {
                // A mode switch is a move, not a cut: the springs restart from where the camera
                // actually is, so going back to `follow` glides the camera behind the car instead of
                // teleporting it. cameraOnly freezes the aim on the point it had at this instant.
                if (chaseMode != mode)
                {
                    if (chaseMode == Components::FollowCamera::Mode::targetOnly)
                    {
                        driverSpot = trans.position;
                        hasDriverSpot = true;
                    }
                    else if (mode == Components::FollowCamera::Mode::targetOnly && hasDriverSpot)
                        trans.position = driverSpot;    // a cut back to the driver's spot
                    chaseMode = mode;
                    chasePosition = trans.position;
                    chasePositionVelocity = float3(0);
                    chaseLookAtVelocity = float3(0);
                }

                float dt = engineTime.deltaSeconds;
                if (mode == Components::FollowCamera::Mode::targetOnly)
                {
                    // The camera is wherever the free-fly keys (or the Transform field) put it.
                    MoveFreeFly(trans);
                    chasePosition = trans.position;
                }
                else
                {
                    SmoothDamp(chasePosition, chasePositionVelocity, desiredPosition, follow.smoothTime, dt);
                }
                // Half the smooth time: the aim has to settle before the position does, or the car
                // slides around the frame while the rig catches up behind it.
                if (mode != Components::FollowCamera::Mode::cameraOnly)
                    SmoothDamp(chaseLookAt, chaseLookAtVelocity, desiredLookAt, follow.smoothTime * 0.5f, dt);
            }

            trans.position = chasePosition;
            trans.scale = float3(1);

            float3 toTarget = chaseLookAt - chasePosition;
            float toTargetLength = (float)length(toTarget);
            if (toTargetLength < 1.0e-4f)
                return true;   // sitting on the target; keep last frame's rotation rather than NaN it

            trans.rotation = LookRotation(toTarget * (1.0f / toTargetLength));
            if (mode == Components::FollowCamera::Mode::targetOnly)
                chaseLeadAngle = AngleBetween(toTarget, carLookAt - chasePosition);
            return true;
        }

        void UpdateCarVelocity(float3 carPosition, bool cut, float smoothTime)
        {
            float dt = engineTime.deltaSeconds;
            if (cut || dt <= 0.0f)
            {
                if (cut)
                {
                    chaseCarVelocity = float3(0);
                    chaseCarVelocityRate = float3(0);
                }
                chaseCarLastPosition = carPosition;
                return;
            }
            float3 velocity = (carPosition - chaseCarLastPosition) * (1.0f / dt);
            chaseCarLastPosition = carPosition;
            SmoothDamp(chaseCarVelocity, chaseCarVelocityRate, velocity, smoothTime, dt);
        }

        static float AngleBetween(float3 a, float3 b)
        {
            float lengths = (float)length(a) * (float)length(b);
            if (lengths < 1.0e-8f)
                return 0.0f;
            float c = (float)dot(a, b) / lengths;
            return acosf(c < -1.0f ? -1.0f : (c > 1.0f ? 1.0f : c));
        }

        // A vector given in the frame of the axes right / up / forward, in their space.
        static float3 InFrame(float3 v, float3 right, float3 up, float3 forward)
        {
            return right * (float)v.x + up * (float)v.y + forward * (float)v.z;
        }

        // The mount's axes in the car's frame, from its pitch / yaw / roll in degrees.
        static void MountBasis(float3 angles, float3& right, float3& up, float3& forward)
        {
            const float toRadians = 3.14159265f / 180.0f;
            float pitch = (float)angles.x * toRadians, yaw = (float)angles.y * toRadians, roll = (float)angles.z * toRadians;
            forward = float3(sinf(yaw) * cosf(pitch), -sinf(pitch), cosf(yaw) * cosf(pitch));
            float3 levelRight = normalize(cross(float3(0, 1, 0), forward));
            float3 levelUp = cross(forward, levelRight);
            right = levelRight * cosf(roll) + levelUp * sinf(roll);
            up = levelUp * cosf(roll) - levelRight * sinf(roll);
        }

        // On board: the camera rides on the car at its mount. WASD and left drag move the mount
        // itself, in the car's frame, so the place found is the car's (saved with its setup). The
        // position is welded to the car; the orientation follows the car's through a spring, with
        // FollowCamera::onboardLevel of its roll taken out. `snap` restarts the spring on the car.
        bool UpdateOnboardCamera(World::Entity car, const float4x4& carMatrix, bool snap)
        {
            float3* mountPosition = nullptr;
            float3* mountAngles = nullptr;
            if (!OnboardCameraMount(car, mountPosition, mountAngles))
                return false;
            const Components::FollowCamera& follow = camera.Get<Components::FollowCamera>();

            float3 mountRight, mountUp, mountForward;
            MountBasis(*mountAngles, mountRight, mountUp, mountForward);
            float3 move = FreeFlyMove() * chaseCameraTarget.scale.load(std::memory_order_relaxed);
            *mountPosition = *mountPosition + InFrame(move, mountRight, mountUp, mountForward);
            if (ios.mouse.mouseButtonLeft)
            {
                const float toDegrees = 180.0f / 3.14159265f;
                float pitch = (float)mountAngles->x + (float)ios.mouse.mouseDelta.y * sensibilityLook * toDegrees;
                float yaw = (float)mountAngles->y + (float)ios.mouse.mouseDelta.x * sensibilityLook * toDegrees;
                pitch = pitch < -89.0f ? -89.0f : (pitch > 89.0f ? 89.0f : pitch);
                *mountAngles = float3(pitch, yaw, (float)mountAngles->z);
                MountBasis(*mountAngles, mountRight, mountUp, mountForward);
            }

            float3 carRight = normalize(float3(carMatrix[0].xyz));
            float3 carUp = normalize(float3(carMatrix[1].xyz));
            float3 carForward = normalize(float3(carMatrix[2].xyz));
            float3 levelUp = carUp + (float3(0, 1, 0) - carUp) * (float)follow.onboardLevel;
            float levelUpLength = (float)length(levelUp);
            levelUp = levelUpLength > 1.0e-4f ? levelUp * (1.0f / levelUpLength) : carUp;   // half levelled upside down
            if (snap)
            {
                onboardForward = carForward;
                onboardUp = levelUp;
                onboardForwardVelocity = float3(0);
                onboardUpVelocity = float3(0);
            }
            else
            {
                float dt = engineTime.deltaSeconds;
                SmoothDamp(onboardForward, onboardForwardVelocity, carForward, follow.onboardSmoothTime, dt);
                SmoothDamp(onboardUp, onboardUpVelocity, levelUp, follow.onboardSmoothTime, dt);
            }
            float3 forward = normalize(onboardForward);
            float3 right = normalize(cross(onboardUp, forward));
            float3 up = cross(forward, right);

            auto& trans = camera.Get<Components::Transform>();
            trans.position = float3(carMatrix[3].xyz) + InFrame(*mountPosition, carRight, carUp, carForward);
            trans.scale = float3(1);
            float3 cameraRight = InFrame(mountRight, right, up, forward);
            float3 cameraUp = InFrame(mountUp, right, up, forward);
            float3 cameraForward = InFrame(mountForward, right, up, forward);
            float4x4 basis = float4x4(
                (float)cameraRight.x, (float)cameraRight.y, (float)cameraRight.z, 0,
                (float)cameraUp.x, (float)cameraUp.y, (float)cameraUp.z, 0,
                (float)cameraForward.x, (float)cameraForward.y, (float)cameraForward.z, 0,
                0, 0, 0, 1);
            trans.rotation = MatrixToQuaternion(float3x3(basis));
            return true;
        }

        // FollowCamera::fovByDistance: fovMax at distanceMin, fovMin at distanceMax, linear and
        // clamped, from the camera's final position this frame (after the springs) to the car.
        // targetOnly then opens it by leadZoom times the lead's angle on each side, so the car
        // keeps its distance to the trailing edge of the screen.
        // On board the Camera's own fovY is used.
        void UpdateChaseFov(bool chasing)
        {
            auto& cam = camera.Get<Components::Camera>();
            bool drive = chasing && camera.Has<Components::FollowCamera>()
                      && camera.Get<Components::FollowCamera>().fovByDistance
                      && camera.Get<Components::FollowCamera>().mode != Components::FollowCamera::Mode::onboard;
            if (!drive)
            {
                if (fovDriven)
                {
                    cam.fovY = fovSaved;
                    fovDriven = false;
                }
                return;
            }
            if (!fovDriven)
            {
                fovSaved = cam.fovY;
                fovDriven = true;
            }

            const Components::FollowCamera& follow = camera.Get<Components::FollowCamera>();
            float distance = (float)length(chaseCarPosition - camera.Get<Components::Transform>().position);
            float range = follow.distanceMax - follow.distanceMin;
            float t = range > 1.0e-4f ? (distance - follow.distanceMin) / range : (distance >= follow.distanceMax ? 1.0f : 0.0f);
            t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
            const float toDegrees = 180.0f / 3.14159265f;
            float fov = follow.fovMin + (follow.fovMax - follow.fovMin) * t + 2.0f * follow.leadZoom * chaseLeadAngle * toDegrees;
            cam.fovY = fov < 1.0f ? 1.0f : (fov > 170.0f ? 170.0f : fov);   // a 0 or 180 fov is a degenerate projection
        }

        // Free-fly keys as this frame's move along the camera's right / up / forward: WASD (ZQSD),
        // Space / Shift up and down, the mouse wheel scales the speed. Shared by the free camera,
        // the targetOnly chase mode and the on-board mount.
        float3 FreeFlyMove()
        {
            sensibility += ios.mouse.mouseWheel * .001f * sensibility;
            sensibility = clamp(float1(sensibility), 0.0025f, 1000.0f);

            float sensDt = sensibility * engineTime.deltaSeconds;
            float right = 0.0f, up = 0.0f, forward = 0.0f;
            if (ios.keys.down[VK_W] || ios.keys.down[VK_Z]) forward += sensDt;
            if (ios.keys.down[VK_S]) forward -= sensDt;
            if (ios.keys.down[VK_D]) right += sensDt;
            if (ios.keys.down[VK_A] || ios.keys.down[VK_Q]) right -= sensDt;
            if (ios.keys.down[VK_SPACE]) up += sensDt;
            if (ios.keys.down[VK_SHIFT]) up -= sensDt;
            return float3(right, up, forward);
        }

        void MoveFreeFly(Components::Transform& trans)
        {
            float4x4 matrix = Matrix(trans.position, trans.rotation, trans.scale);
            trans.position = trans.position + InFrame(FreeFlyMove(), matrix[0].xyz, matrix[1].xyz, matrix[2].xyz);
        }

        void Update(World* world) override
        {
            ZoneScoped;

            // The camera is listed in the hierarchy, so it can be deleted from there.
            if (!camera.IsValid() || !camera.Has<Components::Transform>())
                return;

            bool orbited = UpdateOrbitCamera(world);
            bool chasing = !orbited && UpdateChaseCamera(world);
            if (camera.Has<Components::Camera>())
                UpdateChaseFov(chasing);
            if (orbited || chasing)
                return;

            auto& trans = camera.Get<Components::Transform>();
            MoveFreeFly(trans);

            Components::WorldMatrix mat;
            mat.matrix = Matrix(trans.position, trans.rotation, trans.scale);

            float sensLookDt = sensibilityLook;
            if (ios.mouse.mouseButtonLeft)
            {
                trans.rotation = mul(quaternion::rotation_axis(float3(mat.matrix[0].xyz), (float)ios.mouse.mouseDelta.y * sensLookDt), trans.rotation);
                mat.matrix = Matrix(trans.position, trans.rotation, trans.scale);
                trans.rotation = mul(quaternion::rotation_axis(float3(mat.matrix[1].xyz), (float)ios.mouse.mouseDelta.x * sensLookDt), trans.rotation);
                mat.matrix = Matrix(trans.position, trans.rotation, trans.scale);
            }

            //reset the up for the cam
            float3 right = mat.matrix[0].xyz;
            right.y = 0;
            right = normalize(right);
            float3 up = cross(mat.matrix[2].xyz, right);
            mat.matrix[0].xyz = right;
            mat.matrix[1].xyz = up;
            trans.rotation = MatrixToQuaternion(float3x3(mat.matrix));
        }
    };

    struct PrefabStreaming : SystemBase
    {
        struct Instance { World::LoadResult load; bool loaded = false; };
        std::unordered_map<uint, Instance> instances; // key = placeholder entity id
        float3 cameraPos = float3(0);

        PrefabStreaming() { phase = Phase::exclusive; }
        void Off() override { UnloadAll(); }

        bool FindCamera(World* world)
        {
            uint camBucket = Components::MaskToBucket(Components::Camera::mask);
            uint trBucket = Components::MaskToBucket(Components::Transform::mask);
            for (uint pi = 0; pi < world->components.size(); pi++)
            {
                World::Pool& pool = world->components[pi];
                if (pool.count == 0 || !pool.mask[camBucket] || !pool.mask[trBucket]) continue;
                World::EntitySlot slot{ 0, 0, pi, 0 };
                cameraPos = slot.Get<Components::Transform>().position;
                return true;
            }
            return false;
        }

        void Unload(Instance& inst)
        {
            world.Unload(inst.load);
            inst.loaded = false;
        }

        void UnloadAll()
        {
            for (auto& kv : instances)
                if (kv.second.loaded) Unload(kv.second);
        }

        static void ParentUnder(World::Entity child, World::Entity parent)
        {
            if (!child.IsValid() || !child.Has<Components::Transform>()) return;
            if (!child.Has<Components::Parent>()) child.Add(Components::Parent::mask);
            child.Get<Components::Parent>().entity.Set(parent);
        }

        void Update(World* world) override
        {
            ZoneScoped;
            if (!engineState.playing) { UnloadAll(); return; }
            if (!FindCamera(world)) return;

            uint prefabBucket = Components::MaskToBucket(Components::Prefab::mask);
            uint trBucket = Components::MaskToBucket(Components::Transform::mask);

            World::EntityList placeholders = world->Query(Components::Prefab::mask, 0, true);
            for (auto& eb : placeholders)
            {
                World::Entity e = eb;
                if (!e.IsValid()) continue;
                auto& pf = e.Get<Components::Prefab>();
                auto& tr = e.Get<Components::Transform>();
                float d = length(tr.position - cameraPos);
                Instance& inst = instances[e.id];
                if (!inst.loaded && pf.file[0] != 0 && d < pf.loadDistance)
                {
                    inst.load = world->Load(String(pf.file));
                    World::Entity root = inst.load.root;
                    if (root.IsValid())
                    {
                        ParentUnder(root, e);
                    }
                    else
                    {
                        std::unordered_set<uint> createdIds;
                        for (auto& ceb : inst.load.created) createdIds.insert(ceb.id);
                        for (auto& ceb : inst.load.created)
                        {
                            World::Entity child = ceb;
                            if (!child.IsValid() || !child.Has<Components::Transform>()) continue;
                            if (child.Has<Components::Parent>())
                            {
                                auto& pe = child.Get<Components::Parent>().entity;
                                if (pe.IsValid() && createdIds.count(pe.id)) continue; // child of another loaded entity
                            }
                            ParentUnder(child, e);
                        }
                    }
                    inst.loaded = true;
                    world->StructureChanged();
                }
                else if (inst.loaded && d > pf.loadDistance * 1.1f)
                {
                    Unload(inst);
                }
            }
        }
    };

}
