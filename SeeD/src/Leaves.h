#pragma once

// Dead leaves: they lie where the scene put them until a car's wake lifts them, then flutter down again.
// Too light to touch a car, they are not physics bodies: a drag toward the air's speed, gravity, and a
// ray to the ground while they move.
namespace Components
{
    struct Leaf : ComponentBase<Leaf>
    {
        float fallsFrom = 0.0f;     // m above where it lies: once settled there, it falls again from a tree. 0: it stays on the ground
    };
}

namespace RCBuggy
{
struct Leaves : SystemBase
{
    Leaves(Engine& engine, std::vector<SystemBase*> runAfter) : SystemBase(engine, SystemTypeId<Leaves>(), runAfter) {}

    void Update(World* world) override
    {
        ZoneScoped;
        if (!playing)
        {
            leaves.clear();
            return;
        }
        if (leaves.size() != world->CountQuery(Components::Leaf::mask, 0))
            Collect(world);
        float dt = std::min((float)engineTime.deltaSeconds, 0.05f);
        if (leaves.empty() || dt <= 0.0f)
            return;
        time += dt;
        Wake wake = CarWake(dt);
        for (Leaf& leaf : leaves)
        {
            float3 air = wake.At(leaf.position);
            if (!leaf.moving && leaf.fallsFrom > 0.0f && time > leaf.fallsAt)
                Drop(leaf);
            leaf.moving = leaf.moving || (float)dot(air, air) > liftSpeed * liftSpeed;
            if (leaf.moving)
                Move(leaf, air, dt);
        }
    }

private:
    static constexpr float gravity = 9.81f;
    static constexpr float fallSpeed = 1.1f;            // m/s, in still air
    static constexpr float liftSpeed = 1.6f;            // m/s of wake that picks a leaf up
    static constexpr float wakeRadius = 0.30f;          // m around the car
    static constexpr float restTime = 0.4f;             // s lying still before it is left alone
    static constexpr float above = 0.012f;              // m over the ground

    struct Leaf
    {
        World::Entity entity;
        float3 position, velocity, up, home;
        float yaw, phase, fallsFrom, fallsAt, still;
        bool moving;
    };
    std::vector<Leaf> leaves;
    float time = 0.0f;
    float3 carBefore = float3(0, 0, 0);

    // The air a car drags along: forward, upward and to the sides, strongest at the car.
    struct Wake
    {
        float3 centre, velocity;

        float3 At(float3 p) const
        {
            float3 offset = p - centre;
            float strength = expf(-(float)dot(offset, offset) / (wakeRadius * wakeRadius));
            if (strength < 0.01f)
                return float3(0, 0, 0);
            float speed = (float)length(velocity);
            float3 forward = velocity * (1.0f / std::max(speed, 1.0e-3f));
            float3 aside = offset - forward * dot(offset, forward);
            aside = aside * (1.0f / std::max((float)length(aside), 0.05f));
            return (velocity * 0.45f + (aside * 0.5f + float3(0, 0.45f, 0)) * speed) * strength;
        }
    };

    Wake CarWake(float dt)
    {
        World::Entity car = world.GetSystem<Driver>().FindVehicle(&world);
        if (!car.IsValid())
            return { float3(0, -1000, 0), float3(0, 0, 0) };
        float3 position;
        quaternion rotation;
        PhysicsGetWorldPose(car, position, rotation);
        float3 velocity = (position - carBefore) * (1.0f / dt);
        carBefore = position;
        if ((float)length(velocity) > 40.0f)            // reset, not driven
            velocity = float3(0, 0, 0);
        return { position, velocity };
    }

    void Collect(World* world)
    {
        leaves.clear();
        World::EntityList entities = world->Query(Components::Leaf::mask | Components::Transform::mask);
        for (uint i = 0; i < (uint)entities.size(); i++)
        {
            World::Entity entity = entities[i];
            float4x4 m = ComputeWorldMatrix(entity);
            Leaf leaf = {};
            leaf.entity = entity;
            leaf.position = leaf.home = m[3].xyz;
            leaf.up = normalize(m[1].xyz);
            leaf.yaw = atan2f((float)m[2].x, (float)m[2].z);
            leaf.phase = (float)i * 2.4f;
            leaf.fallsFrom = entity.Get<Components::Leaf>().fallsFrom;
            leaf.fallsAt = time + fmodf((float)i * 0.618f, 1.0f) * 12.0f;
            leaves.push_back(leaf);
        }
    }

    void Drop(Leaf& leaf)
    {
        leaf.position = leaf.home + float3(0, leaf.fallsFrom, 0);
        leaf.velocity = float3(0, 0, 0);
        leaf.fallsAt = time + leaf.fallsFrom / fallSpeed + 6.0f + fmodf(leaf.phase, 5.0f);
        leaf.still = 0.0f;
        leaf.moving = true;
    }

    void Move(Leaf& leaf, float3 air, float dt)
    {
        float swing = time * 5.0f + leaf.phase;         // it slides from side to side as it falls
        air = air + float3(sinf(swing) * 0.5f, 0, cosf(swing * 0.83f) * 0.5f);
        float drag = 1.0f - expf(-gravity / fallSpeed * dt);
        leaf.velocity = leaf.velocity + (air - float3(0, fallSpeed, 0) - leaf.velocity) * drag;
        leaf.position = leaf.position + leaf.velocity * dt;

        float3 normal;
        float ground;
        bool down = Ground(leaf.position, ground, normal) && (float)leaf.position.y < ground + above;
        float3 lean = float3(sinf(swing), 1.0f, cosf(swing * 1.3f));
        if (down)
        {
            leaf.position.y = ground + above;
            leaf.velocity = leaf.velocity * expf(-9.0f * dt);
            leaf.velocity.y = 0.0f;
            lean = normal;
        }
        else
            leaf.yaw += (3.0f + fmodf(leaf.phase, 4.0f)) * dt;
        leaf.up = normalize(leaf.up + (lean - leaf.up) * std::min(12.0f * dt, 1.0f));
        leaf.still = down && (float)length(leaf.velocity) < 0.25f ? leaf.still + dt : 0.0f;
        leaf.moving = leaf.still < restTime;

        float3 x = normalize(cross(leaf.up, float3(sinf(leaf.yaw), 0, cosf(leaf.yaw))));
        float3 z = cross(x, leaf.up);
        PhysicsSetWorldPose(leaf.entity, leaf.position, MatrixToQuaternion(float3x3(
            (float)x.x, (float)x.y, (float)x.z,
            (float)leaf.up.x, (float)leaf.up.y, (float)leaf.up.z,
            (float)z.x, (float)z.y, (float)z.z)));
    }

    // What does not move, under a point.
    static bool Ground(float3 p, float& height, float3& normal)
    {
        static constexpr float from = 0.25f, reach = 1.5f;
        const JPH::PhysicsSystem& physics = world.GetSystem<Physics>().physicsSystem;
        JPH::RRayCast ray(JPH::RVec3((float)p.x, (float)p.y + from, (float)p.z), JPH::Vec3(0, -reach, 0));
        JPH::RayCastResult hit;
        if (!physics.GetNarrowPhaseQueryNoLock().CastRay(ray, hit, JPH::SpecifiedBroadPhaseLayerFilter(PhysicsBroadPhaseLayers::nonMoving)))
            return false;
        JPH::RVec3 point = ray.GetPointOnRay(hit.mFraction);
        const JPH::Body* body = physics.GetBodyLockInterfaceNoLock().TryGetBody(hit.mBodyID);
        JPH::Vec3 n = body != nullptr ? body->GetWorldSpaceSurfaceNormal(hit.mSubShapeID2, point) : JPH::Vec3::sAxisY();
        height = (float)point.GetY();
        normal = float3(n.GetX(), std::max(n.GetY(), 0.2f), n.GetZ());
        return true;
    }
};
}
