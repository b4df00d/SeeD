#pragma once

// windows.h (via Time.h) defines min/max as macros and SeeD relies on them, so NOMINMAX is not an
// option engine-wide -- but they break Jolt's JPH::min / JPH::max declarations. Hide them for the
// duration of the Jolt includes only.
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max

// SeeD builds with /fp:fast, and MSVC 19.52 /O2 /fp:fast miscompiles Jolt's SIMD sign-mask math:
// Quat::operator* flips term signs and returns a non-unit quaternion (trips the IsNormalized
// assert in MotionProperties::GetInverseInertiaForRotation, Release only). Precise semantics for
// every Jolt inline function fixes it, even when inlined into /fp:fast SeeD code. Jolt.lib itself
// is built /fp:precise for the same reason (Build/CMakeLists.txt).
#pragma float_control(precise, on, push)

#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/Body/BodyID.h>
#include <Jolt/Physics/Body/MotionType.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Body/BodyLockMulti.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Collision/ObjectLayer.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayer.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/ScaledShape.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Body/BodyFilter.h>
#ifdef JPH_DEBUG_RENDERER
#include <Jolt/Renderer/DebugRendererSimple.h>
#endif
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Constraints/PointConstraint.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Constraints/SliderConstraint.h>
#include <Jolt/Physics/Constraints/FixedConstraint.h>
#include <Jolt/Physics/Constraints/DistanceConstraint.h>

#pragma float_control(pop)

#pragma pop_macro("max")
#pragma pop_macro("min")


// Authored floats come from the property window or an old file and can be anything (NaN breaks
// Jolt). These assign only when the source is usable, leaving the destination's default otherwise.
#define PHYSICS_VALID(v)            (isfinite(v))
#define PHYSICS_VALID_NONNEG(v)     (isfinite(v) && (v) >= 0.0f)
#define PHYSICS_VALID_POSITIVE(v)   (isfinite(v) && (v) >  0.0f)

namespace Components
{
    struct RigidBody : ComponentBase<RigidBody>
    {
        uint  motionType = 0;          // 0 = Static, 1 = Kinematic, 2 = Dynamic (JPH::EMotionType order)
        uint  objectLayer = 0;         // broadphase/object layer index, resolved by the init system's ObjectLayerPairFilter
        float mass = 1.0f;             // kg, ignored when motionType != Dynamic
        float friction = 0.2f;         // Jolt default
        float restitution = 0.0f;      // bounciness, 0..1
        float linearDamping = 0.05f;   // Jolt default
        float angularDamping = 0.05f;  // Jolt default
        float gravityFactor = 1.0f;    // scales the world gravity for this body
        uint  allowSleeping = 1;
        uint  isSensor = 0;            // reports overlaps without solving contacts
    };

    struct CollisionShape : ComponentBase<CollisionShape>
    {
        uint   shapeType = 0;          // 0 = Box, 1 = Sphere, 2 = Capsule, 3 = Cylinder, 4 = ConvexHull, 5 = Mesh, 6 = None (only the child colliders). On an entity WITHOUT a RigidBody, the shape joins the nearest ancestor's body as a compound part.
        Handle<Mesh> mesh;             // shapeType 4/5 only
        float3 halfExtent;             // Box: half size on each axis. Sphere: .x = radius. Capsule/Cylinder: .x = radius, .y = half height of the cylindrical section (a capsule's total height is 2*(.y + .x)).
        float3 offset;                 // shape origin relative to the entity Transform (Jolt rotates around the shape's center of mass)
        float  convexRadius = 0.05f;   // Box/Cylinder bevel, keep small
        uint   overrideCenterOfMass = 0;   // 1 = use centerOfMass below instead of the shape's own (uniform density) one
        float3 centerOfMass;           // entity local space; where Jolt puts the mass and rotates the body around
    };

    struct Constraint : ComponentBase<Constraint>
    {
        uint   constraintType = 0;     // 0 = Fixed, 1 = Point, 2 = Hinge, 3 = Slider, 4 = Distance
        Handle<Entity> target;         // other body; invalid = attach to the world
        float3 anchorLocal;            // attachment point on this body, local space
        float3 anchorTarget;           // attachment point on the target body, target local space
        float3 axis;                   // hinge rotation axis / slider travel axis, local space
        float  limitMin = 0.0f;        // Hinge: radians. Slider/Distance: meters. min >= max = unlimited.
        float  limitMax = 0.0f;
    };
}

// ============================================================================
// Jolt -> Tracy profiling bridge
// ============================================================================
// Jolt gives us a 16-byte-aligned 64-byte mUserData scratch buffer per measurement, so the Tracy
// zone is placement-new'd into it -- no allocation, and the lifetime matches the Jolt scope exactly.
// The name is a runtime string (JPH_FUNCTION_NAME), hence ScopedZone's runtime-source-location
// constructor rather than the usual static-srcloc ZoneScoped macro.
#ifdef JPH_EXTERNAL_PROFILE
JPH_NAMESPACE_BEGIN

ExternalProfileMeasurement::ExternalProfileMeasurement(const char* inName, JPH::uint32 inColor)
{
    static_assert(sizeof(tracy::ScopedZone) <= sizeof(mUserData), "Tracy zone no longer fits in Jolt's measurement scratch");
    new (mUserData) tracy::ScopedZone(0, nullptr, 0, nullptr, 0, inName, strlen(inName), inColor);
}

ExternalProfileMeasurement::~ExternalProfileMeasurement()
{
    ((tracy::ScopedZone*)mUserData)->~ScopedZone();
}

JPH_NAMESPACE_END
#endif

// ============================================================================
// Jolt runtime
// ============================================================================
// Two object layers to start: static geometry never collides with static geometry, everything else
// collides with everything. the layer is derived from motionType instead until there is a real layer editor.

namespace PhysicsLayers
{
    static constexpr JPH::ObjectLayer nonMoving = 0;
    static constexpr JPH::ObjectLayer moving = 1;
    static constexpr JPH::ObjectLayer count = 2;
}
namespace PhysicsBroadPhaseLayers
{
    static constexpr JPH::BroadPhaseLayer nonMoving(0);
    static constexpr JPH::BroadPhaseLayer moving(1);
    static constexpr JPH::uint count = 2;
}

class PhysicsBroadPhaseLayerInterface final : public JPH::BroadPhaseLayerInterface
{
public:
    PhysicsBroadPhaseLayerInterface()
    {
        layers[PhysicsLayers::nonMoving] = PhysicsBroadPhaseLayers::nonMoving;
        layers[PhysicsLayers::moving] = PhysicsBroadPhaseLayers::moving;
    }
    virtual JPH::uint GetNumBroadPhaseLayers() const override { return PhysicsBroadPhaseLayers::count; }
    virtual JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer inLayer) const override
    {
        return layers[inLayer < PhysicsLayers::count ? inLayer : PhysicsLayers::nonMoving];
    }
#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
    virtual const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer inLayer) const override
    {
        return inLayer == PhysicsBroadPhaseLayers::moving ? "moving" : "nonMoving";
    }
#endif
private:
    JPH::BroadPhaseLayer layers[PhysicsLayers::count] = { JPH::BroadPhaseLayer(0), JPH::BroadPhaseLayer(0) };
};

class PhysicsObjectVsBroadPhaseLayerFilter final : public JPH::ObjectVsBroadPhaseLayerFilter
{
public:
    virtual bool ShouldCollide(JPH::ObjectLayer inLayer1, JPH::BroadPhaseLayer inLayer2) const override
    {
        if (inLayer1 == PhysicsLayers::nonMoving)
            return inLayer2 == PhysicsBroadPhaseLayers::moving;
        return true;
    }
};

class PhysicsObjectLayerPairFilter final : public JPH::ObjectLayerPairFilter
{
public:
    virtual bool ShouldCollide(JPH::ObjectLayer inLayer1, JPH::ObjectLayer inLayer2) const override
    {
        if (inLayer1 == PhysicsLayers::nonMoving)
            return inLayer2 == PhysicsLayers::moving;
        return true;
    }
};

// Jolt's own precondition checks, routed to the engine log. Without JPH_ENABLE_ASSERTS (both here
// and in the lib -- it changes struct layouts, so the two must match) JPH_ASSERT compiles out
// entirely and Jolt misuse surfaces as a raw crash somewhere deep in the library instead of a named
// condition with a file and line. Returning true lets the JPH_BREAKPOINT fire so the debugger stops
// at the call site with the message already in the log.
static bool PhysicsAssertFailed(const char* inExpression, const char* inMessage, const char* inFile, JPH::uint inLine)
{
    String expression = inExpression != nullptr ? inExpression : "";
    String message = inMessage != nullptr ? inMessage : "";
    String file = inFile != nullptr ? inFile : "";
    uint line = (uint)inLine;
    IOs::Log("Jolt assert: {} ({}) at {}:{}", expression.c_str(), message.c_str(), file.c_str(), line);
    return true;
}

static JPH::EMotionType PhysicsMotionType(const Components::RigidBody& rigidBody)
{
    return rigidBody.motionType >= 2 ? JPH::EMotionType::Dynamic
        : rigidBody.motionType == 1 ? JPH::EMotionType::Kinematic
        : JPH::EMotionType::Static;
}

// ---- world-space pose <-> Components::Transform ----------------------------------------------
// Jolt works in world space; Components::Transform is LOCAL to Parent. Components::WorldMatrix is
// NOT a place to write the result -- MainView::UpdateInstances recomputes it from Transform via
// ComputeWorldMatrix every time its dirty/version gate opens (Renderer.h), so anything written
// there is discarded. The math below mirrors Guizmo::SetWorldPositionRotationScale (Editor.h),
// which solves the identical problem for the gizmo; that lives after this header, so it is
// repeated rather than shared. Row-vector convention throughout: world = mul(local, parent).
static void PhysicsGetWorldPose(World::Entity ent, float3& outPosition, quaternion& outRotation, float3& outScale)
{
    float4x4 worldMatrix = ComputeWorldMatrix(ent);
    float3x3 rotation = float3x3(worldMatrix);
    outScale = float3(length(rotation[0]), length(rotation[1]), length(rotation[2]));
    rotation[0] = normalize(rotation[0]);   // drop scale, Jolt takes a pure rotation
    rotation[1] = normalize(rotation[1]);
    rotation[2] = normalize(rotation[2]);
    outRotation = MatrixToQuaternion(rotation);
    outPosition = worldMatrix[3].xyz;
}

static void PhysicsGetWorldPose(World::Entity ent, float3& outPosition, quaternion& outRotation)
{
    float3 ignoredScale;
    PhysicsGetWorldPose(ent, outPosition, outRotation, ignoredScale);
}

// The ONLY way a SeeD quaternion may reach Jolt: Jolt asserts IsNormalized() on every rotation it
// takes, and a degenerate world matrix (zero scale axis -> normalize() NaN) or garbage component
// memory can hand us anything. Non-finite or near-zero falls back to identity.
static JPH::Quat ToJoltRotation(quaternion rotation)
{
    float qx = rotation.f32[0], qy = rotation.f32[1], qz = rotation.f32[2], qw = rotation.f32[3];
    float lengthSq = qx * qx + qy * qy + qz * qz + qw * qw;
    if (!PHYSICS_VALID(lengthSq) || lengthSq <= 1.0e-6f)
        return JPH::Quat::sIdentity();
    return JPH::Quat(qx, qy, qz, qw).Normalized();
}

static void PhysicsSetWorldPose(World::Entity ent, float3 position, quaternion rotation)
{
    auto& transform = ent.Get<Components::Transform>();

    if (ent.Has<Components::Parent>())
    {
        World::Entity parentEnt = World::Entity(ent.Get<Components::Parent>().entity.Get());
        if (parentEnt != entityInvalid && parentEnt.IsValid())
        {
            float4x4 parentMatrix = ComputeWorldMatrix(parentEnt);
            float4x4 invParentMatrix = inverse(parentMatrix);

            float3x3 localRotation = mul(float3x3(float4x4(normalize(rotation))), inverse(float3x3(parentMatrix)));
            localRotation[0] = normalize(localRotation[0]);
            localRotation[1] = normalize(localRotation[1]);
            localRotation[2] = normalize(localRotation[2]);
            rotation = MatrixToQuaternion(localRotation);   // not hlslpp's quaternion(float3x3): broken under /fp:fast

            position = mul(float4(position, 1.0f), invParentMatrix).xyz;
        }
    }

    transform.position = position;
    transform.rotation = rotation;
    // Not optional. MainView::UpdateInstances only re-derives a world matrix when
    // loaded/dirty/ComputeTransformVersion changed (Renderer.h) -- without this bump the bodies
    // simulate perfectly and nothing moves on screen.
    transform.version++;
}

// ---- debug shape visualization ----------------------------------------------------------------
struct PhysicsDebugVertex
{
    float px, py, pz;
    float cr, cg, cb;
};
static_assert(sizeof(PhysicsDebugVertex) == 24, "PhysicsDebugVertex must match the shader's DebugVertex layout");

#ifdef JPH_DEBUG_RENDERER
class PhysicsDebugRenderer final : public JPH::DebugRendererSimple
{
public:
    std::vector<PhysicsDebugVertex> lines;

    virtual void DrawLine(JPH::RVec3Arg inFrom, JPH::RVec3Arg inTo, JPH::ColorArg inColor) override
    {
        PhysicsDebugVertex vertex;
        vertex.cr = inColor.r / 255.0f;
        vertex.cg = inColor.g / 255.0f;
        vertex.cb = inColor.b / 255.0f;

        vertex.px = (float)inFrom.GetX(); vertex.py = (float)inFrom.GetY(); vertex.pz = (float)inFrom.GetZ();
        lines.push_back(vertex);
        vertex.px = (float)inTo.GetX();   vertex.py = (float)inTo.GetY();   vertex.pz = (float)inTo.GetZ();
        lines.push_back(vertex);
    }

    virtual void DrawText3D(JPH::RVec3Arg, const std::string_view&, JPH::ColorArg, float) override
    {
        // The debug line pipeline has no text path; body labels aren't worth a separate system yet.
    }
};

class PhysicsSelectionDrawFilter final : public JPH::BodyDrawFilter
{
public:
    uint selectedEntity = 0;
    virtual bool ShouldDraw(const JPH::Body& inBody) const override
    {
        return (uint)inBody.GetUserData() == selectedEntity;
    }
};
#endif

// 1/10 RC buggies (RCBuggy.h, included after this header). They run off their own Jolt step
// listeners, built from the chassis bodies this file creates, so they sync right after the bodies.
void RCBuggySync(World* world);
void RCBuggyShutdown();
// An RC buggy chassis gets a car-shaped compound (rounded tub, nose/tail skids, wheel cylinders)
// instead of its plain CollisionShape box. False = not a buggy, build the CollisionShape as usual.
bool RCBuggyChassisShape(World::Entity ent, const Components::CollisionShape& collisionShape, float convexRadius, JPH::ShapeRefC& outShape);
// Drops the contacts of a buggy's wheel colliders that the tire model already handles (ground
// under the tire); everything else on the wheels (walls, other cars, the car on its side or
// upside down) stays a normal Jolt contact.
JPH::ValidateResult RCBuggyValidateContact(const JPH::Body& body1, const JPH::Body& body2, JPH::RVec3Arg baseOffset, const JPH::CollideShapeResult& result);
// Per-part friction / restitution of an RC buggy's chassis collider (skids are slippery).
void RCBuggyContactSettings(const JPH::Body& body1, const JPH::Body& body2, const JPH::ContactManifold& manifold, JPH::ContactSettings& ioSettings);

class PhysicsContactListener final : public JPH::ContactListener
{
public:
    // Runs on Jolt workers with every body locked: no locking, no world access.
    virtual JPH::ValidateResult OnContactValidate(const JPH::Body& body1, const JPH::Body& body2, JPH::RVec3Arg baseOffset, const JPH::CollideShapeResult& result) override
    {
        return RCBuggyValidateContact(body1, body2, baseOffset, result);
    }
    virtual void OnContactAdded(const JPH::Body& body1, const JPH::Body& body2, const JPH::ContactManifold& manifold, JPH::ContactSettings& ioSettings) override
    {
        RCBuggyContactSettings(body1, body2, manifold, ioSettings);
    }
    virtual void OnContactPersisted(const JPH::Body& body1, const JPH::Body& body2, const JPH::ContactManifold& manifold, JPH::ContactSettings& ioSettings) override
    {
        RCBuggyContactSettings(body1, body2, manifold, ioSettings);
    }
};

// Two ECS systems:
//  - Physics itself, the SYNC (parallel phase): Update drains last frame's simulation into the
//    Transforms and pushes ECS edits into Jolt. It changes no world structure. Systems that read or
//    move simulated poses runAfter it (Engine::On).
//  - Physics::StepSystem, the RUN (afterRender phase): steps Jolt once the renderer has submitted the
//    frame, while the CPU waits on the GPU. Nothing else touches Jolt then: the editor, the game UI
//    and every world system are done for the frame, and the next sync is next frame.
struct Physics : Systems::SystemBase
{
    static Physics* instance;

    struct StepSystem : Systems::SystemBase
    {
        StepSystem() { phase = Phase::afterRender; }
        void Update(World* world) override { Physics::instance->Step(); }
    };
    StepSystem stepSystem;

    static constexpr float fixedDeltaSeconds = 1.0f / 60.0f;
    static constexpr float maxAccumulatedSeconds = 0.25f;   // a hitch must not turn into a step spiral
    static constexpr int   collisionSteps = 10;
    static constexpr JPH::uint maxBodies = 65536;
    static constexpr JPH::uint numBodyMutexes = 0;          // 0 = let Jolt pick
    static constexpr JPH::uint maxBodyPairs = 65536;
    static constexpr JPH::uint maxContactConstraints = 10240;

    JPH::TempAllocatorImpl* tempAllocator = nullptr;
    JPH::JobSystemThreadPool* jobSystem = nullptr;
    PhysicsBroadPhaseLayerInterface broadPhaseLayerInterface;
    PhysicsObjectVsBroadPhaseLayerFilter objectVsBroadPhaseLayerFilter;
    PhysicsObjectLayerPairFilter objectLayerPairFilter;
    PhysicsContactListener contactListener;
    JPH::PhysicsSystem physicsSystem;

    struct BodyRecord
    {
        JPH::BodyID bodyID;
        uint rev;               // entity revision the body was created for, to survive entity id reuse
        uint seenFrame;         // last sync that still found the entity; older than current = destroy
        uint transformVersion;  // ComputeTransformVersion as of our last read/write; a mismatch means
                                // something OUTSIDE physics moved the entity -> teleport the body
        float worldScale[3];    // world scale the shape was built at; Jolt shapes are immutable and
                                // carry their own scale, so a change here means rebuilding the shape
    };
    std::unordered_map<uint, BodyRecord> bodies;    // key = entity id
    // Mesh-derived shapes are immutable and shared, so one per asset is enough. Without this every
    // instance of the same mesh would re-read the .mesh off disk and rebuild the hull/BVH.
    std::unordered_map<assetID, JPH::ShapeRefC> convexHullShapeCache;
    std::unordered_map<assetID, JPH::ShapeRefC> meshShapeCache;
    // Entities already warned about a not-yet-available collision mesh, so the retry does not log
    // every frame. Cleared per entity once its body finally gets created.
    std::unordered_set<uint> pendingMeshWarned;
    // Entities whose body could not be built (no shape, body limit), by id -> rev: not retried every
    // frame, only once physicsDirty is raised again.
    std::unordered_map<uint, uint> failedBodies;

    struct ConstraintRecord
    {
        JPH::Ref<JPH::Constraint> constraint;
        uint rev;
        uint seenFrame;
        JPH::BodyID bodyA;
        JPH::BodyID bodyB;      // invalid when anchored to the world
    };
    std::unordered_map<uint, ConstraintRecord> constraints;   // key = entity id
    std::unordered_set<uint> pendingConstraintWarned;

    // Child colliders: a descendant with a CollisionShape but NO RigidBody is not a body of its own,
    // its shape is merged into the nearest ancestor body as a compound (BuildBodyShape). Parent ->
    // children map, built lazily at most once per sync (Query slots are a fixed 128 per frame, so not
    // one query per body). Entities with their own RigidBody are left out: they are separate bodies
    // and stop the descent.
    std::unordered_map<uint, std::vector<EntityBase>> childrenWithoutBody;
    uint childrenWithoutBodyFrame = ~0u;

    uint syncFrame = 0;
    float accumulator = 0.0f;

#ifdef JPH_DEBUG_RENDERER
    PhysicsDebugRenderer* debugRenderer = nullptr;
    PhysicsSelectionDrawFilter selectionDrawFilter;
#endif

    void On() override
    {
        ZoneScoped;

        JPH::RegisterDefaultAllocator();
#ifdef JPH_ENABLE_ASSERTS
        JPH::AssertFailed = PhysicsAssertFailed;
#endif
        JPH::Factory::sInstance = new JPH::Factory();
        JPH::RegisterTypes();

        tempAllocator = new JPH::TempAllocatorImpl(32 * 1024 * 1024);

        // Deliberately below hardware_concurrency: Taskflow's executor already owns a pool that
        // size, and Step() runs concurrently with the render tasks, so a full-width Jolt pool would
        // just fight it for cores.
        uint cores = (uint)std::thread::hardware_concurrency();
        //int workers = (int)(cores > 2 ? cores / 2 : 1);
        int workers = (int)(cores > 2 ? cores - 2 : 1);
        jobSystem = new JPH::JobSystemThreadPool(JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, workers);

        /*
        // TODO : I would prefere to see a tracy row per logical core of the CPU and have JPH mixed with the other engine threads

        // Give Jolt's threads names so they show up as identifiable rows in Tracy instead of
        // anonymous ones. Names are in static storage on purpose: Tracy's fallback naming paths
        // keep the pointer rather than copying it. JPH_PROFILE_THREAD_START is a no-op under
        // JPH_EXTERNAL_PROFILE, so this hook is the only way to label them.
        static char threadNames[64][24] = {};
        jobSystem->SetThreadInitFunction([](int threadIndex)
        {
            if (threadIndex >= 0 && threadIndex < 64)
            {
                sprintf_s(threadNames[threadIndex], "Jolt Worker %d", threadIndex);
                tracy::SetThreadName(threadNames[threadIndex]);
            }
            else
            {
                tracy::SetThreadName("Jolt Worker");
            }
        });
        */
        
        physicsSystem.Init(maxBodies, numBodyMutexes, maxBodyPairs, maxContactConstraints, broadPhaseLayerInterface, objectVsBroadPhaseLayerFilter, objectLayerPairFilter);
        physicsSystem.SetContactListener(&contactListener);

#ifdef JPH_DEBUG_RENDERER
        debugRenderer = new PhysicsDebugRenderer();
#endif

        instance = this;
        IOs::Log("Physics: Jolt up, {} worker threads", workers);
    }

    void Off() override
    {
        ZoneScoped;

        // RC buggies are step listeners too, holding body ids: out before anything else goes.
        RCBuggyShutdown();

        if (tempAllocator != nullptr)
        {
            for (auto it = constraints.begin(); it != constraints.end(); ++it)
                DestroyConstraintRecord(it);
            constraints.clear();

            JPH::BodyInterface& bodyInterface = physicsSystem.GetBodyInterface();
            for (auto& kv : bodies)
                DestroyBody(bodyInterface, kv.second.bodyID);
        }
        constraints.clear();
        bodies.clear();
        failedBodies.clear();

#ifdef JPH_DEBUG_RENDERER
        delete debugRenderer;
        debugRenderer = nullptr;
#endif

        delete jobSystem;
        jobSystem = nullptr;
        delete tempAllocator;
        tempAllocator = nullptr;

        JPH::UnregisterTypes();
        delete JPH::Factory::sInstance;
        JPH::Factory::sInstance = nullptr;

        instance = nullptr;
    }

    // A regenerated mesh keeps its assetID (Systems::TrackBuilder rewrites it under the same name):
    // drop the shapes built from the old geometry so the next body reads the new one.
    void ForgetMeshShape(assetID id)
    {
        convexHullShapeCache.erase(id);
        meshShapeCache.erase(id);
    }

    // The sync. Drains LAST frame's simulation into the ECS, then pushes ECS changes into Jolt.
    void Update(World* world) override
    {
        ZoneScopedN("PhysicsSyncReadback");
        Readback(world);
        Sync(world);
        SyncConstraints(world);
        RCBuggySync(world);
        DrawDebug();
    }

    // Single entry point for every physics overlay: they all feed the one line list, so it is
    // cleared here once, and DebugRendererSimple's camera position (it picks shape LOD from it) only
    // has to be pushed once as well.
    void DrawDebug()
    {
#ifdef JPH_DEBUG_RENDERER
        ZoneScopedN("PhysicsDebugDraw");

        if (debugRenderer == nullptr)
            return;
        debugRenderer->lines.clear();

        HLSL::Camera camera;
        if (GetMainViewCamera(camera))
            debugRenderer->SetCameraPos(JPH::RVec3(camera.worldPos.f32[0], camera.worldPos.f32[1], camera.worldPos.f32[2]));

        // Normalized once so the two draws below only have to test the id: a stale selection (the
        // entity was released) reads as "nothing selected" rather than as a live entity.
        World::Entity selected = editorState.selectedObject;
        if (!selected.IsValid())
            selected = World::Entity();

        DrawDebugShapes(selected);
        DrawDebugConstraints(selected);
#endif
    }

#ifdef JPH_DEBUG_RENDERER
    void DrawDebugShapes(World::Entity selected)
    {
        ZoneScopedN("PhysicsDebugShapes");

        // With the toggle off, still draw whatever is selected -- that costs nothing when nothing
        // is selected, and it is the fastest way to see that a body failed to be created at all.
        uint selectedEntity = 0;
        bool drawSelectionOnly = !options.drawPhysicsShapes;
        if (drawSelectionOnly)
        {
            if (selected.id == entityInvalid.id || bodies.find(selected.id) == bodies.end())
                return;
            selectedEntity = selected.ToUInt();
        }

        JPH::BodyManager::DrawSettings settings;
        settings.mDrawShape = true;
        settings.mDrawShapeWireframe = true;   // the debug pipeline draws lines, not solids
        settings.mDrawShapeColor = JPH::BodyManager::EShapeColor::MotionTypeColor;

        selectionDrawFilter.selectedEntity = selectedEntity;
        physicsSystem.DrawBodies(settings, debugRenderer, drawSelectionOnly ? &selectionDrawFilter : nullptr);
    }

    // Walks OUR record map instead of calling physicsSystem.DrawConstraints(), because that one
    // draws every constraint in the system with no filter -- there is no constraint equivalent of
    // BodyDrawFilter -- and the selection-only mode below is the half of this that gets used most.
    void DrawDebugConstraints(World::Entity selected)
    {
        ZoneScopedN("PhysicsDebugConstraints");

        if (constraints.empty())
            return;

        // The selection test is done on the BODY, not on the constraint's own entity, so that
        // picking EITHER end of a pair lights the constraint up -- including the target entity,
        // which carries no Constraint component of its own and would otherwise never match.
        JPH::BodyID selectedBody;
        bool drawSelectionOnly = !options.drawPhysicsConstraints;
        if (drawSelectionOnly)
        {
            if (selected.id == entityInvalid.id)
                return;
            auto body = bodies.find(selected.id);
            if (body == bodies.end() || body->second.rev != selected.rev)
                return;
            selectedBody = body->second.bodyID;
        }

        for (auto& kv : constraints)
        {
            JPH::Constraint* constraint = kv.second.constraint.GetPtr();
            if (constraint == nullptr)
                continue;
            if (drawSelectionOnly && kv.second.bodyA != selectedBody && kv.second.bodyB != selectedBody)
                continue;

            bool anchoredToWorld = kv.second.bodyB.IsInvalid();

            // FixedConstraint::DrawConstraint draws body-centre -> anchor for BOTH of its bodies.
            // Anchored to the world, body 2 IS Body::sFixedToWorld at the origin, so that second
            // line shoots across the whole level from 0,0,0. The anchor marker below says the same
            // thing without the stray line; every other type draws from its anchors, not the centre.
            if (!(anchoredToWorld && constraint->GetSubType() == JPH::EConstraintSubType::Fixed))
                constraint->DrawConstraint(debugRenderer);
            constraint->DrawConstraintLimits(debugRenderer);   // no-op on the types that have none

            // Everything we build in BuildConstraint is two-body, but GetType() is the cheap way to
            // make the downcast safe if a one-body type is ever added.
            if (constraint->GetType() != JPH::EConstraintType::TwoBodyConstraint)
                continue;
            JPH::TwoBodyConstraint* twoBody = static_cast<JPH::TwoBodyConstraint*>(constraint);
            // Matches what every JPH ...Constraint::DrawConstraint does internally: the constraint
            // matrices are relative to the body's CENTER OF MASS, not its origin.
            JPH::RVec3 anchorA = twoBody->GetBody1()->GetCenterOfMassTransform() * twoBody->GetConstraintToBody1Matrix().GetTranslation();

            if (anchoredToWorld)
            {
                // Nothing to connect to, so mark the pinned point itself.
                debugRenderer->DrawMarker(anchorA, JPH::Color::sYellow, 0.25f);
                continue;
            }

            // The one thing Jolt's per-type drawing never shows: WHICH two bodies a constraint ties
            // together. Fixed and Point in particular are otherwise just two loose markers.
            JPH::RVec3 anchorB = twoBody->GetBody2()->GetCenterOfMassTransform() * twoBody->GetConstraintToBody2Matrix().GetTranslation();
            debugRenderer->DrawLine(anchorA, anchorB, constraint->GetEnabled() ? JPH::Color::sYellow : JPH::Color::sGrey);
        }
    }

#endif

    // The run (StepSystem, afterRender phase).
    void Step()
    {
        ZoneScopedN("PhysicsStep");

        // TODO : do the same "is playing" test for the readback ?
        if (World::instance == nullptr || !engineState.playing)
        {
            accumulator = 0.0f;
            return;
        }

        accumulator += Time::instance->deltaSeconds;
        if (accumulator > maxAccumulatedSeconds)
            accumulator = maxAccumulatedSeconds;

        // Just do a step every frame... I like it better to test
        // see if does really simulate unheavenly. If so, maybe subdivide the collisionSteps depending on deltatime?
        // A hitch (shader compile, loading) used to arrive as one huge step: 10 sub-steps of 27 ms
        // for a 0.27 s frame, which stiff things -- an RC buggy's suspension and tires, step
        // listeners in general -- cannot survive. Clamp the frame, and keep the sub-step at or
        // below what 10 steps give at 60 fps (1/600 s) by adding steps when the frame is long.
        float stepSeconds = Time::instance->deltaSeconds;
        if (stepSeconds > 0.05f)
            stepSeconds = 0.05f;
        int steps = (int)ceilf(stepSeconds * 600.0f);
        if (steps < collisionSteps)
            steps = collisionSteps;
        physicsSystem.Update(stepSeconds, steps, tempAllocator, jobSystem);
        while (accumulator >= fixedDeltaSeconds)
        {
            //physicsSystem.Update(fixedDeltaSeconds, collisionSteps, tempAllocator, jobSystem);
            accumulator -= fixedDeltaSeconds;
        }

    }

    // Kill a body's linear and angular velocity. Anything that repositions an entity from outside
    // physics has to come here too: the teleport Sync does for an outside Transform edit is a
    // SetPositionAndRotation, which does NOT touch velocity, so a car flipped onto its roof and only
    // rotated upright keeps the spin that put it there and rolls straight back over.
    // Safe from a system task -- PhysicsStep succeeds the whole world subflow (Engine.h), so nothing
    // is stepping Jolt while systems run.
    bool StopBody(World::Entity ent)
    {
        auto record = bodies.find(ent.id);
        if (record == bodies.end() || record->second.rev != ent.rev)
            return false;

        JPH::BodyInterface& bodyInterface = physicsSystem.GetBodyInterface();
        if (bodyInterface.GetMotionType(record->second.bodyID) == JPH::EMotionType::Static)
            return false;

        bodyInterface.SetLinearAndAngularVelocity(record->second.bodyID, JPH::Vec3::sZero(), JPH::Vec3::sZero());
        return true;
    }

private:
    bool ReadCollisionGeometry(assetID meshAssetId, JPH::VertexList& outVertices, JPH::IndexedTriangleList& outTriangles)
    {
        ZoneScopedN("PhysicsReadCollisionGeometry");

        if (AssetLibrary::instance == nullptr || MeshLoader::instance == nullptr)
            return false;

        if (!AssetLibrary::instance->map.contains(meshAssetId) && !AssetLibrary::instance->ProbeCache(meshAssetId))
            return false;

        String meshPath = AssetLibrary::instance->map[meshAssetId].path;
        if (meshPath.empty())
            return false;

        MeshData meshData = MeshLoader::instance->Read(meshPath);
        if (meshData.vertices.empty() || meshData.LODs.empty())
            return false;

        outVertices.resize(meshData.vertices.size());

        // dont forget to unpack the vertex positions from the mesh's SNORM quantization !
        for (uint i = 0; i < (uint)meshData.vertices.size(); i++)
        {
            const VertexPacked& packed = meshData.vertices[i];
            // packedPos0 = [x | y<<16], packedPos1 = [z | handedness<<16] -- the high half of
            // packedPos1 is the TBN handedness sign, not geometry.
            int16_t quantized[3] =
            {
                (int16_t)(uint16_t)(packed.packedPos0 & 0xFFFF),
                (int16_t)(uint16_t)(packed.packedPos0 >> 16),
                (int16_t)(uint16_t)(packed.packedPos1 & 0xFFFF)
            };
            float decoded[3];
            for (uint axis = 0; axis < 3; axis++)
            {
                float normalized = (float)quantized[axis] / 32767.0f;   // hardware SNORM decode
                if (normalized < -1.0f)
                    normalized = -1.0f;
                decoded[axis] = meshData.aabbMin[axis] + (normalized * 0.5f + 0.5f) * meshData.aabbExtent[axis];
            }
            outVertices[i] = JPH::Float3(decoded[0], decoded[1], decoded[2]);
        }

        // LOD 0 is the highest detail. A coarser LOD would make a cheaper collider; correctness first.
        const std::vector<unsigned int>& indices = meshData.LODs[0].indices;
        uint vertexCount = (uint)outVertices.size();
        outTriangles.clear();
        outTriangles.reserve(indices.size() / 3);
        for (uint i = 0; i + 2 < (uint)indices.size(); i += 3)
        {
            seedAssert(indices[i] < vertexCount && indices[i + 1] < vertexCount && indices[i + 2] < vertexCount);
            if (indices[i] >= vertexCount || indices[i + 1] >= vertexCount || indices[i + 2] >= vertexCount)
                continue;   // still skipped in Release rather than handing Jolt an out-of-range index
            outTriangles.push_back(JPH::IndexedTriangle(indices[i], indices[i + 1], indices[i + 2]));
        }
        return !outTriangles.empty();
    }

    JPH::ShapeRefC GetOrCreateMeshBasedShape(Components::CollisionShape& collisionShape, uint entityId, bool wantsConvexHull, float convexRadius, bool& outRetry)
    {
        if (!collisionShape.mesh.IsValid())
        {
            IOs::Log("Physics: entity {} uses a mesh-based CollisionShape but its mesh handle is not set", entityId);
            return nullptr;
        }
        assetID meshAssetId = collisionShape.mesh.Get().id;

        auto& cache = wantsConvexHull ? convexHullShapeCache : meshShapeCache;
        auto cached = cache.find(meshAssetId);
        if (cached != cache.end())
            return cached->second;

        JPH::VertexList vertices;
        JPH::IndexedTriangleList triangles;
        if (!ReadCollisionGeometry(meshAssetId, vertices, triangles))
        {
            if (pendingMeshWarned.insert(entityId).second)
                IOs::Log("Physics: entity {} is waiting on its collision mesh asset (not registered/readable yet), retrying", entityId);
            outRetry = true;
            return nullptr;
        }

        JPH::ShapeSettings::ShapeResult result;
        if (wantsConvexHull)
        {
            JPH::Array<JPH::Vec3> points;
            points.reserve(vertices.size());
            for (uint i = 0; i < (uint)vertices.size(); i++)
                points.push_back(JPH::Vec3(vertices[i].x, vertices[i].y, vertices[i].z));
            result = JPH::ConvexHullShapeSettings(points, convexRadius).Create();
        }
        else
        {
            result = JPH::MeshShapeSettings(vertices, triangles).Create();
        }
        if (result.HasError())
        {
            IOs::Log("Physics: entity {} mesh-based shape build failed: {}", entityId, result.GetError().c_str());
            return nullptr;
        }

        uint vertexCount = (uint)vertices.size();
        uint triangleCount = (uint)triangles.size();
        IOs::Log("Physics: built {} collider from mesh ({} verts, {} tris), cached for reuse",
            wantsConvexHull ? "convex hull" : "mesh", vertexCount, triangleCount);

        cache[meshAssetId] = result.Get();
        return result.Get();
    }

    void DestroyConstraintRecord(std::unordered_map<uint, ConstraintRecord>::iterator it)
    {
        if (it->second.constraint != nullptr)
            physicsSystem.RemoveConstraint(it->second.constraint);
        pendingConstraintWarned.erase(it->first);
    }

    void RemoveConstraintsForBody(JPH::BodyID bodyID)
    {
        if (bodyID.IsInvalid() || constraints.empty())
            return;
        for (auto it = constraints.begin(); it != constraints.end();)
        {
            if (it->second.bodyA == bodyID || it->second.bodyB == bodyID)
            {
                DestroyConstraintRecord(it);
                it = constraints.erase(it);
            }
            else
            {
                ++it;
            }
        }
    }

    void DestroyBody(JPH::BodyInterface& bodyInterface, JPH::BodyID bodyID)
    {
        RemoveConstraintsForBody(bodyID);

        if (bodyID.IsInvalid())
            return;
        if (bodyInterface.IsAdded(bodyID))
            bodyInterface.RemoveBody(bodyID);
        bodyInterface.DestroyBody(bodyID);
    }

    // Anchors and axes are authored in the entity's LOCAL space, but the constraint is built in
    // EConstraintSpace::WorldSpace on purpose: Jolt's local space is relative to the body's CENTER OF
    // MASS, not its origin ("you need to subtract Shape::GetCenterOfMass()"), which is not what
    // Components::Constraint means. Converting here with the body's own transform is exact and needs
    // no COM correction.
    static JPH::Vec3 LocalPointToWorld(const JPH::Body& body, float3 localPoint)
    {
        float values[3];
        store(localPoint, values);
        for (uint axis = 0; axis < 3; axis++)
        {
            if (!PHYSICS_VALID(values[axis]))
                values[axis] = 0.0f;
        }
        return JPH::Vec3(body.GetWorldTransform() * JPH::Vec3(values[0], values[1], values[2]));
    }

    static JPH::Vec3 LocalAxisToWorld(const JPH::Body& body, float3 localAxis)
    {
        float values[3];
        store(localAxis, values);
        for (uint axis = 0; axis < 3; axis++)
        {
            if (!PHYSICS_VALID(values[axis]))
                values[axis] = 0.0f;
        }
        JPH::Vec3 result = body.GetWorldTransform().Multiply3x3(JPH::Vec3(values[0], values[1], values[2]));
        return result.LengthSq() > 1.0e-8f ? result.Normalized() : JPH::Vec3::sAxisY();
    }

    JPH::Ref<JPH::Constraint> BuildConstraint(World::Entity ent, JPH::BodyID idA, JPH::BodyID idB, bool anchoredToWorld, bool& outRetry)
    {
        outRetry = false;
        uint entityId = ent.id;

        Components::Constraint authored = ent.Get<Components::Constraint>();

        JPH::BodyID lockIds[2] = { idA, idB };
        JPH::BodyLockMultiWrite lock(physicsSystem.GetBodyLockInterface(), lockIds, anchoredToWorld ? 1 : 2);
        JPH::Body* bodyA = lock.GetBody(0);
        JPH::Body* bodyB = anchoredToWorld ? &JPH::Body::sFixedToWorld : lock.GetBody(1);
        if (bodyA == nullptr || bodyB == nullptr)
        {
            outRetry = true;
            return nullptr;
        }

        JPH::Vec3 pointA = LocalPointToWorld(*bodyA, authored.anchorLocal);
        // World-anchored: the second attachment point is the same world position, so the body starts
        // pinned where it already is rather than being yanked to the origin.
        JPH::Vec3 pointB = anchoredToWorld ? pointA : LocalPointToWorld(*bodyB, authored.anchorTarget);
        JPH::Vec3 axis = LocalAxisToWorld(*bodyA, authored.axis);
        JPH::Vec3 normalAxis = axis.GetNormalizedPerpendicular();

        bool hasLimits = PHYSICS_VALID(authored.limitMin) && PHYSICS_VALID(authored.limitMax) && authored.limitMin < authored.limitMax;

        JPH::Ref<JPH::Constraint> created;
        switch (authored.constraintType)
        {
        case 0:
        {
            JPH::FixedConstraintSettings settings;
            settings.mSpace = JPH::EConstraintSpace::WorldSpace;
            settings.mAutoDetectPoint = false;
            settings.mPoint1 = pointA;
            settings.mPoint2 = pointB;
            created = settings.Create(*bodyA, *bodyB);
            break;
        }
        case 1:
        {
            JPH::PointConstraintSettings settings;
            settings.mSpace = JPH::EConstraintSpace::WorldSpace;
            settings.mPoint1 = pointA;
            settings.mPoint2 = pointB;
            created = settings.Create(*bodyA, *bodyB);
            break;
        }
        case 2:
        {
            JPH::HingeConstraintSettings settings;
            settings.mSpace = JPH::EConstraintSpace::WorldSpace;
            settings.mPoint1 = pointA;
            settings.mPoint2 = pointB;
            settings.mHingeAxis1 = settings.mHingeAxis2 = axis;
            settings.mNormalAxis1 = settings.mNormalAxis2 = normalAxis;
            if (hasLimits)
            {
                // Jolt requires min in [-pi, 0] and max in [0, pi].
                settings.mLimitsMin = JPH::Clamp(authored.limitMin, -JPH::JPH_PI, 0.0f);
                settings.mLimitsMax = JPH::Clamp(authored.limitMax, 0.0f, JPH::JPH_PI);
            }
            created = settings.Create(*bodyA, *bodyB);
            break;
        }
        case 3:
        {
            JPH::SliderConstraintSettings settings;
            settings.mSpace = JPH::EConstraintSpace::WorldSpace;
            settings.mPoint1 = pointA;
            settings.mPoint2 = pointB;
            settings.mSliderAxis1 = settings.mSliderAxis2 = axis;
            settings.mNormalAxis1 = settings.mNormalAxis2 = normalAxis;
            if (hasLimits)
            {
                settings.mLimitsMin = authored.limitMin;
                settings.mLimitsMax = authored.limitMax;
            }
            created = settings.Create(*bodyA, *bodyB);
            break;
        }
        case 4:
        {
            JPH::DistanceConstraintSettings settings;
            settings.mSpace = JPH::EConstraintSpace::WorldSpace;
            settings.mPoint1 = pointA;
            settings.mPoint2 = pointB;
            if (hasLimits)
            {
                settings.mMinDistance = authored.limitMin;
                settings.mMaxDistance = authored.limitMax;
            }
            // else left at -1/-1, which tells Jolt to keep the current separation
            created = settings.Create(*bodyA, *bodyB);
            break;
        }
        default:
        {
            uint constraintType = authored.constraintType;
            IOs::Log("Physics: entity {} has unknown Constraint.constraintType {}, no constraint created", entityId, constraintType);
            return nullptr;
        }
        }

        if (created == nullptr)
        {
            IOs::Log("Physics: entity {} constraint creation failed", entityId);
            return nullptr;
        }

        physicsSystem.AddConstraint(created);
        pendingConstraintWarned.erase(entityId);
        return created;
    }

    void SyncConstraints(World* world)
    {
        ZoneScopedN("PhysicsSyncConstraints");

        World::EntityList queryResult = world->Query(Components::Constraint::mask, 0, true);
        for (uint i = 0; i < (uint)queryResult.size(); i++)
        {
            World::Entity ent = queryResult[i];

            auto record = constraints.find(ent.id);
            bool constraintDirty = ent.Has<Components::State>() && (ent.Get<Components::State>().flags & Components::State::Flags::constraintDirty);

            if (record != constraints.end() && (record->second.rev != ent.rev || constraintDirty))
            {
                DestroyConstraintRecord(record);
                constraints.erase(record);
                record = constraints.end();
            }
            if (record != constraints.end())
            {
                record->second.seenFrame = syncFrame;
                if (constraintDirty)
                    ent.Get<Components::State>().flags.Unset(Components::State::Flags::constraintDirty);
                continue;
            }

            auto bodyA = bodies.find(ent.id);
            if (bodyA == bodies.end() || bodyA->second.rev != ent.rev)
                continue;

            auto& authored = ent.Get<Components::Constraint>();
            World::Entity target = World::Entity(authored.target);
            bool anchoredToWorld = target.id == entityInvalid.id || !target.IsValid();

            JPH::BodyID idB;
            if (!anchoredToWorld)
            {
                auto bodyB = bodies.find(target.id);
                if (bodyB == bodies.end() || bodyB->second.rev != target.rev)
                {
                    uint entityId = ent.id;
                    if (pendingConstraintWarned.insert(entityId).second)
                        IOs::Log("Physics: entity {} constraint is waiting on its target's body, retrying", entityId);
                    continue;
                }
                idB = bodyB->second.bodyID;
            }

            bool retry = false;
            JPH::Ref<JPH::Constraint> created = BuildConstraint(ent, bodyA->second.bodyID, idB, anchoredToWorld, retry);
            if (created == nullptr)
            {
                if (!retry && ent.Has<Components::State>())
                    ent.Get<Components::State>().flags.Unset(Components::State::Flags::constraintDirty);
                continue;
            }

            constraints[ent.id] = { created, ent.rev, syncFrame, bodyA->second.bodyID, idB };
            if (ent.Has<Components::State>())
                ent.Get<Components::State>().flags.Unset(Components::State::Flags::constraintDirty);
        }

        for (auto it = constraints.begin(); it != constraints.end();)
        {
            if (it->second.seenFrame != syncFrame)
            {
                DestroyConstraintRecord(it);
                it = constraints.erase(it);
            }
            else
            {
                ++it;
            }
        }
    }

    void Readback(World* world)
    {
        ZoneScopedN("PhysicsReadback");

        JPH::BodyIDVector active;
        physicsSystem.GetActiveBodies(JPH::EBodyType::RigidBody, active);
        if (active.empty())
            return;

        const JPH::BodyInterface& bodyInterface = physicsSystem.GetBodyInterfaceNoLock();
        for (uint i = 0; i < (uint)active.size(); i++)
        {
            World::Entity ent;
            ent.FromUInt((uint)bodyInterface.GetUserData(active[i]));
            if (ent.id >= (uint)world->entitySlots.size() || !ent.IsValid())
                continue;

            if (!ent.Has<Components::Transform>())
                continue;

            auto record = bodies.find(ent.id);
            bool tracked = record != bodies.end() && record->second.rev == ent.rev;

            // Something outside physics (gizmo, a moved ancestor, a loader) wrote this Transform
            // since we last touched it. Do NOT overwrite it with the body's stale pose: leave it
            // alone and let Sync -- which runs straight after -- push it into Jolt as a teleport.
            // Writing first is what made a gizmo drag snap back, because absorbing the version below
            // then hid the edit from Sync's teleport check entirely.
            if (tracked && ComputeTransformVersion(ent) != record->second.transformVersion)
                continue;

            JPH::RVec3 position;
            JPH::Quat rotation;
            bodyInterface.GetPositionAndRotation(active[i], position, rotation);

            PhysicsSetWorldPose(ent,
                float3((float)position.GetX(), (float)position.GetY(), (float)position.GetZ()),
                quaternion(rotation.GetX(), rotation.GetY(), rotation.GetZ(), rotation.GetW()));

            // Absorb the version bump we just caused, so Sync sees only outside changes. Without
            // this every simulated body would teleport itself back to where it already is, forever.
            if (tracked)
                record->second.transformVersion = ComputeTransformVersion(ent);
        }
    }

    void Sync(World* world)
    {
        ZoneScopedN("PhysicsSync");

        JPH::BodyInterface& bodyInterface = physicsSystem.GetBodyInterface();
        syncFrame++;

        PropagateChildColliderDirty(world);

        World::EntityList queryResult = world->Query(Components::RigidBody::mask | Components::CollisionShape::mask, 0, true);
        for (uint i = 0; i < (uint)queryResult.size(); i++)
        {
            World::Entity ent = queryResult[i];

            auto record = bodies.find(ent.id);
            if (record != bodies.end() && (record->second.rev != ent.rev || (uint)bodyInterface.GetUserData(record->second.bodyID) != ent.ToUInt()))
            {
                // The entity id was recycled by a different entity while our record survived (a
                // release only frees the slot at DeferredRelease, so the sweep below sees it a frame
                // late). Kill the orphaned body now -- otherwise CreateBody overwrites the record
                // below and the old Jolt body leaks for the rest of the session.
                DestroyBody(bodyInterface, record->second.bodyID);
                bodies.erase(record);
                record = bodies.end();
            }

            bool physicsDirty = ent.Has<Components::State>() && (ent.Get<Components::State>().flags & Components::State::Flags::physicsDirty);

            if (record != bodies.end())
            {
                record->second.seenFrame = syncFrame;
                if (physicsDirty)
                {
                    if (bodyInterface.GetMotionType(record->second.bodyID) != PhysicsMotionType(ent.Get<Components::RigidBody>()))
                    {
                        DestroyBody(bodyInterface, record->second.bodyID);
                        bodies.erase(record);
                        ent.Get<Components::State>().flags.Unset(Components::State::Flags::physicsDirty);
                        CreateBody(ent, bodyInterface);
                        continue;
                    }
                    if (!ApplyBodyProperties(ent, record->second.bodyID, bodyInterface))
                        ent.Get<Components::State>().flags.Unset(Components::State::Flags::physicsDirty);
                }
                // Anything that moved the entity from outside physics (gizmo, a moved ancestor,
                // a loader) shows up as a version change. Readback refreshes this cache after each
                // write, so a body's own simulated motion never looks like a teleport here.
                uint transformVersion = ComputeTransformVersion(ent);
                if (transformVersion != record->second.transformVersion && ent.Has<Components::Transform>())
                {
                    float3 position;
                    quaternion rotation;
                    float3 worldScale;
                    PhysicsGetWorldPose(ent, position, rotation, worldScale);

                    // A Transform edit that changed the world SCALE (this entity's or any
                    // ancestor's) needs the shape rebuilt -- Jolt shapes are immutable and carry
                    // their own scale, so there is nothing to update in place.
                    bool scaleChanged = false;
                    for (uint axis = 0; axis < 3; axis++)
                        scaleChanged |= fabsf(worldScale[axis] - record->second.worldScale[axis]) > 1.0e-4f;
                    if (scaleChanged && ent.Has<Components::CollisionShape>())
                    {
                        uint entityId = ent.id;
                        JPH::EMotionType motionType = PhysicsMotionType(ent.Get<Components::RigidBody>());
                        bool ignoredRetry = false;
                        JPH::ShapeRefC shape = BuildBodyShape(ent, motionType, worldScale, ignoredRetry);
                        if (shape != nullptr)
                        {
                            bodyInterface.SetShape(record->second.bodyID, shape, true, motionType == JPH::EMotionType::Static ? JPH::EActivation::DontActivate : JPH::EActivation::Activate);
                            record->second.worldScale[0] = worldScale[0];
                            record->second.worldScale[1] = worldScale[1];
                            record->second.worldScale[2] = worldScale[2];
                        }
                    }

                    bodyInterface.SetPositionAndRotation(record->second.bodyID,
                        JPH::RVec3(position[0], position[1], position[2]),
                        ToJoltRotation(rotation),
                        bodyInterface.GetMotionType(record->second.bodyID) == JPH::EMotionType::Static ? JPH::EActivation::DontActivate : JPH::EActivation::Activate);
                    record->second.transformVersion = transformVersion;
                }
                continue;
            }

            auto failed = failedBodies.find(ent.id);
            bool alreadyFailed = failed != failedBodies.end() && failed->second == ent.rev;
            if (!alreadyFailed || physicsDirty)
            {
                if (physicsDirty)
                    ent.Get<Components::State>().flags.Unset(Components::State::Flags::physicsDirty);
                CreateBody(ent, bodyInterface);
            }
        }

        // Anything the query no longer returns is gone (released, or its RigidBody was removed).
        // Runs before DeferredRelease, so the Jolt body dies before the entity slot is recycled.
        for (auto it = bodies.begin(); it != bodies.end();)
        {
            if (it->second.seenFrame != syncFrame)
            {
                DestroyBody(bodyInterface, it->second.bodyID);
                it = bodies.erase(it);
            }
            else
            {
                ++it;
            }
        }
    }

    // Returns true when the shape could not be rebuilt yet (a mesh still loading): the caller keeps
    // physicsDirty so it is tried again next frame instead of keeping the stale shape forever.
    bool ApplyBodyProperties(World::Entity ent, JPH::BodyID bodyID, JPH::BodyInterface& bodyInterface)
    {
        bool shapeRetry = false;
        if (bodyID.IsInvalid() || !ent.Has<Components::RigidBody>())
            return shapeRetry;
        auto& rigidBody = ent.Get<Components::RigidBody>();

        JPH::EMotionType motionType = PhysicsMotionType(rigidBody);

        if (ent.Has<Components::CollisionShape>())
        {
            float3 worldScale = float3(1, 1, 1);
            if (ent.Has<Components::Transform>())
            {
                float3 ignoredPosition;
                quaternion ignoredRotation;
                PhysicsGetWorldPose(ent, ignoredPosition, ignoredRotation, worldScale);
            }
            JPH::ShapeRefC shape = BuildBodyShape(ent, motionType, worldScale, shapeRetry);
            if (shape != nullptr && shape != bodyInterface.GetShape(bodyID))
            {
                bodyInterface.SetShape(bodyID, shape, true, motionType == JPH::EMotionType::Static ? JPH::EActivation::DontActivate : JPH::EActivation::Activate);
                auto record = bodies.find(ent.id);
                if (record != bodies.end())
                    store(worldScale, record->second.worldScale);
            }
        }

        if (PHYSICS_VALID_NONNEG(rigidBody.friction))
            bodyInterface.SetFriction(bodyID, rigidBody.friction);
        if (PHYSICS_VALID_NONNEG(rigidBody.restitution))
            bodyInterface.SetRestitution(bodyID, rigidBody.restitution);
        if (PHYSICS_VALID(rigidBody.gravityFactor))
            bodyInterface.SetGravityFactor(bodyID, rigidBody.gravityFactor);

        // Damping, mass and the sensor flag have no BodyInterface setters, so go through the body.
        JPH::BodyLockWrite lock(physicsSystem.GetBodyLockInterface(), bodyID);
        if (!lock.Succeeded())
            return shapeRetry;
        JPH::Body& body = lock.GetBody();
        body.SetIsSensor(rigidBody.isSensor != 0);

        JPH::MotionProperties* motionProperties = body.GetMotionPropertiesUnchecked();
        if (motionProperties == nullptr)
            return shapeRetry;
        if (PHYSICS_VALID_NONNEG(rigidBody.linearDamping))
            motionProperties->SetLinearDamping(rigidBody.linearDamping);
        if (PHYSICS_VALID_NONNEG(rigidBody.angularDamping))
            motionProperties->SetAngularDamping(rigidBody.angularDamping);
        if (motionType == JPH::EMotionType::Dynamic && PHYSICS_VALID_POSITIVE(rigidBody.mass))
        {
            JPH::MassProperties massProperties = body.GetShape()->GetMassProperties();
            massProperties.ScaleToMass(rigidBody.mass);
            motionProperties->SetMassProperties(motionProperties->GetAllowedDOFs(), massProperties);
        }
        return shapeRetry;
    }

    JPH::ShapeRefC BuildShape(World::Entity ent, Components::CollisionShape collisionShape, JPH::EMotionType motionType, uint entityId, float3 worldScale, bool& outRetry)
    {
        outRetry = false;
        for (uint axis = 0; axis < 3; axis++)
        {
            if (!PHYSICS_VALID_POSITIVE(collisionShape.halfExtent[axis]))
                collisionShape.halfExtent[axis] = 0.5f;
        }
        float smallest = min(min(collisionShape.halfExtent[0], collisionShape.halfExtent[1]), collisionShape.halfExtent[2]);
        float convexRadius = collisionShape.convexRadius;
        if (!PHYSICS_VALID_NONNEG(convexRadius))
            convexRadius = 0.0f;
        if (convexRadius > smallest * 0.5f)
            convexRadius = smallest * 0.5f;

        // halfExtent means: 
        // Box = half size per axis. 
        // Sphere = .x radius. 
        // Capsule/Cylinder = .x radius, .y half height of the CYLINDRICAL section (Jolt's convention -- a capsule's total height is 2 * (halfExtent.y + halfExtent.x)).
        JPH::ShapeRefC shape;
        JPH::ShapeSettings::ShapeResult shapeResult;
        // An RC buggy builds its own compound, already placed in the entity frame (offset included).
        const bool chassisCompound = RCBuggyChassisShape(ent, collisionShape, convexRadius, shape);
        if (!chassisCompound)
        switch (collisionShape.shapeType)
        {
        case 0:
            shapeResult = JPH::BoxShapeSettings(JPH::Vec3(collisionShape.halfExtent[0], collisionShape.halfExtent[1], collisionShape.halfExtent[2]), convexRadius).Create();
            break;
        case 1:
            shapeResult = JPH::SphereShapeSettings(collisionShape.halfExtent[0]).Create();
            break;
        case 2:
            shapeResult = JPH::CapsuleShapeSettings(collisionShape.halfExtent[1], collisionShape.halfExtent[0]).Create();
            break;
        case 3:
            shapeResult = JPH::CylinderShapeSettings(collisionShape.halfExtent[1], collisionShape.halfExtent[0], convexRadius > collisionShape.halfExtent[0] ? collisionShape.halfExtent[0] : convexRadius).Create();
            break;
        case 4:
        case 5:
        {
            // Convex hull is the default; a Mesh collider is the special case, and only on a static
            // body -- Jolt cannot simulate a concave triangle mesh as a moving one. Falling back to a
            // hull keeps the entity simulating instead of silently vanishing from the world.
            bool wantsConvexHull = collisionShape.shapeType == 4;
            if (!wantsConvexHull && motionType != JPH::EMotionType::Static)
            {
                IOs::Log("Physics: entity {} uses a Mesh collider on a non-static body, which Jolt does not support -- falling back to a convex hull", entityId);
                wantsConvexHull = true;
            }
            shape = GetOrCreateMeshBasedShape(collisionShape, entityId, wantsConvexHull, convexRadius, outRetry);
            if (shape == nullptr)
                return nullptr;
            break;
        }
        default:
        {
            uint shapeType = collisionShape.shapeType;
            IOs::Log("Physics: entity {} has unknown CollisionShape.shapeType {}, no shape built", entityId, shapeType);
            return nullptr;
        }
        }
        // Read the error only if not a mesh
        if (shape == nullptr)
        {
            if (shapeResult.HasError())
            {
                uint shapeType = collisionShape.shapeType;
                IOs::Log("Physics: entity {} shape type {} failed: {}", entityId, shapeType, shapeResult.GetError().c_str());
                return nullptr;
            }
            shape = shapeResult.Get();
        }

        bool hasOffset = false;
        for (uint axis = 0; axis < 3; axis++)
        {
            if (!PHYSICS_VALID(collisionShape.offset[axis]))
                collisionShape.offset[axis] = 0.0f;
            hasOffset |= collisionShape.offset[axis] != 0.0f;
        }
        if (hasOffset && !chassisCompound)
        {
            JPH::ShapeSettings::ShapeResult offsetResult = JPH::RotatedTranslatedShapeSettings(JPH::Vec3(collisionShape.offset[0], collisionShape.offset[1], collisionShape.offset[2]), JPH::Quat::sIdentity(), shape).Create();
            if (offsetResult.HasError())
            {
                IOs::Log("Physics: entity {} shape offset failed: {}", entityId, offsetResult.GetError().c_str());
                return nullptr;
            }
            shape = offsetResult.Get();
        }

        // A car is not a box of uniform density: the battery and motor sit low. Shifting the centre
        // of mass leaves the collider where it is and moves only the mass (and the inertia with it).
        if (collisionShape.overrideCenterOfMass != 0)
        {
            float com[3];
            store(collisionShape.centerOfMass, com);
            bool finite = PHYSICS_VALID(com[0]) && PHYSICS_VALID(com[1]) && PHYSICS_VALID(com[2]);
            if (finite)
            {
                JPH::Vec3 shift = JPH::Vec3(com[0], com[1], com[2]) - shape->GetCenterOfMass();
                JPH::ShapeSettings::ShapeResult comResult = JPH::OffsetCenterOfMassShapeSettings(shift, shape).Create();
                if (comResult.HasError())
                {
                    IOs::Log("Physics: entity {} centre of mass override failed: {}", entityId, comResult.GetError().c_str());
                    return nullptr;
                }
                shape = comResult.Get();
            }
        }

        bool scaled = false;
        for (uint axis = 0; axis < 3; axis++)
        {
            if (!PHYSICS_VALID(worldScale[axis]) || worldScale[axis] == 0.0f)
                worldScale[axis] = 1.0f;
            scaled |= fabsf(worldScale[axis] - 1.0f) > 1.0e-4f;
        }
        if (scaled)
        {
            // Several shapes reject non-uniform scale outright (a sphere cannot become an ellipsoid,
            // a capsule cannot be squashed on one axis). MakeScaleValid returns the closest scale
            // the shape does accept, so the collider degrades predictably instead of asserting.
            JPH::Vec3 requestedScale(worldScale[0], worldScale[1], worldScale[2]);
            JPH::Vec3 validScale = shape->MakeScaleValid(requestedScale);
            if (validScale != requestedScale)
            {
                IOs::Log("Physics: entity {} world scale ({}, {}, {}) is not supported by its shape type, using ({}, {}, {}) instead",
                    entityId, worldScale[0], worldScale[1], worldScale[2], (float)validScale.GetX(), (float)validScale.GetY(), (float)validScale.GetZ());
            }

            JPH::ShapeSettings::ShapeResult scaledResult = JPH::ScaledShapeSettings(shape, validScale).Create();
            if (scaledResult.HasError())
            {
                IOs::Log("Physics: entity {} shape scaling failed: {}", entityId, scaledResult.GetError().c_str());
                return nullptr;
            }
            shape = scaledResult.Get();
        }

        return shape;
    }

    void BuildChildrenWithoutBody()
    {
        if (childrenWithoutBodyFrame == syncFrame)
            return;
        childrenWithoutBodyFrame = syncFrame;
        for (auto& bucket : childrenWithoutBody)
            bucket.second.clear();
        World::EntityList result = World::instance->Query(Components::Parent::mask, Components::RigidBody::mask, true);
        for (uint i = 0; i < (uint)result.size(); i++)
        {
            uint parentId = result[i].Get<Components::Parent>().entity.id;
            if (parentId != entityInvalid.id)
                childrenWithoutBody[parentId].push_back(result[i].Get<Components::Entity>());
        }
    }

    // A child collider changes (property edit, preset) -> its own physicsDirty is set, but it has no
    // body for Sync to visit. Hand the flag to the body it belongs to, which rebuilds its compound.
    void PropagateChildColliderDirty(World* world)
    {
        World::EntityList result = world->Query(Components::CollisionShape::mask | Components::Parent::mask, Components::RigidBody::mask, true);
        for (uint i = 0; i < (uint)result.size(); i++)
        {
            World::Entity child = result[i];
            auto& state = child.Get<Components::State>();
            if (!(state.flags & Components::State::Flags::physicsDirty))
                continue;
            state.flags.Unset(Components::State::Flags::physicsDirty);

            World::Entity owner = child;
            for (uint depth = 0; depth < 256 && owner.Has<Components::Parent>(); depth++)
            {
                World::Entity parent = World::Entity((EntityBase)owner.Get<Components::Parent>().entity);
                if (!parent.IsValid())
                    break;
                owner = parent;
                if (owner.Has<Components::RigidBody>())
                {
                    owner.Get<Components::State>().flags |= Components::State::Flags::physicsDirty;
                    break;
                }
            }
        }
    }

    // The body's whole shape: its own CollisionShape plus every child collider below it (descendants
    // with a CollisionShape and no RigidBody, through any depth of plain nodes), as one static
    // compound. Sub-shapes are placed in the body's rotation+translation frame with their own world
    // scale baked in, so the compound itself is never scaled. Without child colliders this is exactly
    // BuildShape. outRetry = some mesh is not loaded yet: return nothing rather than a body missing parts.
    JPH::ShapeRefC BuildBodyShape(World::Entity ent, JPH::EMotionType motionType, float3 worldScale, bool& outRetry)
    {
        outRetry = false;
        Components::CollisionShape ownShape = ent.Get<Components::CollisionShape>();
        const bool ownNone = ownShape.shapeType == 6;

        std::vector<EntityBase> colliders;
        BuildChildrenWithoutBody();
        {
            std::vector<uint> stack = { ent.id };
            std::unordered_set<uint> visited;
            while (!stack.empty())
            {
                uint id = stack.back(); stack.pop_back();
                if (!visited.insert(id).second)
                    continue;
                auto it = childrenWithoutBody.find(id);
                if (it == childrenWithoutBody.end())
                    continue;
                for (auto& c : it->second)
                {
                    World::Entity child(c);
                    if (!child.IsValid())
                        continue;
                    if (child.Has<Components::CollisionShape>() && child.Get<Components::CollisionShape>().shapeType != 6)
                        colliders.push_back(c);
                    stack.push_back(c.id);
                }
            }
        }

        if (colliders.empty())
        {
            if (ownNone)
            {
                IOs::Log("Physics: entity {} has CollisionShape None and no child colliders, no shape built", (uint)ent.id);
                return nullptr;
            }
            return BuildShape(ent, ownShape, motionType, ent.id, worldScale, outRetry);
        }

        float3 rootPosition;
        quaternion rootRotation;
        float3 ignoredScale;
        PhysicsGetWorldPose(ent, rootPosition, rootRotation, ignoredScale);
        JPH::Quat inverseRootRotation = ToJoltRotation(rootRotation).Conjugated();
        JPH::Vec3 rootJ(rootPosition[0], rootPosition[1], rootPosition[2]);

        JPH::StaticCompoundShapeSettings compound;
        if (!ownNone)
        {
            Components::CollisionShape own = ownShape;
            own.overrideCenterOfMass = 0; // applied to the whole compound below
            bool retry = false;
            JPH::ShapeRefC shape = BuildShape(ent, own, motionType, ent.id, worldScale, retry);
            outRetry |= retry;
            if (shape != nullptr)
                compound.AddShape(JPH::Vec3::sZero(), JPH::Quat::sIdentity(), shape);
        }
        for (auto& c : colliders)
        {
            World::Entity child(c);
            float3 position;
            quaternion rotation;
            float3 scale;
            PhysicsGetWorldPose(child, position, rotation, scale);
            Components::CollisionShape childShape = child.Get<Components::CollisionShape>();
            childShape.overrideCenterOfMass = 0; // only the body's own override means anything
            bool retry = false;
            JPH::ShapeRefC shape = BuildShape(child, childShape, motionType, child.id, scale, retry);
            outRetry |= retry;
            if (shape == nullptr)
                continue;
            JPH::Vec3 relativePosition = inverseRootRotation * (JPH::Vec3(position[0], position[1], position[2]) - rootJ);
            if (!relativePosition.IsNaN())
                compound.AddShape(relativePosition, (inverseRootRotation * ToJoltRotation(rotation)).Normalized(), shape);
        }
        if (outRetry)
            return nullptr;
        if (compound.mSubShapes.empty())
        {
            IOs::Log("Physics: entity {} has child colliders but none of them built a shape", (uint)ent.id);
            return nullptr;
        }

        JPH::ShapeSettings::ShapeResult compoundResult = compound.Create();
        if (compoundResult.HasError())
        {
            IOs::Log("Physics: entity {} compound of child colliders failed: {}", (uint)ent.id, compoundResult.GetError().c_str());
            return nullptr;
        }
        JPH::ShapeRefC shape = compoundResult.Get();

        if (ownShape.overrideCenterOfMass != 0)
        {
            float com[3];
            store(ownShape.centerOfMass, com);
            if (PHYSICS_VALID(com[0]) && PHYSICS_VALID(com[1]) && PHYSICS_VALID(com[2]))
            {
                JPH::Vec3 shift = JPH::Vec3(com[0], com[1], com[2]) - shape->GetCenterOfMass();
                JPH::ShapeSettings::ShapeResult comResult = JPH::OffsetCenterOfMassShapeSettings(shift, shape).Create();
                if (!comResult.HasError())
                    shape = comResult.Get();
            }
        }
        return shape;
    }

    void CreateBody(World::Entity ent, JPH::BodyInterface& bodyInterface)
    {
        Components::RigidBody rigidBody = ent.Get<Components::RigidBody>();
        Components::CollisionShape collisionShape = ent.Get<Components::CollisionShape>();
        float3 position = float3(0, 0, 0);
        quaternion rotation = quaternion::identity();
        float3 scale = float3(1, 1, 1);

        seedAssert(ent.Has<Components::Transform>());
        if (ent.Has<Components::Transform>())
        {
            PhysicsGetWorldPose(ent, position, rotation, scale);
        }
        uint entityId = ent.id;
        uint entityRev = ent.rev;

        JPH::EMotionType motionType = PhysicsMotionType(rigidBody);

        bool retry = false;
        JPH::ShapeRefC shape = BuildBodyShape(ent, motionType, scale, retry);
        if (shape == nullptr && retry)
            return;

        // Failed until proven otherwise: not retried every frame, only once physicsDirty is raised.
        failedBodies[entityId] = entityRev;

        if (shape == nullptr)
            return;

        JPH::ObjectLayer objectLayer = motionType == JPH::EMotionType::Static ? PhysicsLayers::nonMoving : PhysicsLayers::moving;

        for (uint axis = 0; axis < 3; axis++)
        {
            if (!PHYSICS_VALID(position[axis]))
                position[axis] = 0.0f;
        }
        JPH::Quat jphRotation = ToJoltRotation(rotation);
        JPH::RVec3 jphPosition(position[0], position[1], position[2]);

        JPH::BodyCreationSettings settings(shape, jphPosition, jphRotation, motionType, objectLayer);
        settings.mUserData = (JPH::uint64)ent.ToUInt();
        if (PHYSICS_VALID_NONNEG(rigidBody.friction))       settings.mFriction = rigidBody.friction;
        if (PHYSICS_VALID_NONNEG(rigidBody.restitution))    settings.mRestitution = rigidBody.restitution;
        if (PHYSICS_VALID_NONNEG(rigidBody.linearDamping))  settings.mLinearDamping = rigidBody.linearDamping;
        if (PHYSICS_VALID_NONNEG(rigidBody.angularDamping)) settings.mAngularDamping = rigidBody.angularDamping;
        if (PHYSICS_VALID(rigidBody.gravityFactor))         settings.mGravityFactor = rigidBody.gravityFactor;
        settings.mAllowSleeping = rigidBody.allowSleeping != 0;
        settings.mIsSensor = rigidBody.isSensor != 0;
        if (motionType == JPH::EMotionType::Dynamic && PHYSICS_VALID_POSITIVE(rigidBody.mass))
        {
            settings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
            settings.mMassPropertiesOverride.mMass = rigidBody.mass;
        }

        JPH::Body* body = bodyInterface.CreateBody(settings);
        if (body == nullptr)
        {
            IOs::Log("Physics: entity {} body creation failed -- max body count ({}) reached", entityId, (uint)maxBodies);
            return;
        }
        bodyInterface.AddBody(body->GetID(), motionType == JPH::EMotionType::Static ? JPH::EActivation::DontActivate : JPH::EActivation::Activate);

        pendingMeshWarned.erase(entityId);
        failedBodies.erase(entityId);
        bodies[entityId] = { body->GetID(), entityRev, syncFrame, ComputeTransformVersion(ent), { scale[0], scale[1], scale[2] } };
    }
};
Physics* Physics::instance = nullptr;
