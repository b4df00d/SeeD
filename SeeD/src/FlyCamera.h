#pragma once

namespace Systems
{
    // The camera, flown freely: WASD (ZQSD) along its axes, Space / Shift up and down, the wheel
    // scales the speed, left drag turns it. It makes the camera entity, transient (never written to a
    // .seed) and named so the hierarchy lists it. The project saves its pose (Project.h).
    struct FlyCamera : SystemBase
    {
        World::Entity camera;
        float sensibility = 1.0f;
        float sensibilityLook = 0.003f;
        // Where the camera starts (Project::SetupCamera), and whether there is one: without, the
        // scene's own camera is used.
        float3 position = float3(0, 1, -2);
        quaternion rotation = quaternion::identity();
        bool enabled = true;
        // This frame's move along the camera's right / up / forward, for whoever drives the camera
        // after it (RCBuggy::Player's on-board mount).
        float3 move = float3(0);

        FlyCamera(Engine& engine, std::vector<SystemBase*> runAfter) : SystemBase(engine, SystemTypeId<FlyCamera>(), runAfter) {}

        void On() override
        {
            if (!enabled)
                return;
            auto& cam = camera.Make(Components::Transform::mask | Components::WorldMatrix::mask | Components::Camera::mask, "Camera").Get<Components::Camera>();
            cam.fovY = 90;
            cam.nearClip = 0.02;
            cam.farClip = 8000.0f;
            cam.proj = float4x4(0.0f);   // no previous projection yet
            auto& trans = camera.Get<Components::Transform>();
            trans.position = position;
            trans.rotation = rotation;
            trans.scale = 1;
            camera.Get<Components::State>().flags |= Components::State::Flags::transient;
        }

        // Clear released the camera with everything else: make a new one
        void OnWorldCleared() override { On(); }

        // A vector given in the frame of the axes right / up / forward, in their space.
        static float3 InFrame(float3 v, float3 right, float3 up, float3 forward)
        {
            return right * (float)v.x + up * (float)v.y + forward * (float)v.z;
        }

        float3 Move()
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

        void Update(World*) override
        {
            ZoneScoped;

            // The camera is listed in the hierarchy, so it can be deleted from there.
            if (!camera.IsValid() || !camera.Has<Components::Transform>())
                return;

            auto& trans = camera.Get<Components::Transform>();
            float4x4 matrix = Matrix(trans.position, trans.rotation, trans.scale);
            move = Move();
            trans.position = trans.position + InFrame(move, matrix[0].xyz, matrix[1].xyz, matrix[2].xyz);
            matrix = Matrix(trans.position, trans.rotation, trans.scale);
            if (ios.mouse.mouseButtonLeft)
            {
                trans.rotation = mul(quaternion::rotation_axis(float3(matrix[0].xyz), (float)ios.mouse.mouseDelta.y * sensibilityLook), trans.rotation);
                matrix = Matrix(trans.position, trans.rotation, trans.scale);
                trans.rotation = mul(quaternion::rotation_axis(float3(matrix[1].xyz), (float)ios.mouse.mouseDelta.x * sensibilityLook), trans.rotation);
                matrix = Matrix(trans.position, trans.rotation, trans.scale);
            }

            // keep the camera level: right stays horizontal
            float3 right = matrix[0].xyz;
            right.y = 0;
            right = normalize(right);
            float3 up = cross(matrix[2].xyz, right);
            matrix[0].xyz = right;
            matrix[1].xyz = up;
            trans.rotation = MatrixToQuaternion(float3x3(matrix));
        }
    };
}
