#pragma once

// The RC game's camera: while playing it takes the fly camera (FlyCamera.h) over to chase the car
// RCBuggy::Driver publishes (Components::FollowCamera), or to orbit it for the car picker. With
// nothing to chase it leaves the camera alone, so the fly camera's keys and mouse move it. Runs after
// FlyCamera: targetOnly and on board build on what it moved this frame.

namespace Components
{
    // Chase rig, on a camera entity. While playing, RCBuggy::Player (below) drives the camera
    // from it toward the car RCBuggy::Driver is steering; without one -- or with nothing to drive --
    // the camera is the fly camera (FlyCamera.h). Removing the component is how you turn following off.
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
        float distance = 3.8f;      // behind the car, in chassis half lengths @drag(0.05, 0.5, 20) @enableIf(mode!=1)
        float height = 2.5f;        // above it, in chassis half lengths @drag(0.05, -2, 20) @enableIf(mode!=1)
        float lookAtHeight = 1.25f; // where on the car the rig aims, above its origin, in chassis half lengths @drag(0.05, -2, 20) @enableIf(mode!=2)
        float smoothTime = 0.1f;   // seconds for the spring to close the gap: 0 welds the camera to the car, 0.25 is a normal chase lag @drag(0.01, 0, 2)
        // Two sets of parameters, near and far: the near ones at distanceNear and closer, the far ones
        // at distanceFar and beyond, blended between (Player::FarAmount). The distance is camera to car, in METRES (not
        // chassis multiples -- this is mostly for targetOnly, where that distance is the camera's
        // placement in the level).
        float distanceNear = 0.0f;  // camera-to-car distance where the near parameters apply @drag(0.1, 0, 10000) @format(%.1f m)
        float distanceFar = 15.0f;  // camera-to-car distance where the far parameters apply @drag(0.1, 0, 10000) @format(%.1f m)
        float distancePower = 2.0f; // how early the far parameters come in between the two distances: 1 is linear, higher is earlier, lower is later @drag(0.01, 0.25, 4)
        // Zoom: the Camera's fovY follows the distance, so the car keeps roughly its size on screen as
        // it drives away. The Camera's own fovY comes back when following stops.
        bool fovByDistance = true;  // drive the Camera's fovY from the camera-to-car distance while following
        float fovNear = 90.0f;      // vertical fov when the car is near @drag(0.25, 1, 170) @format(%.1f deg) @enableIf(fovByDistance)
        float fovFar = 30.0f;       // vertical fov when the car is far @drag(0.25, 1, 170) @format(%.1f deg) @enableIf(fovByDistance)
        // On board: the camera's position is welded to the car; its orientation follows the car's
        // through a spring, like a gimbal on the mount, and can keep the horizon level.
        float onboardSmoothTime = 0.08f; // seconds for the camera's orientation to catch up with the car's: 0 welds it @drag(0.005, 0, 1) @showIf(mode==3)
        float onboardLevel = 0.5f;       // how much of the car's roll the camera ignores: 0 rolls with the car, 1 keeps the horizon level @drag(0.01, 0, 1) @showIf(mode==3)
        // targetOnly: the aim leads the car by its velocity, and the fov opens by the angle that
        // lead takes from the camera, so a fast car still has room ahead of it on screen.
        float leadTimeNear = 0.3f;  // car near: seconds of the car's velocity the aim is put ahead of it @drag(0.01, 0, 2) @format(%.2f s) @showIf(mode==1)
        float leadZoomNear = 1.0f;  // car near: how much of the lead's angle opens the fov: 0 keeps it, 1 keeps the car about where it was on screen @drag(0.01, 0, 3) @showIf(mode==1)
        float leadSmoothTimeNear = 0.15f; // car near: seconds the car's speed is smoothed over before it moves the lead and the zoom @drag(0.01, 0, 2) @format(%.2f s) @showIf(mode==1)
        float leadTimeFar = 0.3f;  // car far: seconds of the car's velocity the aim is put ahead of it @drag(0.01, 0, 2) @format(%.2f s) @showIf(mode==1)
        float leadZoomFar = 1.0f;  // car far: how much of the lead's angle opens the fov: 0 keeps it, 1 keeps the car about where it was on screen @drag(0.01, 0, 3) @showIf(mode==1)
        float leadSmoothTimeFar = 0.15f; // car far: seconds the car's speed is smoothed over before it moves the lead and the zoom @drag(0.01, 0, 2) @format(%.2f s) @showIf(mode==1)
    };
}

namespace RCBuggy
{
    struct Player : SystemBase
    {
        Systems::FlyCamera& fly;

        // The camera's chase rig, as the project saved it: the camera entity is transient, so the .seed
        // never holds it -- the project's followCamera line does (Project::Value). Line:
        //   followCamera <present> <mode> <distance> <height> <lookAtHeight> <smoothTime>
        //                <fovByDistance> <distanceNear> <distanceFar> <fovNear> <fovFar>
        //                <onboardSmoothTime> <onboardLevel>
        //                <leadTimeNear> <leadZoomNear> <leadSmoothTimeNear>
        //                <leadTimeFar> <leadZoomFar> <leadSmoothTimeFar> <distancePower>
        // A project without the line gets the component with its defaults; present = 0 is a camera
        // whose FollowCamera was deleted in the editor.
        bool hasRig = true;
        Components::FollowCamera rig;

        Player(Engine& engine, Systems::FlyCamera& fly, std::vector<SystemBase*> runAfter)
            : SystemBase(engine, SystemTypeId<Player>(), runAfter), fly(fly)
        {
            if (const std::string* line = project.Value("followCamera"))
                ReadRig(*line);
        }

        // On the fly camera, which FlyCamera made first (it is declared before).
        void On() override
        {
            if (fly.camera.IsValid() && hasRig)
                fly.camera.Set(rig);
        }
        void OnWorldCleared() override { On(); }

        void OnProjectSave() override
        {
            if (fly.camera.IsValid())
            {
                hasRig = fly.camera.Has<Components::FollowCamera>();
                if (hasRig)
                    rig = fly.camera.Get<Components::FollowCamera>();
            }
            std::ostringstream line;
            line << (hasRig ? 1 : 0) << " " << (uint)rig.mode
                 << " " << rig.distance << " " << rig.height
                 << " " << rig.lookAtHeight << " " << rig.smoothTime
                 << " " << (rig.fovByDistance ? 1 : 0) << " " << rig.distanceNear << " " << rig.distanceFar
                 << " " << rig.fovNear << " " << rig.fovFar
                 << " " << rig.onboardSmoothTime << " " << rig.onboardLevel
                 << " " << rig.leadTimeNear << " " << rig.leadZoomNear << " " << rig.leadSmoothTimeNear
                 << " " << rig.leadTimeFar << " " << rig.leadZoomFar << " " << rig.leadSmoothTimeFar
                 << " " << rig.distancePower;
            project.SetValue("followCamera", line.str());
        }

        void ReadRig(const std::string& line)
        {
            std::istringstream ss(line);
            int present = 1;
            uint mode = 0;
            Components::FollowCamera fc;
            ss >> present >> mode >> fc.distance >> fc.height >> fc.lookAtHeight >> fc.smoothTime;
            // Zoom fields came later: a line without them keeps the defaults (read into
            // temporaries -- a failed >> would write 0 straight into the component).
            int fovByDistance = 0;
            float distanceNear, distanceFar, fovNear, fovFar;
            if (ss >> fovByDistance >> distanceNear >> distanceFar >> fovNear >> fovFar)
            {
                fc.fovByDistance = fovByDistance != 0;
                fc.distanceNear = distanceNear;
                fc.distanceFar = distanceFar;
                fc.fovNear = fovNear;
                fc.fovFar = fovFar;
            }
            float onboardSmoothTime, onboardLevel;     // later still
            if (ss >> onboardSmoothTime >> onboardLevel)
            {
                fc.onboardSmoothTime = onboardSmoothTime;
                fc.onboardLevel = onboardLevel;
            }
            float leadTime, leadZoom;                  // and later
            if (ss >> leadTime >> leadZoom)
            {
                fc.leadTimeNear = fc.leadTimeFar = leadTime;
                fc.leadZoomNear = fc.leadZoomFar = leadZoom;
            }
            float leadSmoothTime;
            if (ss >> leadSmoothTime)
                fc.leadSmoothTimeNear = fc.leadSmoothTimeFar = leadSmoothTime;
            if (ss >> leadTime >> leadZoom >> leadSmoothTime)      // a line without a far set uses the near one
            {
                fc.leadTimeFar = leadTime;
                fc.leadZoomFar = leadZoom;
                fc.leadSmoothTimeFar = leadSmoothTime;
            }
            float distancePower;
            if (ss >> distancePower)
                fc.distancePower = distancePower;
            fc.mode = mode < (uint)Components::FollowCamera::Mode::count
                ? (Components::FollowCamera::Mode)mode : Components::FollowCamera::Mode::follow;
            hasRig = present != 0;
            rig = fc;
        }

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
        // (FollowCamera::leadSmoothTimeNear / Far): the physics step and the frame do not line up, so the raw
        // difference jitters. Feeds the lead.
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

        // The car RCBuggy::Driver published, or an invalid entity.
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

        // Rows are right / up / forward, the same left-handed basis FlyCamera rebuilds, so right = up x forward and up = forward x right. forward is unit length.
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
            if (!orbit || !playing || !target.IsValid())
            {
                EndOrbit();
                return false;
            }

            auto& trans = fly.camera.Get<Components::Transform>();
            float scale = chaseCameraTarget.scale.load(std::memory_order_relaxed);
            float lookAtHeight = fly.camera.Has<Components::FollowCamera>() ? fly.camera.Get<Components::FollowCamera>().lookAtHeight : Components::FollowCamera().lookAtHeight;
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
                orbitYaw += (float)ios.mouse.mouseDelta.x * fly.sensibilityLook;
                orbitPitch += (float)ios.mouse.mouseDelta.y * fly.sensibilityLook;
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
            auto& trans = fly.camera.Get<Components::Transform>();
            if (fly.camera.Has<Components::FollowCamera>() && fly.camera.Get<Components::FollowCamera>().mode == Components::FollowCamera::Mode::targetOnly)
                trans.position = orbitSavedPosition;
            chasePosition = trans.position;
            chasePositionVelocity = float3(0);
            chaseLookAtVelocity = float3(0);
        }

        // Where the camera-to-car distance stands between FollowCamera's near (0) and far (1) sets.
        // By what is left to the far distance, to distancePower: above 1 most of the change comes early,
        // as the car shrinks on screen fastest when it leaves the camera.
        static float FarAmount(const Components::FollowCamera& follow, float3 cameraToCar)
        {
            float distance = (float)length(cameraToCar);
            float range = follow.distanceFar - follow.distanceNear;
            float t = range > 1.0e-4f ? (distance - follow.distanceNear) / range : (distance >= follow.distanceFar ? 1.0f : 0.0f);
            float left = 1.0f - (t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t));
            return 1.0f - powf(left, follow.distancePower);
        }

        static float Blend(float nearValue, float farValue, float t) { return nearValue + (farValue - nearValue) * t; }

        // Drives the camera from its FollowCamera toward the car RCBuggy::Driver published, on the
        // springs above. Returns false when there is nothing to follow (no component, not playing, no
        // car), which leaves the camera to the fly camera.
        bool UpdateChaseCamera(World* world)
        {
            if (!playing || !fly.camera.Has<Components::FollowCamera>())
            {
                chaseEntity = chaseCameraNoTarget;
                return false;
            }
            const Components::FollowCamera& follow = fly.camera.Get<Components::FollowCamera>();
            Components::FollowCamera::Mode mode = (uint)follow.mode < (uint)Components::FollowCamera::Mode::count
                ? follow.mode : Components::FollowCamera::Mode::follow;

            World::Entity target = FollowedCar(world);
            if (!target.IsValid())
            {
                chaseEntity = chaseCameraNoTarget;
                return false;
            }
            uint packed = target.ToUInt();

            auto& trans = fly.camera.Get<Components::Transform>();

            float4x4 carMatrix = ComputeWorldMatrix(target);
            float3 carPosition = carMatrix[3].xyz;
            chaseCarPosition = carPosition;
            float farAmount = FarAmount(follow, carPosition - trans.position);
            UpdateCarVelocity(carPosition, chaseEntity != packed, Blend(follow.leadSmoothTimeNear, follow.leadSmoothTimeFar, farAmount));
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
                ? carLookAt + chaseCarVelocity * Blend(follow.leadTimeNear, follow.leadTimeFar, farAmount) : carLookAt;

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
                    // The camera is wherever the fly camera (or the Transform field) put it.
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

        static float3 InFrame(float3 v, float3 right, float3 up, float3 forward) { return Systems::FlyCamera::InFrame(v, right, up, forward); }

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
            const Components::FollowCamera& follow = fly.camera.Get<Components::FollowCamera>();

            float3 mountRight, mountUp, mountForward;
            MountBasis(*mountAngles, mountRight, mountUp, mountForward);
            float3 move = fly.move * chaseCameraTarget.scale.load(std::memory_order_relaxed);
            *mountPosition = *mountPosition + InFrame(move, mountRight, mountUp, mountForward);
            if (ios.mouse.mouseButtonLeft)
            {
                const float toDegrees = 180.0f / 3.14159265f;
                float pitch = (float)mountAngles->x + (float)ios.mouse.mouseDelta.y * fly.sensibilityLook * toDegrees;
                float yaw = (float)mountAngles->y + (float)ios.mouse.mouseDelta.x * fly.sensibilityLook * toDegrees;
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

            auto& trans = fly.camera.Get<Components::Transform>();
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

        // FollowCamera::fovByDistance: fovNear at distanceNear, fovFar at distanceFar, blended by
        // FarAmount, from the camera's final position this frame (after the springs) to the car.
        // targetOnly then opens it by leadZoom times the lead's angle on each side, so the car
        // keeps its distance to the trailing edge of the screen.
        // On board the Camera's own fovY is used.
        void UpdateChaseFov(bool chasing)
        {
            auto& cam = fly.camera.Get<Components::Camera>();
            bool drive = chasing && fly.camera.Has<Components::FollowCamera>()
                      && fly.camera.Get<Components::FollowCamera>().fovByDistance
                      && fly.camera.Get<Components::FollowCamera>().mode != Components::FollowCamera::Mode::onboard;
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

            const Components::FollowCamera& follow = fly.camera.Get<Components::FollowCamera>();
            float farAmount = FarAmount(follow, chaseCarPosition - fly.camera.Get<Components::Transform>().position);
            const float toDegrees = 180.0f / 3.14159265f;
            float leadZoom = Blend(follow.leadZoomNear, follow.leadZoomFar, farAmount);
            float fov = Blend(follow.fovNear, follow.fovFar, farAmount) + 2.0f * leadZoom * chaseLeadAngle * toDegrees;
            cam.fovY = fov < 1.0f ? 1.0f : (fov > 170.0f ? 170.0f : fov);   // a 0 or 180 fov is a degenerate projection
        }

        void Update(World* world) override
        {
            ZoneScoped;

            // The camera is listed in the hierarchy, so it can be deleted from there.
            if (!fly.camera.IsValid() || !fly.camera.Has<Components::Transform>())
                return;

            bool orbited = UpdateOrbitCamera(world);
            bool chasing = !orbited && UpdateChaseCamera(world);
            if (fly.camera.Has<Components::Camera>())
                UpdateChaseFov(chasing);
        }
    };
}
