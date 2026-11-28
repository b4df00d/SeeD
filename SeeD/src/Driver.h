#pragma once

// Systems::Driver: the player's hands on one car (an RC buggy, RCBuggy.h) while playing.

namespace Systems
{
    // Arrow keys or a game controller / RC radio -> one car's throttle and steering, while playing.
    // The buggy's ESC does brake-then-reverse itself from the raw throttle, so this is a straight
    // pass-through, written every frame (zeros included: letting go of a key has to mean "off").
    //
    // One frame of latency by construction, and that is fine at 16 ms: the parallel systems run after
    // the physics sync (Engine::ScheduleWorld), so what is written here is consumed by the NEXT
    // frame's sync and step.
    struct Driver : SystemBase
    {
        static Driver* instance;

        bool wasPlaying = false;

        // Every car ResetVehicle teleported this frame (player, and later AI / network drivers going
        // through the same function). Cleared at the start of Update, read by systems that
        // runAfter Driver -- Systems::LapTimer voids the lap of a car that was reset.
        static std::vector<World::Entity> resetsThisFrame;

        // Where a reset puts a car when some system knows better than "where it stands": the lap timer
        // answers with the last gate the car validated (LapTimer.h, included after this file). Returns
        // false to fall back to the default reset below.
        static std::function<bool(World::Entity vehicle, float3& position, quaternion& rotation)> resetPose;

        static bool WasResetThisFrame(World::Entity vehicle)
        {
            for (const World::Entity& reset : resetsThisFrame)
                if (reset.id == vehicle.id && reset.rev == vehicle.rev)
                    return true;
            return false;
        }

        void On() override
        {
            instance = this;
        }

        void Off() override
        {
            instance = nullptr;
        }

        // The car under the wheel: the selected one in the editor when the selection is (part of) a
        // car, so a scene with more than one car is drivable at all. Otherwise the first car.
        static World::Entity FindVehicle(World* world)
        {
            World::Entity selected = editorState.selectedObject;
            if (selected.IsValid())
            {
                World::Entity buggy = RCBuggyChassisOf(selected);
                if (buggy.IsValid())
                    return buggy;
            }
            return RCBuggyFirst(world);
        }

        // throttle: -1..1 (the ESC brakes before it reverses), steering: -1..1, + = right
        static void SetInput(World::Entity vehicle, float throttle, float steering)
        {
            RCBuggySetInput(vehicle, throttle, steering);
        }

        // Hand the chase camera (Systems::Player, World.h) the car to sit behind, and the length to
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

        static void ResetVehicle(World::Entity vehicle)
        {
            if (!vehicle.Has<Components::Transform>())
                return;

            float3 position;
            quaternion rotation;

            // back to the last validated checkpoint / start line, when there is one
            if (resetPose && resetPose(vehicle, position, rotation))
            {
                PhysicsSetWorldPose(vehicle, position, rotation);
                if (Physics::instance != nullptr)
                    Physics::instance->StopBody(vehicle);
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

            if (Physics::instance != nullptr)
                Physics::instance->StopBody(vehicle);

            resetsThisFrame.push_back(vehicle);
        }

        void Update(World* world) override
        {
            ZoneScoped;

            resetsThisFrame.clear();

            if (!engineState.playing)
            {
                // Once, on the way out -- so a car does not drive off by itself the next time play starts.
                if (wasPlaying)
                {
                    World::Entity vehicle = FindVehicle(world);
                    if (vehicle.IsValid())
                        SetInput(vehicle, 0.0f, 0.0f);
                    wasPlaying = false;
                }
                PublishChaseTarget(World::Entity());
                return;
            }
            wasPlaying = true;

            World::Entity vehicle = FindVehicle(world);
            PublishChaseTarget(vehicle);
            if (!vehicle.IsValid())
                return;

            IOs::Keys& keys = IOs::instance->keys;
            const IOs::Controller& pad = IOs::instance->controller;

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

            float throttle = 0.0f;
            if (keys.down[VK_UP])    throttle += 1.0f;
            if (keys.down[VK_DOWN])  throttle -= 1.0f;
            float steering = 0.0f;
            if (keys.down[VK_RIGHT]) steering += 1.0f;
            if (keys.down[VK_LEFT])  steering -= 1.0f;

            // A game controller / RC radio (IOs::controller), analog. The keyboard wins on each axis
            // while one of its keys is held.
            if (pad.connected)
            {
                if (throttle == 0.0f) throttle = pad.throttle;
                if (steering == 0.0f) steering = pad.steering;
            }

            SetInput(vehicle, throttle, steering);
        }
    };
    Driver* Driver::instance = nullptr;
    std::vector<World::Entity> Driver::resetsThisFrame;
    std::function<bool(World::Entity, float3&, quaternion&)> Driver::resetPose;
}
