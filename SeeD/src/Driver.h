#pragma once

// RCBuggy::Driver: the player's hands on one car (an RC buggy, RCBuggy.h) while playing.

namespace RCBuggy
{
    // What RCBuggy::Driver (Driver.h) hands to RCBuggy::Player's chase camera. It is the only state
    // that crosses between two ECS systems, and World::Schedule emplaces them as independent tasks with
    // no edges between them -- they run in parallel, in no defined order -- so it is atomic. Reading a
    // value one frame old is fine here: it only ever names WHICH car to follow, never where it is. The
    // car's pose is read from its Transform, which the physics sync wrote before Driver and Player run
    // (both runAfter it, WinMain).
    static constexpr uint chaseCameraNoTarget = 0xFFFFFFFFu;   // entityInvalid, packed as ToUInt packs it
    struct ChaseCameraTarget
    {
        std::atomic<uint> entity{ chaseCameraNoTarget };
        std::atomic<float> scale{ 1.0f };   // chassis half length; the rig's distances are multiples of it
    };
    static ChaseCameraTarget chaseCameraTarget;

    // Arrow keys or a game controller / RC radio -> one car's throttle and steering, while playing.
    // The buggy's ESC does brake-then-reverse itself from the raw throttle, so this is a straight
    // pass-through, written every frame (zeros included: letting go of a key has to mean "off").
    //
    // One frame of latency by construction, and that is fine at 16 ms: the parallel systems run after
    // the physics sync (Engine::ScheduleWorld), so what is written here is consumed by the NEXT
    // frame's sync and step.
    struct Driver : SystemBase
    {
        Driver(Engine& engine, std::vector<SystemBase*> runAfter) : SystemBase(engine, SystemTypeId<Driver>(), runAfter) {}

        bool wasPlaying = false;

        bool keyboardDrive = true;      // off: the arrow keys do nothing, only the controller drives (R still resets)
        // The arrow keys ramp each axis toward -1, 0 or 1 instead of jumping: seconds from 0 to full,
        // the same back to 0. 0 is instant. Set by the player's options (GameOptions.h).
        float keyThrottleRampTime = 0.25f;
        float keySteeringRampTime = 0.15f;
        float keyThrottle = 0.0f;
        float keySteering = 0.0f;

        // Every car ResetVehicle teleported this frame (player, and later AI / network drivers going
        // through the same function). Cleared at the start of Update, read by systems that
        // runAfter Driver -- RCBuggy::LapTimer voids the lap of a car that was reset.
        std::vector<World::Entity> resetsThisFrame;

        // Where a reset puts a car when some system knows better than "where it stands": the lap timer
        // answers with the last gate the car validated (LapTimer.h, included after this file). Returns
        // false to fall back to the default reset below.
        std::function<bool(World::Entity vehicle, bool toGate, float3& position, quaternion& rotation)> resetPose;

        // A scripted driver (the RC test bench, RCTestBench.h, or an AI, AIDriver.h) takes the car while it returns true:
        // it sets the inputs itself, and the player's keys, pad and resets are ignored.
        std::function<bool(World::Entity vehicle, float dt)> autopilot;

        bool WasResetThisFrame(World::Entity vehicle)
        {
            for (const World::Entity& reset : resetsThisFrame)
                if (reset.id == vehicle.id && reset.rev == vehicle.rev)
                    return true;
            return false;
        }

        void On() override
        {
        }

        void Off() override
        {
        }

        // The car to drive: the one the editor last selected (it sets `vehicle`), while that is still a
        // car; otherwise the first car in the world.
        World::Entity vehicle;

        World::Entity FindVehicle(World* world)
        {
            if (vehicle.IsValid() && RCBuggyChassisOf(vehicle).IsValid())
                return vehicle;
            return RCBuggyFirst(world);
        }

        // throttle: -1..1 (the ESC brakes before it reverses), steering: -1..1, + = right
        static void SetInput(World::Entity vehicle, float throttle, float steering)
        {
            RCBuggySetInput(vehicle, throttle, steering);
        }

        // Hand the chase camera (RCBuggy::Player, Player.h) the car to sit behind, and the length to
        // size its rig by -- the same rig numbers then frame cars of any size.
        // Cleared whenever there is nothing to drive, which is what gives the free camera back.
        static void PublishChaseTarget(World::Entity vehicle)
        {
            if (!vehicle.IsValid())
            {
                chaseCameraTarget.entity.store(chaseCameraNoTarget, std::memory_order_relaxed);
                return;
            }

            float halfLength = 1.0f;
            if (vehicle.Has<Components::CollisionShape>())
            {
                float authored = (float)vehicle.Get<Components::CollisionShape>().halfExtent[2];
                if (authored > 1.0e-3f)     // also rejects a NaN out of a half-authored shape
                    halfLength = authored;
            }
            // Scale first: a camera that reads the new car with the old scale for one frame is
            // better than one that reads the old car with the new scale and jumps.
            chaseCameraTarget.scale.store(halfLength, std::memory_order_relaxed);
            chaseCameraTarget.entity.store(vehicle.ToUInt(), std::memory_order_relaxed);
        }

        // R: set the car back on its wheels where it stands. Yaw is kept -- you want to carry on the
        // way you were pointing -- pitch and roll go, and it lifts 0.1 m and moves 0.15 m forward so it
        // does not have to resolve its way out of the ground (or wall) it was leaning against. Zeroing the velocities is not
        // optional here: see Physics::StopBody.
        static constexpr float fallOffHeight = -1.0f;      // m; below this the car is reset automatically

        // toGate: back to the last gate even on a StartLine::resetInPlace. The AI cannot tell what it is stuck on.
        void ResetVehicle(World::Entity vehicle, bool toGate = false)
        {
            if (!vehicle.Has<Components::Transform>())
                return;

            float3 position;
            quaternion rotation;

            // back to the last validated checkpoint / start line, when there is one
            if (resetPose && resetPose(vehicle, toGate, position, rotation))
            {
                PhysicsSetWorldPose(vehicle, position, rotation);
                world.GetSystem<Physics>().StopBody(vehicle);
                resetsThisFrame.push_back(vehicle);
                return;
            }

            PhysicsGetWorldPose(vehicle, position, rotation);

            float4x4 matrix = float4x4(normalize(rotation));
            float3 flat = float3((float)matrix[2].x, 0.0f, (float)matrix[2].z);
            float flatLength = (float)length(flat);
            // Standing exactly on its nose or its tail: no yaw survives the flattening, so face +Z.
            float3 forward = flatLength > 1.0e-4f ? flat * (1.0f / flatLength) : float3(0, 0, 1);
            float3 right = cross(float3(0, 1, 0), forward);   // left-handed, as everywhere else here

            float4x4 upright = float4x4(
                (float)right.x, (float)right.y, (float)right.z, 0,
                0, 1, 0, 0,
                (float)forward.x, (float)forward.y, (float)forward.z, 0,
                0, 0, 0, 1);

            // Fell off the world: back to the spawn point instead of righting it down there.
            // Otherwise also 0.15 m along the flattened heading, to clear whatever it was stuck on.
            static constexpr float resetForward = 0.15f;   // m
            float3 target = (float)position.y < fallOffHeight ? float3(0, 0, 1) : position + float3(0, 0.1f, 0) + forward * resetForward;

            // Goes through the Transform, so Physics::Sync picks it up as an outside edit next frame
            // and teleports the body -- the one supported way of moving something under simulation.
            PhysicsSetWorldPose(vehicle, target, MatrixToQuaternion(float3x3(upright)));

            world.GetSystem<Physics>().StopBody(vehicle);

            resetsThisFrame.push_back(vehicle);
        }

        void Update(World* world) override
        {
            ZoneScoped;

            resetsThisFrame.clear();

            if (!playing)
            {
                // Once, on the way out -- so a car does not drive off by itself the next time play starts.
                if (wasPlaying)
                {
                    World::Entity vehicle = FindVehicle(world);
                    if (vehicle.IsValid())
                        SetInput(vehicle, 0.0f, 0.0f);
                    wasPlaying = false;
                }
                keyThrottle = 0.0f;
                keySteering = 0.0f;
                PublishChaseTarget(World::Entity());
                return;
            }
            wasPlaying = true;

            World::Entity vehicle = FindVehicle(world);
            PublishChaseTarget(vehicle);
            if (!vehicle.IsValid())
                return;
            if (autopilot && autopilot(vehicle, engineTime.deltaSeconds))
                return;

            IOs::Keys& keys = ios.keys;
            const IOs::Controller& pad = ios.controller;

            bool fellOff = false;
            if (vehicle.Has<Components::Transform>())
            {
                float3 position;
                quaternion rotation;
                PhysicsGetWorldPose(vehicle, position, rotation);
                fellOff = (float)position.y < fallOffHeight;
            }
            if (keys.pressed[VK_R] || pad.reset || fellOff)
                ResetVehicle(vehicle);

            float dt = engineTime.deltaSeconds;
            keyThrottle = Ramp(keyThrottle, keyboardDrive ? KeyAxis(keys, VK_DOWN, VK_UP) : 0.0f, keyThrottleRampTime, dt);
            keySteering = Ramp(keySteering, keyboardDrive ? KeyAxis(keys, VK_LEFT, VK_RIGHT) : 0.0f, keySteeringRampTime, dt);
            float throttle = keyThrottle;
            float steering = keySteering;

            // A game controller / RC radio (IOs::controller), analog. The keyboard wins on each axis
            // while one of its keys is held.
            if (pad.connected)
            {
                if (throttle == 0.0f) throttle = pad.throttle;
                if (steering == 0.0f) steering = pad.steering;
            }

            SetInput(vehicle, throttle, steering);
        }

        static float KeyAxis(const IOs::Keys& keys, int negative, int positive)
        {
            return (keys.down[positive] ? 1.0f : 0.0f) - (keys.down[negative] ? 1.0f : 0.0f);
        }

        static float Ramp(float value, float target, float rampTime, float dt)
        {
            if (rampTime <= 0.0f)
                return target;
            float step = dt / rampTime;
            return std::clamp(target, value - step, value + step);
        }
    };
}
