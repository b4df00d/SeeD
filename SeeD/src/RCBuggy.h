#pragma once

// 1/10 electric off-road buggy, simulated the way the real car works rather than as a scaled-down
// road car (which is all Jolt's VehicleConstraint is -- an engine with a clutch and a gearbox, a
// straight-line strut, and a tire model tuned for 1500 kg).
//
// WHAT JOLT DOES. The chassis is an ordinary dynamic Jolt body (RigidBody + CollisionShape on the
// same entity): Jolt integrates it, collides it with the track, rolls it over, lands it. Each tire
// finds the ground with a Jolt narrow-phase SPHERE cast of that tire's radius, every ~0.7 ms.
// The body's collider is a compound (RCBuggy::ChassisCompound): rounded tub, nose / tail skids,
// and the four tires as cylinders that only take the contacts the tire cast does not.
//
// WHAT THIS FILE DOES, from a Jolt step listener (so at Jolt's sub-step rate, 10x per frame):
//   * suspension: the real RC10-style linkage (RCBuggyKinematics.h) -- arm, outer pin, camber link,
//     kingpin, bellcrank -- tabulated, so camber gain, bump steer, kick-up, anti-squat, roll centre
//     and Ackermann all fall out of the hardpoints instead of being tuning knobs. Each corner's arm
//     angle is a real degree of freedom with the wheel's unsprung mass, so wheels hop and droop;
//   * shocks from the setup sheet: spring rate, oil weight, piston holes and thickness (laminar +
//     orifice flow), stroke and droop limiter, preload solved so the car sits at its ride height;
//   * anti-roll bars from wire diameter;
//   * tires: combined-slip Pacejka-style curve, load sensitivity, camber thrust, radial stiffness;
//   * drivetrain: brushless motor from its wind (17.5T, 13.5T, ...) and timing, battery sag,
//     ESC drag brake / brake / reverse, pinion + spur + transmission ratio, slipper clutch, gear
//     (oil) or ball diffs, 2WD or 4WD -- integrated implicitly, because a 40 g wheel against a tire
//     that grips is far too stiff for an explicit step;
//   * aero: body drag, wing and body downforce; wheel gyroscopic torque.
// All of it ends up as one force + torque on the chassis body per Jolt step.
//
// ENTITIES. Chassis = Transform + RigidBody (dynamic) + CollisionShape + RCBuggy + RCBuggyGeometry.
// Its CHILD entities carrying RCBuggyPart are OUTPUT: wheels, arms, caster blocks / hub carriers,
// steering blocks, camber links, steering links, shocks, driveshafts, bellcranks, rockers, pushrods. Their Transform is
// rewritten every frame as a delta from the design pose, so a mesh exported IN PLACE from the CAD /
// Blender model (same origin and axes as RCBuggyGeometry, no re-pivoting) animates correctly.
//
// UNITS. RCBuggy holds the setup sheet, in the setup sheet's own units (mm, deg, lb/in, oil wt,
// teeth, motor turns). RCBuggyGeometry holds CAD hardpoints in metres, RIGHT side only (the left is
// mirrored), in the chassis MODEL frame: +X right, +Y up, +Z forward, origin on the ground plane of
// the design pose.

#include "RCBuggyKinematics.h"


namespace Components
{
    // The setup sheet. Defaults (MakeRCBuggy) are Brady Carrico's RC10B7.1 sheet, 2026 JConcepts
    // Indoor Nationals, RC One, CRC carpet -- with the values the sheet does not give (spring rates
    // of a colour, the motor in "17.5T Expert") filled with typical numbers.
    struct RCBuggy : ComponentBase<RCBuggy>
    {
        // ---- driver, -1..1, written by RCBuggy::Driver while playing
        float throttleInput = 0.0f;         // > 0 throttle, < 0 brake, then reverse once stopped (like the ESC)
        float steeringInput = 0.0f;         // > 0 steers right
        uint  fourWheelDrive = 0;           // 0 = 2WD (B7.1), 1 = 4WD (B84.1: front + rear diff on one layshaft)

        // ---- motor + ESC + battery
        float motorTurns = 17.5f;           // wind: 21.5, 17.5, 13.5, 10.5, 8.5, 6.5 ... -> kV and resistance
        float motorTiming = 0.0f;           // deg of advance (endbell + ESC boost); 0 = blinky
        float batteryVoltage = 7.6f;        // V under load, 2S LiPo
        float batteryResistance = 0.006f;   // ohm, pack + wires + ESC
        float currentLimit = 180.0f;        // A
        float dragBrake = 0.05f;            // 0..1, braking at neutral throttle
        float brakeStrength = 0.8f;         // 0..1
        float reverseStrength = 0.5f;       // 0..1

        // ---- gearing
        uint  pinion = 32;                  // teeth
        uint  spur = 69;                    // teeth
        float transmissionRatio = 2.6f;     // spur shaft -> diff, internal to the gearbox
        float slipperTorque = 0.0f;         // N.m at the spur that the slipper holds before slipping. 0 = slipper eliminator (locked)

        // ---- differentials: 0 = gear diff (oil), 1 = ball diff, 2 = spool (locked)
        uint  rearDiffType = 0;
        float rearDiffOil = 80000.0f;       // cSt, gear diff
        uint  frontDiffType = 0;            // 4WD only
        float frontDiffOil = 10000.0f;      // cSt
        float ballDiffTorque = 0.15f;       // N.m at the wheels a ball diff holds before it slips

        // ---- front suspension (setup-sheet units)
        float rideHeightFront = 13.0f;      // mm, chassis underside to ground
        float camberFront = -2.0f;          // deg, negative = top in. Sets the camber link length
        float toeFront = -0.5f;             // deg, negative = toe out. Sets the steering link length
        float springRateFront = 3.5f;       // lb/in
        float shockOilFront = 40.0f;        // wt (x12.5 = cSt)
        uint  pistonHolesFront = 2;
        float pistonHoleFront = 1.8f;       // mm
        float shockStrokeFront = 23.0f;     // mm
        float shockLengthFront = 0.0f;      // mm eye to eye at full droop (after limiters). 0 = auto: 35% of the stroke is droop
        float antiRollBarFront = 1.0f;      // mm wire, 0 = none

        // ---- rear suspension
        float rideHeightRear = 13.0f;
        float camberRear = -2.0f;
        float springRateRear = 2.3f;
        float shockOilRear = 35.0f;
        uint  pistonHolesRear = 2;
        float pistonHoleRear = 1.9f;
        float shockStrokeRear = 29.0f;
        float shockLengthRear = 0.0f;
        float antiRollBarRear = 1.4f;

        // ---- shocks, both ends
        float shockBore = 13.0f;            // mm (Associated "big bore")
        float pistonThickness = 1.6f;       // mm

        // ---- steering
        float steeringThrow = 22.0f;        // deg of bellcrank rotation at full lock (EPA)
        float servoSpeed = 0.07f;           // s per 60 deg

        // ---- tires + track
        float tireGripFront = 1.6f;         // peak friction coefficient on this surface
        float tireGripRear = 1.8f;
        float tireRateFront = 6.0f;         // N/mm radial stiffness (insert, compound)
        float tireRateRear = 8.0f;
        float surfaceGrip = 1.0f;           // multiplies both grips: carpet 1, clay ~0.8, dusty ~0.6
        float tirePeakSlipAngle = 20.0f;    // deg where cornering force peaks. Lower = stiffer tire: more response, and static toe fights harder
        float tirePeakSlipRatio = 0.15f;    // wheelspin / lock-up ratio where drive and brake force peak

        // ---- aero + mass
        float wingAngle = 3.0f;             // deg
        float unsprungMassFront = 60.0f;    // g per corner: wheel, tire, hub, half the arm and shock
        float unsprungMassRear = 85.0f;

        // ---- tires, added later (fields go at the end: scene files migrate by name)
        float tireSlideGrip = 0.81f;        // share of the peak grip a fully sliding tire keeps (spinning, locked or sideways)
        float tireWidthFront = 21.0f;       // mm, tire width (grip, cornering stiffness, colliders; the 3D wheel is scaled to it)
        float tireWidthRear = 40.0f;        // mm
        float escPunch = 0.15f;             // s for the ESC to ramp from neutral to full throttle, 0 = instant
        float tireDiameterFront = 77.0f;    // mm, outside diameter of wheel + tire (the sim's rolling radius; the 3D wheel is scaled to it)
        float tireDiameterRear = 81.0f;     // mm
        float shockMassFront = 21.0f;       // g, each: body, shaft, spring and oil. Counted where the shock sits, for the car's inertia
        float shockMassRear = 24.0f;
        float drivetrainEfficiency = 0.93f; // share of the motor's torque that reaches the wheels: gear meshes, bearings and driveshafts lose the rest
        float rollingResistanceFront = 0.025f;  // drag of a rolling front tire, as a share of its load
        float rollingResistanceRear = 0.05f;    // drag of a rolling rear tire, as a share of its load: its pins dig into the carpet
    };

    // CAD hardpoints, metres, right side, chassis model frame (see the top of this file). Defaults
    // were measured off a Team Associated B5M model (BuggyRef.blend) -- an older car, same layout.
    struct RCBuggyGeometry : ComponentBase<RCBuggyGeometry>
    {
        float  chassisBottom = 0.0223f;     // Y of the chassis plate underside in the design pose
        float  wheelRadiusFront = 0.0425f;
        float  wheelWidthFront = 0.0325f;
        float  wheelRadiusRear = 0.0434f;
        float  wheelWidthRear = 0.0517f;

        float3 frontLowerInner;             // on the inner hinge pin axis
        float3 frontLowerAxis;              // hinge pin direction (kick-up)
        float3 frontLowerOuter;             // on the outer hinge pin axis
        float3 frontUpperInner;             // camber link ball, tower side
        float3 frontUpperOuter;             // camber link ball, caster block side
        float3 frontKingpinTop;
        float3 frontKingpinBottom;
        float3 frontTieInner;               // steering link ball on the bellcrank
        float3 frontTieOuter;               // steering link ball on the steering block
        float3 frontBellcrankPivot;
        float3 frontBellcrankAxis;
        float3 frontWheelCenter;
        float3 frontAxle;                   // pointing outward
        float3 frontShockTop;
        float3 frontShockBottom;

        float3 rearLowerInner;
        float3 rearLowerAxis;               // its sideways lean is the rear toe-in, its tilt the anti-squat
        float3 rearLowerOuter;
        float3 rearUpperInner;
        float3 rearUpperOuter;
        float3 rearWheelCenter;
        float3 rearAxle;
        float3 rearShockTop;
        float3 rearShockBottom;
        float3 driveshaftInner;             // gearbox / diff output, right side (front ones mirrored to +Z in 4WD)

        // Chassis collider layout (RC Setup > Collision editor), model frame, metres. The tub (the
        // metal chassis) is the CollisionShape box. 0 = auto: the skids are derived from the tub and its rounding
        // is at least 15 mm (RCBuggy::ResolveColliderLayout); the editor's first edit writes
        // everything out and sets 1, from then on exactly these values are used.
        uint   colliderAuthored = 0;
        float  skidRadiusFront = 0.0f;      // capsule radius
        float  skidHalfWidthFront = 0.0f;   // half length of the capsule's straight part, along X
        float  skidYFront = 0.0f;           // capsule axis height
        float  skidZFront = 0.0f;           // capsule axis position along the car
        float  skidRadiusRear = 0.0f;
        float  skidHalfWidthRear = 0.0f;
        float  skidYRear = 0.0f;
        float  skidZRear = 0.0f;
        // The flexible parts, optional: a zero half extent = none (RC Setup > Collision, "add shell" / "add wing").
        float3 shellHalfExtent = float3(0.0f);  // body shell box
        float3 shellCenter = float3(0.0f);
        float  shellRounding = 0.0f;
        float3 wingHalfExtent = float3(0.0f);   // rear wing box
        float3 wingCenter = float3(0.0f);
        float  wingRounding = 0.0f;

        // Distance constraints between hardpoints (RC Setup > Front / Rear, constraints mode), held in
        // the shown pose whenever a hardpoint of that end is edited. One per element: x, y the two
        // points (end * 32 + point * 2 + left, + 1; point = RCSetupWindow::GeoPoints order), z the
        // length in metres, w unused. Only the first constraintCount are used.
        uint   constraintCount = 0;     // @hidden
        float4 constraints[32];         // @hidden

        // The on-board camera's mount (FollowCamera onboard mode), model frame. The default sits on
        // top of the B7.1 rear shock tower, looking a little down over the car.
        float3 onboardCameraPosition = float3(0.0f, 0.115f, -0.155f);   // metres
        float3 onboardCameraAngles = float3(10.0f, 0.0f, 0.0f);         // pitch (+ looks down), yaw, roll, degrees

        // Cantilever suspension: a pushrod from the arm turns a rocker, and the shock's moving eye
        // (shockBottom) is on that rocker. A zero rocker axis = no rocker, that eye is on the arm.
        float3 frontPushrodOuter = float3(0.0f);    // pushrod ball on the arm
        float3 frontPushrodInner = float3(0.0f);    // pushrod ball on the rocker
        float3 frontRockerPivot = float3(0.0f);
        float3 frontRockerAxis = float3(0.0f);      // rocker post direction, zero = no rocker
        float3 rearPushrodOuter = float3(0.0f);
        float3 rearPushrodInner = float3(0.0f);
        float3 rearRockerPivot = float3(0.0f);
        float3 rearRockerAxis = float3(0.0f);       // zero = no rocker
    };

    // A moving piece of the car, on a CHILD entity of the chassis. Its Transform is output.
    struct RCBuggyPart : ComponentBase<RCBuggyPart>
    {
        uint corner = 0;    // 0 front left, 1 front right, 2 rear left, 3 rear right
        uint part = 0;      // 0 wheel, 1 lower arm, 2 caster block / hub carrier, 3 steering block,
                            // 4 camber link, 5 steering link, 6 shock body (hangs from the top
                            // eyelet), 7 driveshaft, 8 bellcrank, 9 shock shaft (rides the bottom eyelet),
                            // 10 rocker, 11 pushrod
    };

    // On the meshes of a wheel that comes in two versions: the light one is shown while the wheel
    // turns, the detailed one when it is (nearly) still. See Manager::SwitchWheelMeshes.
    struct RCBuggyWheelMesh : ComponentBase<RCBuggyWheelMesh>
    {
        Handle<RCBuggyPart> wheel;
        bool detailed = false;
    };

    // On the chassis: the source file its meshes come from ("Load visual..."), project-relative.
    struct RCBuggyVisualFile : ComponentBase<RCBuggyVisualFile>
    {
        #define ECS_VISUAL_PATH 256
        char path[ECS_VISUAL_PATH] = {};
    };
}

// =================================================================================================
// Runtime
// =================================================================================================

namespace RCBuggy
{
    using Systems::SystemBase;
    using Systems::SystemTypeId;
    using RCKin::V3;
    using RCKin::Q;

    static constexpr double pi = 3.14159265358979;
    static constexpr double lbPerInToNPerM = 175.126835;
    static constexpr double airDensity = 1.2;
    static constexpr double oilDensity = 970.0;

    static V3 ToV3(float3 f)
    {
        float v[3];
        store(f, v);
        for (uint i = 0; i < 3; i++)
            if (!isfinite(v[i])) v[i] = 0.0f;
        return V3(v[0], v[1], v[2]);
    }
    static JPH::Vec3 J(const V3& v) { return JPH::Vec3((float)v.x, (float)v.y, (float)v.z); }
    static V3 FromJ(JPH::Vec3Arg v) { return V3(v.GetX(), v.GetY(), v.GetZ()); }
    static double Pos(float v, double fallback) { return (isfinite(v) && v > 0.0f) ? (double)v : fallback; }
    static double Fin(float v, double fallback) { return isfinite(v) ? (double)v : fallback; }
    static double Clamp(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }

    // Inverted wing with a gurney, aspect ratio 3. alpha: rad, downforce-positive; cl: downforce-
    // positive. Attached: lift slope ~4/rad (low-AR flat plate), cl 0.45 at 0 from the gurney, profile +
    // induced drag. Stalls past +16 deg (-10 deg the other way) into a flat plate, which also covers
    // flight sideways-in-pitch and reversed flow.
    static void WingCoefficients(double alpha, double& cl, double& cd)
    {
        alpha = remainder(alpha, 2.0 * pi);
        const double deg = pi / 180.0;
        double clAttached = 0.45 + 4.0 * alpha;
        double cdAttached = 0.03 + clAttached * clAttached / (pi * 0.8 * 3.0);
        double clPlate = sin(2.0 * alpha);
        double cdPlate = 0.03 + 1.25 * sin(alpha) * sin(alpha);
        double stallStart = (alpha >= 0 ? 16.0 : 10.0) * deg;
        double t = Clamp((fabs(alpha) - stallStart) / (12.0 * deg), 0.0, 1.0);
        t = t * t * (3.0 - 2.0 * t);
        cl = clAttached + (clPlate - clAttached) * t;
        cd = cdAttached + (cdPlate - cdAttached) * t;
    }

    // ---- chassis collider ------------------------------------------------------------------------
    // The chassis body's shape (RCBuggyChassisShape) is one mutable compound, in the model frame:
    //   0     the tub + body shell: the CollisionShape box, rounded (a Jolt box with a convex radius
    //         IS a chamfered box) -- a near-sharp edge catches the track when the car lands or
    //         slides, stops it dead and throws it into a spin;
    //   1, 2  nose and tail skids: capsules across the car at the bottom front / rear edge, sticking
    //         out past the box like the real bumpers, so a nose-down landing glances off;
    //   3..6  the four tires as cylinders, moved every frame to the simulated wheel pose. They give
    //         the wheels side collisions (walls, other cars) and something to land on when the car
    //         is on its side or upside down. Their contacts with GROUND UNDER THE TIRE are
    //         rejected (RCBuggyValidateContact) -- that is the tire model's job, via its cast.
    //   7, 8  the body shell and the wing, rounded boxes, each only when placed: softer, bouncier
    //         contacts than the metal tub (CollisionDebug::friction / restitution).
    // Everything but the tub gets a negligible density so the body's mass and inertia stay the box's.
    static constexpr JPH::uint32 chassisCompoundTag = 0x52434348;          // 'RCCH', compound user data of sub-shape 0
    static constexpr JPH::uint64 wheelShapeTag = 0x5243570000000000ull;    // leaf user data of the tires, | corner index
    static constexpr JPH::uint64 tubShapeTag = 0x5243540000000000ull;      // leaf user data of the tub box
    static constexpr JPH::uint64 skidShapeTag = 0x5243530000000000ull;     // leaf user data of the skids, | end
    static constexpr JPH::uint64 shellShapeTag = 0x5243420000000000ull;    // leaf user data of the body shell box
    static constexpr JPH::uint64 wingShapeTag = 0x5243410000000000ull;     // leaf user data of the wing box
    static constexpr JPH::uint chassisFirstWheel = 3;
    static constexpr JPH::uint chassisSubShapes = 7;                       // at least: shell and wing follow when placed
    // A contact whose normal is within ~65 deg of the chassis' up is ground for a tire, steeper is a
    // wall. Shared by the tire cast and the contact filter so the two hand over exactly.
    static constexpr float groundMinUp = 0.42f;
    // A contact not touching yet is face on when its normal is within 5 deg of the surface's own.
    static constexpr float faceOnMinCos = 0.996f;
    static constexpr float skidDensity = 1.0e-3f;                           // kg/m^3, i.e. massless

    // ---- collision debugging (RC Setup > Collision) ----------------------------------------------
    // Switches read by RCBuggyValidateContact (Jolt workers) and the shape builder, plus what the
    // filter saw: per collider part, contacts kept / dropped and the deepest kept penetration --
    // both for the last frame and as a peak since the last reset, so a throw can be read after
    // the fact. Global, not per car: it is a debugging aid.
    enum ColliderPart { partTub, partSkid, partTire, partShell, partWing, partCount };
    // a chassis compound leaf's part from its user data, -1 = not one
    static int PartOfShape(JPH::uint64 userData)
    {
        JPH::uint64 kind = userData & ~JPH::uint64(0xFF);
        return kind == tubShapeTag ? partTub : kind == skidShapeTag ? partSkid : kind == wheelShapeTag ? partTire
             : kind == shellShapeTag ? partShell : kind == wingShapeTag ? partWing : -1;
    }
    struct CollisionDebug
    {
        std::atomic<bool> enabled[partCount] = { true, true, true, true, true };
        std::atomic<bool> tireGroundFilter = true;      // drop tire contacts whose normal is "ground"
        std::atomic<bool> tireHeightFilter = true;      // drop tire contacts below -0.5 r, while the tire model has ground
        std::atomic<bool> edgeRemoval = true;           // Jolt enhanced internal edge removal
        // On: tub + skids collide only while the car is flipping (Runtime::UpdateColliderGate).
        // Off (default since the landing-force fix): every collider is active at all times.
        std::atomic<bool> autoGate = false;
        std::atomic<float> gateTiltDeg = 50.0f;         // on above this tilt from world up, tires or not
        std::atomic<float> gateHoldTime = 0.25f;        // s, stays on this long after the condition clears
        // shape parameters: need a collider rebuild (button)
        float tireRadiusScale = 0.88f;
        // live: friction and restitution of each part's contacts, whatever it touches
        // (RCBuggyContactSettings). Tub and skids are stiff aluminium and plastic; the tire
        // cylinders only take walls, other cars and the car on its side -- the tire model has the
        // ground; the shell and the wing flex, soaking up part of a hit and giving some back.
        std::atomic<float> friction[partCount] = { 0.1f, 0.1f, 0.8f, 0.8f, 0.8f };
        std::atomic<float> restitution[partCount] = { 0.1f, 0.1f, 0.1f, 0.5f, 0.5f };

        // Written by the workers during the step. Counts are summed over every collision step of the
        // frame (Physics::subSteps at 60 fps) and include SPECULATIVE contacts: Jolt reports any
        // shape pair closer than PhysicsSettings::mSpeculativeContactDistance (20 mm), touching or not.
        std::atomic<JPH::uint> kept[partCount] = {}, dropped[partCount] = {}, touching[partCount] = {};
        std::atomic<JPH::uint> deepest[partCount] = {};          // float bits, positive floats order like uints
        static constexpr JPH::uint noGap = 0x7F800000;          // +inf
        std::atomic<JPH::uint> nearest[partCount] = { noGap, noGap, noGap, noGap, noGap };  // smallest gap of a kept speculative contact
        // last frame / peak, written by Manager::Sync
        JPH::uint lastKept[partCount] = {}, lastDropped[partCount] = {}, lastTouching[partCount] = {};
        float lastDeepest[partCount] = {}, peakDeepest[partCount] = {};
        float lastGap[partCount] = {};                          // +inf = no speculative contact

        // The kept contact that most opposes the car's motion this frame: closing =
        // push-out . chassis velocity (m/s, < 0 = pushes against the motion). A floor contact under
        // a car driving along is ~0; a ghost edge or a wall is about minus the speed.
        struct Worst { float closing = 0, up = 1, depth = 0; int part = -1; JPH::uint otherSubType = 0, otherBody = 0; float point[3] = {}; };
        std::mutex worstMutex;
        Worst worst, lastWorst;
        void RecordWorst(const Worst& w)
        {
            std::lock_guard<std::mutex> lock(worstMutex);
            if (w.closing < worst.closing) worst = w;
        }
        JPH::uint peakTouching[partCount] = {};

        void Record(int part, bool keep, float depth)
        {
            (keep ? kept : dropped)[part].fetch_add(1, std::memory_order_relaxed);
            if (!keep || !(depth > -1.0f))
                return;
            if (depth > 0.0f)
            {
                StoreMax(deepest[part], depth);
                touching[part].fetch_add(1, std::memory_order_relaxed);
            }
            else
                StoreMin(nearest[part], -depth);
        }
        static void StoreMin(std::atomic<JPH::uint>& v, float f)
        {
            JPH::uint bits;
            memcpy(&bits, &f, 4);
            JPH::uint cur = v.load(std::memory_order_relaxed);
            while (bits < cur && !v.compare_exchange_weak(cur, bits, std::memory_order_relaxed)) {}
        }
        static void StoreMax(std::atomic<JPH::uint>& v, float f)
        {
            JPH::uint bits;
            memcpy(&bits, &f, 4);
            JPH::uint cur = v.load(std::memory_order_relaxed);
            while (bits > cur && !v.compare_exchange_weak(cur, bits, std::memory_order_relaxed)) {}
        }
        void EndFrame()
        {
            for (int p = 0; p < partCount; p++)
            {
                lastKept[p] = kept[p].exchange(0, std::memory_order_relaxed);
                lastDropped[p] = dropped[p].exchange(0, std::memory_order_relaxed);
                lastTouching[p] = touching[p].exchange(0, std::memory_order_relaxed);
                JPH::uint bits = deepest[p].exchange(0, std::memory_order_relaxed);
                memcpy(&lastDeepest[p], &bits, 4);
                bits = nearest[p].exchange(noGap, std::memory_order_relaxed);
                memcpy(&lastGap[p], &bits, 4);
                if (lastDeepest[p] > peakDeepest[p]) peakDeepest[p] = lastDeepest[p];
                if (lastTouching[p] > peakTouching[p]) peakTouching[p] = lastTouching[p];
            }
            std::lock_guard<std::mutex> lock(worstMutex);
            lastWorst = worst;
            worst = Worst();
        }
        void ResetPeaks()
        {
            for (int p = 0; p < partCount; p++) { peakDeepest[p] = 0; peakTouching[p] = 0; }
        }
    };
    inline CollisionDebug collisionDebug;

    // The tub + skids, resolved from CollisionShape (the tub box) and RCBuggyGeometry's collider
    // fields. Used by the shape builder and the Collision editor, so both always agree.
    // Auto (colliderAuthored == 0, every car made before the editor): tub rounding at least 15 mm,
    // skids R 30 mm, as wide as the tub, centred on its front / rear face, their bottom 5 mm ABOVE
    // the tub's flat. Why 5 mm above, measured on RCtrack6 (scripted runs, 41 km/h into a 16 mm
    // step): a skid hanging at or below the tub flat meets the step edge ~50 mm before the front
    // tire can climb it, with a normal ~55 deg off vertical -- a wall: 41 -> 3 km/h in one frame, or
    // a launch. 5 mm above it never touches the step, yet still lands first when pitched > ~16 deg.
    // Shell and wing: optional rounded boxes (present = false until placed), with no auto layout.
    enum ColliderBox { boxTub, boxShell, boxWing, boxCount };
    struct ColliderLayout
    {
        struct Box { float half[3] = {}, center[3] = {}, rounding = 0; bool present = false; } box[boxCount];
        struct Skid { float radius = 0, halfWidth = 0, y = 0, z = 0; } skid[2];     // 0 front, 1 rear
        bool authored = false;
    };
    static constexpr float autoMinRounding = 0.015f, autoSkidRadius = 0.030f, autoSkidLift = 0.005f;
    static constexpr float minColliderSize = 0.001f;

    static float MaxRounding(const float half[3])
    {
        float smallest = half[0] < half[1] ? half[0] : half[1];
        if (half[2] < smallest) smallest = half[2];
        return 0.5f * smallest;     // Jolt's limit for a box's convex radius
    }

    static ColliderLayout::Box ReadBox(const float3& half, const float3& center, float rounding)
    {
        ColliderLayout::Box b;
        store(half, b.half);
        store(center, b.center);
        for (int a = 0; a < 3; a++)
            if (!isfinite(b.half[a]) || b.half[a] < minColliderSize || !isfinite(b.center[a]))
                return ColliderLayout::Box();
        b.present = true;
        float maxR = MaxRounding(b.half);
        b.rounding = isfinite(rounding) && rounding > 0.0f ? (rounding > maxR ? maxR : rounding) : 0.0f;
        return b;
    }
    static void WriteBox(const ColliderLayout::Box& b, float3& half, float3& center, float& rounding)
    {
        half = b.present ? float3(b.half[0], b.half[1], b.half[2]) : float3(0.0f);
        center = b.present ? float3(b.center[0], b.center[1], b.center[2]) : float3(0.0f);
        rounding = b.present ? b.rounding : 0.0f;
    }

    static ColliderLayout ResolveColliderLayout(const Components::CollisionShape& cs, const Components::RCBuggyGeometry& g)
    {
        ColliderLayout L;
        ColliderLayout::Box& T = L.box[boxTub];
        store(cs.halfExtent, T.half);
        store(cs.offset, T.center);
        for (int a = 0; a < 3; a++)
        {
            if (!isfinite(T.half[a]) || T.half[a] < minColliderSize) T.half[a] = minColliderSize;
            if (!isfinite(T.center[a])) T.center[a] = 0.0f;
        }
        T.present = true;
        L.authored = g.colliderAuthored != 0;
        float r = isfinite(cs.convexRadius) && cs.convexRadius > 0.0f ? cs.convexRadius : 0.0f;
        if (!L.authored && r < autoMinRounding) r = autoMinRounding;
        float maxR = MaxRounding(T.half);
        T.rounding = r > maxR ? maxR : r;
        L.box[boxShell] = ReadBox(g.shellHalfExtent, g.shellCenter, g.shellRounding);
        L.box[boxWing] = ReadBox(g.wingHalfExtent, g.wingCenter, g.wingRounding);

        for (int end = 0; end < 2; end++)
        {
            ColliderLayout::Skid& k = L.skid[end];
            ColliderLayout::Skid authored = end == 0
                ? ColliderLayout::Skid{ g.skidRadiusFront, g.skidHalfWidthFront, g.skidYFront, g.skidZFront }
                : ColliderLayout::Skid{ g.skidRadiusRear, g.skidHalfWidthRear, g.skidYRear, g.skidZRear };
            bool valid = isfinite(authored.radius) && isfinite(authored.halfWidth) && isfinite(authored.y) && isfinite(authored.z) && authored.radius >= minColliderSize;
            if (L.authored && valid)
            {
                k = authored;
                if (!(k.halfWidth >= 0.5f * minColliderSize)) k.halfWidth = 0.5f * minColliderSize;    // Jolt: > 0
            }
            else
            {
                k.radius = autoSkidRadius;
                k.halfWidth = T.half[0];
                k.y = T.center[1] - T.half[1] + autoSkidLift + autoSkidRadius;
                k.z = end == 0 ? T.center[2] + T.half[2] : T.center[2] - T.half[2];
            }
        }
        return L;
    }

    // Where "add shell" / "add wing" put a new box: the shell on the tub, as long and wide; the wing
    // a thin plate behind the rear axle, above the shock towers.
    static ColliderLayout::Box DefaultBox(int which, const ColliderLayout& L, const Components::RCBuggyGeometry& g)
    {
        const ColliderLayout::Box& T = L.box[boxTub];
        const float top = T.center[1] + T.half[1];
        ColliderLayout::Box b;
        b.present = true;
        if (which == boxShell)
        {
            b.half[0] = T.half[0]; b.half[1] = 0.025f; b.half[2] = T.half[2];
            b.center[0] = T.center[0]; b.center[1] = top + 0.025f; b.center[2] = T.center[2];
            b.rounding = 0.015f;
        }
        else
        {
            const V3 shock = ToV3(g.rearShockTop), wheel = ToV3(g.rearWheelCenter);
            b.half[0] = 0.085f; b.half[1] = 0.003f; b.half[2] = 0.035f;
            b.center[0] = 0.0f; b.center[1] = (float)fmax(shock.y + 0.04, top + 0.06); b.center[2] = (float)wheel.z - 0.02f;
            b.rounding = 0.002f;
        }
        float maxR = MaxRounding(b.half);
        if (b.rounding > maxR) b.rounding = maxR;
        return b;
    }

    // Writes a layout back (the editor): the tub into CollisionShape, the skids into the geometry,
    // marks it authored and asks Physics for a new shape (it keeps the body and its velocity).
    static void WriteColliderLayout(World::Entity car, const ColliderLayout& L)
    {
        auto& cs = car.Get<Components::CollisionShape>();
        const ColliderLayout::Box& T = L.box[boxTub];
        cs.halfExtent = float3(T.half[0], T.half[1], T.half[2]);
        cs.offset = float3(T.center[0], T.center[1], T.center[2]);
        cs.convexRadius = T.rounding;
        auto& g = car.Get<Components::RCBuggyGeometry>();
        g.colliderAuthored = 1;
        WriteBox(L.box[boxShell], g.shellHalfExtent, g.shellCenter, g.shellRounding);
        WriteBox(L.box[boxWing], g.wingHalfExtent, g.wingCenter, g.wingRounding);
        g.skidRadiusFront = L.skid[0].radius; g.skidHalfWidthFront = L.skid[0].halfWidth; g.skidYFront = L.skid[0].y; g.skidZFront = L.skid[0].z;
        g.skidRadiusRear = L.skid[1].radius;  g.skidHalfWidthRear = L.skid[1].halfWidth;  g.skidYRear = L.skid[1].y;  g.skidZRear = L.skid[1].z;
        if (car.Has<Components::State>())
            car.Get<Components::State>().flags |= Components::State::Flags::physicsDirty;
    }

    static const JPH::MutableCompoundShape* ChassisCompound(const JPH::Shape* s)
    {
        while (s != nullptr && s->GetType() == JPH::EShapeType::Decorated)
            s = static_cast<const JPH::DecoratedShape*>(s)->GetInnerShape();
        if (s == nullptr || s->GetSubType() != JPH::EShapeSubType::MutableCompound)
            return nullptr;
        const JPH::MutableCompoundShape* c = static_cast<const JPH::MutableCompoundShape*>(s);
        if (c->GetNumSubShapes() < chassisSubShapes || c->GetCompoundUserData(0) != chassisCompoundTag)
            return nullptr;
        return c;
    }

    // Cars pass through each other: neither their colliders (RCBuggyShapeFilter) nor their tires' casts meet
    // another car. Until the AI can really avoid one.
    class NoCarFilter : public JPH::BodyFilter
    {
    public:
        bool ShouldCollideLocked(const JPH::Body& body) const override { return ChassisCompound(body.GetShape()) == nullptr; }
    };

    // Interpolated table read. Linear in theta and beta; quaternions nlerp'd (the steps are tiny).
    struct Lookup
    {
        V3 wheel, axle;
        double shockLength;
        Q armQ, carrierQ, knuckleQ, shockCarrierQ;
        V3 armT, carrierT, knuckleT, shockCarrierT;
        V3 upperOuter, tieOuter, tieInner, shockBottom;
    };

    static V3 LV(const float* a, const float* b, double t) { return V3(a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t); }
    static Q LQ(const float* a, const float* b, double t)
    {
        double s = (a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3]) < 0 ? -1.0 : 1.0;
        return Q(a[0] + (s * b[0] - a[0]) * t, a[1] + (s * b[1] - a[1]) * t, a[2] + (s * b[2] - a[2]) * t, a[3] + (s * b[3] - a[3]) * t).Normalized();
    }
    static V3 LerpV(const V3& a, const V3& b, double t) { return a + (b - a) * t; }
    static Q LerpQ(const Q& a, const Q& b, double t)
    {
        double s = (a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w) < 0 ? -1.0 : 1.0;
        return Q(a.x + (s * b.x - a.x) * t, a.y + (s * b.y - a.y) * t, a.z + (s * b.z - a.z) * t, a.w + (s * b.w - a.w) * t).Normalized();
    }

    static void ReadRow(const RCKin::CornerTable& t, int ib, double theta, Lookup& o)
    {
        double ft = Clamp((theta - t.theta0) / t.dTheta, 0.0, (double)(t.nTheta - 1) - 1e-6);
        int i0 = (int)ft;
        double a = ft - i0;
        const RCKin::Sample& s0 = t.At(i0, ib);
        const RCKin::Sample& s1 = t.At(i0 + 1, ib);
        o.wheel = LV(s0.wheel, s1.wheel, a);
        o.axle = RCKin::Normalize(LV(s0.axle, s1.axle, a));
        o.shockLength = s0.shockLength + (s1.shockLength - s0.shockLength) * a;
        o.armQ = LQ(s0.armQ, s1.armQ, a);             o.armT = LV(s0.armT, s1.armT, a);
        o.carrierQ = LQ(s0.carrierQ, s1.carrierQ, a); o.carrierT = LV(s0.carrierT, s1.carrierT, a);
        o.knuckleQ = LQ(s0.knuckleQ, s1.knuckleQ, a); o.knuckleT = LV(s0.knuckleT, s1.knuckleT, a);
        o.upperOuter = LV(s0.upperOuter, s1.upperOuter, a);
        o.tieOuter = LV(s0.tieOuter, s1.tieOuter, a);
        o.tieInner = LV(s0.tieInner, s1.tieInner, a);
        o.shockBottom = LV(s0.shockBottom, s1.shockBottom, a);
        o.shockCarrierQ = LQ(s0.shockCarrierQ, s1.shockCarrierQ, a); o.shockCarrierT = LV(s0.shockCarrierT, s1.shockCarrierT, a);
    }

    // RIGHT-side pose at (theta, beta).
    static void Read(const RCKin::CornerTable& t, double theta, double beta, Lookup& o)
    {
        if (t.nBeta <= 1)
        {
            ReadRow(t, 0, theta, o);
            return;
        }
        double fb = Clamp((beta - t.beta0) / t.dBeta, 0.0, (double)(t.nBeta - 1) - 1e-6);
        int j0 = (int)fb;
        double b = fb - j0;
        Lookup l0, l1;
        ReadRow(t, j0, theta, l0);
        ReadRow(t, j0 + 1, theta, l1);
        o.wheel = LerpV(l0.wheel, l1.wheel, b);
        o.axle = RCKin::Normalize(LerpV(l0.axle, l1.axle, b));
        o.shockLength = l0.shockLength + (l1.shockLength - l0.shockLength) * b;
        o.armQ = LerpQ(l0.armQ, l1.armQ, b);             o.armT = LerpV(l0.armT, l1.armT, b);
        o.carrierQ = LerpQ(l0.carrierQ, l1.carrierQ, b); o.carrierT = LerpV(l0.carrierT, l1.carrierT, b);
        o.knuckleQ = LerpQ(l0.knuckleQ, l1.knuckleQ, b); o.knuckleT = LerpV(l0.knuckleT, l1.knuckleT, b);
        o.upperOuter = LerpV(l0.upperOuter, l1.upperOuter, b);
        o.tieOuter = LerpV(l0.tieOuter, l1.tieOuter, b);
        o.tieInner = LerpV(l0.tieInner, l1.tieInner, b);
        o.shockBottom = LerpV(l0.shockBottom, l1.shockBottom, b);
        o.shockCarrierQ = LerpQ(l0.shockCarrierQ, l1.shockCarrierQ, b); o.shockCarrierT = LerpV(l0.shockCarrierT, l1.shockCarrierT, b);
    }

    // The same pose on the given side: the left corner at bellcrank angle beta is the mirror image
    // of the right corner at -beta (both bellcranks turn together, the mirror swaps left and right).
    static void ReadSide(const RCKin::CornerTable& t, double theta, double beta, int side, Lookup& o)
    {
        Read(t, theta, side > 0 ? beta : -beta, o);
        if (side > 0)
            return;
        o.wheel = RCKin::MirrorX(o.wheel);
        o.axle = RCKin::MirrorX(o.axle);
        o.armQ = o.armQ.MirrorX();         o.armT = RCKin::MirrorX(o.armT);
        o.carrierQ = o.carrierQ.MirrorX(); o.carrierT = RCKin::MirrorX(o.carrierT);
        o.knuckleQ = o.knuckleQ.MirrorX(); o.knuckleT = RCKin::MirrorX(o.knuckleT);
        o.upperOuter = RCKin::MirrorX(o.upperOuter);
        o.tieOuter = RCKin::MirrorX(o.tieOuter);
        o.tieInner = RCKin::MirrorX(o.tieInner);
        o.shockBottom = RCKin::MirrorX(o.shockBottom);
        o.shockCarrierQ = o.shockCarrierQ.MirrorX(); o.shockCarrierT = RCKin::MirrorX(o.shockCarrierT);
    }

    // ---- everything the step needs, derived once per (re)build from the two components -----------
    struct EndParams
    {
        RCKin::EndGeometry geometry;        // right side
        RCKin::CornerTable table;
        double radius, width;
        double unsprungMass, armInertia;
        double shockMass;
        double springRate;                  // N/m at the shock
        double springForceStatic;           // N at the shock in the static pose (= the preload a racer would set)
        double dampLinear, dampQuadratic;   // N per m/s, N per (m/s)^2 at the shock
        double arbRate;                     // N/m at the wheel, per metre of left/right travel difference
        double tireRate, tireDamping;
        double grip;
        double treadWidth;                  // mm: contact pressure, ground cast, tire collider
        double visualRadialScale;           // setup tire radius / the 3D model's (geometry wheelRadius*): the wheel part's scale across the axle
        double visualWidthScale;            // setup tire width / the 3D model's (geometry wheelWidth*): along the axle
        double tirePeakTanAlpha;            // where cornering force peaks, this end's tires
        double staticLoad;                  // N per tire
        double wheelInertia;
        double rollingResistance;           // share of the load
        double motionRatio;                 // shock / wheel travel at static, for the property window
    };

    struct Params
    {
        EndParams end[2];                   // 0 front, 1 rear
        bool fourWD = false;
        double kt, kvRad, resistance, noLoadTorque;
        double drivetrainLoss;              // share of the motor's torque lost on the way to the wheels
        double batteryVoltage, currentLimit;
        double dragBrake, brakeStrength, reverseStrength;
        double gearPinionSpur, gearTransmission, gearTotal;
        double slipperTorque;               // at the spur shaft, 0 = locked
        double motorInertia;                // rotor + pinion, kg m^2
        uint   diffType[2];                 // 0 front, 1 rear
        double diffViscous[2];              // N.m per rad/s of wheel speed difference
        double ballDiffTorque;
        double steeringThrow, servoRate;
        double dragArea, bodyLiftArea;
        double wingArea, wingAngle;         // planform m^2; rad, downforce-positive, vs the chassis
        double wingSideArea;                // both endplates, m^2
        V3 wingPoint, bodyLiftPoint, dragPoint;
        V3 driveshaftInner;
        double tirePeakSlipRatio;
        double escPunch;                    // s, neutral to full throttle
        double tireShapeC, tireShapeB;      // sin(C atan(B s)): C from the slide grip, B puts the peak at s = 1
        double totalMass;
        V3 centerOfMass;                    // chassis model frame
    };

    struct Corner
    {
        int end = 0;                        // 0 front, 1 rear
        int side = 1;                       // +1 right, -1 left
        double theta = 0, thetaDot = 0;
        double omega = 0;                   // wheel spin, rad/s, positive = rolling forward
        double stretchX = 0, stretchY = 0;  // m, how far the tire is pulled from where it grips the ground (see Tire)
        double spin = 0;                    // accumulated spin angle, for the wheel mesh
        bool still = true;                  // slow enough for the detailed wheel mesh

        // ground, refreshed every ~0.7 ms by the sphere cast
        bool hasGround = false;
        JPH::Vec3 groundPoint, groundNormal;

        // last values, for the property window
        float load = 0, slipRatio = 0, slipAngle = 0, camber = 0, toe = 0, travel = 0, shockLength = 0;
        float fx = 0, fy = 0, mu = 0;       // tire force in the ground plane (N, after the caps) and the friction it had
        float jackNormal = 0, jackLong = 0, jackLat = 0;    // each part of the tire force on the arm, as N at the wheel (+ = up into the travel)
        bool contact = false;
    };

    // One car. Registered as a Jolt step listener, so OnStep runs once per Jolt collision step, with
    // every body locked -- it reads and writes ITS OWN chassis body only (Jolt may run listeners in
    // parallel), and only through the no-lock interfaces.
    class Runtime final : public JPH::PhysicsStepListener
    {
    public:
        JPH::BodyID body;
        uint entityRev = 0;
        uint syncedFrame = 0;       // Manager::frame of the last Sync that saw its chassis
        Params P;
        Corner corner[4];

        // Chassis collider gate, written by OnStep, read by RCBuggyShapeFilter (workers) and
        // Manager::Sync (which invalidates the contact cache when it flips).
        std::atomic<bool> chassisColliders = true;
        std::atomic<bool> gateChanged = false;
        double gateTimer = 0;
        void UpdateColliderGate(JPH::Vec3Arg up, double dt);

        // drivetrain state
        double carrierOmega = 0;            // diff carrier(s), rad/s (wheel speed units)
        double diffOmega[2] = { 0, 0 };     // half the left - right difference, per axle (0 front, 1 rear)
        double motorOmega = 0;
        bool   slipping = false;
        bool   reversing = false;
        double punchThrottle = 0;           // the throttle after the ESC's punch ramp
        bool   reverseArmed = false;      // neutral seen with the car stopped: the next push back reverses
        double beta = 0;                    // bellcrank angle, rad

        // inputs, copied in by Sync while the step is not running
        double throttle = 0, steering = 0;

        // Whether the last frame's steps hit a wall, for the AI driver. `hittingWall` is filled by the
        // workers, Sync turns it into `hitWall`.
        // Speculative contacts within hitGap count: Jolt often stops a hit before the shapes overlap.
        static constexpr float hitGap = 0.002f;     // m
        std::atomic<bool> hittingWall = false, hitWall = false;
        void RecordHit(const JPH::Body& other, float depth)
        {
            if (depth > -hitGap && other.IsStatic())
                hittingWall.store(true, std::memory_order_relaxed);
        }
        void PublishHits() { hitWall = hittingWall.exchange(false); }
        // Set by anything that teleports the car and wants it to start from rest (the test bench);
        // Sync calls Reset, so no other system touches the running state.
        std::atomic<bool> resetRequested = false;

        // Chassis bottom probes, model frame: the tub's bottom corners and the skids' undersides
        // (SetChassisProbes, every Sync, from the collider layout). While the rigid chassis colliders
        // are gated off they are the chassis' only contact with the ground -- see OnStep.
        static constexpr int maxProbes = 12;
        V3 probe[maxProbes];
        int probeCount = 0;
        int probesTouching = 0;             // readout
        float probeDeepest = 0;             // m, readout

        void SetChassisProbes(const ColliderLayout& L)
        {
            int n = 0;
            const ColliderLayout::Box& T = L.box[boxTub];
            const float cx = T.center[0], cy = T.center[1], cz = T.center[2];
            const float inX = T.half[0] - T.rounding * 0.5f, inZ = T.half[2] - T.rounding;
            for (float sx : { -1.0f, 1.0f })
                for (float sz : { -1.0f, 1.0f })
                    probe[n++] = V3(cx + sx * (inX > 0 ? inX : 0), cy - T.half[1], cz + sz * (inZ > 0 ? inZ : 0));
            for (int end = 0; end < 2; end++)
            {
                const ColliderLayout::Skid& k = L.skid[end];
                if (k.radius <= 0) continue;
                const float out = end == 0 ? 1.0f : -1.0f;      // the skid's leading side: forward at the front, back at the rear
                for (float sx : { -1.0f, 1.0f })
                {
                    probe[n++] = V3(cx + sx * k.halfWidth, k.y - k.radius, k.z);
                    probe[n++] = V3(cx + sx * k.halfWidth, k.y - 0.70710678 * k.radius, k.z + out * 0.70710678 * k.radius);
                }
            }
            probeCount = n;
        }

        // what OnStep added to the body so far this Update (see the end of OnStep)
        JPH::Vec3 appliedForce = JPH::Vec3::sZero();
        JPH::Vec3 appliedTorque = JPH::Vec3::sZero();
        // the predicted chassis' end velocity minus the mean velocity Jolt was steered to (end of OnStep)
        JPH::Vec3 carryVelocity = JPH::Vec3::sZero();
        JPH::Vec3 carryAngular = JPH::Vec3::sZero();

        // live readouts
        float motorCurrent = 0, motorRPM = 0, forwardSpeed = 0, motorTorque = 0;
        bool  built = false;

        // the chassis body's mass properties as this car wants them (ChassisMassProperties), and the
        // inverse inertia diagonal Jolt ended up with -- a physics rebuild of the shape resets them
        JPH::MassProperties massTarget;
        JPH::Vec3 appliedInvInertia = JPH::Vec3::sZero();

        // What Jolt's contacts did to the chassis, for the test bench: the difference between where and how
        // fast OnStep steered it and what the step made of it. Summed until the reader clears it.
        struct ContactEffect
        {
            float push = 0, spin = 0, shift = 0;            // m/s, rad/s, m: sums of the steps' lengths
            JPH::Vec3 velocity = JPH::Vec3::sZero();        // m/s, the vector sum
        };
        ContactEffect contactEffect;
        bool steered = false;                               // the next four are the last step's
        JPH::Vec3 steeredVelocity, steeredAngular, steeredFrom;
        float steeredTime = 0;
        float peakLoad = 0, peakStop = 0;                   // N, highest tire load / shock stop force since cleared, any corner

        void MeasureContacts(JPH::Vec3Arg com, JPH::Vec3Arg v, JPH::Vec3Arg w)
        {
            if (!steered)
                return;
            steered = false;
            contactEffect.push += (v - steeredVelocity).Length();
            contactEffect.velocity += v - steeredVelocity;
            contactEffect.spin += (w - steeredAngular).Length();
            contactEffect.shift += (com - steeredFrom - v * steeredTime).Length();
        }

        void Reset()
        {
            steered = false;
            carryVelocity = JPH::Vec3::sZero();
            carryAngular = JPH::Vec3::sZero();
            for (int i = 0; i < 4; i++)
            {
                corner[i].theta = P.end[corner[i].end].table.thetaStatic;
                corner[i].thetaDot = 0;
                corner[i].omega = 0;
                corner[i].stretchX = corner[i].stretchY = 0;
            }
            carrierOmega = 0;
            diffOmega[0] = diffOmega[1] = 0;
            motorOmega = 0;
            punchThrottle = 0;
            slipping = false;
            reversing = false;
            reverseArmed = false;
            beta = 0;
        }

        // ---- tire ------------------------------------------------------------------------------
        // Normalised combined slip: each slip is divided by where its own curve peaks, the two are
        // combined as a vector, and one Pacejka-shaped curve sin(C atan(B s)) -- peaking at s = 1 --
        // sets the force along that vector. C = 1.3 keeps ~89% of the peak at full slide, about
        // what a soft carpet tire does.
        // Below slowSpeed the slips are measured against it (stability, see OnStep), which alone is a
        // damper: a parked car crept down every ripple. The tire's stretch makes up the difference: a
        // spring at rest, and exactly the missing slip in a steady roll. From slowSpeed up it plays no part.
        // Stretch: H. B. Pacejka, "Tire and Vehicle Dynamics", single contact point transient model.
        static constexpr double slowSpeed = 1.0;            // m/s
        static constexpr double relaxationLength = 0.02;    // m rolled for the stretch to settle, ~half the radius
        static double StretchShare(double vx) { return std::max(0.0, 1.0 - fabs(vx) / slowSpeed); }

        void Stretch(Corner& c, double slideX, double slideY, double vx, double tanAlphaPeak, double h) const
        {
            const double settle = 1.0 + h * fabs(vx) / relaxationLength;
            c.stretchX = (c.stretchX + h * slideX) / settle;
            c.stretchY = (c.stretchY + h * slideY) / settle;
            // past the peak of the grip the tire slides instead of stretching further
            double sx = c.stretchX / (relaxationLength * P.tirePeakSlipRatio), sy = c.stretchY / (relaxationLength * tanAlphaPeak);
            double over = sqrt(sx * sx + sy * sy);
            if (over > 1.0) { c.stretchX /= over; c.stretchY /= over; }
        }

        struct TireOut { double fx, fy, slipRatio, slipAngle; };
        TireOut Tire(const Corner& c, double omega, double radius, double vx, double vy, double load, double mu, double tanAlphaPeak) const
        {
            // C = 1.4 keeps ~80% of the peak at full slide, like a soft carpet tire. Both ends of
            // the curve matter: one that drops far past its peak (C = 1.6 keeps 59%) never hooks
            // back up once a 2WD spins its rears, and a peak at a small slip angle makes static toe
            // fight itself -- at 8 deg each rear pushed 1.5x its own load inward at 3 deg toe-in,
            // and through the arms' scrub that jacked the rear down 11 mm at speed.
            const double kappaPeak = P.tirePeakSlipRatio;
            const double C = P.tireShapeC;              // 1.4 for the default slide grip 0.81
            const double B = P.tireShapeB;              // tan(pi / (2C)): puts the peak at s = 1
            TireOut out = { 0, 0, 0, 0 };
            double denom = std::max(fabs(vx), slowSpeed);
            double stretch = StretchShare(vx) / relaxationLength;
            double kappa = (omega * radius - vx) / denom + stretch * c.stretchX;
            double tanAlpha = vy / denom + stretch * c.stretchY;
            out.slipRatio = kappa;
            out.slipAngle = atan(tanAlpha);
            double sx = kappa / kappaPeak;
            double sy = tanAlpha / tanAlphaPeak;
            double s = sqrt(sx * sx + sy * sy);
            if (s < 1e-9 || load <= 0)
                return out;
            double f = mu * load * sin(C * atan(B * s));
            // Direction. Below the peak the force follows the stiffness-weighted slip (sx, sy);
            // sliding, it opposes the actual slip VELOCITY (kappa, tan alpha) -- Coulomb friction.
            // Keeping the normalised direction past the peak shrank the lateral share of a spinning
            // or locked tire ~2.4x (the ratio of the two peaks): a rear at kappa 0.5 and 5 deg kept
            // 7% of its grip sideways instead of 17%, so any wheelspin or brake lock spun the car.
            double dx = sx / s, dy = sy / s;
            double raw = sqrt(kappa * kappa + tanAlpha * tanAlpha);
            double w = Clamp(s - 1.0, 0.0, 1.0);
            if (w > 0 && raw > 1e-9)
            {
                dx += w * (kappa / raw - dx);
                dy += w * (tanAlpha / raw - dy);
                double l = sqrt(dx * dx + dy * dy);
                if (l > 1e-9) { dx /= l; dy /= l; }
            }
            out.fx = f * dx;
            out.fy = -f * dy;
            return out;
        }

        // ---- motor -----------------------------------------------------------------------------
        // DC model of a sensored brushless motor + its ESC: current from (duty * V - backEMF) over the
        // winding + battery resistance, then regulated the way a race ESC does it (see below): the
        // trigger sets the current, braking shorts the phases at a trigger-set current.
        void Motor(double omegaMotor, double fwdSpeed, double& torque, double& dTorque, double& current)
        {
            double rTotal = P.resistance;
            double emf = omegaMotor / P.kvRad;
            double t = throttle > 0.0 ? punchThrottle : throttle;
            double duty = 0, brake = 0;
            // Forward / brake / reverse the way an RC ESC does it: pushing back brakes, and only a
            // push that comes after a return to neutral with the car stopped reverses (the
            // "double tap"). reverseStrength 0 is race mode -- no reverse at all.
            if (t > 0.0)
            {
                duty = t;
                reversing = false;
                reverseArmed = false;
            }
            else if (t < 0.0)
            {
                if (!reversing && reverseArmed && P.reverseStrength > 0.0)
                    reversing = true;
                if (reversing)
                    duty = t * P.reverseStrength;
                else
                    brake = -t * P.brakeStrength;
            }
            else
            {
                brake = P.dragBrake;
                reversing = false;
                reverseArmed = fwdSpeed < 0.25;
            }

            // The ESC regulates CURRENT, i.e. torque. A bare PWM bridge on a 35 mOhm winding is a stiff
            // speed source: any trigger above the matching speed slams the current limit (part
            // throttle = full torque off the line), any lift below it regenerates as hard as the
            // winding allows, and a shorted-phase brake grows with speed (25% trigger at 45 km/h
            // locked the rears). Measured 2026-11-25 with scripted runs, all three spun the car.
            double slope;
            const double shortSlope = -1.0 / (P.kvRad * rTotal);
            if (brake > 0.0)
            {
                // Brake: the trigger sets the braking current, capped by what the shorted winding
                // can push at this speed (fades to nothing as the car stops).
                double limit = brake * P.currentLimit;
                current = -emf / rTotal;
                slope = shortSlope;
                if (current > limit) { current = limit; slope = 0; }
                if (current < -limit) { current = -limit; slope = 0; }
            }
            else
            {
                current = (duty * P.batteryVoltage - emf) / rTotal;
                slope = shortSlope;
                // Part throttle = part torque: the trigger's share of the current limit (what the
                // throttle profile / punch of a race ESC does), the duty still caps the speed.
                double driveLimit = fabs(duty) * P.currentLimit;
                // Lifting part way at speed coasts down on the drag brake, it does not regenerate.
                double coastLimit = P.dragBrake * P.currentLimit;
                double hi = duty >= 0 ? driveLimit : coastLimit;
                double lo = duty >= 0 ? -coastLimit : -driveLimit;
                if (current > hi) { current = hi; slope = 0; }
                if (current < lo) { current = lo; slope = 0; }
            }
            if (current > P.currentLimit) { current = P.currentLimit; slope = 0; }
            if (current < -P.currentLimit) { current = -P.currentLimit; slope = 0; }

            torque = P.kt * current;
            dTorque = P.kt * slope;
        }

        // Dry friction of the motor and gears: noLoadTorque, and a share of the torque they pass on, driving
        // or braking (drivetrainLoss). It acts on the speed the step would end at: it slows
        // the motor, and holds it still when that takes less. Returns the speed left, takes it off the torque.
        double MotorFriction(double omegaMotor, double inertia, double h, double& torque) const
        {
            const double most = P.noLoadTorque + P.drivetrainLoss * fabs(torque);
            double friction = Clamp(omegaMotor * inertia / h, -most, most);
            torque -= friction;
            return omegaMotor - h * friction / inertia;
        }

        // ---- per-substep wheel state shared by the drivetrain and suspension passes --------------
        struct WheelFrame
        {
            Lookup pose, poseUp, poseDown;
            JPH::Vec3 W, C, dWdTheta, dCdTheta, axleOut, fwd, lat, n;
            // Path of the hub's MATERIAL point at the contact per unit theta (wheel-centre path + the
            // hub's rotation acting on the contact offset). dCdTheta is the contact LOCUS, which also
            // slides across the tread as the camber changes: right for the penetration, wrong as a
            // lever for forces -- see the generalised forces in step 3.
            JPH::Vec3 dPdTheta;
            double pen = 0, load = 0, radius = 0, mu = 0, vx = 0, vy = 0, camber = 0;
            bool contact = false;
            double fx = 0, fy = 0, dfx = 0;     // longitudinal force and its slope in omega
            double capY = 1e30, capX = 1e30;    // friction caps from the chassis' effective mass
        };

        // Angular momentum of everything that spins with the wheels, about the car's right axis.
        double DrivetrainMomentum() const
        {
            double L = P.motorInertia * motorOmega;   // the rotor, mid-motor: axis across the car
            for (int i = 0; i < 4; i++)
                L += P.end[corner[i].end].wheelInertia * corner[i].omega;
            return L;
        }

        void OnStep(const JPH::PhysicsStepListenerContext& ctx) override;
    };

    // ---- the per-step work ---------------------------------------------------------------------------
    // Tub + skids are rigid Jolt contacts only while the car is flipping: tilted past gateTiltDeg
    // (on its side / roof), whether its wheels touch or not. Otherwise the tires carry it -- the tire model and
    // the wheel colliders -- and the chassis contacts only ever produced rogue hits (user report
    // 2026-11-25: with them off the car drives clean). Held on for gateHoldTime after the condition
    // clears, so a car rocking back onto its wheels does not flicker.
    inline void Runtime::UpdateColliderGate(JPH::Vec3Arg up, double dt)
    {
        const CollisionDebug& d = collisionDebug;
        bool want = true;
        if (d.autoGate.load(std::memory_order_relaxed))
        {
            float upY = up.GetY();
            upY = upY > 1.0f ? 1.0f : (upY < -1.0f ? -1.0f : upY);
            float tilt = acosf(upY) * 57.2957795f;
            bool flipping = tilt > d.gateTiltDeg.load(std::memory_order_relaxed);
            if (flipping)
                gateTimer = d.gateHoldTime.load(std::memory_order_relaxed);
            else if (gateTimer > 0)
                gateTimer -= dt;
            want = gateTimer > 0;
        }
        if (want != chassisColliders.load(std::memory_order_relaxed))
        {
            chassisColliders.store(want, std::memory_order_relaxed);
            gateChanged.store(true, std::memory_order_relaxed);
        }
    }

    inline void Runtime::OnStep(const JPH::PhysicsStepListenerContext& ctx)
    {
        if (!built || ctx.mDeltaTime <= 0.0f)
            return;

        JPH::BodyLockWrite lock(ctx.mPhysicsSystem->GetBodyLockInterfaceNoLock(), body);
        if (!lock.Succeeded())
            return;
        JPH::Body& b = lock.GetBody();
        if (!b.IsDynamic() || !b.IsActive())
            return;
        MeasureContacts(JPH::Vec3(b.GetCenterOfMassPosition()), b.GetLinearVelocity(), b.GetAngularVelocity());
        b.SetLinearVelocityClamped(b.GetLinearVelocity() + carryVelocity);
        b.SetAngularVelocityClamped(b.GetAngularVelocity() + carryAngular);
        carryVelocity = JPH::Vec3::sZero();
        carryAngular = JPH::Vec3::sZero();

        // Jolt runs listeners on its workers with FP exceptions UNMASKED (Jolt.cmake turns them on
        // in Release too). Masked here: a NaN in this code must not take the engine down. Instead
        // every stage is checked below, and a non-finite result is dropped before it reaches Jolt.
        JPH::FPExceptionDisableInvalid noInvalid;
        JPH::FPExceptionDisableDivByZero noDivByZero;
        JPH::FPExceptionDisableOverflow noOverflow;
        auto finiteV = [](JPH::Vec3Arg v) { return isfinite(v.GetX()) && isfinite(v.GetY()) && isfinite(v.GetZ()); };

        const double dt = ctx.mDeltaTime;
        const JPH::RMat44 bodyTransform = b.GetWorldTransform();     // body origin = chassis model frame
        const JPH::Quat rot = b.GetRotation();
        const JPH::Vec3 com = JPH::Vec3(b.GetCenterOfMassPosition());
        const JPH::Vec3 vLin = b.GetLinearVelocity();
        const JPH::Vec3 vAng = b.GetAngularVelocity();
        const JPH::Vec3 up = rot * JPH::Vec3::sAxisY();
        const JPH::Vec3 forward = rot * JPH::Vec3::sAxisZ();
        const double invMass = b.GetMotionProperties()->GetInverseMass();
        const JPH::Mat44 invInertia = b.GetMotionProperties()->GetInverseInertiaForRotation(JPH::Mat44::sRotation(rot));

        double fwdSpeed = vLin.Dot(forward);
        forwardSpeed = (float)fwdSpeed;

        // ---- servo -----------------------------------------------------------------------------
        double betaTarget = Clamp(steering, -1, 1) * P.steeringThrow;
        double betaStep = P.servoRate * dt;
        beta += Clamp(betaTarget - beta, -betaStep, betaStep);

        // ---- sub-steps -------------------------------------------------------------------------
        // The tire's radial spring against 60-85 g of unsprung mass is ~45 Hz, the bump stop more;
        // 0.175 ms sub-steps keep the semi-implicit integration well inside its stable range.
        const double subStepSeconds = 0.000175;
        int n = (int)ceil(dt / subStepSeconds);
        if (n < 1) n = 1;
        const double h = dt / n;

        JPH::Vec3 forceSum = JPH::Vec3::sZero();
        const double momentumBefore = DrivetrainMomentum();
        JPH::Vec3 torqueSum = JPH::Vec3::sZero();

        double lastCurrent = 0, lastTorque = 0;
        WheelFrame wf[4];

        // ---- predicted chassis ---------------------------------------------------------------------
        // The sub-steps move a copy of the chassis the way gravity and the tires alone would, so each
        // tire feels what its own force does. With the chassis frozen for a whole Jolt step, one step
        // per frame (Physics::subSteps 1) put 16 ms of tire and bump-stop force on it blind: a 0.3 m
        // flat drop (test bench) bounced 1.2 m and flipped. Jolt's contacts are not in the copy: Jolt
        // is steered onto it below and solves them as usual.
        // Its motion adds up from zero in moved and turned: added to a world position, a sub-step slower
        // than 3 mm/s at 7 m from the origin rounds to nothing or to 3 mm/s, and a parked car wandered.
        struct Chassis { JPH::Vec3 moved; JPH::Quat turned; JPH::RMat44 transform; JPH::Quat rot; JPH::Vec3 com, v, w, up, forward; JPH::Mat44 invInertia; };
        Chassis ch = { JPH::Vec3::sZero(), JPH::Quat::sIdentity(), bodyTransform, rot, com, vLin, vAng, up, forward, invInertia };
        const JPH::Vec3 originFromCom = rot.Conjugated() * (JPH::Vec3(bodyTransform.GetTranslation()) - com);
        const JPH::Vec3 gravity = ctx.mPhysicsSystem->GetGravity() * b.GetMotionProperties()->GetGravityFactor();
        auto advance = [&](JPH::Vec3Arg force, JPH::Vec3Arg torque, double step)
        {
            ch.v += (force * (float)invMass + gravity) * (float)step;
            ch.w += ch.invInertia.Multiply3x3(torque) * (float)step;
            ch.moved += ch.v * (float)step;
            ch.com = com + ch.moved;
            float angle = ch.w.Length() * (float)step;
            if (angle > 1e-9f)
                ch.turned = (JPH::Quat::sRotation(ch.w.Normalized(), angle) * ch.turned).Normalized();
            ch.rot = (ch.turned * rot).Normalized();
            ch.transform = JPH::RMat44::sRotationTranslation(ch.rot, JPH::RVec3(ch.com + ch.rot * originFromCom));
            ch.up = ch.rot * JPH::Vec3::sAxisY();
            ch.forward = ch.rot * JPH::Vec3::sAxisZ();
            ch.invInertia = b.GetMotionProperties()->GetInverseInertiaForRotation(JPH::Mat44::sRotation(ch.rot));
        };

        // ---- ground: one Jolt sphere cast per tire, every ~0.7 ms ------------------------------------
        // A sphere of the tire's radius (2.5x cheaper than a cylinder), from 30 mm above where the wheel
        // is now (predicted chassis), down the chassis' own down axis far enough to cover full droop. The
        // hit is then treated as a plane until the next cast: 6 mm of road at 9 m/s. Cast once per Jolt step, one
        // step per frame ran a tire 15 cm into a ramp or a kerb it had not seen (cars flipped on the track).
        const NoCarFilter bodyFilter;
        const JPH::DefaultBroadPhaseLayerFilter bpFilter = ctx.mPhysicsSystem->GetDefaultBroadPhaseLayerFilter(PhysicsLayers::moving);
        const JPH::DefaultObjectLayerFilter objFilter = ctx.mPhysicsSystem->GetDefaultLayerFilter(PhysicsLayers::moving);
        const double groundCastSeconds = 0.0007;
        const int castEvery = std::max(1, (int)(groundCastSeconds / h + 0.5));
        // A wall is not ground: steeper than ~65 deg from the chassis' up is left to the chassis
        // collider (the tire cylinders in it, see ChassisCompound). Skipped inside the cast, because
        // the sphere is wider than the tire and a wall beside it would hide the floor.
        struct GroundCollector : JPH::ClosestHitCollisionCollector<JPH::CastShapeCollector>
        {
            JPH::Vec3 up;
            void AddHit(const JPH::ShapeCastResult& result) override
            {
                if (-result.mPenetrationAxis.NormalizedOr(-up).Dot(up) > groundMinUp)
                    ClosestHitCollisionCollector::AddHit(result);
            }
        };
        double contactShare = 1.0;      // 1 / tires on the ground
        auto findGround = [&]()
        {
            int contacts = 0;
            for (int i = 0; i < 4; i++)
            {
                Corner& c = corner[i];
                const EndParams& E = P.end[c.end];
                Lookup pose;
                ReadSide(E.table, c.theta, beta, c.side, pose);

                JPH::Vec3 W = JPH::Vec3(ch.transform * J(pose.wheel));
                const float lift = 0.03f;
                const float reach = lift + 0.06f + std::max(0.0f, -ch.v.Dot(ch.up)) * (float)(castEvery * h);     // full droop, and the fall until the next cast

                JPH::SphereShape sphere((float)E.radius);
                sphere.SetEmbedded();
                JPH::RMat44 start = JPH::RMat44::sTranslation(JPH::RVec3(W + ch.up * lift));
                JPH::RShapeCast cast(&sphere, JPH::Vec3::sOne(), start, -ch.up * reach);

                JPH::ShapeCastSettings settings;
                settings.mReturnDeepestPoint = true;
                // The true normal at a triangle's edge. By default Jolt can answer with the triangle's own:
                // a wheel dropping behind a kicker got the ramp's slope from its back edge, and 500 N.
                settings.mActiveEdgeMode = JPH::EActiveEdgeMode::CollideWithAll;
                GroundCollector hit;
                hit.up = ch.up;
                ctx.mPhysicsSystem->GetNarrowPhaseQueryNoLock().CastShape(cast, settings, JPH::RVec3::sZero(), hit, bpFilter, objFilter, bodyFilter);

                c.hasGround = hit.HadHit();
                if (c.hasGround)
                {
                    c.groundPoint = JPH::Vec3(hit.mHit.mContactPointOn2);
                    c.groundNormal = -hit.mHit.mPenetrationAxis.NormalizedOr(-ch.up);
                    contacts++;
                }
            }
            contactShare = contacts > 0 ? 1.0 / contacts : 1.0;
        };

        for (int sub = 0; sub < n; sub++)
        {
            const JPH::Vec3 forceBefore = forceSum, torqueBefore = torqueSum;
            if (sub % castEvery == 0)
                findGround();
            // ESC punch: the forward throttle (= current = torque) can only rise at 1/escPunch per
            // second, so the weight gets to the rear before the full torque does. Lifting, braking
            // and neutral are immediate, and the next squeeze ramps again from where it is.
            if (throttle > 0.0)
                punchThrottle = P.escPunch > 1e-4 ? std::min(throttle, punchThrottle + h / P.escPunch) : throttle;
            else
                punchThrottle = 0;

            // -- 1. kinematics, contact and tire forces at the current state
            for (int i = 0; i < 4; i++)
            {
                Corner& c = corner[i];
                const EndParams& E = P.end[c.end];
                WheelFrame& f = wf[i];
                const double dTh = 0.25 * E.table.dTheta;
                ReadSide(E.table, c.theta, beta, c.side, f.pose);
                ReadSide(E.table, c.theta + dTh, beta, c.side, f.poseUp);
                ReadSide(E.table, c.theta - dTh, beta, c.side, f.poseDown);

                f.W = JPH::Vec3(ch.transform * J(f.pose.wheel));
                f.dWdTheta = ch.rot * J((f.poseUp.wheel - f.poseDown.wheel) * (1.0 / (2 * dTh)));
                f.axleOut = (ch.rot * J(f.pose.axle)).Normalized();
                f.radius = E.radius;
                f.contact = false;
                f.load = 0; f.fx = 0; f.fy = 0; f.dfx = 0; f.pen = 0;

                if (!c.hasGround)
                {
                    f.dCdTheta = f.dWdTheta;
                    f.dPdTheta = f.dWdTheta;
                    f.C = f.W - ch.up * (float)E.radius;
                    continue;
                }

                f.n = c.groundNormal;
                // Lowest point of the tire towards the ground: on the rim circle, pushed half the
                // tread's half-width towards whichever edge leans into the ground (rounded sidewall).
                auto contactPoint = [&](const Lookup& L) -> JPH::Vec3
                {
                    JPH::Vec3 Wp = JPH::Vec3(ch.transform * J(L.wheel));
                    JPH::Vec3 a = (ch.rot * J(L.axle)).Normalized();
                    JPH::Vec3 u = f.n - a * f.n.Dot(a);
                    float ul = u.Length();
                    JPH::Vec3 uh = ul > 1e-6f ? u / ul : f.n;
                    float na = f.n.Dot(a);
                    float edge = na > 0 ? -1.0f : 1.0f;
                    float lean = fabsf(na) * 4.0f;
                    if (lean > 1.0f) lean = 1.0f;
                    return Wp - uh * (float)E.radius + a * (edge * lean * (float)(0.25e-3 * E.treadWidth));
                };
                f.C = contactPoint(f.pose);
                f.dCdTheta = (contactPoint(f.poseUp) - contactPoint(f.poseDown)) / (float)(2 * dTh);
                {
                    // the hub's rotation per unit theta (camber / toe change), from the axle's turn
                    JPH::Vec3 aUp = (ch.rot * J(f.poseUp.axle)).Normalized(), aDown = (ch.rot * J(f.poseDown.axle)).Normalized();
                    JPH::Vec3 spin = f.axleOut.Cross((aUp - aDown) / (float)(2 * dTh));
                    f.dPdTheta = f.dWdTheta + spin.Cross(f.C - f.W);
                }
                f.pen = (c.groundPoint - f.C).Dot(f.n);
                if (f.pen <= 0)
                    continue;

                JPH::Vec3 vC = ch.v + ch.w.Cross(f.C - ch.com) + f.dCdTheta * (float)c.thetaDot;
                double penRate = -vC.Dot(f.n);
                f.load = E.tireRate * f.pen + E.tireDamping * penRate;
                if (f.load <= 0)
                {
                    f.load = 0;
                    continue;
                }
                f.contact = true;

                // Tire frame: forward = axle x normal with the axle pointing to the chassis' right.
                JPH::Vec3 axleRight = f.axleOut * (float)c.side;
                f.fwd = axleRight.Cross(f.n).NormalizedOr(ch.forward);
                f.lat = (axleRight - f.n * axleRight.Dot(f.n)).NormalizedOr(ch.rot * JPH::Vec3::sAxisX());
                f.vx = vC.Dot(f.fwd);
                f.vy = vC.Dot(f.lat);
                f.camber = -asin(Clamp(f.axleOut.Dot(f.n), -1, 1));  // negative = top in (RCKin::Linkage::Camber)

                // Load sensitivity through the contact pressure: rubber gives less friction per newton
                // the harder each mm of tread is pressed, mu ~ (load / width)^-n. The grip setting is
                // the mu at pressRef (a 21 mm front at its static load), so a wide rear carrying the
                // same newtons grips more, and a loaded outside tire loses some.
                const double pressRef = 0.15, pressExp = 0.15;     // N per mm of tread; exponent
                double press = f.load / E.treadWidth;
                f.mu = E.grip * Clamp(pow((press > 1e-3 ? press : 1e-3) / pressRef, -pressExp), 0.6, 1.4);
                double rEff = E.radius - f.pen * 0.33;
                f.radius = rEff;

                // Explicit coupling to the chassis is only stable while the tire's slip damping
                // (force per m/s of slide) cannot reverse the contact point's velocity within one
                // sub-step, or its spring overshoot where the tire grips. Cap at the force that would,
                // shared between the touching tires.
                auto effMass = [&](JPH::Vec3Arg d)
                {
                    JPH::Vec3 r = f.C - ch.com;
                    JPH::Vec3 rd = r.Cross(d);
                    double inv = invMass + rd.Dot(ch.invInertia.Multiply3x3(rd));
                    return inv > 1e-9 ? 1.0 / inv : 1e9;
                };
                const double held = StretchShare(f.vx) / h;
                f.capY = effMass(f.lat) * (fabs(f.vy) + held * fabs(c.stretchY)) / h * contactShare;
                f.capX = effMass(f.fwd) * (fabs(f.vx) + held * fabs(c.stretchX)) / h * contactShare;

                TireOut t0 = Tire(c, c.omega, rEff, f.vx, f.vy, f.load, f.mu, E.tirePeakTanAlpha);
                TireOut t1 = Tire(c, c.omega + 0.5, rEff, f.vx, f.vy, f.load, f.mu, E.tirePeakTanAlpha);
                f.fx = t0.fx;
                f.fy = t0.fy;
                f.dfx = (t1.fx - t0.fx) / 0.5;
                c.slipRatio = (float)t0.slipRatio;
                c.slipAngle = (float)t0.slipAngle;
            }

            // -- 2. drivetrain, implicit in each speed
            {
                const double Rr[4] = { wf[0].radius, wf[1].radius, wf[2].radius, wf[3].radius };
                auto rolling = [&](int i) { return P.end[corner[i].end].rollingResistance * wf[i].load * Rr[i] * tanh(corner[i].omega / 3.0); };
                auto rollingSlope = [&](int i) { double c = cosh(corner[i].omega / 3.0); return P.end[corner[i].end].rollingResistance * wf[i].load * Rr[i] / (3.0 * c * c); };

                // Driven axles: rear always, front too in 4WD. Wheel index pairs (left, right).
                const int axleWheels[2][2] = { { 0, 1 }, { 2, 3 } };
                bool driven[2] = { P.fourWD, true };

                // Carrier inertia: everything that turns with it, in wheel-speed units.
                double Jw = 0;
                double rhsC = 0, slopeC = 0;
                for (int ax = 0; ax < 2; ax++)
                {
                    if (!driven[ax]) continue;
                    for (int k = 0; k < 2; k++)
                    {
                        int i = axleWheels[ax][k];
                        Jw += P.end[ax].wheelInertia;
                        rhsC += -Rr[i] * wf[i].fx - rolling(i);
                        slopeC += -Rr[i] * wf[i].dfx - rollingSlope(i);
                    }
                }

                const double G = P.gearTotal;
                double motorT, motorSlope, current;

                if (!slipping)
                {
                    Motor(G * carrierOmega, fwdSpeed, motorT, motorSlope, current);
                    double Jc = P.motorInertia * G * G + Jw;
                    double rhs = G * motorT + rhsC;
                    double slope = G * G * motorSlope + slopeC;
                    double Jlocked = Jc - h * (slope < 0 ? slope : 0);
                    double newOmega = MotorFriction(G * (carrierOmega + h * rhs / Jlocked), Jlocked / (G * G), h, motorT) / G;

                    // Torque the slipper would have to carry to keep the motor locked to the carrier.
                    if (P.slipperTorque > 0)
                    {
                        double carrierTorque = G * motorT - P.motorInertia * G * G * (newOmega - carrierOmega) / h;
                        double spurTorque = carrierTorque / P.gearTransmission;
                        if (fabs(spurTorque) > P.slipperTorque)
                        {
                            slipping = true;
                            motorOmega = G * carrierOmega;
                        }
                    }
                    if (!slipping)
                    {
                        carrierOmega = newOmega;
                        motorOmega = G * carrierOmega;
                    }
                    lastCurrent = current;
                    lastTorque = motorT;
                }
                if (slipping)
                {
                    // Motor + spur on one side of the slipper, everything else on the other; the
                    // pads pass slipperTorque one way or the other until the two speeds meet.
                    double g1 = P.gearPinionSpur, g2 = P.gearTransmission;
                    double spurSpeed = motorOmega / g1;
                    double shaftSpeed = g2 * carrierOmega;
                    double rel = spurSpeed - shaftSpeed;
                    double Ts = P.slipperTorque * (rel >= 0 ? 1.0 : -1.0);

                    Motor(motorOmega, fwdSpeed, motorT, motorSlope, current);
                    double Jmotor = P.motorInertia - h * (motorSlope < 0 ? motorSlope : 0);
                    double newMotor = MotorFriction(motorOmega + h * (motorT - Ts / g1) / Jmotor, Jmotor, h, motorT);
                    double newCarrier = carrierOmega + h * (g2 * Ts + rhsC) / (Jw - h * (slopeC < 0 ? slopeC : 0));
                    double relNew = newMotor / g1 - g2 * newCarrier;
                    if ((rel >= 0) != (relNew >= 0))
                    {
                        // Speeds crossed: lock, conserving angular momentum across the clutch.
                        double Jm = P.motorInertia * G * G;
                        carrierOmega = (Jm * (newMotor / G) + Jw * newCarrier) / (Jm + Jw);
                        motorOmega = G * carrierOmega;
                        slipping = false;
                    }
                    else
                    {
                        motorOmega = newMotor;
                        carrierOmega = newCarrier;
                    }
                    lastCurrent = current;
                    lastTorque = motorT;
                }

                // Differentials: half the left/right speed difference per driven axle.
                for (int ax = 0; ax < 2; ax++)
                {
                    int L = axleWheels[ax][0], R = axleWheels[ax][1];
                    if (!driven[ax])
                    {
                        // Free-rolling wheels, implicit each.
                        for (int k = 0; k < 2; k++)
                        {
                            int i = axleWheels[ax][k];
                            double I = P.end[ax].wheelInertia;
                            double rhs = -Rr[i] * wf[i].fx - rolling(i);
                            double slope = -Rr[i] * wf[i].dfx - rollingSlope(i);
                            corner[i].omega += h * rhs / (I - h * (slope < 0 ? slope : 0));
                        }
                        continue;
                    }
                    double I = P.end[ax].wheelInertia;
                    double& d = diffOmega[ax];
                    if (P.diffType[ax] == 2)
                    {
                        d = 0;
                    }
                    else
                    {
                        double rhs = -Rr[L] * wf[L].fx + Rr[R] * wf[R].fx - rolling(L) + rolling(R);
                        double slope = -Rr[L] * wf[L].dfx - Rr[R] * wf[R].dfx - rollingSlope(L) - rollingSlope(R);
                        if (P.diffType[ax] == 0)
                        {
                            // Gear diff: the oil is a viscous coupling between the two outputs.
                            rhs -= 4.0 * P.diffViscous[ax] * d;
                            slope -= 4.0 * P.diffViscous[ax];
                            d += h * rhs / (2 * I - h * (slope < 0 ? slope : 0));
                        }
                        else
                        {
                            // Ball diff: locked until the side-to-side torque beats the thrust
                            // spring, then slips at that torque. Stiff viscous coupling, clamped.
                            const double stiff = 0.05;
                            double coupling = Clamp(4.0 * stiff * d, -2.0 * P.ballDiffTorque, 2.0 * P.ballDiffTorque);
                            bool clamped = fabs(4.0 * stiff * d) > 2.0 * P.ballDiffTorque;
                            rhs -= coupling;
                            if (!clamped) slope -= 4.0 * stiff;
                            d += h * rhs / (2 * I - h * (slope < 0 ? slope : 0));
                        }
                    }
                    corner[L].omega = carrierOmega + d;
                    corner[R].omega = carrierOmega - d;
                }
            }

            // -- 3. suspension, tire forces to the chassis
            double travel[4];
            for (int i = 0; i < 4; i++)
                travel[i] = wf[i].pose.wheel.y;     // only differences across an axle are used

            for (int i = 0; i < 4; i++)
            {
                Corner& c = corner[i];
                const EndParams& E = P.end[c.end];
                WheelFrame& f = wf[i];
                const double dTh = 0.25 * E.table.dTheta;

                // Tire force, re-evaluated at the spin speed the drivetrain just settled on.
                JPH::Vec3 F = JPH::Vec3::sZero();
                if (f.contact)
                {
                    TireOut t = Tire(c, c.omega, f.radius, f.vx, f.vy, f.load, f.mu, E.tirePeakTanAlpha);
                    double fx = t.fx, fy = t.fy;
                    // Camber thrust, towards the side the top of the tire leans.
                    JPH::Vec3 outwardFlat = (f.axleOut - f.n * f.axleOut.Dot(f.n)).NormalizedOr(f.lat);
                    double camberThrust = 0.5 * f.camber * f.load;      // N, per rad of inclination
                    fy += camberThrust * outwardFlat.Dot(f.lat);
                    if (fabs(fy) > f.capY && fy * f.vy < 0) fy = fy > 0 ? f.capY : -f.capY;
                    if (fabs(fx) > f.capX && fx * f.vx < 0 && fabs(c.omega * f.radius) < fabs(f.vx)) fx = fx > 0 ? f.capX : -f.capX;
                    F = f.n * (float)f.load + f.fwd * (float)fx + f.lat * (float)fy;
                    c.fx = (float)fx; c.fy = (float)fy; c.mu = (float)f.mu;
                    Stretch(c, c.omega * f.radius - f.vx, f.vy, f.vx, E.tirePeakTanAlpha, h);
                }
                else
                {
                    c.fx = 0; c.fy = 0; c.mu = 0;
                    c.stretchX = c.stretchY = 0;
                }

                // Generalised forces on the arm angle.
                double dLs = (f.poseUp.shockLength - f.poseDown.shockLength) / (2 * dTh);
                double Ls = f.pose.shockLength;
                double vLs = dLs * c.thetaDot;
                const RCKin::CornerTable& T = E.table;

                double spring = E.springForceStatic + E.springRate * (T.shockLengthStatic - Ls);
                if (spring < 0) spring = 0;
                double stop = 0;
                const double kStop = 30000.0, cStop = 40.0;
                if (Ls > T.shockLengthMax) stop -= kStop * (Ls - T.shockLengthMax) + (vLs > 0 ? cStop * vLs : 0);
                if (Ls < T.shockLengthMin) stop += kStop * (T.shockLengthMin - Ls) - (vLs < 0 ? cStop * vLs : 0);
                double shockForce = spring + stop;                       // + = pushes the shock longer
                peakStop = std::max(peakStop, (float)fabs(stop));
                peakLoad = std::max(peakLoad, (float)f.load);
                double Q = shockForce * dLs;
                double dampLin = E.dampLinear + E.dampQuadratic * fabs(vLs);    // damper, treated implicitly

                // Anti-roll bar: opposes the difference in wheel height across the axle.
                int other = (i % 2 == 0) ? i + 1 : i - 1;
                double dWy = (f.poseUp.wheel.y - f.poseDown.wheel.y) / (2 * dTh);
                Q += -E.arbRate * (travel[i] - travel[other]) * dWy;

                // The tire force on the arm. Load and side force act on the hub's material point at
                // the contact (dPdTheta): the contact LOCUS also slides across the tread as the camber
                // changes, and taking that as the lever made each rear's toe-in side force (1.3x its
                // load) jack the rear 15-18 mm down at any speed. Drive / brake force acts through the
                // wheel CENTRE's path: its torque goes back to the chassis through the driveshaft
                // (motor drive and motor brake, both inboard) -- the hinge pins' anti-squat.
                double qNormal = 0, qLong = 0, qLat = 0;
                if (f.contact)
                {
                    double fxPart = (double)F.Dot(f.fwd), fyPart = (double)F.Dot(f.lat);
                    qNormal = (double)(f.n * (float)f.load).Dot(f.dPdTheta);
                    qLong = (double)(f.fwd * (float)fxPart).Dot(f.dWdTheta);
                    qLat = (double)(f.lat * (float)fyPart).Dot(f.dPdTheta);
                }
                Q += qNormal + qLong + qLat;
                // Readout: each part as the vertical force at the wheel that would do the same to
                // the arm (+ = pushes the wheel up into its travel).
                bool canRead = f.contact && fabs(dWy) > 1e-6;
                c.jackNormal = canRead ? (float)(qNormal / dWy) : 0.0f;
                c.jackLong = canRead ? (float)(qLong / dWy) : 0.0f;
                c.jackLat = canRead ? (float)(qLat / dWy) : 0.0f;
                // No gravity / chassis-acceleration term on purpose. The unsprung masses are part
                // of the Jolt body's mass (Jolt already applies their weight), and theta is motion
                // RELATIVE to the chassis -- the term would be m_u (g - a_chassis), and a_chassis
                // can only be estimated by differencing Jolt's velocities, which is noisy enough
                // (+-100 m/s^2 step to step) to pump the suspension. Dropping it neglects the
                // unsprung mass's "added mass" on the chassis, a few % of the total.

                double M = E.unsprungMass * (double)f.dWdTheta.LengthSq() + E.armInertia;
                double cTheta = dampLin * dLs * dLs;
                if (f.contact)
                {
                    double nC = f.dCdTheta.Dot(f.n);
                    cTheta += E.tireDamping * nC * nC;
                }
                c.thetaDot = (c.thetaDot + h * Q / M) / (1.0 + h * cTheta / M);
                // The physical acceleration -- NOT the finite difference of thetaDot, which would
                // also carry the clamp below and fire it into the chassis as a huge reaction.
                double thetaAcc = (Q - cTheta * c.thetaDot) / M;
                c.theta += h * c.thetaDot;
                double lo = T.theta0, hi = T.theta0 + T.dTheta * (T.nTheta - 1);
                if (c.theta < lo) { c.theta = lo; if (c.thetaDot < 0) c.thetaDot = 0; }
                if (c.theta > hi) { c.theta = hi; if (c.thetaDot > 0) c.thetaDot = 0; }

                // To the chassis: the full tire force where it acts, minus what went into
                // accelerating the unsprung mass along its path.
                JPH::Vec3 inertial = f.dWdTheta * (float)(-E.unsprungMass * thetaAcc);
                forceSum += F + inertial;
                torqueSum += (f.C - ch.com).Cross(F) + (f.W - ch.com).Cross(inertial);

                c.spin += c.omega * h;
                c.load = (float)f.load;
                c.contact = f.contact;
                c.shockLength = (float)Ls;
            }
            advance(forceSum - forceBefore, torqueSum - torqueBefore, h);
        }

        UpdateColliderGate(up, dt);

        // Jolt is steered onto the predicted chassis: the force and torque that make its step move the
        // body by exactly the predicted displacement and rotation (Jolt: v += a dt, then x += v dt), and
        // the rest of the predicted velocity carried into the next step. Handing it the mean force gave
        // the right velocity at the wrong place: a hard hit mid-step (a marker disc's edge) left the
        // chassis ~1 cm off the prediction, felt by the next step's tires as 100 N spikes.
        JPH::Vec3 meanVelocity = ch.moved / (float)dt;
        JPH::Vec3 meanAngular = ch.turned.GetAngularVelocity((float)dt);
        JPH::Vec3 force = ((meanVelocity - vLin) / (float)dt - gravity) / (float)invMass;
        JPH::Vec3 torque = invInertia.Inversed3x3().Multiply3x3((meanAngular - vAng) / (float)dt);
        JPH::Vec3 nextCarryVelocity = ch.v - meanVelocity;
        JPH::Vec3 nextCarryAngular = ch.w - meanAngular;

        // Drivetrain reaction. The tire force is applied at the contact patch, and that ALREADY
        // carries the drive torque's reaction (bearing force at the axle + the gearbox's -T couple
        // == the same force at the ground, while the wheel is in torque balance). What is left is
        // the part of the torque that went into spinning the drivetrain up or down: the chassis
        // gets minus the rate of change of its angular momentum about the axle direction. That is
        // what pitches the car when the wheels spin up in the air, or lock under brakes.
        {
            JPH::Vec3 right = rot * JPH::Vec3::sAxisX();
            double momentumNow = DrivetrainMomentum();
            torque -= right * (float)((momentumNow - momentumBefore) / dt);
        }

        // Spinning wheels are gyroscopes: turning the chassis tilts their angular momentum.
        {
            JPH::Vec3 right = rot * JPH::Vec3::sAxisX();
            double L = 0;
            for (int i = 0; i < 4; i++)
                L += P.end[corner[i].end].wheelInertia * corner[i].omega;
            L += P.motorInertia * motorOmega;    // the rotor, mid-motor: axis across the car
            torque -= vAng.Cross(right * (float)L);
        }

        // Aero. Every element sees the air at its own point (still air): linear + angular velocity,
        // so pitch and yaw rates damp themselves through the wing.
        {
            const JPH::Vec3 right = rot * JPH::Vec3::sAxisX();
            auto pointVelocity = [&](JPH::Vec3Arg p) { return vLin + vAng.Cross(p - com); };
            auto apply = [&](JPH::Vec3Arg p, JPH::Vec3Arg f) { force += f; torque += (p - com).Cross(f); };

            // Body + wheels drag.
            {
                JPH::Vec3 p = JPH::Vec3(bodyTransform * J(P.dragPoint));
                JPH::Vec3 v = pointVelocity(p);
                double speed = v.Length();
                if (speed > 0.1)
                    apply(p, -v * (float)(0.5 * airDensity * P.dragArea * speed));
            }

            // Body downforce, forward flow only.
            {
                JPH::Vec3 p = JPH::Vec3(bodyTransform * J(P.bodyLiftPoint));
                double vf = pointVelocity(p).Dot(forward);
                if (vf > 0.1)
                    apply(p, -up * (float)(0.5 * airDensity * vf * vf * P.bodyLiftArea));
            }

            // Wing: lift and drag from the flow in the chassis pitch plane, with the angle of attack
            // that flow makes (chassis pitch vs flight path, pitch rate); endplates take the cross flow.
            {
                JPH::Vec3 p = JPH::Vec3(bodyTransform * J(P.wingPoint));
                JPH::Vec3 v = pointVelocity(p);
                double u = v.Dot(forward), w = v.Dot(up), l = v.Dot(right);
                double v2 = u * u + w * w;
                if (v2 > 0.01)
                {
                    double vpp = sqrt(v2);
                    // Air coming from above the wing (w > 0: wing rising / nose pitched down along
                    // the path) raises the downforce angle.
                    double alpha = P.wingAngle + atan2(w, u);
                    double cl, cd;
                    WingCoefficients(alpha, cl, cd);
                    JPH::Vec3 wind = -(forward * (float)u + up * (float)w) / (float)vpp;   // where the air goes
                    JPH::Vec3 downDir = wind.Cross(right);                                  // -up in plain forward flow
                    double qA = 0.5 * airDensity * v2 * P.wingArea;
                    apply(p, downDir * (float)(qA * cl) + wind * (float)(qA * cd));
                }
                if (fabs(l) > 0.05)
                    apply(p, -right * (float)(0.5 * airDensity * 1.2 * P.wingSideArea * l * fabs(l)));
            }
        }

        // Chassis bottom on the ground. With the car on its wheels the rigid tub / skid colliders are
        // gated off (Jolt's contacts on them threw the car on flat ground), so nothing else stops a
        // hard landing or a bottomed-out suspension from sinking the chassis into the floor. Each
        // probe casts down like a tire and, below the surface, gets a stiff damped spring plus skid
        // friction -- forces only along the contact, only pushing, so no rogue impulses.
        probesTouching = 0;
        probeDeepest = 0;
        if (!chassisColliders.load(std::memory_order_relaxed) && probeCount > 0)
        {
            const double kProbe = 30000.0, cProbe = 60.0;   // per probe: N/m, N/(m/s)
            float skidMu = collisionDebug.friction[partSkid].load(std::memory_order_relaxed);
            const NoCarFilter bodyFilter;
            const JPH::DefaultBroadPhaseLayerFilter bpFilter = ctx.mPhysicsSystem->GetDefaultBroadPhaseLayerFilter(PhysicsLayers::moving);
            const JPH::DefaultObjectLayerFilter objFilter = ctx.mPhysicsSystem->GetDefaultLayerFilter(PhysicsLayers::moving);
            JPH::SphereShape sphere(0.002f);
            sphere.SetEmbedded();
            const float lift = 0.03f, reach = lift + 0.03f;
            for (int k = 0; k < probeCount; k++)
            {
                JPH::Vec3 p = JPH::Vec3(bodyTransform * J(probe[k]));
                JPH::RShapeCast cast(&sphere, JPH::Vec3::sOne(), JPH::RMat44::sTranslation(JPH::RVec3(p + up * lift)), -up * reach);
                JPH::ShapeCastSettings settings;
                settings.mReturnDeepestPoint = true;
                JPH::ClosestHitCollisionCollector<JPH::CastShapeCollector> hit;
                ctx.mPhysicsSystem->GetNarrowPhaseQueryNoLock().CastShape(cast, settings, JPH::RVec3::sZero(), hit, bpFilter, objFilter, bodyFilter);
                if (!hit.HadHit())
                    continue;
                JPH::Vec3 n = -hit.mHit.mPenetrationAxis.NormalizedOr(-up);
                if (n.Dot(up) <= groundMinUp)
                    continue;                               // walls stay with the tire cylinders
                double pen = (JPH::Vec3(hit.mHit.mContactPointOn2) - p).Dot(n);
                if (pen <= 0)
                    continue;
                JPH::Vec3 v = vLin + vAng.Cross(p - com);
                double vn = v.Dot(n);
                double fn = kProbe * pen - cProbe * vn;
                if (fn <= 0)
                    continue;
                JPH::Vec3 vt = v - n * (float)vn;
                double vtLen = vt.Length();
                JPH::Vec3 F = n * (float)fn;
                if (vtLen > 1e-4)
                {
                    // Coulomb, capped at what would stop the slide within the step (mass ~ the car's)
                    double ft = skidMu * fn;
                    double stop = vtLen / (invMass * dt);
                    F -= vt * (float)((ft < stop ? ft : stop) / vtLen);
                }
                force += F;
                torque += (p - com).Cross(F);
                probesTouching++;
                if ((float)pen > probeDeepest) probeDeepest = (float)pen;
            }
        }

        bool stateFinite = isfinite(carrierOmega) && isfinite(motorOmega);
        for (int i = 0; i < 4; i++)
            stateFinite &= isfinite(corner[i].theta) && isfinite(corner[i].thetaDot) && isfinite(corner[i].omega);
        if (!finiteV(force) || !finiteV(torque) || !stateFinite)
        {
            // Never hand Jolt a NaN: drop this step's forces and put the corners back at rest.
            for (int i = 0; i < 4; i++)
            {
                if (!isfinite(corner[i].theta) || !isfinite(corner[i].thetaDot)) { corner[i].theta = P.end[corner[i].end].table.thetaStatic; corner[i].thetaDot = 0; }
                if (!isfinite(corner[i].omega)) corner[i].omega = 0;
                corner[i].stretchX = corner[i].stretchY = 0;
            }
            if (!isfinite(carrierOmega)) carrierOmega = 0;
            if (!isfinite(motorOmega)) motorOmega = 0;
            if (!finiteV(force) || !finiteV(torque))
            {
                if (!ctx.mIsFirstStep)
                {
                    b.AddForce(-appliedForce);
                    b.AddTorque(-appliedTorque);
                }
                appliedForce = JPH::Vec3::sZero();
                appliedTorque = JPH::Vec3::sZero();
                return;
            }
        }
        // Jolt clears a body's accumulated force and torque only after the LAST collision step of
        // an Update (PhysicsSystem::CheckSleepAndUpdateBounds, `if (ioStep->mIsLast)`), not after
        // every step -- a plain AddForce here would pile up, step after step, into ~n/2 times the
        // intended force. So add only the change from what this listener applied last step, which
        // also leaves anything else's AddForce on this body alone.
        if (ctx.mIsFirstStep)
        {
            appliedForce = JPH::Vec3::sZero();
            appliedTorque = JPH::Vec3::sZero();
        }
        b.AddForce(force - appliedForce);
        b.AddTorque(torque - appliedTorque);
        appliedForce = force;
        appliedTorque = torque;
        carryVelocity = nextCarryVelocity;
        carryAngular = nextCarryAngular;
        steered = true;
        steeredVelocity = vLin + (force * (float)invMass + gravity) * (float)dt;
        steeredAngular = vAng + invInertia.Multiply3x3(torque) * (float)dt;
        steeredFrom = com;
        steeredTime = (float)dt;

        motorCurrent = (float)lastCurrent;
        motorTorque = (float)lastTorque;
        motorRPM = (float)(motorOmega * 60.0 / (2 * pi));
        for (int i = 0; i < 4; i++)
        {
            const Lookup& L = wf[i].pose;
            V3 axle = L.axle;
            corner[i].camber = (float)(RCKin::Linkage::Camber(axle) * 180 / pi);
            corner[i].toe = (float)(atan2(axle.z * corner[i].side, sqrt(axle.x * axle.x + axle.y * axle.y)) * 180 / pi);   // + = toe in, both sides
            const RCKin::CornerTable& T = P.end[corner[i].end].table;
            corner[i].travel = (float)((L.wheel.y - T.At(RCKin::itStaticClamp(T, T.thetaStatic), T.nBeta / 2).wheel[1]) * 1000.0);
        }
    }

    // =============================================================================================
    // Build: components -> Params + tables
    // =============================================================================================

    // The real tire's radius (setup tireDiameter*), vs the geometry's wheelRadius* = the 3D model's tire.
    static double TireRadius(const Components::RCBuggy& s, int end)
    {
        return Clamp((end == 0 ? Pos(s.tireDiameterFront, 77.0) : Pos(s.tireDiameterRear, 81.0)) * 0.5e-3, 0.01, 0.1);
    }
    static double TireWidth(const Components::RCBuggy& s, int end)
    {
        return Clamp(end == 0 ? Pos(s.tireWidthFront, 21.0) : Pos(s.tireWidthRear, 40.0), 5.0, 120.0) * 1e-3;
    }
    // Outside of a tire to the outside of the other, at the wider end. 0 without a geometry.
    static float CarWidth(World::Entity car)
    {
        if (!car.Has<Components::RCBuggyGeometry>())
            return 0.0f;
        const Components::RCBuggyGeometry& g = car.Get<Components::RCBuggyGeometry>();
        const Components::RCBuggy& s = car.Get<Components::RCBuggy>();
        double front = 2.0 * fabs(ToV3(g.frontWheelCenter).x) + TireWidth(s, 0);
        double rear = 2.0 * fabs(ToV3(g.rearWheelCenter).x) + TireWidth(s, 1);
        return (float)std::max(front, rear);
    }
    static bool HasRocker(const Components::RCBuggyGeometry& g, int end)
    {
        return RCKin::Length(ToV3(end == 0 ? g.frontRockerAxis : g.rearRockerAxis)) > 1e-6;
    }
    static RCKin::EndGeometry ReadEndGeometry(const Components::RCBuggyGeometry& g, int end, const Components::RCBuggy* tires = nullptr)
    {
        RCKin::EndGeometry e;
        if (end == 0)
        {
            e.lowerInner = ToV3(g.frontLowerInner);
            e.lowerAxis = ToV3(g.frontLowerAxis);
            e.lowerOuter = ToV3(g.frontLowerOuter);
            e.upperInner = ToV3(g.frontUpperInner);
            e.upperOuter = ToV3(g.frontUpperOuter);
            e.wheelCenter = ToV3(g.frontWheelCenter);
            e.axle = ToV3(g.frontAxle);
            e.shockTop = ToV3(g.frontShockTop);
            e.shockBottom = ToV3(g.frontShockBottom);
            e.wheelRadius = Pos(g.wheelRadiusFront, 0.0425);
            e.steered = true;
            e.kingpinTop = ToV3(g.frontKingpinTop);
            e.kingpinBottom = ToV3(g.frontKingpinBottom);
            e.tieInner = ToV3(g.frontTieInner);
            e.tieOuter = ToV3(g.frontTieOuter);
            e.bellcrankPivot = ToV3(g.frontBellcrankPivot);
            e.bellcrankAxis = ToV3(g.frontBellcrankAxis);
        }
        else
        {
            e.lowerInner = ToV3(g.rearLowerInner);
            e.lowerAxis = ToV3(g.rearLowerAxis);
            e.lowerOuter = ToV3(g.rearLowerOuter);
            e.upperInner = ToV3(g.rearUpperInner);
            e.upperOuter = ToV3(g.rearUpperOuter);
            e.wheelCenter = ToV3(g.rearWheelCenter);
            e.axle = ToV3(g.rearAxle);
            e.shockTop = ToV3(g.rearShockTop);
            e.shockBottom = ToV3(g.rearShockBottom);
            e.wheelRadius = Pos(g.wheelRadiusRear, 0.0434);
            e.steered = false;
        }
        e.rocker = HasRocker(g, end);
        e.pushrodOuter = ToV3(end == 0 ? g.frontPushrodOuter : g.rearPushrodOuter);
        e.pushrodInner = ToV3(end == 0 ? g.frontPushrodInner : g.rearPushrodInner);
        e.rockerPivot = ToV3(end == 0 ? g.frontRockerPivot : g.rearRockerPivot);
        e.rockerAxis = ToV3(end == 0 ? g.frontRockerAxis : g.rearRockerAxis);
        if (RCKin::Length(e.lowerAxis) < 1e-6) e.lowerAxis = V3(0, 0, 1);
        if (RCKin::Length(e.axle) < 1e-6) e.axle = V3(1, 0, 0);
        if (e.steered && RCKin::Length(e.bellcrankAxis) < 1e-6) e.bellcrankAxis = V3(0, 1, 0);
        if (tires)
            e.wheelRadius = TireRadius(*tires, end);
        return e;
    }

    // Static wheel loads from the body's real mass and centre of mass, split front/rear by the lever
    // rule on the static wheel-centre Z. Left/right equal.
    static bool BuildParams(const Components::RCBuggy& s, const Components::RCBuggyGeometry& g, double totalMass, V3 com, double gravity, Params& P, String& error)
    {
        P.fourWD = s.fourWheelDrive != 0;
        P.totalMass = totalMass;
        P.centerOfMass = com;

        // ---- motor: wind -> kV and resistance. kV ~ 38500 / turns matches the ROAR-spec sensored
        // motors (17.5T ~ 2200, 13.5T ~ 2850, 10.5T ~ 3650 rpm/V); the phase resistance grows with
        // the square of the turns (17.5T ~ 49 mOhm). Timing advance trades torque for revs.
        double turns = Clamp(Pos(s.motorTurns, 17.5), 2.0, 40.0);
        double timing = Clamp(Fin(s.motorTiming, 0.0), 0.0, 70.0);
        double kv = 38500.0 / turns * (1.0 + 0.006 * timing);
        P.kvRad = kv * 2 * pi / 60.0;
        P.kt = 1.0 / P.kvRad;
        P.resistance = 1.6e-4 * turns * turns * (1.0 + 0.003 * timing) + Pos(s.batteryResistance, 0.006);
        P.noLoadTorque = P.kt * 2.5;                    // ~2.5 A no-load current: bearings, iron, gear mesh
        P.drivetrainLoss = 1.0 - Clamp(Pos(s.drivetrainEfficiency, 0.93), 0.5, 1.0);
        P.batteryVoltage = Pos(s.batteryVoltage, 7.6);
        P.currentLimit = Pos(s.currentLimit, 180.0);
        P.dragBrake = Clamp(Fin(s.dragBrake, 0.05), 0, 1);
        P.brakeStrength = Clamp(Fin(s.brakeStrength, 0.8), 0, 1);
        P.reverseStrength = Clamp(Fin(s.reverseStrength, 0.5), 0, 1);
        P.motorInertia = 8.0e-7;                        // 12.5 mm rotor + pinion

        // ---- gearing
        double pinion = s.pinion > 0 ? (double)s.pinion : 32.0;
        double spur = s.spur > 0 ? (double)s.spur : 69.0;
        P.gearPinionSpur = spur / pinion;
        P.gearTransmission = Pos(s.transmissionRatio, 2.6);
        P.gearTotal = P.gearPinionSpur * P.gearTransmission;
        P.slipperTorque = Fin(s.slipperTorque, 0) > 0 ? (double)s.slipperTorque : 0;

        // ---- diffs. A gear diff's oil couples its two outputs; 2.5e-8 N.m.s per cSt puts 80k on
        // the order of a tenth of a N.m at 40 rad/s of wheel speed difference -- noticeably locked
        // under power with an inside wheel unloaded, nearly free in a steady corner.
        P.diffType[0] = s.frontDiffType <= 2 ? s.frontDiffType : 0;
        P.diffType[1] = s.rearDiffType <= 2 ? s.rearDiffType : 0;
        P.diffViscous[0] = 2.5e-8 * Pos(s.frontDiffOil, 10000);
        P.diffViscous[1] = 2.5e-8 * Pos(s.rearDiffOil, 80000);
        P.ballDiffTorque = Pos(s.ballDiffTorque, 0.15);

        // ---- steering
        P.steeringThrow = Clamp(Pos(s.steeringThrow, 22.0), 1.0, 45.0) * pi / 180.0;
        P.servoRate = (pi / 3.0) / Clamp(Pos(s.servoSpeed, 0.07), 0.02, 1.0);

        // ---- aero: 1/10 buggy body + wheels ~0.016 m^2 of drag area (wing excluded: it has its own
        // drag); a 165 x 55 mm wing with a gurney, ~55 x 50 mm endplates. See WingCoefficients.
        P.dragArea = 0.016;
        P.wingArea = 0.165 * 0.055;
        P.wingAngle = Clamp(Fin(s.wingAngle, 3.0), -5.0, 20.0) * pi / 180.0;
        P.wingSideArea = 2 * 0.055 * 0.050;
        P.bodyLiftArea = 0.0015;
        V3 rearWheel = ToV3(g.rearWheelCenter);
        V3 frontWheel = ToV3(g.frontWheelCenter);
        P.wingPoint = V3(0, 0.12, rearWheel.z - 0.075);
        P.bodyLiftPoint = V3(0, 0.05, frontWheel.z - 0.02);
        P.dragPoint = V3(0, 0.05, 0.5 * (frontWheel.z + rearWheel.z));
        P.driveshaftInner = ToV3(g.driveshaftInner);
        const double tanAlphaCar = tan(Clamp(Pos(s.tirePeakSlipAngle, 20.0), 3.0, 45.0) * pi / 180.0);
        P.escPunch = Clamp(Fin(s.escPunch, 0.15), 0.0, 2.0);
        P.tirePeakSlipRatio = Clamp(Pos(s.tirePeakSlipRatio, 0.15), 0.03, 1.0);
        // The curve's tail: sin(C pi / 2) is what a full slide keeps, so C = 2 - 2 asin(slide) / pi
        // (slide 0.81 -> C 1.4). Below 1.05 the curve would have no peak to speak of.
        double slide = Clamp(Pos(s.tireSlideGrip, 0.81), 0.3, 0.995);
        P.tireShapeC = Clamp(2.0 - 2.0 * asin(slide) / pi, 1.05, 1.9);
        P.tireShapeB = tan(pi / (2.0 * P.tireShapeC));

        // ---- per end
        double wheelbase = frontWheel.z - rearWheel.z;
        if (wheelbase < 0.05)
        {
            error = "the front wheel centre must be ahead (+Z) of the rear one";
            return false;
        }
        double frontShare = Clamp((com.z - rearWheel.z) / wheelbase, 0.05, 0.95);
        double chassisBottom = Fin(g.chassisBottom, 0.0223);

        for (int end = 0; end < 2; end++)
        {
            EndParams& E = P.end[end];
            bool front = end == 0;
            E.geometry = ReadEndGeometry(g, end, &s);
            E.radius = E.geometry.wheelRadius;
            E.width = front ? Pos(g.wheelWidthFront, 0.0325) : Pos(g.wheelWidthRear, 0.0517);   // the 3D model's tire
            E.unsprungMass = (front ? Pos(s.unsprungMassFront, 60) : Pos(s.unsprungMassRear, 85)) * 1e-3;
            E.rollingResistance = Clamp(front ? Fin(s.rollingResistanceFront, 0.025) : Fin(s.rollingResistanceRear, 0.05), 0.0, 0.5);
            E.shockMass = (front ? Pos(s.shockMassFront, 21) : Pos(s.shockMassRear, 24)) * 1e-3;
            E.armInertia = 0.008 * 0.073 * 0.073 / 3.0;
            E.wheelInertia = (front ? 0.035 : 0.050) * E.radius * E.radius * 0.6;
            E.tireRate = (front ? Pos(s.tireRateFront, 6.0) : Pos(s.tireRateRear, 8.0)) * 1000.0;
            E.tireDamping = 2.0 * 0.15 * sqrt(E.tireRate * E.unsprungMass);
            E.grip = (front ? Pos(s.tireGripFront, 1.6) : Pos(s.tireGripRear, 1.8)) * Pos(s.surfaceGrip, 1.0);
            E.staticLoad = totalMass * gravity * (front ? frontShare : 1.0 - frontShare) * 0.5;
            E.treadWidth = Clamp(front ? Pos(s.tireWidthFront, 21.0) : Pos(s.tireWidthRear, 40.0), 5.0, 120.0);
            // The setup's tire is the one the car drives on (cast, colliders); the 3D wheel is
            // scaled from the model's tire to it.
            E.visualRadialScale = E.radius / (front ? Pos(g.wheelRadiusFront, 0.0425) : Pos(g.wheelRadiusRear, 0.0434));
            E.visualWidthScale = E.treadWidth * 1e-3 / E.width;
            E.width = E.treadWidth * 1e-3;

            double rideHeight = (front ? Pos(s.rideHeightFront, 13.0) : Pos(s.rideHeightRear, 13.0)) * 1e-3;
            double stroke = (front ? Pos(s.shockStrokeFront, 23.0) : Pos(s.shockStrokeRear, 29.0)) * 1e-3;
            double lengthMax = (front ? Fin(s.shockLengthFront, 0) : Fin(s.shockLengthRear, 0)) * 1e-3;

            RCKin::BuildSettings bs;
            double deflection = E.staticLoad / E.tireRate;
            // In the static pose the ground sits (chassisBottom - rideHeight) above the model origin.
            bs.wheelCenterHeight = chassisBottom - rideHeight + E.radius - deflection;
            bs.camber = (front ? Fin(s.camberFront, -2.0) : Fin(s.camberRear, -2.0)) * pi / 180.0;
            bs.toe = front ? Fin(s.toeFront, -0.5) * pi / 180.0 : 0.0;
            bs.shockLengthMax = lengthMax > 0 ? lengthMax : 0;
            bs.shockStroke = stroke;
            bs.steeringThrow = P.steeringThrow;
            E.table = RCKin::BuildCorner(E.geometry, bs);
            if (!E.table.ok)
            {
                error = std::format("{} suspension: {}", front ? "front" : "rear", E.table.error);
                return false;
            }

            // Motion ratio and static shock force from the table around the static pose.
            const RCKin::CornerTable& T = E.table;
            int ib = T.nBeta / 2;
            int it = RCKin::itStaticClamp(T, T.thetaStatic);
            int i0 = it > 0 ? it - 1 : it, i1 = it < T.nTheta - 1 ? it + 1 : it;
            double dTheta = (i1 - i0) * T.dTheta;
            double dLs = (T.At(i1, ib).shockLength - T.At(i0, ib).shockLength) / dTheta;
            double dWy = (T.At(i1, ib).wheel[1] - T.At(i0, ib).wheel[1]) / dTheta;
            E.motionRatio = fabs(dWy) > 1e-9 ? -dLs / dWy : 0.6;

            // Static balance of the arm: the spring holds the tire load through the linkage's
            // leverage. This IS the preload. (The whole tire load, unsprung weight included: the
            // step carries that weight in the Jolt body, see OnStep.)
            E.springForceStatic = fabs(dLs) > 1e-9 ? (E.staticLoad * dWy) / (-dLs) : 0;
            if (E.springForceStatic < 0) E.springForceStatic = 0;
            E.springRate = (front ? Pos(s.springRateFront, 3.5) : Pos(s.springRateRear, 2.3)) * lbPerInToNPerM;

            // Damper: laminar (Hagen-Poiseuille) flow through the piston holes plus an orifice loss.
            double bore = Pos(s.shockBore, 13.0) * 1e-3;
            double shaft = 3.0e-3;
            double areaPiston = pi * 0.25 * (bore * bore - shaft * shaft);
            double holes = (double)((front ? s.pistonHolesFront : s.pistonHolesRear) > 0 ? (front ? s.pistonHolesFront : s.pistonHolesRear) : 2);
            double hole = (front ? Pos(s.pistonHoleFront, 1.8) : Pos(s.pistonHoleRear, 1.9)) * 1e-3;
            double thickness = Pos(s.pistonThickness, 1.6) * 1e-3;
            double viscosity = (front ? Pos(s.shockOilFront, 40) : Pos(s.shockOilRear, 35)) * 12.5e-6 * oilDensity;   // Pa.s
            E.dampLinear = 128.0 * viscosity * thickness * areaPiston * areaPiston / (holes * pi * pow(hole, 4));
            double areaHoles = holes * pi * 0.25 * hole * hole * 0.8;
            E.dampQuadratic = 0.5 * oilDensity * pow(areaPiston, 3) / (areaHoles * areaHoles);

            // Anti-roll bar: torsion of a steel wire between its two lever bends, each lever linked to
            // its arm. B7.1 kit geometry (manual p.5 parts, measured on the p.15 / p.19 / p.24 CAD
            // views): front twist length 28 mm, levers 21.9 mm (square to the bar), link 22.4 mm out
            // from the inner hinge pin; rear 46 / 31.0 / 30.3 mm. The link moves linkFromPin per radian
            // of arm, the wheel dWy, so wheel-rate = (G J / L) / lever^2 * (linkFromPin / dWy)^2.
            double wire = (front ? Fin(s.antiRollBarFront, 0) : Fin(s.antiRollBarRear, 0)) * 1e-3;
            if (wire > 0 && fabs(dWy) > 1e-9)
            {
                const double twistLength = front ? 0.028 : 0.046;
                const double lever = front ? 0.0219 : 0.031;
                const double linkFromPin = front ? 0.0224 : 0.0303;
                double J = pi * pow(wire, 4) / 32.0;
                double ratio = linkFromPin / fabs(dWy);
                E.arbRate = 79e9 * J / twistLength / (lever * lever) * ratio * ratio;
            }
            else
            {
                E.arbRate = 0;
            }
        }

        // Peak slip angle per end. Brush model: cornering stiffness ~ tread width x contact length^2,
        // contact length^2 ~ radius x deflection, deflection = load / tire rate -- so the slip angle
        // at the peak goes as tireRate / (width x radius), load cancels. The setting is the car's
        // (geometric) mean: a wide, soft rear peaks earlier = a stiffer, more stable rear.
        {
            double stiff[2];
            for (int end = 0; end < 2; end++)
                stiff[end] = P.end[end].tireRate / (P.end[end].treadWidth * P.end[end].radius);
            double mean = sqrt(stiff[0] * stiff[1]);
            for (int end = 0; end < 2; end++)
                P.end[end].tirePeakTanAlpha = Clamp(tanAlphaCar * stiff[end] / mean, tan(3.0 * pi / 180.0), tan(45.0 * pi / 180.0));
        }
        return true;
    }

    // The chassis body's inertia, from where a buggy's mass really is -- not the CollisionShape box,
    // which is the whole body shell filled uniformly with the car's mass. Sprung mass: a slab as
    // long and wide as the tub but only 40 mm tall (plate, battery, motor, servo -- all low),
    // centred on the centre of mass; unsprung mass (wheel, tire, hub, half the arm and shock) as
    // point masses at the four wheel centres, ~20% of the car out at the corners; each shock as a
    // point mass halfway between its eyes, so shocks laid inboard make the car turn easier. Compared with
    // the box (1.49 kg B7): pitch +20%, yaw +65%, roll +70% -- the box made the car snap into
    // spins and flips far quicker than the real one. Mass and centre of mass are unchanged.
    static JPH::MassProperties ChassisMassProperties(const Params& P, const Components::CollisionShape& cs, const Components::RCBuggyGeometry& g)
    {
        double m = P.totalMass;
        double corner[2] = { P.end[0].unsprungMass, P.end[1].unsprungMass };
        double unsprung = 2.0 * (corner[0] + corner[1]);
        if (unsprung > 0.5 * m)
        {
            double k = 0.5 * m / unsprung;
            corner[0] *= k; corner[1] *= k; unsprung = 0.5 * m;
        }
        const double shock[2] = { P.end[0].shockMass, P.end[1].shockMass };    // half of each is in the unsprung mass
        double sprung = std::max(0.0, m - unsprung - shock[0] - shock[1]);
        float he[3];
        store(cs.halfExtent, he);
        double wx = 2.0 * Clamp(Fin(he[0], 0.05), 0.01, 0.5);
        double wz = 2.0 * Clamp(Fin(he[2], 0.15), 0.02, 1.0);
        const double wy = 0.04;
        double I[3][3] = {};
        I[0][0] = sprung / 12.0 * (wy * wy + wz * wz);
        I[1][1] = sprung / 12.0 * (wx * wx + wz * wz);
        I[2][2] = sprung / 12.0 * (wx * wx + wy * wy);
        auto AddBothSides = [&](double mass, V3 right)
        {
            for (int side = -1; side <= 1; side += 2)
            {
                V3 r = V3(right.x * side, right.y, right.z) - P.centerOfMass;
                double rv[3] = { r.x, r.y, r.z };
                double rr = r.x * r.x + r.y * r.y + r.z * r.z;
                for (int a = 0; a < 3; a++)
                    for (int b = 0; b < 3; b++)
                        I[a][b] += mass * ((a == b ? rr : 0.0) - rv[a] * rv[b]);
            }
        };
        AddBothSides(corner[0] - 0.5 * shock[0], ToV3(g.frontWheelCenter));
        AddBothSides(corner[1] - 0.5 * shock[1], ToV3(g.rearWheelCenter));
        AddBothSides(shock[0], (ToV3(g.frontShockTop) + ToV3(g.frontShockBottom)) * 0.5);
        AddBothSides(shock[1], (ToV3(g.rearShockTop) + ToV3(g.rearShockBottom)) * 0.5);
        JPH::MassProperties mp;
        mp.mMass = (float)m;
        mp.mInertia = JPH::Mat44(
            JPH::Vec4((float)I[0][0], (float)I[1][0], (float)I[2][0], 0),
            JPH::Vec4((float)I[0][1], (float)I[1][1], (float)I[2][1], 0),
            JPH::Vec4((float)I[0][2], (float)I[1][2], (float)I[2][2], 0),
            JPH::Vec4(0, 0, 0, 1));
        return mp;
    }

    // =============================================================================================
    // The system: records per chassis entity, rebuilt on vehicleDirty, transforms written back
    // =============================================================================================
    // The RC buggy system (parallel, runs after the physics sync): builds a Runtime -- a Jolt step
    // listener -- per chassis body, and owns the physics contact listener and chassis shape hooks.
    struct Manager : Systems::SystemBase
    {
        Manager(Engine& engine, std::vector<SystemBase*> runAfter) : SystemBase(engine, Systems::SystemTypeId<Manager>(), runAfter) {}
        // key = chassis entity id. Only Sync changes it, so Jolt's workers read it without a lock.
        std::unordered_map<uint, Runtime*> cars;

        Runtime* FindByBody(const JPH::Body& b) const
        {
            for (auto& [id, rt] : cars)
                if (rt->body == b.GetID())
                    return rt;
            return nullptr;
        }
        bool ChassisCollidersOn(const JPH::Body& b) const
        {
            const Runtime* rt = FindByBody(b);
            return rt == nullptr || rt->chassisColliders.load(std::memory_order_relaxed);
        }
        // Whether the tire model found ground to hold this wheel on, this step.
        bool TireHasGround(const JPH::Body& b, int corner) const
        {
            const Runtime* rt = FindByBody(b);
            return rt == nullptr || rt->corner[corner].hasGround;
        }
        std::unordered_set<uint> warned;
        uint frame = 0;

        Runtime* Find(World::Entity ent)
        {
            auto it = cars.find(ent.id);
            if (it == cars.end() || it->second->entityRev != ent.rev)
                return nullptr;
            return it->second;
        }

        void Remove(std::unordered_map<uint, Runtime*>::iterator it)
        {
            world.GetSystem<Physics>().physicsSystem.RemoveStepListener(it->second);
            delete it->second;
        }

        void On() override;     // below: it installs hooks defined after the Manager
        void Off() override;
        void Update(World* world) override { Sync(world); }

        void Shutdown()
        {
            for (auto it = cars.begin(); it != cars.end(); ++it)
                Remove(it);
            cars.clear();
            warned.clear();
        }

        bool Build(World::Entity ent, JPH::BodyID bodyID, Runtime& rt)
        {
            uint entityId = ent.id;
            double mass = 1.5;
            V3 com(0, 0.035, 0);
            {
                JPH::BodyLockRead lock(world.GetSystem<Physics>().physicsSystem.GetBodyLockInterface(), bodyID);
                if (!lock.Succeeded())
                    return false;
                const JPH::Body& body = lock.GetBody();
                if (!body.IsDynamic())
                {
                    if (warned.insert(entityId).second)
                        IOs::Log("RCBuggy: entity {} -- its RigidBody must be Dynamic (motionType 2), no car built", entityId);
                    return false;
                }
                double invMass = body.GetMotionProperties()->GetInverseMass();
                if (invMass > 0) mass = 1.0 / invMass;
                com = FromJ(body.GetShape()->GetCenterOfMass());
            }
            double g = world.GetSystem<Physics>().physicsSystem.GetGravity().Length();
            if (g < 0.1) g = 9.81;

            Params P;
            String error;
            if (!BuildParams(ent.Get<Components::RCBuggy>(), ent.Get<Components::RCBuggyGeometry>(), mass, com, g, P, error))
            {
                if (warned.insert(entityId).second)
                    IOs::Log("RCBuggy: entity {} -- {}", entityId, error.c_str());
                return false;
            }

            bool hadState = rt.built;
            rt.P = std::move(P);
            rt.massTarget = ChassisMassProperties(rt.P, ent.Get<Components::CollisionShape>(), ent.Get<Components::RCBuggyGeometry>());
            rt.appliedInvInertia = JPH::Vec3::sZero();     // ApplyMass sets it on the next Sync
            for (int i = 0; i < 4; i++)
            {
                rt.corner[i].end = i < 2 ? 0 : 1;
                rt.corner[i].side = (i % 2 == 0) ? -1 : 1;
            }
            if (!hadState)
                rt.Reset();
            rt.body = bodyID;
            rt.entityRev = ent.rev;
            rt.built = true;
            warned.erase(entityId);

            // Sliding on a triangle-mesh track, a box catches the INTERNAL edges between triangles
            // (Jolt's "ghost collisions") and stops dead; enhanced internal edge removal drops
            // those. NOT LinearCast: its sweep takes the whole compound, tire cylinders included,
            // which always sit a few mm in the ground -- a sweep that starts inside the floor
            // returns whatever EPA makes of it, and the CCD impulse threw the car around.
            {
                JPH::BodyLockWrite lock(world.GetSystem<Physics>().physicsSystem.GetBodyLockInterface(), bodyID);
                if (lock.Succeeded())
                {
                    lock.GetBody().SetEnhancedInternalEdgeRemoval(true);
                    // Reduction merges the parts' contacts into one, with the friction of whichever part came first.
                    lock.GetBody().SetUseManifoldReduction(false);
                }
            }
            world.GetSystem<Physics>().physicsSystem.GetBodyInterface().SetMotionQuality(bodyID, JPH::EMotionQuality::Discrete);

            const EndParams& F = rt.P.end[0];
            const EndParams& R = rt.P.end[1];
            IOs::Log("RCBuggy: entity {} built -- {:.0f} g, inertia pitch/yaw/roll {:.4f}/{:.4f}/{:.4f} kg.m2, FDR {:.2f}, camber links {:.1f}/{:.1f} mm, steering links {:.1f} mm, preload {:.1f}/{:.1f} N, Ackermann {:.1f}/{:.1f} deg",
                entityId, mass * 1000.0, rt.massTarget.mInertia(0, 0), rt.massTarget.mInertia(1, 1), rt.massTarget.mInertia(2, 2), rt.P.gearTotal, F.table.camberLinkLength * 1000.0, R.table.camberLinkLength * 1000.0, F.table.tieRodLength * 1000.0,
                F.springForceStatic, R.springForceStatic, F.table.steerAtFullLock[0] * 180 / pi, F.table.steerAtFullLock[1] * 180 / pi);
            return true;
        }

        void Sync(World* world)
        {
            ZoneScopedN("RCBuggySync");
            frame++;
            collisionDebug.EndFrame();      // the step that just ran filled the counters

            World::EntityList result = world->Query(Components::RCBuggy::mask | Components::RCBuggyGeometry::mask, 0, true);
            for (uint i = 0; i < (uint)result.size(); i++)
            {
                World::Entity ent = result[i];

                auto bodyRecord = world->GetSystem<Physics>().bodies.find(ent.id);
                bool hasBody = bodyRecord != world->GetSystem<Physics>().bodies.end() && bodyRecord->second.rev == ent.rev;
                bool dirty = ent.Has<Components::State>() && (ent.Get<Components::State>().flags & Components::State::Flags::vehicleDirty);

                auto it = cars.find(ent.id);
                if (it != cars.end() && (it->second->entityRev != ent.rev || !hasBody || it->second->body != bodyRecord->second.bodyID))
                {
                    Remove(it);
                    cars.erase(it);
                    it = cars.end();
                }
                if (!hasBody)
                    continue;

                Runtime* rt = nullptr;
                if (it == cars.end())
                {
                    rt = new Runtime();
                    if (!Build(ent, bodyRecord->second.bodyID, *rt))
                    {
                        delete rt;
                        if (ent.Has<Components::State>())
                            ent.Get<Components::State>().flags.Unset(Components::State::Flags::vehicleDirty);
                        continue;
                    }
                    cars[ent.id] = rt;
                    world->GetSystem<Physics>().physicsSystem.AddStepListener(rt);
                }
                else
                {
                    rt = it->second;
                    if (dirty)
                        Build(ent, bodyRecord->second.bodyID, *rt);     // keeps the running state
                }
                if (ent.Has<Components::State>())
                    ent.Get<Components::State>().flags.Unset(Components::State::Flags::vehicleDirty);

                if (rt->resetRequested.exchange(false))
                    rt->Reset();
                rt->PublishHits();

                // Inputs in (the step is not running while systems and this sync do).
                auto& setup = ent.Get<Components::RCBuggy>();
                rt->throttle = Clamp(Fin(setup.throttleInput, 0), -1, 1);
                rt->steering = Clamp(Fin(setup.steeringInput, 0), -1, 1);
                // A sleeping body's listener still runs, but OnStep skips inactive bodies -- and the
                // listener does not run at all while nothing in the world is active.
                if (rt->throttle != 0 || rt->steering != 0)
                    world->GetSystem<Physics>().physicsSystem.GetBodyInterface().ActivateBody(rt->body);

                ApplyMass(*rt);
                if (ent.Has<Components::CollisionShape>())
                    rt->SetChassisProbes(ResolveColliderLayout(ent.Get<Components::CollisionShape>(), ent.Get<Components::RCBuggyGeometry>()));
                UpdateWheelColliders(*rt);
                rt->syncedFrame = frame;
            }

            for (auto it = cars.begin(); it != cars.end();)
            {
                if (it->second->syncedFrame != frame)
                {
                    Remove(it);
                    it = cars.erase(it);
                }
                else
                {
                    ++it;
                }
            }

            World::EntityList parts = world->Query(Components::RCBuggyPart::mask | Components::Parent::mask, 0, true);
            for (World::Entity part : parts)
                if (const Runtime* rt = Find(World::Entity(part.Get<Components::Parent>().entity)))
                    WritePart(part, *rt);
            SwitchWheelMeshes(world);

            // Collider gate: a pair whose chassis contacts were just switched on / off must not keep
            // reusing its cached manifolds (Jolt skips the contact filter while a pair barely moves).
            for (auto& [id, rt] : cars)
                if (rt->gateChanged.exchange(false, std::memory_order_relaxed))
                    world->GetSystem<Physics>().physicsSystem.GetBodyInterface().InvalidateContactCache(rt->body);
        }

        // ---- chassis inertia -----------------------------------------------------------------------
        // Puts ChassisMassProperties on the body, and again whenever something else replaced them
        // (Physics recomputes a body's mass properties from its shape when the shape is rebuilt).
        // The body's mass is kept as Physics set it. The step is not running here (see Sync).
        void ApplyMass(Runtime& rt)
        {
            JPH::BodyLockWrite lock(world.GetSystem<Physics>().physicsSystem.GetBodyLockInterface(), rt.body);
            if (!lock.Succeeded() || !lock.GetBody().IsDynamic())
                return;
            JPH::MotionProperties* mp = lock.GetBody().GetMotionProperties();
            JPH::Vec3 current = mp->GetInverseInertiaDiagonal();
            if (rt.appliedInvInertia != JPH::Vec3::sZero() && current.IsClose(rt.appliedInvInertia, 1e-6f * current.LengthSq()))
                return;
            JPH::MassProperties target = rt.massTarget;
            if (mp->GetInverseMass() > 0.0f)
                target.mMass = 1.0f / mp->GetInverseMass();
            if (!(target.mMass > 0.0f) || target.mInertia.GetAxisX().IsNaN() || target.mInertia.GetAxisY().IsNaN() || target.mInertia.GetAxisZ().IsNaN())
                return;
            mp->SetMassProperties(mp->GetAllowedDOFs(), target);
            rt.appliedInvInertia = mp->GetInverseInertiaDiagonal();
        }

        // ---- tire colliders ------------------------------------------------------------------------
        // Moves the four tire cylinders of the chassis compound to where the suspension and the
        // steering put the wheels. Once a frame is plenty for side hits; the ground under the tire
        // never goes through them anyway. The step is not running here (see Sync).
        void UpdateWheelColliders(Runtime& rt)
        {
            JPH::PhysicsSystem& physicsSystem = world.GetSystem<Physics>().physicsSystem;
            JPH::BodyLockWrite lock(physicsSystem.GetBodyLockInterface(), rt.body);
            if (!lock.Succeeded())
                return;
            JPH::Body& b = lock.GetBody();
            JPH::MutableCompoundShape* compound = const_cast<JPH::MutableCompoundShape*>(ChassisCompound(b.GetShape()));
            if (compound == nullptr)
                return;
            JPH::Vec3 position[4];
            JPH::Quat rotation[4];
            for (int i = 0; i < 4; i++)
            {
                const Corner& c = rt.corner[i];
                Lookup pose;
                ReadSide(rt.P.end[c.end].table, c.theta, rt.beta, c.side, pose);
                position[i] = J(pose.wheel);
                rotation[i] = JPH::Quat::sFromTo(JPH::Vec3::sAxisY(), J(pose.axle).NormalizedOr(JPH::Vec3::sAxisX()));
                if (position[i].IsNaN() || rotation[i].IsNaN())
                    return;     // never hand Jolt a NaN pose
            }
            compound->ModifyShapes(chassisFirstWheel, 4, position, rotation);
            b.SetEnhancedInternalEdgeRemoval(collisionDebug.edgeRemoval.load(std::memory_order_relaxed));
            // The broad phase starts the next step with the body's bounds. The body is already locked here.
            physicsSystem.GetBodyInterfaceNoLock().NotifyShapeChanged(rt.body, b.GetShape()->GetCenterOfMass(), false, JPH::EActivation::DontActivate);
        }

        // ---- output transforms -------------------------------------------------------------------
        static void SetTransform(World::Entity e, const Q& q, const V3& t, float scaleX = 1.0f, float scaleYZ = 1.0f)
        {
            if (!e.Has<Components::Transform>())
                return;
            auto& transform = e.Get<Components::Transform>();
            float3 position = float3((float)t.x, (float)t.y, (float)t.z);
            quaternion rotation = quaternion((float)q.x, (float)q.y, (float)q.z, (float)q.w);
            float cur[3], nxt[3];
            store(transform.position, cur);
            store(position, nxt);
            bool changed = false;
            for (uint a = 0; a < 3; a++)
                changed |= !isfinite(cur[a]) || fabsf(cur[a] - nxt[a]) > 1e-6f;
            for (uint k = 0; k < 4; k++)
                changed |= !isfinite(transform.rotation.f32[k]) || fabsf(transform.rotation.f32[k] - rotation.f32[k]) > 1e-6f;
            float curScale[3];
            store(transform.scale, curScale);
            changed |= fabsf(curScale[0] - scaleX) > 1e-6f || fabsf(curScale[1] - scaleYZ) > 1e-6f || fabsf(curScale[2] - scaleYZ) > 1e-6f;
            if (!changed)
                return;
            transform.position = position;
            transform.rotation = rotation;
            transform.scale = float3(scaleX, scaleYZ, scaleYZ);
            transform.version++;
        }

        // A link drawn between a fixed and a moving point: rotate the design segment onto the
        // current one about its first end. Rigid (no stretch) -- the turnbuckle's solved length can
        // differ a little from the CAD's, which shows as a small gap at the far ball.
        static void Aim(V3 designA, V3 designB, V3 nowA, V3 nowB, Q& q, V3& t)
        {
            q = RCKin::FromTo(RCKin::Normalize(designB - designA), RCKin::Normalize(nowB - nowA));
            t = nowA - q.Rotate(designA);
        }

        // Shows the detailed or the light meshes of each wheel, from its own spin. Two thresholds, so a
        // wheel creeping around one does not flicker.
        void SwitchWheelMeshes(World* world)
        {
            static constexpr double stillBelow = 1.0, turningAbove = 2.0;   // rad/s, 2 = 0.3 km/h
            for (auto& [id, rt] : cars)
                for (Corner& c : rt->corner)
                    c.still = fabs(c.omega) < (c.still ? turningAbove : stillBelow);

            World::EntityList meshes = world->Query(Components::RCBuggyWheelMesh::mask | Components::Instance::mask);
            for (uint i = 0; i < (uint)meshes.size(); i++)
            {
                World::Entity ent = meshes[i];
                auto& mesh = ent.Get<Components::RCBuggyWheelMesh>();
                World::Entity wheel = World::Entity(mesh.wheel);
                if (!wheel.IsValid() || !wheel.Has<Components::RCBuggyPart>() || !wheel.Has<Components::Parent>())
                    continue;
                auto car = cars.find(wheel.Get<Components::Parent>().entity.id);
                uint corner = wheel.Get<Components::RCBuggyPart>().corner;
                if (car == cars.end() || corner > 3)
                    continue;
                bool hidden = mesh.detailed != car->second->corner[corner].still;
                auto& instance = ent.Get<Components::Instance>();
                if (instance.hidden == hidden)
                    continue;
                instance.hidden = hidden;
                ent.Get<Components::State>().flags |= Components::State::Flags::instanceDirty;
            }
        }

        void WritePart(World::Entity part, const Runtime& rt)
        {
            const auto& info = part.Get<Components::RCBuggyPart>();
            uint ci = info.corner < 4 ? info.corner : 0;
            const Corner& c = rt.corner[ci];
            const EndParams& E = rt.P.end[c.end];
            const RCKin::EndGeometry& G = E.geometry;
            int side = c.side;
            auto S = [&](const V3& v) { return side > 0 ? v : RCKin::MirrorX(v); };

            Lookup L;
            ReadSide(E.table, c.theta, rt.beta, side, L);

            Q q; V3 t;
            double scaleX = 1.0, scaleYZ = 1.0;
            switch (info.part)
            {
            case 0:     // wheel: spin about its own design axle, then the steering block's pose
            {
                V3 wheelDesign = S(G.wheelCenter);
                V3 axleDesign = RCKin::Normalize(S(G.axle));        // outward on this side
                Q spin = Q::AxisAngle(axleDesign * (double)side, c.spin);   // + about the chassis' right = rolling forward
                q = (L.knuckleQ * spin).Normalized();
                t = L.knuckleQ.Rotate(wheelDesign - spin.Rotate(wheelDesign)) + L.knuckleT;
                // The 3D wheel scaled to the setup's tire (width, diameter), about the wheel centre.
                // The part's local X is the design frame's, within a few degrees of the axle (hub
                // toe/camber): X stands in for "along the axle", Y and Z for "across" it.
                scaleX = Clamp(E.visualWidthScale, 0.2, 5.0);
                scaleYZ = Clamp(E.visualRadialScale, 0.3, 3.0);
                t = t + q.Rotate(V3((1.0 - scaleX) * wheelDesign.x, (1.0 - scaleYZ) * wheelDesign.y, (1.0 - scaleYZ) * wheelDesign.z));
                break;
            }
            case 1: q = L.armQ; t = L.armT; break;
            case 2: q = L.carrierQ; t = L.carrierT; break;
            case 3: q = L.knuckleQ; t = L.knuckleT; break;
            case 4: Aim(S(G.upperInner), S(G.upperOuter), S(G.upperInner), L.upperOuter, q, t); break;
            case 5:
                if (!G.steered) { q = Q(); t = V3(); break; }
                Aim(S(G.tieInner), S(G.tieOuter), L.tieInner, L.tieOuter, q, t);
                break;
            case 6: Aim(S(G.shockTop), S(G.shockBottom), S(G.shockTop), L.shockBottom, q, t); break;
            case 9: Aim(S(G.shockBottom), S(G.shockTop), L.shockBottom, S(G.shockTop), q, t); break;
            case 7:
            {
                V3 inner = S(rt.P.driveshaftInner);
                if (c.end == 0) inner.z = -inner.z;     // the front gearbox, mirrored fore/aft
                Aim(inner, S(G.wheelCenter), inner, L.wheel, q, t);
                break;
            }
            case 8:
            {
                if (!G.steered) { q = Q(); t = V3(); break; }
                double angle = (side > 0 ? rt.beta : -rt.beta) * E.table.bellcrankSign;
                Q r = Q::AxisAngle(RCKin::Normalize(G.bellcrankAxis), angle);
                if (side < 0) r = r.MirrorX();
                V3 pivot = S(G.bellcrankPivot);
                q = r;
                t = pivot - r.Rotate(pivot);
                break;
            }
            case 10: q = L.shockCarrierQ; t = L.shockCarrierT; break;
            case 11:
                Aim(S(G.pushrodOuter), S(G.pushrodInner), L.armQ.Rotate(S(G.pushrodOuter)) + L.armT, L.shockCarrierQ.Rotate(S(G.pushrodInner)) + L.shockCarrierT, q, t);
                break;
            default: q = Q(); t = V3(); break;
            }
            SetTransform(part, q, t, (float)scaleX, (float)scaleYZ);
        }
    };
}


World::Entity RCBuggyChassisOf(World::Entity ent)
{
    if (!ent.IsValid())
        return World::Entity();
    if (ent.Has<Components::RCBuggy>())
        return ent;
    if (ent.Has<Components::RCBuggyPart>() && ent.Has<Components::Parent>())
    {
        World::Entity chassis = World::Entity(ent.Get<Components::Parent>().entity);
        if (chassis.id != entityInvalid.id && chassis.IsValid() && chassis.Has<Components::RCBuggy>())
            return chassis;
    }
    return World::Entity();
}

World::Entity RCBuggyFirst(World* world)
{
    return world->First(Components::RCBuggy::mask);
}

// Where the on-board camera sits on a car, in the car's frame: position in metres, angles = pitch,
// yaw, roll in degrees (pitch + looks down). Both writable: the onboard mode moves the mount.
// False when the car has none. Kept on RCBuggyGeometry, so it is saved in the .rcsetup. The chassis
// entity's frame is the model frame (the body origin), so the mount is used as is.
bool OnboardCameraMount(World::Entity car, float3*& position, float3*& angles)
{
    if (!car.Has<Components::RCBuggyGeometry>())
        return false;
    Components::RCBuggyGeometry& g = car.Get<Components::RCBuggyGeometry>();
    position = &g.onboardCameraPosition;
    angles = &g.onboardCameraAngles;
    return true;
}

// The name of a moving part's entity ("Front Left Wheel", "Rear Right Hub Carrier", ...). It is
// also the VISUAL CONVENTION: a source file's node with this name (see RCBuggyVisual) is the mesh
// group that rides on that part.
constexpr uint RCBuggyPartCount = 12;
String RCBuggyPartName(uint corner, uint part)
{
    static const char* cornerNames[4] = { "Front Left", "Front Right", "Rear Left", "Rear Right" };
    static const char* partNames[RCBuggyPartCount] = { "Wheel", "Lower Arm", "Caster Block", "Steering Block", "Camber Link", "Steering Link", "Shock Body", "Driveshaft", "Bellcrank", "Shock Shaft", "Rocker", "Pushrod" };
    if (corner > 3 || part >= RCBuggyPartCount)
        return "";
    return String(cornerNames[corner]) + " " + (corner >= 2 && part == 2 ? "Hub Carrier" : partNames[part]);
}

// The parts a car is made of: steering at the front, driveshafts on the driven wheels, a rocker and
// its pushrod on an end with cantilever suspension.
bool RCBuggyHasPart(World::Entity car, uint corner, uint part)
{
    const bool front = corner < 2;
    switch (part)
    {
    case 3: case 5: case 8: return front;
    case 7: return !front || car.Get<Components::RCBuggy>().fourWheelDrive != 0;
    case 10: case 11: return RCBuggy::HasRocker(car.Get<Components::RCBuggyGeometry>(), front ? 0 : 1);
    default: return true;
    }
}

// "Load visual...": dresses a car with the meshes of a source file (fbx / gltf ...), replacing the
// previous ones. Convention for the file (Tools\B71Model\B5WithShocks.fbx follows it):
//   * one node per moving part, named exactly like the part entity (RCBuggyPartName, case
//     ignored, Blender ".001" suffixes ignored), plus one node named "Chassis" for everything rigid;
//     the legacy "RC|FL|3" / "RC|CH|chassis" names are accepted too;
//   * everything below such a node rides on that part, whatever its sub-hierarchy;
//   * meshes IN PLACE in the car's model frame as Blender sees it: front toward -Y, +X = the car's
//     left, +Z up, origin on the ground of the design pose (the RCBuggyGeometry hardpoints),
//     exported with Blender's default FBX axes. No re-pivoting needed;
//   * a wheel may come in two versions, meshes named "... Light" and "... Detailed" below its node:
//     SeeD shows the detailed one while the wheel is still (RCBuggyWheelMesh);
//   * a mesh under no recognised node is attached to the chassis and listed in the report.
// Defined in RCEditor.h (needs the importer and the file browser).
namespace RCBuggyVisual
{
    bool Load(World::Entity car, String path, String& report);
    void Dialog(World::Entity car);         // file browser on the project's Source dir, then Load
    inline String status;
    inline String lastPath;

    // The car's visual file, project-relative, or "". Saved with the car; "Save setup..." names it.
    static String FileOf(World::Entity car)
    {
        return car.Has<Components::RCBuggyVisualFile>() ? String(car.Get<Components::RCBuggyVisualFile>().path) : String();
    }

    static void SetFile(World::Entity car, const String& relative)
    {
        if (!car.Has<Components::RCBuggyVisualFile>())
            car.Add(Components::RCBuggyVisualFile::mask);
        strcpy_s(car.Get<Components::RCBuggyVisualFile>().path, ECS_VISUAL_PATH, relative.c_str());
    }

    // RE-FIT. The model files are authored at RCBuggyReferenceGeometry() (the B5M CAD), but the parts
    // animate as deltas from the car's OWN design pose. When the car's hardpoints differ (measured
    // B7.1 geometry), a mesh left where the CAD drew it spins about the wrong axle (wheel wobble) and
    // floats off its pins. Load therefore moves every part group rigidly from the reference design
    // pose to the car's design pose first. Rigid only: a B5 arm or link stays its own length, so a
    // longer measured link shows a gap (split evenly at both balls for links).
    using RCKin::V3;
    using RCKin::Q;

    // p' = q p + t taking r0 onto c0, the r0->r1 direction onto c0->c1, then rolled about that
    // direction so r2 lies in the same half-plane as c2.
    inline void FrameFit(V3 r0, V3 r1, V3 r2, V3 c0, V3 c1, V3 c2, Q& q, V3& t)
    {
        V3 dc = RCKin::Normalize(c1 - c0);
        Q a = RCKin::FromTo(RCKin::Normalize(r1 - r0), dc);
        V3 u = a.Rotate(r2 - r0), v = c2 - c0;
        u = u - dc * RCKin::Dot(u, dc);
        v = v - dc * RCKin::Dot(v, dc);
        Q roll;
        if (RCKin::Length(u) > 1e-9 && RCKin::Length(v) > 1e-9)
            roll = Q::AxisAngle(dc, std::atan2(RCKin::Dot(RCKin::Cross(u, v), dc), RCKin::Dot(u, v)));
        q = (roll * a).Normalized();
        t = c0 - q.Rotate(r0);
    }
    // Shortest arc: r0 onto c0 and r0->r1 onto c0->c1, no roll (round parts, links).
    inline void AimFit(V3 r0, V3 r1, V3 c0, V3 c1, Q& q, V3& t)
    {
        q = RCKin::FromTo(RCKin::Normalize(r1 - r0), RCKin::Normalize(c1 - c0));
        t = c0 - q.Rotate(r0);
    }

    // The re-fit of one part (RCBuggyPart corner/part numbering), model frame. False = leave as is.
    inline bool Refit(const Components::RCBuggyGeometry& ref, const Components::RCBuggyGeometry& cur, uint corner, uint part, Q& q, V3& t)
    {
        if (corner > 3)
            return false;
        const bool front = corner < 2;
        struct End { V3 li, ax, lo, ui, uo, w, axle, kpTop, tieIn, tieOut, shockTop, shockBottom, bellPivot, dsInner, rodOut, rodIn, rocker, rockerAx; };
        auto end = [&](const Components::RCBuggyGeometry& g)
        {
            using RCBuggy::ToV3;
            End e;
            e.li = ToV3(front ? g.frontLowerInner : g.rearLowerInner);
            e.ax = RCKin::Normalize(ToV3(front ? g.frontLowerAxis : g.rearLowerAxis));
            e.lo = ToV3(front ? g.frontLowerOuter : g.rearLowerOuter);
            e.ui = ToV3(front ? g.frontUpperInner : g.rearUpperInner);
            e.uo = ToV3(front ? g.frontUpperOuter : g.rearUpperOuter);
            e.w = ToV3(front ? g.frontWheelCenter : g.rearWheelCenter);
            e.axle = RCKin::Normalize(ToV3(front ? g.frontAxle : g.rearAxle));
            if (e.axle.x < 0) e.axle = -e.axle;
            e.kpTop = ToV3(g.frontKingpinTop);
            e.tieIn = ToV3(g.frontTieInner);
            e.tieOut = ToV3(g.frontTieOuter);
            e.shockTop = ToV3(front ? g.frontShockTop : g.rearShockTop);
            e.shockBottom = ToV3(front ? g.frontShockBottom : g.rearShockBottom);
            e.bellPivot = ToV3(g.frontBellcrankPivot);
            e.dsInner = ToV3(g.driveshaftInner);
            if (front) e.dsInner.z = -e.dsInner.z;      // the front gearbox, mirrored fore/aft (4WD)
            e.rodOut = ToV3(front ? g.frontPushrodOuter : g.rearPushrodOuter);
            e.rodIn = ToV3(front ? g.frontPushrodInner : g.rearPushrodInner);
            e.rocker = ToV3(front ? g.frontRockerPivot : g.rearRockerPivot);
            e.rockerAx = RCKin::Normalize(ToV3(front ? g.frontRockerAxis : g.rearRockerAxis));
            return e;
        };
        End r = end(ref), c = end(cur);
        if (RCKin::Dot(r.ax, c.ax) < 0)
            c.ax = -c.ax;
        auto mid = [](V3 a, V3 b) { return (a + b) * 0.5; };

        switch (part)
        {
        case 0: AimFit(r.w, r.w + r.axle, c.w, c.w + c.axle, q, t); break;                              // wheel: exact axle -> no wobble
        case 1: FrameFit(r.li, r.li + r.ax, r.lo, c.li, c.li + c.ax, c.lo, q, t); break;              // arm: on its pin, aimed at the outer pin
        case 2:
            if (front) FrameFit(r.lo, r.uo, r.w, c.lo, c.uo, c.w, q, t);                               // caster block: outer pin -> camber ball
            else       FrameFit(r.w, r.w + r.axle, r.lo, c.w, c.w + c.axle, c.lo, q, t);               // hub carrier: holds the wheel
            break;
        case 3:
            if (front) FrameFit(r.w, r.w + r.axle, r.kpTop, c.w, c.w + c.axle, c.kpTop, q, t);         // steering block: holds the wheel
            else       FrameFit(r.w, r.w + r.axle, r.lo, c.w, c.w + c.axle, c.lo, q, t);
            break;
        case 4: AimFit(mid(r.ui, r.uo), r.uo, mid(c.ui, c.uo), c.uo, q, t); break;
        case 5:
            if (!front) return false;
            AimFit(mid(r.tieIn, r.tieOut), r.tieOut, mid(c.tieIn, c.tieOut), c.tieOut, q, t);
            break;
        case 6: AimFit(r.shockTop, r.shockBottom, c.shockTop, c.shockBottom, q, t); break;            // body hangs from the top eyelet
        case 9: AimFit(r.shockBottom, r.shockTop, c.shockBottom, c.shockTop, q, t); break;            // shaft rides the bottom eyelet
        case 7: AimFit(mid(r.dsInner, r.w), r.w, mid(c.dsInner, c.w), c.w, q, t); break;
        case 8:
            if (!front) return false;
            q = Q(); t = c.bellPivot - r.bellPivot;
            break;
        case 10: case 11:
            if (!RCBuggy::HasRocker(ref, front ? 0 : 1) || !RCBuggy::HasRocker(cur, front ? 0 : 1)) return false;
            if (part == 10) FrameFit(r.rocker, r.rocker + r.rockerAx, r.rodIn, c.rocker, c.rocker + c.rockerAx, c.rodIn, q, t);
            else            AimFit(mid(r.rodOut, r.rodIn), r.rodIn, mid(c.rodOut, c.rodIn), c.rodIn, q, t);
            break;
        default: return false;
        }
        if (corner % 2 == 0)        // left side: the mirror image of the right
        {
            q = q.MirrorX();
            t = RCKin::MirrorX(t);
        }
        return true;
    }
}

void RCBuggySetInput(World::Entity chassis, float throttle, float steering)
{
    if (!chassis.IsValid() || !chassis.Has<Components::RCBuggy>())
        return;
    auto& setup = chassis.Get<Components::RCBuggy>();
    setup.throttleInput = throttle;
    setup.steeringInput = steering;
}

// Forward-declared in Physic.h, called from Physics::BuildShape. See RCBuggy::ChassisCompound for
// the layout. Built in the entity (model) frame, CollisionShape::offset included; Physics wraps it in
// the centre-of-mass override and the scale as for any other shape.
bool RCBuggyChassisShape(World::Entity ent, const Components::CollisionShape& collisionShape, float convexRadius, JPH::ShapeRefC& outShape)
{
    using namespace RCBuggy;
    if (collisionShape.shapeType != 0 || !ent.Has<Components::RCBuggy>() || !ent.Has<Components::RCBuggyGeometry>())
        return false;

    // convexRadius is already capped by BuildShape; the layout applies the auto rules on top.
    Components::CollisionShape sanitised = collisionShape;
    sanitised.convexRadius = convexRadius;
    const ColliderLayout L = ResolveColliderLayout(sanitised, ent.Get<Components::RCBuggyGeometry>());

    JPH::MutableCompoundShapeSettings settings;
    auto addBox = [&](const ColliderLayout::Box& b, JPH::uint64 tag, float density, JPH::uint32 compoundTag)
    {
        JPH::Ref<JPH::BoxShapeSettings> box = new JPH::BoxShapeSettings(JPH::Vec3(b.half[0], b.half[1], b.half[2]), b.rounding);
        if (density > 0.0f) box->SetDensity(density);
        box->mUserData = tag;
        settings.AddShape(JPH::Vec3(b.center[0], b.center[1], b.center[2]), JPH::Quat::sIdentity(), box, compoundTag);
    };
    const ColliderLayout::Box& T = L.box[boxTub];
    addBox(T, tubShapeTag, 0.0f, chassisCompoundTag);

    JPH::Quat acrossCar = JPH::Quat::sRotation(JPH::Vec3::sAxisZ(), 0.5f * JPH::JPH_PI);
    for (int end = 0; end < 2; end++)
    {
        const ColliderLayout::Skid& k = L.skid[end];
        JPH::Ref<JPH::CapsuleShapeSettings> skid = new JPH::CapsuleShapeSettings(k.halfWidth, k.radius);
        skid->SetDensity(skidDensity);
        skid->mUserData = skidShapeTag | (JPH::uint64)end;
        settings.AddShape(JPH::Vec3(T.center[0], k.y, k.z), acrossCar, skid);
    }

    // Tires, at the design pose until the first UpdateWheelColliders. Corner order = Runtime's
    // (0 FL, 1 FR, 2 RL, 3 RR -- even = left).
    const auto& g = ent.Get<Components::RCBuggyGeometry>();
    for (int i = 0; i < 4; i++)
    {
        int end = i < 2 ? 0 : 1;
        // the setup's tire (width, diameter), not the 3D model's
        const Components::RCBuggy* tires = ent.Has<Components::RCBuggy>() ? &ent.Get<Components::RCBuggy>() : nullptr;
        RCKin::EndGeometry e = ReadEndGeometry(g, end, tires);
        double width = tires ? TireWidth(*tires, end) : (end == 0 ? Pos(g.wheelWidthFront, 0.0325) : Pos(g.wheelWidthRear, 0.0517));
        V3 wheel = e.wheelCenter, axle = e.axle;
        if (i % 2 == 0)
        {
            wheel = RCKin::MirrorX(wheel);
            axle = RCKin::MirrorX(axle);
        }
        // Under the real radius (collisionDebug.tireRadiusScale, 0.88): the tire model lets the tire
        // sink a few mm into the floor (its radial spring, camber), and the collider should not be
        // sitting in the floor all the time.
        double radiusScale = Clamp(collisionDebug.tireRadiusScale, 0.3, 1.2);
        JPH::Ref<JPH::CylinderShapeSettings> tire = new JPH::CylinderShapeSettings((float)(0.5 * width), (float)(radiusScale * e.wheelRadius), 0.002f);
        tire->SetDensity(skidDensity);
        tire->mUserData = wheelShapeTag | (JPH::uint64)i;
        settings.AddShape(J(wheel), JPH::Quat::sFromTo(JPH::Vec3::sAxisY(), J(axle).NormalizedOr(JPH::Vec3::sAxisX())), tire);
    }

    if (L.box[boxShell].present) addBox(L.box[boxShell], shellShapeTag, skidDensity, 0);
    if (L.box[boxWing].present) addBox(L.box[boxWing], wingShapeTag, skidDensity, 0);

    JPH::ShapeSettings::ShapeResult result = settings.Create();
    if (result.HasError())
    {
        uint entityId = ent.id;
        IOs::Log("RCBuggy: entity {} chassis collider failed ({}), using the plain box", entityId, result.GetError().c_str());
        return false;
    }
    outShape = result.Get();
    return true;
}

// Forward-declared in Physic.h, called by Jolt (OnContactValidate) on its workers with every body
// locked -- reads the two bodies only. Rejects a tire cylinder's contact when the surface it touches
// is "ground under the tire" relative to the chassis: the tire model already carries that contact
// through its own cast, with suspension and slip. The same tire against a wall, a curb face,
// another car, or the floor while the car is on its side / upside down stays a rigid contact.
JPH::ValidateResult RCBuggyValidateContact(const JPH::Body& body1, const JPH::Body& body2, JPH::RVec3Arg baseOffset, const JPH::CollideShapeResult& result)
{
    using namespace RCBuggy;
    auto isBuggy = [](const JPH::Body& b) { return b.IsDynamic() && ChassisCompound(b.GetShape()) != nullptr; };
    if (!isBuggy(body1) && !isBuggy(body2))
        return JPH::ValidateResult::AcceptAllContactsForThisBodyPair;

    // A tire contact is kept only when it is clearly NOT the tire model's: the surface it touches is
    // not "ground" relative to the chassis, AND it touches the tire above its lower quarter or the tire
    // model has no ground at all: a car lying 65 to 90 deg over, its wheels' lowest point on the floor.
    // The surface's own normal, not the contact's: a tire landing 20 mm deep in a flat floor gets an
    // EPA axis out through its flat side (along the axle) -- kept as a wall, that hit took a landing
    // car from 8 to 1.5 m/s in one frame and flipped it (2026-12-19, AI driver runs).
    // The second test matters: a tire sitting a few mm in the floor also touches every active edge it rolls
    // over (jump crests, seams, the foot of a ramp), and EPA's normal there is sideways or forward
    // -- a rigid contact on that is a kick out of nowhere. A wall, another car, or the floor when
    // the car is on its side or on its roof touches the tire at mid height or above.
    // Whatever the part, a contact still apart (Jolt looks 20 mm ahead) is kept only face on. Against an
    // edge -- a ramp's foot, a lip -- its normal leans back, and Jolt stops the car at the endless plane
    // through that edge although the chassis would pass over it: a kick from something it never touched.
    // Which part of a buggy the hit is on (-1 = not a buggy's), and whether to drop it.
    CollisionDebug& dbg = collisionDebug;
    // mPenetrationAxis moves shape 2 out of shape 1: body 2 is pushed along it, body 1 against it.
    const JPH::Vec3 axis = result.mPenetrationAxis.NormalizedOr(JPH::Vec3::sZero());
    const bool apart = result.mPenetrationDepth < 0.0f;
    auto judge = [&](const JPH::Body& b, const JPH::SubShapeID& subShape, JPH::Vec3Arg point, JPH::Vec3Arg pushOut,
                     const JPH::Body& other, const JPH::SubShapeID& otherSubShape, JPH::Vec3Arg otherPoint, bool& reject, bool& floor) -> int
    {
        reject = false;
        floor = false;
        if (!b.IsDynamic())
            return -1;
        const JPH::MutableCompoundShape* compound = ChassisCompound(b.GetShape());
        if (compound == nullptr)
            return -1;
        JPH::uint64 tag = b.GetShape()->GetSubShapeUserData(subShape);
        int part = PartOfShape(tag);
        if (part < 0)
            return -1;
        JPH::Vec3 up = b.GetRotation() * JPH::Vec3::sAxisY();
        JPH::Vec3 surface = other.GetWorldSpaceSurfaceNormal(otherSubShape, baseOffset + otherPoint);
        floor = surface.Dot(up) > groundMinUp;
        if (apart && surface.Dot(pushOut) < faceOnMinCos)
        {
            reject = true;
            return part;
        }
        // gated body shapes never get here: RCBuggyShapeFilter skips them before Jolt collides them
        if (part != partTire)
            return part;
        if (!dbg.enabled[partTire].load(std::memory_order_relaxed))
        {
            reject = true;
            return partTire;
        }
        if (dbg.tireGroundFilter.load(std::memory_order_relaxed) && floor)
        {
            reject = true;
            return partTire;
        }
        const int corner = (int)(tag & 3);
        if (dbg.tireHeightFilter.load(std::memory_order_relaxed) && world.GetSystem<Manager>().TireHasGround(b, corner))
        {
            const JPH::CompoundShape::SubShape& tire = compound->GetSubShape(chassisFirstWheel + corner);
            float radius = static_cast<const JPH::CylinderShape*>(tire.mShape.GetPtr())->GetRadius();
            JPH::Vec3 centerShape = tire.GetPositionCOM() + compound->GetCenterOfMass();      // body shape frame
            JPH::RVec3 center = b.GetCenterOfMassPosition() + b.GetRotation() * (centerShape - b.GetShape()->GetCenterOfMass());
            JPH::Vec3 rel = JPH::Vec3(baseOffset + point - center);
            reject = rel.Dot(up) < -0.5f * radius;
        }
        return partTire;
    };
    bool reject1, reject2, floor1, floor2;
    int part1 = judge(body1, result.mSubShapeID1, result.mContactPointOn1, -axis, body2, result.mSubShapeID2, result.mContactPointOn2, reject1, floor1);
    int part2 = judge(body2, result.mSubShapeID2, result.mContactPointOn2, axis, body1, result.mSubShapeID1, result.mContactPointOn1, reject2, floor2);
    bool reject = reject1 || reject2;
    if (part1 >= 0) dbg.Record(part1, !reject, result.mPenetrationDepth);
    if (part2 >= 0) dbg.Record(part2, !reject, result.mPenetrationDepth);
    if (!reject)
    {
        Manager& manager = world.GetSystem<Manager>();
        Runtime* car1 = part1 >= 0 && !floor1 ? manager.FindByBody(body1) : nullptr;
        Runtime* car2 = part2 >= 0 && !floor2 ? manager.FindByBody(body2) : nullptr;
        if (car1) car1->RecordHit(body2, result.mPenetrationDepth);
        if (car2) car2->RecordHit(body1, result.mPenetrationDepth);
        for (int side = 0; side < 2; side++)
        {
            int part = side == 0 ? part1 : part2;
            if (part < 0)
                continue;
            const JPH::Body& car = side == 0 ? body1 : body2;
            const JPH::Body& other = side == 0 ? body2 : body1;
            JPH::Vec3 pushOut = side == 0 ? -axis : axis;
            CollisionDebug::Worst w;
            w.closing = pushOut.Dot(car.GetLinearVelocity());
            if (!(w.closing < 0.0f))
                continue;
            w.up = pushOut.GetY();
            w.depth = result.mPenetrationDepth;
            w.part = part;
            w.otherSubType = (JPH::uint)other.GetShape()->GetSubType();
            w.otherBody = other.GetID().GetIndexAndSequenceNumber();
            JPH::Vec3 pt = JPH::Vec3(baseOffset + (side == 0 ? result.mContactPointOn1 : result.mContactPointOn2));
            w.point[0] = pt.GetX(); w.point[1] = pt.GetY(); w.point[2] = pt.GetZ();
            dbg.RecordWorst(w);
        }
    }
    return reject ? JPH::ValidateResult::RejectContact : JPH::ValidateResult::AcceptContact;
}

// Forward-declared in Physic.h, called by Jolt (OnContactAdded / OnContactPersisted) on its workers.
// A buggy part's contact takes that part's friction and restitution (CollisionDebug), not the
// bodies' combined ones: the skids glance off a step instead of grabbing it -- with the track's
// friction a skid catching a step edge at speed stopped the car dead. Two buggies: the lower
// friction and the higher restitution of the two parts.
// On its roof the car rests on whatever stands highest, often the top of a skid: there the tub and
// the skids count as the shell, their low friction is for what slides under the car.
void RCBuggyContactSettings(const JPH::Body& body1, const JPH::Body& body2, const JPH::ContactManifold& manifold, JPH::ContactSettings& ioSettings)
{
    using namespace RCBuggy;
    bool first = true;
    for (int side = 0; side < 2; side++)
    {
        const JPH::Body& b = side == 0 ? body1 : body2;
        if (!b.IsDynamic() || ChassisCompound(b.GetShape()) == nullptr)
            continue;
        int part = PartOfShape(b.GetShape()->GetSubShapeUserData(side == 0 ? manifold.mSubShapeID1 : manifold.mSubShapeID2));
        if (part < 0)
            continue;
        const JPH::Vec3 towardsOther = side == 0 ? manifold.mWorldSpaceNormal : -manifold.mWorldSpaceNormal;
        const bool onTop = towardsOther.Dot(b.GetRotation() * JPH::Vec3::sAxisY()) > groundMinUp;
        if (onTop && (part == partTub || part == partSkid))
            part = partShell;
        float friction = collisionDebug.friction[part].load(std::memory_order_relaxed);
        float restitution = collisionDebug.restitution[part].load(std::memory_order_relaxed);
        ioSettings.mCombinedFriction = first ? friction : std::min(ioSettings.mCombinedFriction, friction);
        ioSettings.mCombinedRestitution = first ? restitution : std::max(ioSettings.mCombinedRestitution, restitution);
        first = false;
    }
}

// Physics' contact listener: Jolt workers call it with every body locked (no locking, no world access).
class RCBuggyContactListener final : public JPH::ContactListener
{
public:
    JPH::ValidateResult OnContactValidate(const JPH::Body& body1, const JPH::Body& body2, JPH::RVec3Arg baseOffset, const JPH::CollideShapeResult& result) override
    {
        return RCBuggyValidateContact(body1, body2, baseOffset, result);
    }
    void OnContactAdded(const JPH::Body& body1, const JPH::Body& body2, const JPH::ContactManifold& manifold, JPH::ContactSettings& ioSettings) override
    {
        RCBuggyContactSettings(body1, body2, manifold, ioSettings);
    }
    void OnContactPersisted(const JPH::Body& body1, const JPH::Body& body2, const JPH::ContactManifold& manifold, JPH::ContactSettings& ioSettings) override
    {
        RCBuggyContactSettings(body1, body2, manifold, ioSettings);
    }
};
RCBuggyContactListener rcBuggyContactListener;

// Physics' shape filter, on Jolt's workers before any collision test: a buggy's tub and skids while
// their gate is closed (or switched off for debugging) are not collided at all. Rejecting their
// contacts afterwards cost a full collision each -- a big tub over dense track meshes made that
// Jolt's FindCollisions dominate.
class RCBuggyShapeFilter final : public JPH::SimShapeFilter
{
public:
    bool ShouldCollide(const JPH::Body& body1, const JPH::Shape* shape1, const JPH::SubShapeID&,
                       const JPH::Body& body2, const JPH::Shape* shape2, const JPH::SubShapeID&) const override
    {
        const bool twoCars = RCBuggy::ChassisCompound(body1.GetShape()) != nullptr && RCBuggy::ChassisCompound(body2.GetShape()) != nullptr;
        return !twoCars && Wanted(body1, shape1) && Wanted(body2, shape2);
    }

private:
    static bool Wanted(const JPH::Body& b, const JPH::Shape* shape)
    {
        using namespace RCBuggy;
        int part = PartOfShape(shape->GetUserData());
        if (part < 0 || part == partTire || !b.IsDynamic())
            return true;
        return collisionDebug.enabled[part].load(std::memory_order_relaxed) && world.GetSystem<Manager>().ChassisCollidersOn(b);
    }
};
RCBuggyShapeFilter rcBuggyShapeFilter;

// Declared after physics in WinMain, so Jolt is up here and still up in Off.
void RCBuggy::Manager::On()
{
    world.GetSystem<Physics>().physicsSystem.SetContactListener(&rcBuggyContactListener);
    world.GetSystem<Physics>().physicsSystem.SetSimShapeFilter(&rcBuggyShapeFilter);
    world.GetSystem<Physics>().shapeOverrides.push_back(RCBuggyChassisShape);
}

void RCBuggy::Manager::Off()
{
    // step listeners holding body ids: out before physics destroys the bodies
    Shutdown();
    world.GetSystem<Physics>().physicsSystem.SetContactListener(nullptr);
    world.GetSystem<Physics>().physicsSystem.SetSimShapeFilter(nullptr);
    world.GetSystem<Physics>().RemoveShapeOverride(RCBuggyChassisShape);
}

// =================================================================================================
// Setup files (.rcsetup): the whole car in one text file
// =================================================================================================
// Plain text, INI-like, one "key = value" per line (ComponentTextFile.h), from the component
// reflection so a field added to a component is saved without touching this:
//   [RCBuggy]           the setup sheet (driver inputs excluded)
//   [RCBuggyGeometry]   CAD hardpoints + collider layout (metres, model frame)
//   [RigidBody]         mass, friction, damping, ... of the chassis body
//   [CollisionShape]    the tub box, its rounding and the centre of mass override
// float3 = three numbers. '#' starts a comment. LOADING IS PARTIAL ON PURPOSE: a key that is not
// in the file keeps the car's current value, so a sheet copied from a real setup can carry only
// what it knows (no hardpoints, say) and still be loaded onto any car.
namespace RCSetupFile
{
    struct Section { const char* name; Components::Mask mask; std::vector<const char*> skip; };
    static std::vector<Section> Sections()
    {
        return {
            { "RCBuggy", Components::RCBuggy::mask, { "throttleInput", "steeringInput" } },
            { "RCBuggyGeometry", Components::RCBuggyGeometry::mask, {} },
            { "RigidBody", Components::RigidBody::mask, { "motionType", "objectLayer", "isSensor" } },
            { "CollisionShape", Components::CollisionShape::mask, { "shapeType" } },
        };
    }

    static char* Data(World::Entity car, Components::Mask mask)
    {
        if (mask == Components::RCBuggy::mask) return car.Has<Components::RCBuggy>() ? (char*)&car.Get<Components::RCBuggy>() : nullptr;
        if (mask == Components::RCBuggyGeometry::mask) return car.Has<Components::RCBuggyGeometry>() ? (char*)&car.Get<Components::RCBuggyGeometry>() : nullptr;
        if (mask == Components::RigidBody::mask) return car.Has<Components::RigidBody>() ? (char*)&car.Get<Components::RigidBody>() : nullptr;
        if (mask == Components::CollisionShape::mask) return car.Has<Components::CollisionShape>() ? (char*)&car.Get<Components::CollisionShape>() : nullptr;
        return nullptr;
    }

    // The car's sections for ComponentTextFile (the only array: the geometry constraints).
    static std::vector<ComponentTextFile::Section> TextSections(World::Entity car)
    {
        std::vector<ComponentTextFile::Section> out;
        static const Components::RCBuggyGeometry geometryDefaults;      // trims the constraints array
        for (const Section& s : Sections())
            out.push_back({ s.name, Data(car, s.mask), s.mask == Components::RCBuggyGeometry::mask ? (const char*)&geometryDefaults : nullptr, s.skip });
        return out;
    }

    static String VisualOf(const String& path);
    static bool Save(World::Entity car, const String& path, String& error)
    {
        String visual = RCBuggyVisual::FileOf(car);
        if (visual.empty())
            visual = VisualOf(path);     // a car saved before it knew its visual: keep the overwritten file's
        std::string out = "# SeeD RC buggy setup -- [section] then key = value, '#' comments.\n"
                          "# Loading is partial: keys left out keep the car's current values.\n";
        if (car.Has<Components::Name>())
            out += std::format("# car: {}\n", (const char*)car.Get<Components::Name>().name);
        if (!visual.empty())
            out += std::format("# visual: {}\n", visual.c_str());
        ComponentTextFile::Write(out, TextSections(car), true);
        std::ofstream f(std::filesystem::path(path.c_str()), std::ios::binary);
        if (!f)
        {
            error = std::format("cannot write {}", path.c_str());
            return false;
        }
        f << out;
        return true;
    }

    // Returns false (and changes nothing) when the file cannot be read; unknown sections / keys
    // and unparsable values are skipped and listed in `report`.
    static void Apply(World::Entity car, std::istream& f, const std::string& source, String& report);
    static bool Load(World::Entity car, const String& path, String& report)
    {
        std::ifstream f(std::filesystem::path(path.c_str()), std::ios::binary);
        if (!f)
        {
            report = std::format("cannot read {}", path.c_str());
            return false;
        }
        Apply(car, f, std::filesystem::path(path.c_str()).filename().string(), report);
        return true;
    }

    // The "# visual: <project-relative path>" line of the file's header comments, or "".
    static String VisualOf(const String& path)
    {
        std::ifstream f(std::filesystem::path(path.c_str()), std::ios::binary);
        const std::string key = "# visual:";
        std::string line;
        while (std::getline(f, line) && !line.empty() && line[0] == '#')
            if (line.rfind(key, 0) == 0)
            {
                size_t begin = line.find_first_not_of(" \t", key.size());
                size_t end = line.find_last_not_of(" \t\r");
                return begin == std::string::npos ? String() : String(line.substr(begin, end + 1 - begin).c_str());
            }
        return String();
    }

    // The same text as a file, from anywhere (the test bench's overrides).
    static void Apply(World::Entity car, std::istream& f, const std::string& source, String& report)
    {
        std::string skipped;
        int applied = ComponentTextFile::Read(f, TextSections(car), true, skipped);
        if (car.Has<Components::State>())
        {
            car.Get<Components::State>().flags |= Components::State::Flags::vehicleDirty;
            car.Get<Components::State>().flags |= Components::State::Flags::physicsDirty;     // mass, box, centre of mass
        }
        report = std::format("{} values from {}", applied, source);
        if (!skipped.empty())
            report += std::format(", skipped:{}", skipped);
        IOs::Log("RC setup: loaded {}", report.c_str());
    }

    // The file dialog lives in RCEditor.h (included after Editor.h); it calls back with the chosen path.
    void Dialog(bool save, void (*result)(String));
    inline World::Entity pendingCar;
    inline String status;
}

// =================================================================================================
// "RC Setup" window: the setup sheet as a configurator
// =================================================================================================
// Edits the selected buggy (or the first one) with the choices a racer actually has -- spring
// colours, oil weights, piston holes, motor winds, pinion/spur -- and shows what the geometry does
// with them: the whole car in four views (front, side, rear, top) posed from full droop to live,
// with the roll centres, the collider and the hardpoints edited right there, the camber, bump-steer and motion-ratio curves over the travel, and
// the four corner loads while driving. Every edit raises vehicleDirty, which rebuilds the tables
// without resetting the running car.

void RCTestBenchOpen();     // RCTestBench.h
Components::RCBuggyGeometry RCBuggyReferenceGeometry();     // below

namespace RCBuggy
{
class RCSetupWindow : public EditorWindow
{
public:
    RCSetupWindow() : EditorWindow("RC Setup") {}

    int viewEnd = 0;        // 0 front, 1 rear, for the diagrams

    // ---- the views' interaction state (DrawCarViews) --------------------------------------------
    bool collisionTab = false;
    int setupTab = 0;       // the vertical tab list: Front, Rear, Drivetrain, Electronics, Tires & body, Collision
    int colDrag = -1, colDragView = -1;             // handle being dragged, and in which view
    enum ColHandle
    {
        // a collider box's, + box * boxHandles (RCBuggy::ColliderBox)
        hBoxMove, hBoxFront, hBoxRear, hBoxTop, hBoxBottom, hBoxSidePos, hBoxSideNeg, hBoxRound, boxHandles,
        hSkidMove = 30,         // + end (0 front, 1 rear)
        hSkidRadius = 32,       // + end
        hSkidWidthPos = 34,     // + end
        hSkidWidthNeg = 36,     // + end
        hCoM = 40,              // the centre of mass: side view Z/Y, top view Z/X
    };
    int colBox = RCBuggy::boxTub;   // the collider box whose handles are shown

    // ---- geometry: the hardpoints of one end, in the Front / Rear tabs ---------------------------
    // Left column (under the setup): wheel size, axis directions as angles, chassis bottom. The
    // hardpoints are handles in the car views (DrawCarViews); the clicked one also gets typed
    // coordinates. Edits are made in the shown pose and taken back to the stored design pose
    // through the part's own transform (arm, caster block / hub carrier, steering block), so a car
    // measured at ride height or hanging at droop can be entered as measured. The pose re-solves
    // after each edit (ride height and camber hold), so a moving-part point can settle elsewhere.
    // Edits raise vehicleDirty (tables rebuilt, the running car kept); a wheel size edit also
    // physicsDirty (the tire cylinders). The visual meshes are re-fitted on "Load visual...".
    float geoTravel = 1.0f;             // shown pose: 0 full droop .. 1 live (where the car is now; the live steering always on)
    int geoHot = -1;                    // hardpoint hovered (views)
    int geoSelected = -1;               // handle clicked (point * 2 + left): typed coordinates under the front view
    bool geoConstraints = false;        // constraints mode: drag point to point adds one, click selects, right click deletes
    int geoConsSelected = -1;           // constraint selected (index in RCBuggyGeometry::constraints): its length under the front view
    int geoDrag = -1, geoDragView = -1; // hardpoint being dragged, and in which view
    int geoFrameEnd = -1;               // geoSelected belongs to this view mode
    float geoBounds[5] = {};            // xMax, y0, y1, z0, z1 -- frozen while dragging
    // inline edit of a constraint's length, on its label (double click): validated on Enter or when
    // the field loses focus, Escape cancels
    int geoConsEdit = -1, geoConsEditView = -1, geoConsEditFrames = 0;
    bool geoConsEditCancel = false;     // Escape seen while editing
    char geoConsEditText[32] = {};
    // the views' zoom (mouse wheel, about the cursor) and pan (middle drag); middle double click fits
    float viewZoom[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    double viewCentre[4][2] = {};       // view coordinates at the view's centre, once zoomed or panned
    bool viewMoved[4] = {};             // false: centred on the fit
    int viewPan = -1;                   // view being panned

    // group: which part carries the point -- 0 chassis, 1 arm, 2 caster block / hub carrier,
    // 3 steering block (== the carrier at the rear), 4 bellcrank (the steering link's inner ball),
    // 5 what the shock's moving eye rides on: the rocker, the arm on an end without one.
    // The rocker's points come last: an end without a rocker leaves them out.
    struct GeoPoint { const char* name; float3 Components::RCBuggyGeometry::* member; int group; };
    static const GeoPoint* GeoPoints(const Components::RCBuggyGeometry& g, int end, int& count)
    {
        using G = Components::RCBuggyGeometry;
        static const GeoPoint front[] =
        {
            { "lower inner (hinge pin)", &G::frontLowerInner, 0 },
            { "lower outer (outer pin)", &G::frontLowerOuter, 1 },
            { "camber link, tower", &G::frontUpperInner, 0 },
            { "camber link, caster block", &G::frontUpperOuter, 2 },
            { "kingpin top", &G::frontKingpinTop, 2 },
            { "kingpin bottom", &G::frontKingpinBottom, 2 },
            { "steering link, bellcrank", &G::frontTieInner, 4 },
            { "steering link, steering block", &G::frontTieOuter, 3 },
            { "bellcrank pivot", &G::frontBellcrankPivot, 0 },
            { "wheel centre", &G::frontWheelCenter, 3 },
            { "shock top", &G::frontShockTop, 0 },
            { "shock bottom", &G::frontShockBottom, 5 },
            { "pushrod, arm", &G::frontPushrodOuter, 1 },
            { "pushrod, rocker", &G::frontPushrodInner, 5 },
            { "rocker pivot", &G::frontRockerPivot, 0 },
        };
        static const GeoPoint rear[] =
        {
            { "lower inner (hinge pin)", &G::rearLowerInner, 0 },
            { "lower outer (outer pin)", &G::rearLowerOuter, 1 },
            { "camber link, tower", &G::rearUpperInner, 0 },
            { "camber link, hub carrier", &G::rearUpperOuter, 2 },
            { "wheel centre", &G::rearWheelCenter, 3 },
            { "shock top", &G::rearShockTop, 0 },
            { "shock bottom", &G::rearShockBottom, 5 },
            { "driveshaft inner", &G::driveshaftInner, 0 },
            { "pushrod, arm", &G::rearPushrodOuter, 1 },
            { "pushrod, rocker", &G::rearPushrodInner, 5 },
            { "rocker pivot", &G::rearRockerPivot, 0 },
        };
        count = (end == 0 ? IM_ARRAYSIZE(front) : IM_ARRAYSIZE(rear)) - (RCBuggy::HasRocker(g, end) ? 0 : 3);
        return end == 0 ? front : rear;
    }

    // Design -> shown pose, per group. Identity (the stored design pose) when the car is not built.
    struct GeoPose
    {
        RCKin::Q q[6];
        RCKin::V3 t[6];
        RCKin::V3 tieInner;     // group 4: the bellcrank turns it (live steering)
        double wheelY = 0.0;    // wheel centre height in this pose
        bool posed = false;
        RCKin::V3 Apply(int group, const RCKin::V3& p) const
        {
            if (group == 4) return posed ? tieInner : p;
            return q[group].Rotate(p) + t[group];
        }
        // A move in the shown pose -> the same move of the stored design point.
        RCKin::V3 Back(int group, const RCKin::V3& d) const
        {
            if (group == 4) return d;
            const RCKin::Q& r = q[group];
            return RCKin::Q(-r.x, -r.y, -r.z, r.w).Rotate(d);
        }
    };
    // travel: 0 ride height .. 1 full droop; below 0 towards full bump (-1). live: travel measured
    // from where the corner is right now instead of the ride height. steer: the live steering applied.
    // side: the right (+1) or left (-1) corner -- its own live travel and steering, in the right side's frame.
    static GeoPose PoseOf(const RCBuggy::Runtime* rt, int end, double travel, bool steer, bool live = false, int side = 1)
    {
        GeoPose p;
        if (rt == nullptr || !rt->built)
            return p;
        const RCKin::CornerTable& T = rt->P.end[end].table;
        if (!T.ok || T.samples.empty())
            return p;
        const RCBuggy::Corner& corner = rt->corner[end * 2 + (side > 0 ? 1 : 0)];
        const double base = live && isfinite(corner.theta) ? corner.theta : T.thetaStatic;
        const double theta = base + (travel >= 0.0 ? travel * (T.thetaDroop - base) : -travel * (T.thetaBump - base));
        const double beta = steer ? (corner.side > 0 ? rt->beta : -rt->beta) : 0.0;
        RCBuggy::Lookup L;
        RCBuggy::Read(T, theta, beta, L);
        p.q[1] = L.armQ;     p.t[1] = L.armT;
        p.q[2] = L.carrierQ; p.t[2] = L.carrierT;
        p.q[3] = L.knuckleQ; p.t[3] = L.knuckleT;
        p.q[5] = L.shockCarrierQ; p.t[5] = L.shockCarrierT;
        p.tieInner = L.tieInner;
        p.wheelY = L.wheel.y;
        p.posed = true;
        return p;
    }

    static float Deg(double r) { return (float)(r * 180.0 / RCBuggy::pi); }
    static double Rad(float d) { return d * RCBuggy::pi / 180.0; }

    // A direction as two angles, its main axis' sign kept (the rear hinge pins point backwards).
    // main/a/b: component indices; the angles are atan(a / main) and atan(b / main).
    static bool AxisAngles(float3& axis, int main, int a, int b, const char* labelA, const char* labelB, const char* tip, float signA = 1.0f)
    {
        float v[3];
        store(axis, v);
        if (!(fabsf(v[main]) > 1e-6f)) { v[0] = v[1] = v[2] = 0.0f; v[main] = 1.0f; }
        const float s = v[main] < 0.0f ? -1.0f : 1.0f;
        float angA = signA * Deg(atan2(s * v[a], s * v[main])), angB = Deg(atan2(s * v[b], s * v[main]));
        bool c = false;
        c |= ImGui::DragFloat(labelA, &angA, 0.05f, -80.0f, 80.0f, "%.2f deg");
        ImGui::SetItemTooltip("%s", tip);
        c |= ImGui::DragFloat(labelB, &angB, 0.05f, -80.0f, 80.0f, "%.2f deg");
        ImGui::SetItemTooltip("%s", tip);
        if (c)
        {
            float r[3];
            r[main] = s;
            r[a] = s * (float)tan(Rad(signA * angA));
            r[b] = s * (float)tan(Rad(angB));
            float len = sqrtf(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
            axis = float3(r[0] / len, r[1] / len, r[2] / len);
        }
        return c;
    }

    // Under the end's setup. 0 nothing changed, 1 the kinematics, 2 also a wheel's size (the tire colliders).
    int GeometrySection(World::Entity car, int end)
    {
        if (!car.Has<Components::RCBuggyGeometry>())
            return 0;
        Components::RCBuggyGeometry& g = car.Get<Components::RCBuggyGeometry>();
        int changed = 0;
        ImGui::PushID(end == 0 ? "geofront" : "georear");
        ImGui::SeparatorText("geometry");
        ImGui::TextDisabled("hardpoints: drag them in the views");
        ImGui::SameLine();
        if (ImGui::SmallButton("reset"))
            ImGui::OpenPopup("resetend");
        ImGui::SetItemTooltip("This end's hardpoints, axes and wheel back to the reference (B5M CAD) geometry.");
        if (ImGui::BeginPopup("resetend"))
        {
            if (ImGui::Selectable(end == 0 ? "reset the FRONT geometry to the reference" : "reset the REAR geometry to the reference"))
            {
                const Components::RCBuggyGeometry ref = RCBuggyReferenceGeometry();
                int count;
                const GeoPoint* pts = GeoPoints(g, end, count);
                for (int i = 0; i < count; i++)
                    g.*(pts[i].member) = ref.*(pts[i].member);
                if (end == 0)
                {
                    g.frontLowerAxis = ref.frontLowerAxis; g.frontAxle = ref.frontAxle; g.frontBellcrankAxis = ref.frontBellcrankAxis; g.frontRockerAxis = ref.frontRockerAxis;
                    g.wheelRadiusFront = ref.wheelRadiusFront; g.wheelWidthFront = ref.wheelWidthFront;
                }
                else
                {
                    g.rearLowerAxis = ref.rearLowerAxis; g.rearAxle = ref.rearAxle; g.rearRockerAxis = ref.rearRockerAxis;
                    g.wheelRadiusRear = ref.wheelRadiusRear; g.wheelWidthRear = ref.wheelWidthRear;
                }
                changed = 2;
            }
            ImGui::EndPopup();
        }

        auto mm = [&](const char* label, float& metres, float lo, int level, const char* tip)
        {
            float shown = metres * 1000.0f;
            if (ImGui::DragFloat(label, &shown, 0.05f, lo, 500.0f, "%.2f mm"))
            {
                metres = fmaxf(shown, lo) * 0.001f;
                changed = changed > level ? changed : level;
            }
            ImGui::SetItemTooltip("%s", tip);
        };
        mm("model tire radius", end == 0 ? g.wheelRadiusFront : g.wheelRadiusRear, 10.0f, 2, "Radius of the tire in the imported 3D model (B5WithShocks: 42.5 front, 43.5 rear).\nThe sim rolls on the setup's tire diameter (Tires tab) and the 3D wheel is scaled to it.");
        mm("model tire width", end == 0 ? g.wheelWidthFront : g.wheelWidthRear, 5.0f, 2, "Width of the tire in the imported 3D model (B5WithShocks: 32.5 front, 51.7 rear).\nThe sim uses the setup's tire width (Tires tab) and the 3D wheel is scaled to it.");
        if (AxisAngles(end == 0 ? g.frontAxle : g.rearAxle, 0, 1, 2, "hub camber", "hub toe",
            "The axle relative to its caster block / hub carrier, as stored (design pose):\nthe built-in camber and toe of the part. camber: - = top in. toe: + = toe in.\nThe static camber and toe of the setup above set the link lengths on top of it.", -1.0f))
            changed = changed > 1 ? changed : 1;
        if (AxisAngles(end == 0 ? g.frontLowerAxis : g.rearLowerAxis, 2, 1, 0, end == 0 ? "kick-up" : "anti-squat", "pin yaw",
            "Inner hinge pin direction (the outer pin is parallel).\npitch: its front end up -- kick-up at the front, anti-squat at the rear.\nyaw: its front end outboard (- at the rear = toe-in)."))
            changed = changed > 1 ? changed : 1;
        if (RCBuggy::HasRocker(g, end) && AxisAngles(end == 0 ? g.frontRockerAxis : g.rearRockerAxis, 0, 1, 2, "rocker post up", "rocker post fwd",
            "Rocker post lean: its outboard end up / forward."))
            changed = changed > 1 ? changed : 1;
        if (end == 0)
        {
            if (AxisAngles(g.frontBellcrankAxis, 1, 2, 0, "bellcrank fwd", "bellcrank out",
                "Bellcrank post lean: its top end forward / outboard."))
                changed = changed > 1 ? changed : 1;
            mm("chassis bottom", g.chassisBottom, 0.0f, 1, "Height of the chassis plate underside in the design pose (both ends).\nThe ride height is measured from it.");
        }
        ImGui::PopID();
        return changed;
    }

    // ---- the right column: the whole car in four views -------------------------------------------
    // front | side | rear on top (sharing Y), the top view under the side view (sharing Z): a
    // drafting layout, one scale. Side and top: forward = left, the car's right side up in the top
    // view. Front: looking at the nose (the car's right on the left); rear: looking at the tail.
    // Every corner is posed by the pose slider (full droop .. live, the live steering applied) and
    // the collider and centre of mass are drawn over the chassis.
    // mode 0 / 1: the front / rear hardpoints (the right side) are handles in every view, the
    //   clicked one gets typed coordinates under the front view. Edits are made in the shown pose
    //   and taken back to the stored design pose through the part's own transform.
    // mode 2: view only.
    // mode 3: the collider is edited -- side and top views: the tub body moves it (Shift: the skids
    //   come along), its edges resize it, the dot on its front-bottom corner is the rounding; a skid
    //   body moves it, the dot on its rim is its radius (side), its cap ends its width (top); the
    //   circled symbol is the centre of mass -- with the numbers under the views.
    // Returns true when a hardpoint was edited (the caller raises vehicleDirty); collider edits are
    // written to the car right here.
    // panel == false: the toolbar, the four views (and the collider numbers in mode 3) -- the right
    // column. panel == true: the selected point / constraint's numbers and the legend -- the left
    // column, under the setup fields. Both run the same set-up; the panel shows last frame's picks.
    // ---- the geometry lines, shared by the views (DrawCarViews) and the 3D overlay of the selected
    // car (RCBuggyDrawGeometry3D): the same points, posed the same way, the same segments
    static constexpr ImU32 cWhite = IM_COL32(230, 230, 230, 255), cCyan = IM_COL32(90, 200, 255, 255), cShock = IM_COL32(255, 170, 60, 255);
    static constexpr ImU32 cSteer = IM_COL32(120, 230, 120, 255), cCrank = IM_COL32(200, 140, 255, 255), cWheel = IM_COL32(150, 150, 160, 200);
    static constexpr ImU32 cPushrod = IM_COL32(255, 110, 110, 255);
    static constexpr ImU32 cGrey = IM_COL32(170, 170, 175, 255);

    using GeoMember = float3 Components::RCBuggyGeometry::*;
    struct EndDef { GeoMember lowerInner, lowerOuter, upperInner, upperOuter, wheel, shockTop, shockBottom, pushrodOuter, pushrodInner, rockerPivot, rockerAxis; };
    static const EndDef* Ends()
    {
        using G = Components::RCBuggyGeometry;
        static const EndDef ends[2] =
        {
            { &G::frontLowerInner, &G::frontLowerOuter, &G::frontUpperInner, &G::frontUpperOuter, &G::frontWheelCenter, &G::frontShockTop, &G::frontShockBottom,
              &G::frontPushrodOuter, &G::frontPushrodInner, &G::frontRockerPivot, &G::frontRockerAxis },
            { &G::rearLowerInner, &G::rearLowerOuter, &G::rearUpperInner, &G::rearUpperOuter, &G::rearWheelCenter, &G::rearShockTop, &G::rearShockBottom,
              &G::rearPushrodOuter, &G::rearPushrodInner, &G::rearRockerPivot, &G::rearRockerAxis },
        };
        return ends;
    }

    // one corner in its shown pose, on its own side, model frame
    struct CornerDraw
    {
        RCKin::V3 lowerInner, lowerOuter, upperInner, upperOuter, wheel, shockTop, shockBottom;
        RCKin::V3 axle, hinge, hingeOuter, patch;
        RCKin::V3 kpTop, kpBottom, tieInner, tieOuter, crank, crankAxis, driveshaft;
        bool rocker = false;
        RCKin::V3 pushrodOuter, pushrodInner, rockerPivot, rockerAxis;
    };

    // the setup's tire (width, diameter), not the 3D model's
    static void TireSize(World::Entity car, const Components::RCBuggyGeometry& g, double radius[2], double width[2])
    {
        radius[0] = RCBuggy::Pos(g.wheelRadiusFront, 0.0425); radius[1] = RCBuggy::Pos(g.wheelRadiusRear, 0.0434);
        width[0] = RCBuggy::Pos(g.wheelWidthFront, 0.0325); width[1] = RCBuggy::Pos(g.wheelWidthRear, 0.0517);
        if (car.Has<Components::RCBuggy>())
            for (int e = 0; e < 2; e++)
            {
                radius[e] = RCBuggy::TireRadius(car.Get<Components::RCBuggy>(), e);
                width[e] = RCBuggy::TireWidth(car.Get<Components::RCBuggy>(), e);
            }
    }

    // the tire as two rims at +-width/2 along the axle: point k of n on one of them
    static RCKin::V3 RimPoint(const RCKin::V3& centre, const RCKin::V3& axleIn, double radius, double width, int face, int k, int n)
    {
        using RCKin::V3;
        V3 axle = RCKin::Normalize(axleIn);
        V3 e1 = RCKin::Normalize(RCKin::Cross(axle, V3(0, 0, 1)));
        V3 e2 = RCKin::Cross(axle, e1);
        double t = 2.0 * RCBuggy::pi * k / n;
        return centre + axle * ((face ? 0.5 : -0.5) * width) + e1 * (radius * cos(t)) + e2 * (radius * sin(t));
    }

    // the four corners (FL FR RL RR) from the stored right-side design points, each through its own pose
    static void CornerPoints(const Components::RCBuggyGeometry& g, const GeoPose pose[4], const double wheelRadius[2], CornerDraw cd[4])
    {
        using RCKin::V3;
        using G = Components::RCBuggyGeometry;
        using M = float3 G::*;
        auto Mirror = [](const V3& v, int side) { return side > 0 ? v : V3(-v.x, v.y, v.z); };
        auto CP = [&](int c, M member, int group) { return Mirror(pose[c].Apply(group, RCBuggy::ToV3(g.*member)), (c & 1) ? 1 : -1); };
        for (int c = 0; c < 4; c++)
        {
            const int e = c >> 1, side = (c & 1) ? 1 : -1;
            const EndDef& d = Ends()[e];
            V3 hingeDesign = RCKin::Normalize(RCBuggy::ToV3(e == 0 ? g.frontLowerAxis : g.rearLowerAxis));
            V3 axleDesign = RCKin::Normalize(RCBuggy::ToV3(e == 0 ? g.frontAxle : g.rearAxle));
            if (axleDesign.x < 0) axleDesign = -axleDesign;
            CornerDraw& k = cd[c];
            k.lowerInner = CP(c, d.lowerInner, 0);
            k.lowerOuter = CP(c, d.lowerOuter, 1);
            k.upperInner = CP(c, d.upperInner, 0);
            k.upperOuter = CP(c, d.upperOuter, 2);
            k.wheel = CP(c, d.wheel, 3);
            k.shockTop = CP(c, d.shockTop, 0);
            k.shockBottom = CP(c, d.shockBottom, 5);
            k.rocker = RCBuggy::HasRocker(g, e);
            k.pushrodOuter = CP(c, d.pushrodOuter, 1);
            k.pushrodInner = CP(c, d.pushrodInner, 5);
            k.rockerPivot = CP(c, d.rockerPivot, 0);
            k.rockerAxis = Mirror(RCKin::Normalize(RCBuggy::ToV3(g.*d.rockerAxis)), side);
            k.axle = Mirror(RCKin::Normalize(pose[c].q[3].Rotate(axleDesign)), side);
            k.hinge = Mirror(hingeDesign, side);
            k.hingeOuter = Mirror(pose[c].q[1].Rotate(hingeDesign), side);
            // the contact patch: the tire's lowest point, square to the axle
            const V3 down(0, -1, 0);
            k.patch = k.wheel + RCKin::Normalize(down - k.axle * RCKin::Dot(down, k.axle)) * wheelRadius[e];
            if (e == 0)
            {
                k.kpTop = CP(c, &G::frontKingpinTop, 2);
                k.kpBottom = CP(c, &G::frontKingpinBottom, 2);
                k.tieInner = CP(c, &G::frontTieInner, 4);
                k.tieOuter = CP(c, &G::frontTieOuter, 3);
                k.crank = CP(c, &G::frontBellcrankPivot, 0);
                k.crankAxis = Mirror(RCKin::Normalize(RCBuggy::ToV3(g.frontBellcrankAxis)), side);
            }
            else
                k.driveshaft = CP(c, &G::driveshaftInner, 0);
        }
    }

    // one corner's lines (e: its end): seg(p, q, colour, thickness in view pixels)
    template<class F> static void CornerLines(const CornerDraw& k, int e, double wheelRadius, double wheelWidth, F&& seg)
    {
        for (int face = 0; face < 2; face++)
            for (int i = 0; i < 32; i++)
                seg(RimPoint(k.wheel, k.axle, wheelRadius, wheelWidth, face, i, 32), RimPoint(k.wheel, k.axle, wheelRadius, wheelWidth, face, i + 1, 32), cWheel, 1.0f);
        for (int i = 0; i < 4; i++)
            seg(RimPoint(k.wheel, k.axle, wheelRadius, wheelWidth, 0, i * 8, 32), RimPoint(k.wheel, k.axle, wheelRadius, wheelWidth, 1, i * 8, 32), cWheel, 1.0f);
        seg(k.wheel - k.axle * (0.6 * wheelWidth), k.wheel + k.axle * (0.6 * wheelWidth), cGrey, 1.0f);
        seg(k.lowerInner - k.hinge * 0.025, k.lowerInner + k.hinge * 0.025, cWhite, 1.0f);
        seg(k.lowerOuter - k.hingeOuter * 0.012, k.lowerOuter + k.hingeOuter * 0.012, cWhite, 1.0f);
        seg(k.lowerInner, k.lowerOuter, cWhite, 3.0f);
        seg(k.lowerOuter, k.upperOuter, cGrey, 1.5f);
        seg(k.upperInner, k.upperOuter, cCyan, 2.0f);
        seg(k.shockTop, k.shockBottom, cShock, 4.0f);
        if (k.rocker)
        {
            seg(k.pushrodOuter, k.pushrodInner, cPushrod, 2.0f);
            seg(k.rockerPivot, k.pushrodInner, cCrank, 2.0f);
            seg(k.rockerPivot, k.shockBottom, cCrank, 2.0f);
            seg(k.pushrodInner, k.shockBottom, cCrank, 1.0f);
            seg(k.rockerPivot - k.rockerAxis * 0.008, k.rockerPivot + k.rockerAxis * 0.008, cCrank, 1.0f);
        }
        if (e == 0)
        {
            seg(k.kpTop, k.kpBottom, cGrey, 2.0f);
            seg(k.tieInner, k.tieOuter, cSteer, 2.0f);
            seg(k.crank, k.tieInner, cCrank, 2.0f);
            seg(k.crank - k.crankAxis * 0.008, k.crank + k.crankAxis * 0.008, cCrank, 1.0f);
        }
        else
            seg(k.driveshaft, k.wheel, cGrey, 2.0f);
    }

    bool DrawCarViews(World::Entity car, const RCBuggy::Runtime* rt, int mode, float reserveBelow, bool panel)
    {
        using RCKin::V3;
        using G = Components::RCBuggyGeometry;
        using M = float3 G::*;
        if (!car.Has<G>())
            return false;
        G& g = car.Get<G>();
        ImGuiIO& io = ImGui::GetIO();
        const bool editEnd = mode == 0 || mode == 1;
        bool changed = false;           // hardpoints
        bool colChanged = false;        // the collider layout

        // ---- collider + centre of mass, chassis model frame
        const bool hasCollider = car.Has<Components::CollisionShape>() && car.Get<Components::CollisionShape>().shapeType == 0;
        const bool editCollider = mode == 3 && hasCollider;
        RCBuggy::ColliderLayout L;
        float com[3] = {};
        bool comEdited = false, comToggled = false;
        if (hasCollider)
        {
            const Components::CollisionShape& cs = car.Get<Components::CollisionShape>();
            L = RCBuggy::ResolveColliderLayout(cs, g);
            // the override when there is one, else what the body ended up with (the shape's own)
            store(cs.centerOfMass, com);
            if (cs.overrideCenterOfMass == 0 && rt != nullptr && rt->built)
            {
                com[0] = (float)rt->P.centerOfMass.x; com[1] = (float)rt->P.centerOfMass.y; com[2] = (float)rt->P.centerOfMass.z;
            }
        }

        // ---- pose: one slider for the four corners
        const int labelEnd = editEnd ? mode : viewEnd;
        GeoPose pose[4];        // FL FR RL RR: end * 2 + right
        for (int c = 0; c < 4; c++)
            pose[c] = PoseOf(rt, c >> 1, 1.0 - geoTravel, true, true, (c & 1) ? 1 : -1);
        if (!panel)
        {
            // the label: how far the wheel hangs below where it is right now
            const GeoPose now = PoseOf(rt, labelEnd, 0.0, true, true);
            const GeoPose& shown = pose[labelEnd * 2 + 1];
            char label[64];
            if (shown.posed)
                snprintf(label, sizeof(label), geoTravel >= 1.0f ? "live" : geoTravel <= 0.0f ? "full droop (%.1f mm)" : "%.1f mm droop",
                    (now.wheelY - shown.wheelY) * 1000.0);
            else
                snprintf(label, sizeof(label), "%.2f", geoTravel);
            ImGui::SetNextItemWidth(220.0f);
            ImGui::SliderFloat("pose", &geoTravel, 0.0f, 1.0f, label);
            ImGui::SameLine();
            ImGui::TextDisabled("(?)");
            ImGui::SetItemTooltip("From hanging at full droop on the shock limiters (left) to where the car is right now\n(right; at rest, the ride height), with the car's live steering input applied.\nHardpoints are entered in the shown pose: measure the car where it sits and type or drag what you measured.");
            if (editEnd)
            {
                ImGui::SameLine();
                ImGui::Checkbox("constraints", &geoConstraints);
                ImGui::SetItemTooltip("Distance constraints between this end's hardpoints (either side), held whenever a point is edited.\nDrag from a point to another: a new constraint at the shown length.\nClick one: select it (its length under the front view). Right click one: delete it.");
            }
            ImGui::SameLine();
            if (ImGui::Button("fit views"))
                for (int v = 0; v < 4; v++) { viewZoom[v] = 1.0f; viewMoved[v] = false; }
            ImGui::SetItemTooltip("Zoom the views with the mouse wheel, pan with the middle button;\na middle double click fits one view again.");
            if (!shown.posed)
            {
                ImGui::SameLine();
                ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.3f, 1.0f), "not built -- showing the stored design pose (the log says why)");
            }
            if (mode == 3 && !hasCollider)
            {
                ImGui::SameLine();
                ImGui::TextDisabled("The chassis needs a box CollisionShape.");
            }
        }

        // ---- per end
        const EndDef* ends = Ends();
        // the setup's tire (width, diameter), not the 3D model's
        double wheelRadius[2], wheelWidth[2];
        TireSize(car, g, wheelRadius, wheelWidth);
        V3 axleDesign[2];
        for (int e = 0; e < 2; e++)
        {
            axleDesign[e] = RCKin::Normalize(RCBuggy::ToV3(e == 0 ? g.frontAxle : g.rearAxle));
            if (axleDesign[e].x < 0) axleDesign[e] = -axleDesign[e];
        }
        auto Mirror = [](const V3& v, int side) { return side > 0 ? v : V3(-v.x, v.y, v.z); };
        // a stored point (right side, design pose) -> corner c's shown pose, on its side
        auto CP = [&](int c, M member, int group) { return Mirror(pose[c].Apply(group, RCBuggy::ToV3(g.*member)), (c & 1) ? 1 : -1); };
        // the tire as two rims at +-width/2 along the axle
        auto Rim = [&](int e, const V3& centre, const V3& axleIn, int face, int k, int n) { return RimPoint(centre, axleIn, wheelRadius[e], wheelWidth[e], face, k, n); };

        // the edited end's handles: the right corner
        int count = 0;
        const GeoPoint* pts = editEnd ? GeoPoints(g, mode, count) : nullptr;
        const int editCorner = editEnd ? mode * 2 + 1 : -1;
        if (geoSelected >= 2 * count || geoFrameEnd != mode) { geoSelected = -1; geoConsSelected = -1; }
        geoFrameEnd = mode;
        auto Point = [&](int i) { return CP(editCorner, pts[i].member, pts[i].group); };
        auto Move = [&](int i, const V3& shownDelta)
        {
            V3 d = pose[editCorner].Back(pts[i].group, shownDelta);
            V3 p = RCBuggy::ToV3(g.*(pts[i].member)) + d;
            g.*(pts[i].member) = float3((float)p.x, (float)p.y, (float)p.z);
            changed = true;
        };
        // handles: h = point * 2 + left; the left side is the mirror of the stored right side
        auto Pos = [&](int h) { return Mirror(Point(h >> 1), (h & 1) ? -1 : 1); };
        auto HandleName = [&](int h) { return std::format("{} ({})", pts[h >> 1].name, (h & 1) ? "left" : "right"); };

        // distance constraints of this end: two handles and a length
        struct Cons { int a, b; double length; };
        const int consCount = editEnd ? (int)std::min<uint>(g.constraintCount, (uint)std::size(g.constraints)) : 0;
        auto ReadCons = [&](int k, Cons& c) -> bool
        {
            float v[4];
            store(g.constraints[k], v);
            const int ca = (int)v[0] - 1, cb = (int)v[1] - 1;
            if (ca < 0 || cb < 0 || (ca >> 5) != mode || (cb >> 5) != mode) return false;
            c = { ca & 31, cb & 31, (double)v[2] };
            return (c.a >> 1) < count && (c.b >> 1) < count;
        };
        auto DeleteCons = [&](int k)
        {
            for (int i = k; i + 1 < consCount; i++) g.constraints[i] = g.constraints[i + 1];
            g.constraints[consCount - 1] = float4(0.0f, 0.0f, 0.0f, 0.0f);
            g.constraintCount = consCount - 1;
            if (geoConsSelected == k) geoConsSelected = -1;
            else if (geoConsSelected > k) geoConsSelected--;
            if (geoConsEdit == k) geoConsEdit = -1;
            else if (geoConsEdit > k) geoConsEdit--;
        };
        if (geoConsSelected >= consCount) geoConsSelected = -1;

        // Moves this end's points so every constraint holds -- the edited handle (-1: none) taken to
        // pinAt, shown pose -- then takes the moves back to the stored points (Move). Gauss-Seidel over
        // the distances, the gradient through the mirror for a left-side handle. The edited point is
        // not pinned, only heavy (1000x): the other points do the moving, but a constraint only it can
        // satisfy -- to its own mirror (left / right shock towers), or between points that cannot
        // move -- still holds, so the drag slides along what the constraints allow.
        auto Solve = [&](int pin, const V3& pinAt)
        {
            std::vector<V3> base(count), x(count);
            std::vector<double> w(count, 1.0);
            for (int i = 0; i < count; i++) base[i] = x[i] = Point(i);
            if (pin >= 0) { x[pin >> 1] = Mirror(pinAt, (pin & 1) ? -1 : 1); w[pin >> 1] = 1e-3; }
            auto Side = [&](const V3& v, int h) { return Mirror(v, (h & 1) ? -1 : 1); };
            for (int iter = 0; iter < 64; iter++)
                for (int k = 0; k < consCount; k++)
                {
                    Cons c;
                    if (!ReadCons(k, c)) continue;
                    const int ia = c.a >> 1, ib = c.b >> 1;
                    const V3 d = Side(x[ib], c.b) - Side(x[ia], c.a);
                    const double len = RCKin::Length(d);
                    if (len < 1e-9) continue;
                    const V3 n = d * (1.0 / len);
                    const double C = len - c.length;
                    const V3 gA = -Side(n, c.a), gB = Side(n, c.b);
                    if (ia == ib)
                    {
                        const V3 gs = gA + gB;
                        const double den = w[ia] * RCKin::Dot(gs, gs);
                        if (den > 1e-12) x[ia] = x[ia] + gs * (-C / den * w[ia]);
                    }
                    else
                    {
                        const double den = w[ia] * RCKin::Dot(gA, gA) + w[ib] * RCKin::Dot(gB, gB);
                        if (den < 1e-12) continue;
                        const double l = -C / den;
                        x[ia] = x[ia] + gA * (l * w[ia]);
                        x[ib] = x[ib] + gB * (l * w[ib]);
                    }
                }
            for (int i = 0; i < count; i++)
            {
                const V3 d = x[i] - base[i];
                if (RCKin::Dot(d, d) > 1e-18) Move(i, d);
            }
        };

        // ---- colours (the corner lines' are the class's: cWhite, cCyan, cShock, cSteer, cCrank, cWheel, cGrey)
        const ImU32 cBg = IM_COL32(25, 27, 32, 255), cGround = IM_COL32(120, 120, 130, 255), cAxis = IM_COL32(60, 62, 72, 255);
        const ImU32 cHandle = IM_COL32(230, 230, 230, 255), cHot = IM_COL32(255, 230, 80, 255);
        const ImU32 cRC = IM_COL32(90, 255, 120, 255), cRCLine = IM_COL32(90, 255, 120, 110), cIC = IM_COL32(150, 150, 160, 90);
        const ImU32 cSel = IM_COL32(255, 120, 200, 255), cTireCol = IM_COL32(150, 150, 160, 110);

        // ---- the panel (left column): the selected point / constraint's numbers, and the legend
        if (panel)
        {
            ImGui::PushItemWidth(-FLT_MIN);
            if (editEnd && geoConstraints)
            {
                Cons c;
                if (geoConsSelected >= 0 && ReadCons(geoConsSelected, c))
                {
                    ImGui::TextColored(ImVec4(1.0f, 0.47f, 0.78f, 1.0f), "%s\n%s", HandleName(c.a).c_str(), HandleName(c.b).c_str());
                    float shown = (float)(c.length * 1000.0);
                    if (ImGui::DragFloat("##length", &shown, 0.05f, 0.0f, 1000.0f, "%.2f mm") && shown >= 0.0f)
                    {
                        float v[4];
                        store(g.constraints[geoConsSelected], v);
                        g.constraints[geoConsSelected] = float4(v[0], v[1], shown * 0.001f, v[3]);
                        Solve(-1, V3());
                    }
                    ImGui::SetItemTooltip("The length to hold, mm. Both points move to reach it (and the others with them,\nso every constraint still holds). Or double click its label in the views.");
                    ImGui::Text("now %.2f mm", RCKin::Length(Pos(c.b) - Pos(c.a)) * 1000.0);
                    ImGui::SameLine();
                    if (ImGui::SmallButton("delete")) DeleteCons(geoConsSelected);
                }
                else
                    ImGui::TextDisabled("drag point to point: add\nclick: select, double click: type its length\nright click: delete");
            }
            else if (editEnd)
            {
                if (geoSelected >= 0)
                {
                    ImGui::TextColored(ImVec4(1.0f, 0.47f, 0.78f, 1.0f), "%s", HandleName(geoSelected).c_str());
                    V3 q = Pos(geoSelected);
                    float vals[3] = { (float)(q.x * 1000.0), (float)(q.y * 1000.0), (float)(q.z * 1000.0) };
                    if (ImGui::DragFloat3("##selected", vals, 0.05f, -500.0f, 500.0f, "%.2f"))
                        Solve(geoSelected, V3(vals[0] * 0.001, vals[1] * 0.001, vals[2] * 0.001));
                    ImGui::SetItemTooltip("X right, Y up, Z forward, mm, in the shown pose.\nA point on a moving part is taken back to the stored pose through that part;\nthe pose then re-solves (ride height, camber), so it can settle a little away.\nThe constraints are held: other points move with it.");
                }
                else
                    ImGui::TextDisabled("click a point to type its coordinates");
            }
            ImGui::PopItemWidth();
            ImGui::TextDisabled("roll centre (?)");
            ImGui::SetItemTooltip("Front / rear view construction at the shown pose, on the right side: the instant\ncentre (grey) where the arm and camber link lines cross, the line from the contact\npatch through it, and where that line crosses the centreline. Measured above the\nground under the two patches; below it = negative.");

            ImDrawList* dl = ImGui::GetWindowDrawList();
            const ImVec2 a = ImGui::GetCursorScreenPos();
            float y = a.y + 2.0f;
            const float half = 0.5f * ImGui::GetContentRegionAvail().x;
            int n = 0;
            auto key = [&](ImU32 col, const char* name)
            {
                const float x = a.x + (n & 1) * half;
                dl->AddLine(ImVec2(x, y + 7), ImVec2(x + 18, y + 7), col, 3.0f);
                dl->AddText(ImVec2(x + 24, y), cGrey, name);
                if (n++ & 1) y += ImGui::GetTextLineHeight() + 2.0f;
            };
            key(cWhite, "arm + hinge pins");
            key(cCyan, "camber link");
            key(cShock, "shock");
            key(cSteer, "steering link");
            key(cCrank, "bellcrank, rocker");
            key(cPushrod, "pushrod");
            key(cGrey, "kingpin, axle, shaft");
            key(cRC, "roll centre");
            if (editEnd) key(IM_COL32(235, 60, 60, 255), "constraint");
            if (hasCollider)
            {
                key(IM_COL32(110, 170, 255, 255), "tub collider");
                key(IM_COL32(255, 180, 90, 255), "skids");
                if (L.box[RCBuggy::boxShell].present) key(IM_COL32(110, 220, 130, 255), "shell collider");
                if (L.box[RCBuggy::boxWing].present) key(IM_COL32(200, 130, 255, 255), "wing collider");
            }
            if (n & 1) y += ImGui::GetTextLineHeight() + 2.0f;
            ImGui::Dummy(ImVec2(1.0f, y - a.y));
            return changed;
        }

        // ---- framing: every corner over the whole travel, the collider and the centre of mass, so
        // the pose and driving keep the scale; frozen while dragging. geoBounds: xMax, y0, y1, z0, z1
        if (geoDrag < 0 && colDrag < 0)
        {
            double xm = 0.0, b[4] = { 0.0, 0.0, 1e9, -1e9 };
            auto grow = [&](const V3& q)
            {
                xm = fmax(xm, fabs(q.x));
                b[0] = fmin(b[0], q.y); b[1] = fmax(b[1], q.y);
                b[2] = fmin(b[2], q.z); b[3] = fmax(b[3], q.z);
            };
            for (int e = 0; e < 2; e++)
                for (double travel : { 0.0, 1.0, -1.0 })
                {
                    GeoPose f = PoseOf(rt, e, travel, false);
                    int n;
                    const GeoPoint* p = GeoPoints(g, e, n);
                    for (int i = 0; i < n; i++)
                        grow(f.Apply(p[i].group, RCBuggy::ToV3(g.*(p[i].member))));
                    V3 w = f.Apply(3, RCBuggy::ToV3(g.*ends[e].wheel));
                    V3 a = f.q[3].Rotate(axleDesign[e]);
                    for (int face = 0; face < 2; face++)
                        for (int k = 0; k < 16; k++) grow(Rim(e, w, a, face, k, 16));
                    if (!f.posed) break;
                }
            if (hasCollider)
            {
                for (const RCBuggy::ColliderLayout::Box& B : L.box)
                    if (B.present)
                        for (int s = -1; s <= 1; s += 2)
                            grow(V3(B.center[0] + s * B.half[0], B.center[1] + s * B.half[1], B.center[2] + s * B.half[2]));
                for (const RCBuggy::ColliderLayout::Skid& k : L.skid)
                {
                    grow(V3(fabs(L.box[RCBuggy::boxTub].center[0]) + k.halfWidth + k.radius, k.y + k.radius, k.z + k.radius));
                    grow(V3(0.0, k.y - k.radius, k.z - k.radius));
                }
                grow(V3(com[0], com[1], com[2]));
            }
            const double m = 0.012;
            geoBounds[0] = (float)(xm + m);
            geoBounds[1] = (float)(b[0] - m); geoBounds[2] = (float)(b[1] + m);
            geoBounds[3] = (float)(b[2] - m); geoBounds[4] = (float)(b[3] + m);
        }
        const float xm = geoBounds[0], y0 = geoBounds[1], y1 = geoBounds[2], z0 = geoBounds[3], z1 = geoBounds[4];
        // Four square views, two by two: side | rear over top | front -- the top view under the side
        // view (forward = left in both). Each is fitted on its own, then zoomed / panned. A view
        // works in its own 2D coordinates (a right, b down, metres): front (-x, -y), side (-z, -y),
        // rear (x, -y), top (-z, -x).
        const float gap = 6.0f, label = 20.0f;
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        float cell = 0.5f * (avail.x - 2.0f - gap);
        const float roomH = avail.y - reserveBelow;
        if (roomH > 200.0f && 2.0f * cell + gap > roomH)
            cell = 0.5f * (roomH - gap);
        cell = fmaxf(cell, 120.0f);
        const ImVec2 p0 = ImGui::GetCursorScreenPos();
        static const int cellOf[4] = { 3, 0, 1, 2 };     // front, side, rear, top -> row-major cell
        ImVec2 org[4], ext[4], mid[4];
        double sc[4], fitScale[4], fitCentre[4][2], centre[4][2];
        auto ViewCoords = [](int v, const V3& q, double& a, double& b)
        {
            switch (v)
            {
            case 0:  a = -q.x; b = -q.y; break;
            case 1:  a = -q.z; b = -q.y; break;
            case 2:  a = q.x;  b = -q.y; break;
            default: a = -q.z; b = -q.x; break;
            }
        };
        for (int v = 0; v < 4; v++)
        {
            org[v] = ImVec2(p0.x + (cellOf[v] & 1) * (cell + gap), p0.y + (cellOf[v] >> 1) * (cell + gap));
            ext[v] = ImVec2(cell, cell);
            mid[v] = ImVec2(org[v].x + 0.5f * cell, org[v].y + label + 0.5f * (cell - label));
            double a0, a1, b0, b1;
            if (v == 0 || v == 2) { a0 = -xm; a1 = xm; b0 = -y1; b1 = -y0; }
            else if (v == 1)      { a0 = -z1; a1 = -z0; b0 = -y1; b1 = -y0; }
            else                  { a0 = -z1; a1 = -z0; b0 = -xm; b1 = xm; }
            const double fit = fmin((cell - 8.0) / fmax(a1 - a0, 1e-3), (cell - label - 8.0) / fmax(b1 - b0, 1e-3));
            fitCentre[v][0] = 0.5 * (a0 + a1); fitCentre[v][1] = 0.5 * (b0 + b1);
            if (!viewMoved[v]) viewZoom[v] = 1.0f;
            fitScale[v] = fit;
            sc[v] = fit * viewZoom[v];
            centre[v][0] = viewMoved[v] ? viewCentre[v][0] : fitCentre[v][0];
            centre[v][1] = viewMoved[v] ? viewCentre[v][1] : fitCentre[v][1];
        }
        auto S = [&](int v, const V3& q)
        {
            double a, b;
            ViewCoords(v, q, a, b);
            return ImVec2(mid[v].x + (float)((a - centre[v][0]) * sc[v]), mid[v].y + (float)((b - centre[v][1]) * sc[v]));
        };
        // a screen point in view v -> its view coordinates
        auto Unproject = [&](int v, ImVec2 s, double& a, double& b)
        {
            a = centre[v][0] + (s.x - mid[v].x) / sc[v];
            b = centre[v][1] + (s.y - mid[v].y) / sc[v];
        };
        // a mouse move in view v -> the same move in the model
        auto Delta = [&](int v, float dx, float dy)
        {
            const double a = dx / sc[v], b = -dy / sc[v];
            switch (v)
            {
            case 0:  return V3(-a, b, 0);
            case 1:  return V3(0, b, -a);
            case 2:  return V3(a, b, 0);
            default: return V3(b, 0, -a);
            }
        };
        auto ViewAt = [&](ImVec2 m)
        {
            for (int v = 0; v < 4; v++)
                if (m.x >= org[v].x && m.y >= org[v].y && m.x < org[v].x + ext[v].x && m.y < org[v].y + ext[v].y) return v;
            return -1;
        };
        const ImVec2 mouse = io.MousePos;

        // ---- a constraint's label: its length, beside the middle of its line
        auto LabelText = [&](int k)
        {
            float v[4];
            store(g.constraints[k], v);
            return std::format("{:.2f}", v[2] * 1000.0);
        };
        auto LabelAt = [&](int v, const Cons& c) { ImVec2 pa = S(v, Pos(c.a)), pb = S(v, Pos(c.b)); return ImVec2(0.5f * (pa.x + pb.x) + 4.0f, 0.5f * (pa.y + pb.y) - 16.0f); };

        // ---- one button per view; the wheel zooms instead of scrolling the window
        bool hovered[4], activated[4], active[4];
        for (int v = 0; v < 4; v++)
        {
            ImGui::SetCursorScreenPos(org[v]);
            ImGui::PushID(v);
            ImGui::SetNextItemAllowOverlap();
            ImGui::InvisibleButton("carview", ext[v]);
            ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
            ImGui::PopID();
            hovered[v] = ImGui::IsItemHovered(); activated[v] = ImGui::IsItemActivated(); active[v] = ImGui::IsItemActive();
        }

        // ---- zoom about the cursor, pan, fit
        {
            auto Moved = [&](int v)
            {
                if (!viewMoved[v]) { viewMoved[v] = true; viewCentre[v][0] = fitCentre[v][0]; viewCentre[v][1] = fitCentre[v][1]; }
            };
            const int under = ViewAt(mouse);
            if (under >= 0 && hovered[under])
            {
                if (io.MouseWheel != 0.0f)
                {
                    double a, b;
                    Unproject(under, mouse, a, b);
                    Moved(under);
                    const float zoom = fminf(fmaxf(viewZoom[under] * powf(1.25f, io.MouseWheel), 0.5f), 60.0f);
                    viewZoom[under] = zoom;
                    sc[under] = fitScale[under] * zoom;
                    viewCentre[under][0] = a - (mouse.x - mid[under].x) / sc[under];      // the point under the cursor stays
                    viewCentre[under][1] = b - (mouse.y - mid[under].y) / sc[under];
                }
                if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Middle)) { viewMoved[under] = false; viewPan = -1; }
                else if (ImGui::IsMouseClicked(ImGuiMouseButton_Middle)) viewPan = under;
            }
            if (viewPan >= 0)
            {
                if (!ImGui::IsMouseDown(ImGuiMouseButton_Middle)) viewPan = -1;
                else
                {
                    Moved(viewPan);
                    viewCentre[viewPan][0] -= io.MouseDelta.x / sc[viewPan];
                    viewCentre[viewPan][1] -= io.MouseDelta.y / sc[viewPan];
                    ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
                }
            }
            for (int v = 0; v < 4; v++)
            {
                if (!viewMoved[v]) viewZoom[v] = 1.0f;
                sc[v] = fitScale[v] * viewZoom[v];
                centre[v][0] = viewMoved[v] ? viewCentre[v][0] : fitCentre[v][0];
                centre[v][1] = viewMoved[v] ? viewCentre[v][1] : fitCentre[v][1];
            }
        }

        // ---- hardpoints: picking + drag
        // Handles on both sides. Constraints mode: a drag from a handle to another adds a constraint,
        // a click on one selects it, a right click deletes it; points are not moved.
        int hot = -1, consHot = -1;
        auto NearestHandle = [&](int v)
        {
            int best = -1;
            float bd = 8.0f * 8.0f;
            for (int h = 0; h < 2 * count; h++)
            {
                ImVec2 s = S(v, Pos(h));
                float dx = mouse.x - s.x, dy = mouse.y - s.y;
                if (dx * dx + dy * dy < bd) { bd = dx * dx + dy * dy; best = h; }
            }
            return best;
        };
        auto NearestCons = [&](int v)
        {
            int best = -1;
            float bd = 5.0f;
            for (int k = 0; k < consCount; k++)
            {
                Cons c;
                if (!ReadCons(k, c)) continue;
                ImVec2 a = S(v, Pos(c.a)), b = S(v, Pos(c.b));
                float dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
                float t = l2 > 0.0f ? fminf(fmaxf(((mouse.x - a.x) * dx + (mouse.y - a.y) * dy) / l2, 0.0f), 1.0f) : 0.0f;
                float ex = a.x + dx * t - mouse.x, ey = a.y + dy * t - mouse.y, dist = sqrtf(ex * ex + ey * ey);
                if (dist < bd) { bd = dist; best = k; }
            }
            return best;
        };
        if (editEnd)
        {
            const int under = ViewAt(mouse);
            if (geoDrag >= 0 && !geoConstraints) hot = geoDrag;
            else if (under >= 0 && (hovered[under] || geoDrag >= 0)) hot = NearestHandle(under);
            if (geoConstraints && hot < 0 && geoDrag < 0 && under >= 0 && hovered[under])
            {
                Cons c;
                if (geoConsSelected >= 0 && ReadCons(geoConsSelected, c))
                {
                    const ImVec2 lo = LabelAt(under, c), size = ImGui::CalcTextSize(LabelText(geoConsSelected).c_str());
                    if (mouse.x >= lo.x - 2.0f && mouse.y >= lo.y - 2.0f && mouse.x <= lo.x + size.x + 2.0f && mouse.y <= lo.y + size.y + 2.0f)
                        consHot = geoConsSelected;
                }
                if (consHot < 0) consHot = NearestCons(under);
                if (consHot >= 0 && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                {
                    geoConsSelected = consHot;
                    geoConsEdit = consHot;
                    geoConsEditView = under;
                    geoConsEditFrames = 0;
                    snprintf(geoConsEditText, sizeof(geoConsEditText), "%s", LabelText(consHot).c_str());
                }
            }
            if (geoDrag < 0)
                for (int v = 0; v < 4; v++)
                    if (activated[v])
                    {
                        if (hot >= 0) { geoDrag = hot; geoDragView = v; if (!geoConstraints) geoSelected = hot; }
                        else if (geoConstraints) geoConsSelected = consHot;
                    }
            if (geoDrag >= 0 && !active[geoDragView])
            {
                // a constraint drag released on another handle: a new constraint at the shown length
                if (geoConstraints && hot >= 0 && hot != geoDrag && consCount < (int)std::size(g.constraints))
                {
                    const double length = RCKin::Length(Pos(hot) - Pos(geoDrag));
                    g.constraints[consCount] = float4((float)(mode * 32 + geoDrag + 1), (float)(mode * 32 + hot + 1), (float)length, 0.0f);
                    g.constraintCount = consCount + 1;
                    geoConsSelected = consCount;
                }
                geoDrag = -1; geoDragView = -1;
            }
            if (geoConstraints && geoDrag < 0 && under >= 0 && hovered[under] && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
            {
                const int k = NearestCons(under);
                if (k >= 0) { DeleteCons(k); consHot = -1; }
            }
            if (!geoConstraints && geoDrag >= 0 && (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f))
                Solve(geoDrag, Pos(geoDrag) + Delta(geoDragView, io.MouseDelta.x, io.MouseDelta.y));
            if (hot >= 0)
            {
                ImGui::SetMouseCursor(geoConstraints ? ImGuiMouseCursor_Hand : ImGuiMouseCursor_ResizeAll);
                V3 q = Pos(hot);
                ImGui::SetTooltip("%s\n%.2f, %.2f, %.2f mm", HandleName(hot).c_str(), q.x * 1000.0, q.y * 1000.0, q.z * 1000.0);
            }
            else if (consHot >= 0)
            {
                Cons c;
                if (ReadCons(consHot, c))
                    ImGui::SetTooltip("%s\n%s\n%.2f mm (now %.2f)", HandleName(c.a).c_str(), HandleName(c.b).c_str(), c.length * 1000.0, RCKin::Length(Pos(c.b) - Pos(c.a)) * 1000.0);
            }
        }
        else if (geoDrag >= 0) { geoDrag = -1; geoDragView = -1; }
        geoHot = hot;

        // ---- collider: handles in the side (1) and top (3) views; u = Y (side) or X (top)
        auto Pzu = [&](int v, float z, float u) { return v == 1 ? S(1, V3(0, u, z)) : S(3, V3(u, 0, z)); };
        struct Handle { int id; ImVec2 p; };
        auto ColHandles = [&](int v, Handle* out)
        {
            int n = 0;
            const RCBuggy::ColliderLayout::Box& B = L.box[colBox];
            const int base = colBox * boxHandles;
            const float cz = B.center[2], hz = B.half[2];
            const float tu = v == 1 ? B.center[1] : B.center[0], th = v == 1 ? B.half[1] : B.half[0];
            const float cornerK = B.rounding * (1.0f - 0.70710678f);
            out[n++] = { hCoM, Pzu(v, com[2], v == 1 ? com[1] : com[0]) };
            out[n++] = { base + hBoxFront, Pzu(v, cz + hz, tu) };
            out[n++] = { base + hBoxRear, Pzu(v, cz - hz, tu) };
            if (v == 1)
            {
                out[n++] = { base + hBoxTop, Pzu(v, cz, tu + th) };
                out[n++] = { base + hBoxBottom, Pzu(v, cz, tu - th) };
                out[n++] = { base + hBoxRound, Pzu(v, cz + hz - cornerK, tu - th + cornerK) };
            }
            else
            {
                out[n++] = { base + hBoxSidePos, Pzu(v, cz, tu + th) };
                out[n++] = { base + hBoxSideNeg, Pzu(v, cz, tu - th) };
            }
            const float tubX = L.box[RCBuggy::boxTub].center[0];
            for (int e = 0; e < 2; e++)
            {
                const RCBuggy::ColliderLayout::Skid& k = L.skid[e];
                if (v == 1)
                    out[n++] = { hSkidRadius + e, Pzu(v, k.z + (e == 0 ? 0.70710678f : -0.70710678f) * k.radius, k.y + 0.70710678f * k.radius) };
                else
                {
                    out[n++] = { hSkidWidthPos + e, Pzu(v, k.z, tubX + k.halfWidth + k.radius) };
                    out[n++] = { hSkidWidthNeg + e, Pzu(v, k.z, tubX - k.halfWidth - k.radius) };
                }
            }
            return n;
        };
        auto Rect = [&](int v, const V3& a, const V3& b, ImVec2& lo, ImVec2& hi)
        {
            ImVec2 p = S(v, a), q = S(v, b);
            lo = ImVec2(fminf(p.x, q.x), fminf(p.y, q.y)); hi = ImVec2(fmaxf(p.x, q.x), fmaxf(p.y, q.y));
        };
        auto Inside = [](ImVec2 m, ImVec2 a, ImVec2 b) { return m.x >= a.x && m.x <= b.x && m.y >= a.y && m.y <= b.y; };
        // a collider box and a skid's extents as boxes (a skid: its capsule's bounds)
        auto BoxExtent = [&](int box, V3& a, V3& b)
        {
            const RCBuggy::ColliderLayout::Box& B = L.box[box];
            a = V3(B.center[0] - B.half[0], B.center[1] - B.half[1], B.center[2] - B.half[2]);
            b = V3(B.center[0] + B.half[0], B.center[1] + B.half[1], B.center[2] + B.half[2]);
        };
        auto SkidBox = [&](int e, V3& a, V3& b)
        {
            const RCBuggy::ColliderLayout::Skid& k = L.skid[e];
            const float x = L.box[RCBuggy::boxTub].center[0];
            a = V3(x - k.halfWidth - k.radius, k.y - k.radius, k.z - k.radius);
            b = V3(x + k.halfWidth + k.radius, k.y + k.radius, k.z + k.radius);
        };
        const int boxHandleEnd = RCBuggy::boxCount * boxHandles;     // ids below: a box's

        int colHot = -1;
        if (hasCollider && !L.box[colBox].present)
            colBox = RCBuggy::boxTub;
        if (editCollider)
        {
            if (colDrag >= 0)
                colHot = colDrag;
            else
                for (int v : { 1, 3 })
                {
                    if (!hovered[v]) continue;
                    Handle hs[24];
                    const int n = ColHandles(v, hs);
                    float best = 8.0f * 8.0f;
                    for (int i = 0; i < n; i++)
                    {
                        float dx = mouse.x - hs[i].p.x, dy = mouse.y - hs[i].p.y;
                        if (dx * dx + dy * dy < best) { best = dx * dx + dy * dy; colHot = hs[i].id; }
                    }
                    for (int e = 0; e < 2 && colHot < 0; e++)
                    {
                        const RCBuggy::ColliderLayout::Skid& k = L.skid[e];
                        if (v == 1)
                        {
                            ImVec2 c = Pzu(1, k.z, k.y);
                            float dx = mouse.x - c.x, dy = mouse.y - c.y, r = k.radius * (float)sc[1];
                            if (dx * dx + dy * dy <= r * r) colHot = hSkidMove + e;
                        }
                        else
                        {
                            V3 a, b;
                            ImVec2 lo, hi;
                            SkidBox(e, a, b);
                            Rect(v, a, b, lo, hi);
                            if (Inside(mouse, lo, hi)) colHot = hSkidMove + e;
                        }
                    }
                    // inside a box: the selected one first, then the small ones over the big ones
                    const int order[RCBuggy::boxCount + 1] = { colBox, RCBuggy::boxWing, RCBuggy::boxShell, RCBuggy::boxTub };
                    for (int box : order)
                    {
                        if (colHot >= 0) break;
                        if (!L.box[box].present) continue;
                        V3 a, b;
                        ImVec2 lo, hi;
                        BoxExtent(box, a, b);
                        Rect(v, a, b, lo, hi);
                        if (Inside(mouse, lo, hi)) colHot = box * boxHandles + hBoxMove;
                    }
                    if (colHot >= 0 && activated[v])
                    {
                        colDrag = colHot;
                        colDragView = v;
                        if (colHot < boxHandleEnd) colBox = colHot / boxHandles;
                    }
                }
            if (colDrag >= 0 && !active[colDragView]) { colDrag = -1; colDragView = -1; }
            if (colHot >= 0)
            {
                ImGuiMouseCursor cursor = ImGuiMouseCursor_ResizeAll;
                const int k = colHot < boxHandleEnd ? colHot % boxHandles : -1;
                if (k == hBoxFront || k == hBoxRear) cursor = ImGuiMouseCursor_ResizeEW;
                else if (k == hBoxTop || k == hBoxBottom || k == hBoxSidePos || k == hBoxSideNeg || (colHot >= hSkidWidthPos && colHot < hCoM)) cursor = ImGuiMouseCursor_ResizeNS;
                else if (k == hBoxRound || (colHot >= hSkidRadius && colHot < hSkidWidthPos)) cursor = ImGuiMouseCursor_ResizeNWSE;
                ImGui::SetMouseCursor(cursor);
            }

            // ---- drag
            if (colDrag >= 0 && (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f))
            {
                const int v = colDragView;
                const float dz = -io.MouseDelta.x / (float)sc[v], du = -io.MouseDelta.y / (float)sc[v];
                double ma, mb;
                Unproject(v, mouse, ma, mb);
                const float mz = (float)-ma, mu = (float)-mb;                                           // mouse, model units
                const float minSpan = 2.0f * RCBuggy::minColliderSize;
                if (colDrag < boxHandleEnd)
                {
                    const int box = colDrag / boxHandles;
                    RCBuggy::ColliderLayout::Box& B = L.box[box];
                    float* c = B.center;
                    float* h = B.half;
                    switch (colDrag % boxHandles)
                    {
                    case hBoxMove:
                        c[2] += dz;
                        if (v == 1) c[1] += du;
                        if (box == RCBuggy::boxTub && io.KeyShift)
                            for (RCBuggy::ColliderLayout::Skid& k : L.skid) { k.z += dz; if (v == 1) k.y += du; }
                        break;
                    case hBoxFront: case hBoxRear: case hBoxTop: case hBoxBottom:
                    {
                        const int k = colDrag % boxHandles;
                        int axis = (k == hBoxFront || k == hBoxRear) ? 2 : 1;
                        bool upper = k == hBoxFront || k == hBoxTop;
                        float hi = c[axis] + h[axis], lo = c[axis] - h[axis];
                        if (upper) hi = fmaxf(hi + (axis == 2 ? dz : du), lo + minSpan);
                        else       lo = fminf(lo + (axis == 2 ? dz : du), hi - minSpan);
                        c[axis] = 0.5f * (hi + lo); h[axis] = 0.5f * (hi - lo);
                        break;
                    }
                    case hBoxSidePos: h[0] = fmaxf(h[0] + du, RCBuggy::minColliderSize); break;
                    case hBoxSideNeg: h[0] = fmaxf(h[0] - du, RCBuggy::minColliderSize); break;
                    case hBoxRound:
                    {
                        // the dot sits where the arc crosses the corner's diagonal: r (1 - 1/sqrt 2) in from the sharp corner
                        float t = 0.5f * ((c[2] + h[2] - mz) + (mu - (c[1] - h[1])));
                        B.rounding = fmaxf(t / (1.0f - 0.70710678f), 0.0f);
                        break;
                    }
                    }
                }
                else switch (colDrag)
                {
                case hCoM:
                    com[2] += dz;
                    if (v == 1) com[1] += du; else com[0] += du;
                    comEdited = true;
                    break;
                default:
                {
                    int e = colDrag & 1;
                    RCBuggy::ColliderLayout::Skid& k = L.skid[e];
                    if (colDrag >= hSkidWidthNeg) k.halfWidth = fmaxf(k.halfWidth - du, 0.5f * RCBuggy::minColliderSize);
                    else if (colDrag >= hSkidWidthPos) k.halfWidth = fmaxf(k.halfWidth + du, 0.5f * RCBuggy::minColliderSize);
                    else if (colDrag >= hSkidRadius) k.radius = fmaxf(sqrtf((mz - k.z) * (mz - k.z) + (mu - k.y) * (mu - k.y)), RCBuggy::minColliderSize);
                    else { k.z += dz; if (v == 1) k.y += du; }
                    break;
                }
                }
                if (colDrag != hCoM)
                    colChanged = true;
            }
        }
        else if (colDrag >= 0) { colDrag = -1; colDragView = -1; }

        // ---- the shown pose, after the edits
        CornerDraw cd[4];
        CornerPoints(g, pose, wheelRadius, cd);

        // ---- roll centres (the front / rear view construction, the right corner): the instant
        // centre where the arm and camber link lines cross, the line from the contact patch through
        // it, and where that crosses the centreline -- above the ground under the two patches.
        struct V2 { double x, y; };
        struct RollCentre { V2 ic, patch; double rcY = 0, height = 0; bool icFinite = false, valid = false; };
        RollCentre rc[2];
        for (int e = 0; e < 2; e++)
        {
            const CornerDraw& k = cd[e * 2 + 1];
            RollCentre& r = rc[e];
            auto cross2 = [](V2 a, V2 b) { return a.x * b.y - a.y * b.x; };
            r.patch = { k.patch.x, k.patch.y };
            const V2 dArm = { k.lowerOuter.x - k.lowerInner.x, k.lowerOuter.y - k.lowerInner.y };
            const V2 dLink = { k.upperOuter.x - k.upperInner.x, k.upperOuter.y - k.upperInner.y };
            V2 dPatch = dArm;
            double det = cross2(dArm, dLink);
            if (fabs(det) > 1e-12)
            {
                V2 w = { k.upperInner.x - k.lowerInner.x, k.upperInner.y - k.lowerInner.y };
                double s = cross2(w, dLink) / det;
                r.ic = { k.lowerInner.x + dArm.x * s, k.lowerInner.y + dArm.y * s };
                r.icFinite = fabs(r.ic.x) < 100.0 && fabs(r.ic.y) < 100.0;
                if (r.icFinite) dPatch = { r.ic.x - r.patch.x, r.ic.y - r.patch.y };
            }
            r.valid = fabs(dPatch.x) > 1e-12;
            r.rcY = r.valid ? r.patch.y + dPatch.y * (0.0 - r.patch.x) / dPatch.x : 0.0;
            r.height = r.rcY - 0.5 * (cd[e * 2].patch.y + cd[e * 2 + 1].patch.y);
        }

        // ---- draw
        const ImU32 cBoxFill[RCBuggy::boxCount] = { IM_COL32(70, 130, 220, editCollider ? 80 : 30), IM_COL32(70, 190, 100, editCollider ? 60 : 25), IM_COL32(160, 90, 230, editCollider ? 80 : 30) };
        const ImU32 cBoxLine[RCBuggy::boxCount] = { IM_COL32(110, 170, 255, editCollider ? 255 : 90), IM_COL32(110, 220, 130, editCollider ? 255 : 90), IM_COL32(200, 130, 255, editCollider ? 255 : 90) };
        const ImU32 cSkid = IM_COL32(255, 150, 50, editCollider ? 90 : 30), cSkidLine = IM_COL32(255, 180, 90, editCollider ? 255 : 90);
        auto Dim = [](ImU32 col, bool dim) { return dim ? ((col & 0x00FFFFFFu) | ((((col >> 24) & 0xFF) * 2 / 5) << 24)) : col; };
        ImDrawList* dl = ImGui::GetWindowDrawList();

        String titles[4];
        titles[0] = rc[0].valid ? String(std::format("front   roll centre {:+.1f} mm", rc[0].height * 1000.0).c_str()) : String("front   roll centre: none");
        titles[1] = String("side (forward = left)");
        titles[2] = rc[1].valid ? String(std::format("rear   roll centre {:+.1f} mm", rc[1].height * 1000.0).c_str()) : String("rear   roll centre: none");
        titles[3] = String("top (forward = left, right side up)");
        for (int v = 0; v < 4; v++)
        {
            const ImVec2 a = org[v], b = ImVec2(org[v].x + ext[v].x, org[v].y + ext[v].y);
            dl->AddRectFilled(a, b, cBg);
            dl->PushClipRect(a, b, true);
            auto Seg = [&](const V3& p, const V3& q, ImU32 col, float thick) { dl->AddLine(S(v, p), S(v, q), col, thick); };
            // a line through p and q, across the whole view
            auto Through = [&](const V3& p, const V3& q, ImU32 col)
            {
                ImVec2 s = S(v, p), t = S(v, q);
                float dx = t.x - s.x, dy = t.y - s.y, len = sqrtf(dx * dx + dy * dy);
                if (len < 1e-3f) { dx = 1.0f; dy = 0.0f; len = 1.0f; }
                const float k = 4000.0f / len;
                dl->AddLine(ImVec2(s.x - dx * k, s.y - dy * k), ImVec2(t.x + dx * k, t.y + dy * k), col, 1.0f);
            };

            // ground under the patches, centreline
            if (v == 0) Through(cd[0].patch, cd[1].patch, cGround);
            if (v == 2) Through(cd[2].patch, cd[3].patch, cGround);
            if (v == 1) Through((cd[0].patch + cd[1].patch) * 0.5, (cd[2].patch + cd[3].patch) * 0.5, cGround);
            if (v != 1) Seg(V3(0, y0 - 1, z0 - 1), V3(0, y1 + 1, z1 + 1), cAxis, 1.0f);

            // collider
            if (hasCollider)
            {
                const float scale = (float)sc[v];
                V3 ta, tb;
                ImVec2 lo, hi;
                for (int box = 0; box < RCBuggy::boxCount; box++)
                {
                    const RCBuggy::ColliderLayout::Box& B = L.box[box];
                    if (!B.present) continue;
                    const float round = B.rounding * scale;
                    BoxExtent(box, ta, tb);
                    Rect(v, ta, tb, lo, hi);
                    const bool boxHot = colHot >= box * boxHandles && colHot < (box + 1) * boxHandles;
                    const bool selected = editCollider && box == colBox;
                    dl->AddRectFilled(lo, hi, cBoxFill[box], round);
                    dl->AddRect(lo, hi, boxHot ? cHot : cBoxLine[box], round, 0, boxHot || selected ? 2.0f : 1.5f);
                }
                for (int e = 0; e < 2; e++)
                {
                    const RCBuggy::ColliderLayout::Skid& k = L.skid[e];
                    const bool skidHot = colHot >= hSkidMove && colHot < hCoM && (colHot & 1) == e;
                    const ImU32 line = skidHot ? cHot : cSkidLine;
                    if (v == 1)
                    {
                        ImVec2 c = S(1, V3(0, k.y, k.z));
                        dl->AddCircleFilled(c, k.radius * scale, cSkid, 40);
                        dl->AddCircle(c, k.radius * scale, line, 40, skidHot ? 2.0f : 1.5f);
                    }
                    else
                    {
                        V3 sa, sb;
                        SkidBox(e, sa, sb);
                        Rect(v, sa, sb, lo, hi);
                        dl->AddRectFilled(lo, hi, cSkid, k.radius * scale);
                        dl->AddRect(lo, hi, line, k.radius * scale, 0, skidHot ? 2.0f : 1.5f);
                    }
                }
            }

            // roll centre construction, under the links
            if (v == 0 || v == 2)
            {
                const RollCentre& r = rc[v == 0 ? 0 : 1];
                const CornerDraw& k = cd[v == 0 ? 1 : 3];
                if (r.icFinite)
                {
                    Seg(k.lowerOuter, V3(r.ic.x, r.ic.y, 0), cIC, 1.0f);
                    Seg(k.upperOuter, V3(r.ic.x, r.ic.y, 0), cIC, 1.0f);
                    dl->AddCircle(S(v, V3(r.ic.x, r.ic.y, 0)), 3.0f, cIC, 12, 1.0f);
                }
                if (r.valid)
                {
                    Seg(V3(r.patch.x, r.patch.y, 0), V3(0, r.rcY, 0), cRCLine, 1.0f);
                    dl->AddCircleFilled(S(v, V3(0, r.rcY, 0)), 4.5f, cRC, 16);
                    dl->AddCircleFilled(S(v, V3(r.patch.x, r.patch.y, 0)), 2.5f, cRC, 12);
                }
            }

            // the four corners; the end not edited dimmed
            for (int c = 0; c < 4; c++)
            {
                const int e = c >> 1;
                const CornerDraw& k = cd[c];
                const bool dim = editEnd && e != mode;
                if (v == 1 && editCollider)
                    dl->AddCircle(S(1, k.wheel), (float)(wheelRadius[e] * RCBuggy::collisionDebug.tireRadiusScale * sc[1]), cTireCol, 48, 1.0f);
                CornerLines(k, e, wheelRadius[e], wheelWidth[e], [&](const V3& p, const V3& q, ImU32 col, float thick) { Seg(p, q, Dim(col, dim), thick); });
            }

            // constraints: dashed; red when held, orange when off by more than 0.05 mm
            for (int k = 0; k < consCount; k++)
            {
                Cons c;
                if (!ReadCons(k, c)) continue;
                const ImVec2 pa = S(v, Pos(c.a)), pb = S(v, Pos(c.b));
                const double now = RCKin::Length(Pos(c.b) - Pos(c.a));
                const bool sel = k == geoConsSelected, isHot = k == consHot;
                ImU32 col = fabs(now - c.length) > 5e-5 ? IM_COL32(255, 150, 60, 255) : IM_COL32(235, 60, 60, 255);
                if (!geoConstraints && !sel) col = (col & 0x00FFFFFFu) | (130u << 24);
                if (sel) col = cSel;
                if (isHot) col = cHot;
                const float thick = sel || isHot ? 2.5f : 1.5f;
                const float dx = pb.x - pa.x, dy = pb.y - pa.y, len = sqrtf(dx * dx + dy * dy);
                const int n = (int)(len / 4.0f);
                if (n < 2) dl->AddLine(pa, pb, col, thick);
                for (int i = 0; i + 1 <= n; i += 2)
                    dl->AddLine(ImVec2(pa.x + dx * i / n, pa.y + dy * i / n), ImVec2(pa.x + dx * (i + 1) / n, pa.y + dy * (i + 1) / n), col, thick);
                if ((sel || isHot) && !(k == geoConsEdit && v == geoConsEditView))
                {
                    const ImVec2 at = LabelAt(v, c);
                    const std::string text = LabelText(k);
                    const ImVec2 size = ImGui::CalcTextSize(text.c_str());
                    dl->AddRectFilled(ImVec2(at.x - 2.0f, at.y - 1.0f), ImVec2(at.x + size.x + 2.0f, at.y + size.y + 1.0f), IM_COL32(25, 27, 32, 200), 2.0f);
                    dl->AddText(at, col, text.c_str());
                }
            }

            // hardpoint handles, both sides
            for (int h = 0; h < 2 * count; h++)
            {
                ImVec2 s = S(v, Pos(h));
                ImU32 col = h == hot ? cHot : (h & 1) ? IM_COL32(170, 170, 175, 255) : cHandle;
                float r = h == hot ? 4.5f : 3.5f;
                dl->AddRectFilled(ImVec2(s.x - r, s.y - r), ImVec2(s.x + r, s.y + r), col);
                if (h == geoSelected && !geoConstraints)
                    dl->AddRect(ImVec2(s.x - 6.5f, s.y - 6.5f), ImVec2(s.x + 6.5f, s.y + 6.5f), cSel, 0.0f, 0, 1.5f);
            }

            // collider handles
            if (editCollider && (v == 1 || v == 3))
            {
                Handle hs[24];
                const int n = ColHandles(v, hs);
                for (int i = 0; i < n; i++)
                {
                    if (hs[i].id == hCoM) continue;
                    ImU32 col = hs[i].id == colHot ? cHot : cHandle;
                    dl->AddRectFilled(ImVec2(hs[i].p.x - 3.5f, hs[i].p.y - 3.5f), ImVec2(hs[i].p.x + 3.5f, hs[i].p.y + 3.5f), col);
                }
            }

            // the centre-of-mass symbol: a circle with two filled quarters
            if (hasCollider)
            {
                ImVec2 c = S(v, V3(com[0], com[1], com[2]));
                const float r = editCollider ? 7.0f : 5.0f;
                ImU32 col = colHot == hCoM ? cHot : IM_COL32(240, 240, 240, editCollider ? 255 : 170);
                dl->AddCircleFilled(c, r, IM_COL32(20, 20, 24, 255), 24);
                for (int q = 0; q < 2; q++)
                {
                    dl->PathLineTo(c);
                    dl->PathArcTo(c, r, q * 3.14159265f, q * 3.14159265f + 1.5707963f, 8);
                    dl->PathFillConvex(col);
                }
                dl->AddCircle(c, r, col, 24, 1.5f);
            }
            dl->PopClipRect();
            dl->AddRectFilled(a, ImVec2(b.x, a.y + label), IM_COL32(25, 27, 32, 230));
            dl->AddText(ImVec2(a.x + 6, a.y + 3), (v == 0 && rc[0].valid) || (v == 2 && rc[1].valid) ? cRC : cWhite, titles[v].c_str());
        }

        if (editEnd && geoConstraints && geoDrag >= 0)
            dl->AddLine(S(geoDragView, Pos(geoDrag)), mouse, cSel, 1.5f);      // the constraint being drawn

        // ---- the inline length field, over the views (their buttons allow the overlap)
        if (geoConsEdit >= 0)
        {
            Cons c;
            if (!editEnd || !geoConstraints || geoConsEditView < 0 || !ReadCons(geoConsEdit, c))
                geoConsEdit = -1;
            else
            {
                ImGui::SetCursorScreenPos(LabelAt(geoConsEditView, c));
                ImGui::SetNextItemWidth(80.0f);
                if (geoConsEditFrames == 0) { ImGui::SetKeyboardFocusHere(); geoConsEditCancel = false; }
                // Escape: the window procedure drops ImGui's focus before ImGui sees the key (IO.h), so the
                // field just deactivates -- read the key itself
                if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) || (GetAsyncKeyState(VK_ESCAPE) & 0x8000)) geoConsEditCancel = true;
                ImGui::InputText("##consLength", geoConsEditText, sizeof(geoConsEditText), ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_AutoSelectAll);
                geoConsEditFrames++;
                if (ImGui::IsItemDeactivated())
                {
                    // Enter or a click elsewhere: validate; Escape: cancel
                    char* end = nullptr;
                    const double typed = strtod(geoConsEditText, &end);
                    if (!geoConsEditCancel && end != geoConsEditText && isfinite(typed) && typed >= 0.0)
                    {
                        float v[4];
                        store(g.constraints[geoConsEdit], v);
                        g.constraints[geoConsEdit] = float4(v[0], v[1], (float)(typed * 0.001), v[3]);
                        Solve(-1, V3());
                    }
                    geoConsEdit = -1;
                }
                else if (!ImGui::IsItemActive() && geoConsEditFrames > 3)
                    geoConsEdit = -1;      // never got the focus
            }
        }

        ImGui::SetCursorScreenPos(p0);
        ImGui::Dummy(ImVec2(2.0f * cell + gap, 2.0f * cell + gap));

        if (!editCollider)
            return changed;

        // ---- collider numbers
        Components::CollisionShape& cs = car.Get<Components::CollisionShape>();
        auto mm = [&](const char* label, float& metres, float factor, float lo)
        {
            float shown = metres * factor * 1000.0f;
            if (ImGui::DragFloat(label, &shown, 0.1f, lo, 1000.0f, "%.1f mm"))
            {
                metres = fmaxf(shown, lo) * 0.001f / factor;
                colChanged = true;
            }
        };
        RCBuggy::ColliderLayout::Box& T = L.box[RCBuggy::boxTub];
        auto boxFields = [&](RCBuggy::ColliderLayout::Box& B)
        {
            mm("length", B.half[2], 2.0f, 2.0f);
            mm("width", B.half[0], 2.0f, 2.0f);
            mm("height", B.half[1], 2.0f, 2.0f);
            mm("centre z", B.center[2], 1.0f, -1000.0f);
            mm("centre y", B.center[1], 1.0f, -1000.0f);
            mm("rounding", B.rounding, 1.0f, 0.0f);
            ImGui::Text("bottom %.1f mm", (B.center[1] - B.half[1]) * 1000.0f);
            ImGui::SetItemTooltip("Above the ground of the design pose.");
        };
        ImGui::TextDisabled(L.authored ? "saved with the car" : "auto layout (derived from the tub) -- the first edit saves it with the car");
        ImGui::SameLine();
        if (ImGui::SmallButton("mirror front -> rear"))
        {
            L.skid[1] = L.skid[0];
            L.skid[1].z = 2.0f * T.center[2] - L.skid[0].z;
            colChanged = true;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("reset to auto"))
        {
            g.colliderAuthored = 0;
            g.skidRadiusFront = g.skidHalfWidthFront = g.skidYFront = g.skidZFront = 0.0f;
            g.skidRadiusRear = g.skidHalfWidthRear = g.skidYRear = g.skidZRear = 0.0f;
            if (car.Has<Components::State>())
                car.Get<Components::State>().flags |= Components::State::Flags::physicsDirty;
            return changed;
        }
        ImGui::SetItemTooltip("Skids back to the derived layout (R 30 mm, tub width, bottom 5 mm above the tub flat).\nThe tub box keeps its size; its rounding is at least 15 mm again. The shell and the wing stay.");
        ImGui::TextUnformatted("handles on:");
        const char* boxNames[RCBuggy::boxCount] = { "tub", "shell", "wing" };
        for (int box = 0; box < RCBuggy::boxCount; box++)
        {
            ImGui::SameLine();
            ImGui::BeginDisabled(!L.box[box].present);
            ImGui::RadioButton(boxNames[box], &colBox, box);
            ImGui::EndDisabled();
        }
        ImGui::SameLine();
        ImGui::TextDisabled("(?)");
        ImGui::SetItemTooltip("Which box shows its handles in the views. Clicking inside a box selects it too.\nTub: the metal chassis, carries the mass. Shell and wing: massless, softer and bouncier contacts.");
        if (ImGui::BeginTable("colfields", 3, ImGuiTableFlags_SizingStretchSame))
        {
            ImGui::TableSetupColumn("tub (metal chassis)");
            ImGui::TableSetupColumn("front skid");
            ImGui::TableSetupColumn("rear skid");
            ImGui::TableHeadersRow();
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::PushItemWidth(-70);
            boxFields(T);
            ImGui::PopItemWidth();
            for (int e = 0; e < 2; e++)
            {
                RCBuggy::ColliderLayout::Skid& k = L.skid[e];
                ImGui::TableSetColumnIndex(1 + e);
                ImGui::PushID(e);
                ImGui::PushItemWidth(-70);
                mm("radius", k.radius, 1.0f, 1.0f);
                mm("width", k.halfWidth, 2.0f, 1.0f);
                ImGui::SetItemTooltip("Straight part of the capsule; the round caps add a radius on each side.");
                mm("axis z", k.z, 1.0f, -1000.0f);
                mm("axis y", k.y, 1.0f, -1000.0f);
                float aboveTub = (k.y - k.radius) - (T.center[1] - T.half[1]);
                ImGui::Text("bottom %+.1f mm", aboveTub * 1000.0f);
                ImGui::SetItemTooltip("Skid bottom vs the tub's flat bottom (+ = above).\nAt or below the tub flat it catches track steps the front tires would climb\n(measured: dead stop or launch at a 16 mm step); +5 mm never touches them\nand still lands first when the car is pitched past ~16 deg.");
                ImGui::PopItemWidth();
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        if (ImGui::BeginTable("colfieldsFlex", 2, ImGuiTableFlags_SizingStretchSame))
        {
            ImGui::TableSetupColumn("body shell");
            ImGui::TableSetupColumn("wing");
            ImGui::TableHeadersRow();
            ImGui::TableNextRow();
            for (int box = RCBuggy::boxShell; box < RCBuggy::boxCount; box++)
            {
                RCBuggy::ColliderLayout::Box& B = L.box[box];
                ImGui::TableSetColumnIndex(box - RCBuggy::boxShell);
                ImGui::PushID(box);
                ImGui::PushItemWidth(-70);
                if (B.present)
                {
                    boxFields(B);
                    if (ImGui::SmallButton("remove")) { B = RCBuggy::ColliderLayout::Box(); colChanged = true; }
                }
                else if (ImGui::SmallButton(box == RCBuggy::boxShell ? "add shell" : "add wing"))
                {
                    B = RCBuggy::DefaultBox(box, L, g);
                    colBox = box;
                    colChanged = true;
                }
                ImGui::PopItemWidth();
                ImGui::PopID();
            }
            ImGui::EndTable();
        }

        // ---- centre of mass
        ImGui::SeparatorText("centre of mass");
        {
            bool overridden = cs.overrideCenterOfMass != 0;
            if (ImGui::Checkbox("override", &overridden))
            {
                cs.overrideCenterOfMass = overridden ? 1 : 0;
                comToggled = true;
            }
            ImGui::SetItemTooltip("Off: the body's own centre (uniform density over the colliders).\nOn: these numbers -- where the battery, motor and electronics actually put it.\nDrag the circled symbol in the views, or type below.");
            ImGui::PushItemWidth(110);
            const char* labels[3] = { "right", "up", "forward" };
            for (int a = 2; a >= 0; a--)
            {
                ImGui::SameLine();
                float shown = com[a] * 1000.0f;
                if (ImGui::DragFloat(labels[a], &shown, 0.1f, -500.0f, 500.0f, "%.1f mm")) { com[a] = shown * 0.001f; comEdited = true; }
            }
            ImGui::PopItemWidth();
            const float zf = (float)RCBuggy::ToV3(g.frontWheelCenter).z, zr = (float)RCBuggy::ToV3(g.rearWheelCenter).z;
            const float wheelbase = zf - zr;
            const float front = wheelbase > 1e-3f ? (com[2] - zr) / wheelbase : 0.5f;
            ImGui::Text("static weight %.1f%% front / %.1f%% rear, %.1f mm above the design ground, %.1f mm ahead of the rear axle",
                front * 100.0f, (1.0f - front) * 100.0f, com[1] * 1000.0f, (com[2] - zr) * 1000.0f);
            ImGui::SetItemTooltip("Higher = more weight transfer and roll: more grip moves to the outside tires,\nand past a point the car tips over before it slides. Forward = more steering, less rear traction.");
        }
        if (comEdited || comToggled)
        {
            if (comEdited) cs.overrideCenterOfMass = 1;
            if (cs.overrideCenterOfMass != 0)
                cs.centerOfMass = float3(com[0], com[1], com[2]);     // switching on starts from where it is now
            if (car.Has<Components::State>())
            {
                car.Get<Components::State>().flags |= Components::State::Flags::physicsDirty;      // the body's mass frame
                car.Get<Components::State>().flags |= Components::State::Flags::vehicleDirty;      // static loads, inertia
            }
        }
        if (colChanged)
        {
            for (RCBuggy::ColliderLayout::Box& B : L.box)
            {
                float maxR = RCBuggy::MaxRounding(B.half);
                if (B.rounding > maxR) B.rounding = maxR;
            }
            RCBuggy::WriteColliderLayout(car, L);
        }
        return changed;
    }

    static bool Combo(const char* label, float& value, const float* options, const char* const* names, int count, const char* fmt = "%.1f")
    {
        int current = -1;
        for (int i = 0; i < count; i++)
            if (fabsf(options[i] - value) < 1e-4f * (fabsf(options[i]) + 1.0f)) current = i;
        char preview[64];
        if (current >= 0 && names != nullptr) snprintf(preview, sizeof(preview), "%s", names[current]);
        else snprintf(preview, sizeof(preview), fmt, value);
        bool changed = false;
        if (ImGui::BeginCombo(label, preview))
        {
            for (int i = 0; i < count; i++)
            {
                char item[64];
                if (names != nullptr) snprintf(item, sizeof(item), "%s", names[i]);
                else snprintf(item, sizeof(item), fmt, options[i]);
                if (ImGui::Selectable(item, i == current))
                {
                    value = options[i];
                    changed = true;
                }
            }
            ImGui::EndCombo();
        }
        return changed;
    }

    static bool ComboU(const char* label, uint& value, const char* const* names, int count)
    {
        int v = (int)value;
        bool changed = ImGui::Combo(label, &v, names, count);
        if (changed) value = (uint)v;
        return changed;
    }

    static bool SliderStep(const char* label, float& v, float lo, float hi, float step, const char* fmt)
    {
        bool changed = ImGui::SliderFloat(label, &v, lo, hi, fmt);
        if (changed && step > 0) v = roundf(v / step) * step;
        return changed;
    }

    // ---- one end's suspension --------------------------------------------------------------------
    static bool EndSection(Components::RCBuggy& s, bool front)
    {
        static const float springRates[] = { 1.8f, 2.0f, 2.1f, 2.2f, 2.3f, 2.4f, 2.6f, 2.8f, 3.0f, 3.2f, 3.4f, 3.5f, 3.6f, 3.8f, 4.0f, 4.2f, 4.5f };
        static const float oils[] = { 20, 22.5f, 25, 27.5f, 30, 32.5f, 35, 37.5f, 40, 42.5f, 45, 50, 55, 60 };
        static const float holes[] = { 1.1f, 1.2f, 1.3f, 1.4f, 1.5f, 1.6f, 1.7f, 1.8f, 1.9f, 2.0f };
        static const float bars[] = { 0.0f, 0.9f, 1.0f, 1.1f, 1.2f, 1.3f, 1.4f, 1.5f, 1.6f, 1.8f, 2.0f };
        static const char* barNames[] = { "none", "0.9 mm", "1.0 mm", "1.1 mm", "1.2 mm", "1.3 mm", "1.4 mm", "1.5 mm", "1.6 mm", "1.8 mm", "2.0 mm" };
        static const char* holeCounts[] = { "1 hole", "2 holes", "3 holes", "4 holes", "5 holes", "6 holes" };

        bool c = false;
        ImGui::PushID(front ? "front" : "rear");
        float& ride = front ? s.rideHeightFront : s.rideHeightRear;
        float& camber = front ? s.camberFront : s.camberRear;
        c |= SliderStep("ride height", ride, 8.0f, 30.0f, 0.5f, "%.1f mm");
        ImGui::SetItemTooltip("Chassis underside to the ground. Spring preload is solved to hold it, like setting the collars.");
        c |= SliderStep("camber", camber, -5.0f, 1.0f, 0.25f, "%.2f deg");
        ImGui::SetItemTooltip("Static camber. Sets the camber link (turnbuckle) length.");
        if (front)
        {
            c |= SliderStep("toe", s.toeFront, -3.0f, 3.0f, 0.25f, "%.2f deg");
            ImGui::SetItemTooltip("Negative = toe out. Sets the steering link length.");
        }

        ImGui::SeparatorText("shock");
        float& rate = front ? s.springRateFront : s.springRateRear;
        float& oil = front ? s.shockOilFront : s.shockOilRear;
        uint& holeCount = front ? s.pistonHolesFront : s.pistonHolesRear;
        float& hole = front ? s.pistonHoleFront : s.pistonHoleRear;
        float& stroke = front ? s.shockStrokeFront : s.shockStrokeRear;
        float& length = front ? s.shockLengthFront : s.shockLengthRear;
        float& bar = front ? s.antiRollBarFront : s.antiRollBarRear;
        c |= Combo("spring", rate, springRates, nullptr, IM_ARRAYSIZE(springRates), "%.1f lb/in");
        c |= Combo("oil", oil, oils, nullptr, IM_ARRAYSIZE(oils), "%.1f wt");
        uint holeIndex = holeCount > 0 ? holeCount - 1 : 1;
        if (ComboU("piston", holeIndex, holeCounts, IM_ARRAYSIZE(holeCounts))) { holeCount = holeIndex + 1; c = true; }
        c |= Combo("hole size", hole, holes, nullptr, IM_ARRAYSIZE(holes), "%.1f mm");
        c |= SliderStep("stroke", stroke, 15.0f, 35.0f, 0.5f, "%.1f mm");
        c |= SliderStep("length (0 = auto)", length, 0.0f, 100.0f, 0.5f, length > 0 ? "%.1f mm" : "auto");
        ImGui::SetItemTooltip("Eye to eye at full extension, after the internal limiters -- this sets the droop.\nAuto puts 35% of the stroke below the ride height.");
        c |= Combo("anti-roll bar", bar, bars, barNames, IM_ARRAYSIZE(bars));
        ImGui::PopID();
        return c;
    }

    // ---- diagrams --------------------------------------------------------------------------------
    void Curves(const RCBuggy::Runtime& rt, int end)
    {
        const RCKin::CornerTable& T = rt.P.end[end].table;
        int ib = T.nBeta / 2;
        float camber[96], toe[96], ratio[96];
        int n = T.nTheta < 96 ? T.nTheta : 96;
        for (int it = 0; it < n; it++)
        {
            const RCKin::Sample& s = T.At(it, ib);
            camber[it] = (float)(RCKin::Linkage::Camber(RCKin::V3(s.axle[0], s.axle[1], s.axle[2])) * 180 / RCBuggy::pi);
            toe[it] = (float)(atan2(s.axle[2], sqrt(s.axle[0] * s.axle[0] + s.axle[1] * s.axle[1])) * 180 / RCBuggy::pi);
            int a = it > 0 ? it - 1 : it, b = it < T.nTheta - 1 ? it + 1 : it;
            double dy = T.At(b, ib).wheel[1] - T.At(a, ib).wheel[1];
            ratio[it] = fabs(dy) > 1e-9 ? (float)(-(T.At(b, ib).shockLength - T.At(a, ib).shockLength) / dy) : 0.0f;
        }
        const ImVec2 size(ImGui::GetContentRegionAvail().x, 52.0f);
        ImGui::PlotLines("##camber", camber, n, 0, std::format("camber {:.1f}..{:.1f} deg", camber[0], camber[n - 1]).c_str(), FLT_MAX, FLT_MAX, size);
        ImGui::SetItemTooltip("Camber over the travel, droop (left) to bump (right).");
        ImGui::PlotLines("##toe", toe, n, 0, std::format("toe {:+.2f}..{:+.2f} deg", toe[0], toe[n - 1]).c_str(), FLT_MAX, FLT_MAX, size);
        ImGui::SetItemTooltip("Toe over the travel (bump steer), steering centred. + = toe in.");
        ImGui::PlotLines("##ratio", ratio, n, 0, std::format("motion ratio {:.2f}..{:.2f}", ratio[0], ratio[n - 1]).c_str(), FLT_MAX, FLT_MAX, size);
        ImGui::SetItemTooltip("Shock travel per wheel travel. Rising = progressive.");
    }

    // Top view of the four corners: load as a bar, slip as a colour.
    void Loads(const RCBuggy::Runtime& rt)
    {
        ImVec2 size(ImGui::GetContentRegionAvail().x, 150);
        ImVec2 p0 = ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton("loads", size);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(p0, ImVec2(p0.x + size.x, p0.y + size.y), IM_COL32(25, 27, 32, 255));
        const char* names[4] = { "FL", "FR", "RL", "RR" };
        double total = rt.P.totalMass * 9.81;
        for (int i = 0; i < 4; i++)
        {
            const RCBuggy::Corner& c = rt.corner[i];
            float cx = p0.x + size.x * (c.side < 0 ? 0.3f : 0.7f);
            float cy = p0.y + (i < 2 ? 40.0f : 110.0f);
            float share = total > 0 ? (float)(c.load / total) : 0.0f;
            float slip = fminf(1.0f, fabsf(c.slipRatio) / 0.2f + fabsf(c.slipAngle) / 0.25f);
            ImU32 col = c.contact ? IM_COL32((int)(80 + 175 * slip), (int)(220 - 120 * slip), 90, 255) : IM_COL32(90, 90, 90, 255);
            float h = 60.0f * fminf(share / 0.5f, 1.0f);
            dl->AddRectFilled(ImVec2(cx - 14, cy + 25 - h), ImVec2(cx + 14, cy + 25), col);
            dl->AddRect(ImVec2(cx - 14, cy - 35), ImVec2(cx + 14, cy + 25), IM_COL32(120, 120, 130, 255));
            dl->AddText(ImVec2(cx + 20, cy - 20), IM_COL32(230, 230, 230, 255), std::format("{} {:.0f}%\n{:+.0f} mm", names[i], share * 100.0f, c.travel).c_str());
        }
        dl->AddText(ImVec2(p0.x + 6, p0.y + 4), IM_COL32(230, 230, 230, 255), std::format("{:.1f} km/h  {:.0f} rpm  {:.0f} A", rt.forwardSpeed * 3.6f, rt.motorRPM, rt.motorCurrent).c_str());
    }

    // Debugging switches for the chassis collider (RCBuggy::CollisionDebug). Global, live, not
    // saved. The live ones act from the next physics step; the shape ones need "rebuild collider".
    void CollisionSection(World::Entity car)
    {
        using namespace RCBuggy;
        CollisionDebug& d = collisionDebug;
        auto check = [](const char* label, std::atomic<bool>& v, const char* tip)
        {
            bool b = v.load(std::memory_order_relaxed);
            if (ImGui::Checkbox(label, &b))
                v.store(b, std::memory_order_relaxed);
            ImGui::SetItemTooltip("%s", tip);
        };

        ImGui::SeparatorText("colliders (live)");
        check("tub", d.enabled[partTub], "The rounded box of the metal chassis.\nOff = the car falls through the floor once the tires stop holding it.");
        check("body shell", d.enabled[partShell], "The shell's rounded box, when the car has one.");
        check("wing", d.enabled[partWing], "The wing's rounded box, when the car has one.");
        check("nose / tail skids", d.enabled[partSkid], "The two capsules across the car at the bottom front and rear edges.");
        check("tire cylinders", d.enabled[partTire], "Rigid tire colliders: walls, other cars, car on its side / roof.\nThe tire MODEL (ground cast, suspension, grip) is not affected.");
        ImGui::Indent();
        ImGui::BeginDisabled(!d.enabled[partTire].load(std::memory_order_relaxed));
        check("drop ground under tire", d.tireGroundFilter, "Drop tire contacts whose normal is within ~65 deg of the chassis' up\n(the tire model carries those). Off = the tires also collide rigidly with the floor.");
        check("drop low contacts", d.tireHeightFilter, "Drop tire contacts touching the tire below half its radius under the axle\n(edges of crests, seams, ramp feet), while the tire model has ground under it.");
        ImGui::EndDisabled();
        ImGui::Unindent();
        check("enhanced internal edge removal", d.edgeRemoval, "Jolt's fix for ghost collisions on the internal edges of a triangle-mesh track.");

        ImGui::SeparatorText("tub + skids only when flipping");
        check("auto", d.autoGate, "On: the tub and skids collide only while the car is flipping --\ntilted past the first angle, or past the second with fewer than 2 tires touching.\nOn its wheels the tire model carries the car. Off: they always collide.");
        ImGui::BeginDisabled(!d.autoGate.load(std::memory_order_relaxed));
        auto slider = [](const char* label, std::atomic<float>& v, float lo, float hi, const char* fmt, const char* tip)
        {
            float f = v.load(std::memory_order_relaxed);
            if (ImGui::SliderFloat(label, &f, lo, hi, fmt))
                v.store(f, std::memory_order_relaxed);
            ImGui::SetItemTooltip("%s", tip);
        };
        slider("tilt", d.gateTiltDeg, 20.0f, 120.0f, "%.0f deg", "Chassis contacts on above this tilt from world up, whatever the tires do (side, roof).");
        slider("hold", d.gateHoldTime, 0.0f, 1.0f, "%.2f s", "Stays on this long after the condition clears.");
        ImGui::EndDisabled();
        if (RCBuggy::Runtime* rt = world.GetSystem<RCBuggy::Manager>().Find(car))
        {
            bool on = rt->chassisColliders.load(std::memory_order_relaxed);
            ImGui::TextColored(on ? ImVec4(1.0f, 0.75f, 0.3f, 1.0f) : ImVec4(0.5f, 0.9f, 0.5f, 1.0f), on ? "tub + skids: ON" : "tub + skids: off (on its wheels)");
            if (!on)
            {
                int touching = rt->probesTouching;
                ImGui::TextColored(touching ? ImVec4(1.0f, 0.75f, 0.3f, 1.0f) : ImVec4(0.6f, 0.6f, 0.6f, 1.0f),
                    "chassis floor probes: %d / %d touching, deepest %.1f mm", touching, rt->probeCount, rt->probeDeepest * 1000.0f);
                ImGui::SetItemTooltip("While the Jolt tub/skid colliders are off, points on the tub bottom corners and the skids push the chassis back out of the ground (stiff spring + damper, skid friction), so a hard landing cannot sink the chassis through the floor.");
            }
        }
        auto partSlider = [](const char* label, std::atomic<float>& v, float max, const char* tip)
        {
            float f = v.load(std::memory_order_relaxed);
            if (ImGui::SliderFloat(label, &f, 0.0f, max, "%.2f"))
                v.store(f, std::memory_order_relaxed);
            ImGui::SetItemTooltip("%s", tip);
        };
        const char* partNames[RCBuggy::partCount] = { "tub", "skid", "tire", "shell", "wing" };
        for (int p = 0; p < RCBuggy::partCount; p++)
        {
            ImGui::PushID(p);
            ImGui::SetNextItemWidth(120.0f);
            partSlider("##friction", d.friction[p], 2.0f, "Friction of this part's contacts, whatever it touches (global debug value, not saved).");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(120.0f);
            partSlider("##restitution", d.restitution[p], 1.0f, "Restitution (bounce) of this part's contacts, whatever it touches (global debug value, not saved).");
            ImGui::SameLine();
            ImGui::Text("%s friction / restitution", partNames[p]);
            ImGui::PopID();
        }

        ImGui::SeparatorText("tire colliders (rebuild)");
        ImGui::SliderFloat("tire collider radius", &d.tireRadiusScale, 0.5f, 1.05f, "%.2f x");
        ImGui::SetItemTooltip("Tire cylinder radius vs the real tire (global debug value, not saved).\nThe tub and skids are edited in the views on the right and saved with the car.");
        if (ImGui::Button("rebuild collider") && car.Has<Components::State>())
            car.Get<Components::State>().flags |= Components::State::Flags::physicsDirty;
        ImGui::SetItemTooltip("Rebuilds the chassis shape (keeps the body, its velocity and the car's state).");

        ImGui::SeparatorText("contacts the filter saw");
        ImGui::TextDisabled("summed over the ~10 collision steps of a frame; new / re-checked\ncontacts only (Jolt reuses a pair's contacts while the car barely moves)");
        if (ImGui::BeginTable("contacts", 7, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg))
        {
            ImGui::TableSetupColumn("part");
            ImGui::TableSetupColumn("touching");
            ImGui::TableSetupColumn("near");
            ImGui::TableSetupColumn("gap");
            ImGui::TableSetupColumn("dropped");
            ImGui::TableSetupColumn("deepest");
            ImGui::TableSetupColumn("peak");
            ImGui::TableHeadersRow();
            const char* names[partCount] = { "tub", "skids", "tires", "shell", "wing" };
            for (int p = 0; p < partCount; p++)
            {
                ImGui::TableNextRow();
                ImGui::TableNextColumn(); ImGui::TextUnformatted(names[p]);
                ImGui::TableNextColumn(); ImGui::Text("%u", d.lastTouching[p]);
                ImGui::TableNextColumn(); ImGui::Text("%u", d.lastKept[p] - d.lastTouching[p]);
                ImGui::TableNextColumn();
                if (d.lastGap[p] < 1.0f) ImGui::Text("%.1f mm", d.lastGap[p] * 1000.0f); else ImGui::TextDisabled("-");
                ImGui::TableNextColumn(); ImGui::Text("%u", d.lastDropped[p]);
                ImGui::TableNextColumn(); ImGui::Text("%.1f mm", d.lastDeepest[p] * 1000.0f);
                ImGui::TableNextColumn(); ImGui::Text("%.1f mm (%u)", d.peakDeepest[p] * 1000.0f, d.peakTouching[p]);
            }
            ImGui::EndTable();
        }
        ImGui::SetItemTooltip("touching: kept contacts actually penetrating. near: kept SPECULATIVE contacts --\nJolt reports every pair closer than 20 mm; they only push if the gap would close within the step.\ngap: the closest of those this frame.\ndropped: rejected by the filter. deepest: deepest kept penetration this frame.\npeak: deepest penetration (and most touching contacts in one frame) since the reset.");
        if (ImGui::Button("reset peaks"))
            d.ResetPeaks();
    }

    // Escape while a constraint length is typed: cancels it (and is not passed on: no deselect, no quit)
    bool KeyEvent() override
    {
        if (geoConsEdit < 0 || !ios.keys.pressed[VK_ESCAPE])
            return false;
        geoConsEditCancel = true;
        return true;
    }

    void Update() override final
    {
        ZoneScoped;
        if (!ImGui::Begin("RC Setup", &isOpen, ImGuiWindowFlags_None))
        {
            ImGui::End();
            return;
        }

        World::Entity car = RCBuggyChassisOf(editorState.selectedObject);
        if (!car.IsValid())
            car = RCBuggyFirst(&world);
        if (!car.IsValid())
        {
            ImGui::TextDisabled("No RC buggy in the scene. Edit > New Entity > RC Buggy 1/10 ...");
            ImGui::End();
            return;
        }

        Components::RCBuggy& s = car.Get<Components::RCBuggy>();
        RCBuggy::Runtime* rt = world.GetSystem<RCBuggy::Manager>().Find(car);
        bool changed = false;

        ImGui::Text("%s", car.Has<Components::Name>() ? car.Get<Components::Name>().name : "RC buggy");
        ImGui::SameLine();
        if (ImGui::Button("B7.1 sheet"))
        {
            Components::RCBuggy fresh;
            fresh.throttleInput = s.throttleInput;
            fresh.steeringInput = s.steeringInput;
            fresh.fourWheelDrive = s.fourWheelDrive;
            s = fresh;
            changed = true;
        }
        ImGui::SetItemTooltip("Back to Brady Carrico's RC10B7.1 sheet (2026 JConcepts Indoor Nationals, RC One).");
        ImGui::SameLine();
        if (ImGui::Button("Save setup..."))
        {
            RCSetupFile::pendingCar = car;
            RCSetupFile::Dialog(true, [](String path)
                {
                    if (path.empty() || !RCSetupFile::pendingCar.IsValid()) return;
                    String error;
                    RCSetupFile::status = RCSetupFile::Save(RCSetupFile::pendingCar, path, error)
                        ? String(std::format("saved {}", std::filesystem::path(path.c_str()).filename().string()).c_str()) : error;
                });
        }
        ImGui::SetItemTooltip("Write the whole car to a .rcsetup text file: the setup sheet, the hardpoints,\nand the chassis body (mass, friction, damping, tub box, centre of mass).");
        ImGui::SameLine();
        if (ImGui::Button("Load setup..."))
        {
            RCSetupFile::pendingCar = car;
            RCSetupFile::Dialog(false, [](String path)
                {
                    if (path.empty() || !RCSetupFile::pendingCar.IsValid()) return;
                    String report;
                    RCSetupFile::Load(RCSetupFile::pendingCar, path, report);
                    RCSetupFile::status = report;
                });
        }
        ImGui::SetItemTooltip("Apply a .rcsetup file to this car. Keys missing from the file keep their current\nvalues (a real-world sheet can leave out the hardpoints). Rebuilds the body.\nSave the world afterwards to keep it in the scene.");
        ImGui::SameLine();
        if (ImGui::Button("Load visual..."))
            RCBuggyVisual::Dialog(car);
        ImGui::SetItemTooltip("Import a car model (fbx, gltf ...) and hang its meshes on the moving parts, replacing\nthe current ones. Nodes are matched by name: \"Chassis\", \"Front Left Wheel\", \"Rear Right Hub Carrier\" ...\n(the part entities' names). Meshes in place, in the car's model frame.");
        ImGui::SameLine();
        if (ImGui::Button("Test bench..."))
            RCTestBenchOpen();
        ImGui::SetItemTooltip("Scripted drives on a flat test pad: launch, lateral limit, sideways slide,\nbrake + turn, jump -- with the numbers.");
        if (!RCSetupFile::status.empty())
            ImGui::TextDisabled("%s", RCSetupFile::status.c_str());
        if (!RCBuggyVisual::status.empty())
            ImGui::TextWrapped("%s", RCBuggyVisual::status.c_str());

        // vertical tabs | the tab's fields | the views
        if (ImGui::BeginTable("rcsetup3", 3, ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV))
        {
            ImGui::TableSetupColumn("tabs", ImGuiTableColumnFlags_WidthFixed, 100.0f);
            ImGui::TableSetupColumn("setup", ImGuiTableColumnFlags_WidthFixed, 330.0f);
            ImGui::TableSetupColumn("view", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            static const char* tabNames[] = { "Front", "Rear", "Drivetrain", "Electronics", "Tires & body", "Collision" };
            for (int t = 0; t < IM_ARRAYSIZE(tabNames); t++)
                if (ImGui::Selectable(tabNames[t], setupTab == t, 0, ImVec2(0.0f, ImGui::GetFrameHeight())))
                    setupTab = t;
            collisionTab = setupTab == 5;

            ImGui::TableSetColumnIndex(1);
            ImGui::PushItemWidth(170);
            {
                for (int end = 0; end < 2; end++)
                    if (setupTab == end)
                    {
                        changed |= EndSection(s, end == 0);
                        int level = GeometrySection(car, end);
                        if (level > 0) changed = true;
                        if (level > 1 && car.Has<Components::State>())
                            car.Get<Components::State>().flags |= Components::State::Flags::physicsDirty;     // tire cylinders
                        viewEnd = end;
                    }
                if (setupTab == 2)
                {
                    static const char* layouts[] = { "2WD (B7.1)", "4WD (B84.1)" };
                    changed |= ComboU("layout", s.fourWheelDrive, layouts, 2);
                    int pinion = (int)s.pinion, spur = (int)s.spur;
                    if (ImGui::SliderInt("pinion", &pinion, 15, 45)) { s.pinion = (uint)pinion; changed = true; }
                    if (ImGui::SliderInt("spur", &spur, 60, 90)) { s.spur = (uint)spur; changed = true; }
                    static const float ratios[] = { 2.43f, 2.6f, 2.72f };
                    static const char* ratioNames[] = { "2.43 (laydown)", "2.60 (standard)", "2.72 (4WD)" };
                    changed |= Combo("transmission", s.transmissionRatio, ratios, ratioNames, 3);
                    changed |= SliderStep("slipper (0 = locked)", s.slipperTorque, 0.0f, 2.0f, 0.05f, s.slipperTorque > 0 ? "%.2f N.m" : "eliminator");
                    changed |= SliderStep("efficiency", s.drivetrainEfficiency, 0.7f, 1.0f, 0.01f, "%.2f");
                    ImGui::SetItemTooltip("Share of the motor's torque that reaches the wheels, driving or braking.\nGear meshes, bearings and driveshafts lose the rest.");
                    ImGui::SeparatorText("diffs");
                    static const char* diffTypes[] = { "gear (oil)", "ball", "spool" };
                    static const float diffOils[] = { 1000, 2000, 3000, 5000, 7000, 10000, 15000, 20000, 30000, 50000, 60000, 80000, 100000, 200000, 500000 };
                    changed |= ComboU("rear diff", s.rearDiffType, diffTypes, 3);
                    if (s.rearDiffType == 0) changed |= Combo("rear diff oil", s.rearDiffOil, diffOils, nullptr, IM_ARRAYSIZE(diffOils), "%.0f cSt");
                    if (s.fourWheelDrive)
                    {
                        changed |= ComboU("front diff", s.frontDiffType, diffTypes, 3);
                        if (s.frontDiffType == 0) changed |= Combo("front diff oil", s.frontDiffOil, diffOils, nullptr, IM_ARRAYSIZE(diffOils), "%.0f cSt");
                    }
                    if (s.rearDiffType == 1 || (s.fourWheelDrive && s.frontDiffType == 1))
                        changed |= SliderStep("ball diff", s.ballDiffTorque, 0.02f, 1.0f, 0.01f, "%.2f N.m");
                    double fdr = (s.pinion > 0 ? (double)s.spur / s.pinion : 0) * s.transmissionRatio;
                    ImGui::Text("FDR %.2f : 1", fdr);
                }
                if (setupTab == 3)
                {
                    static const float winds[] = { 25.5f, 21.5f, 17.5f, 13.5f, 10.5f, 8.5f, 7.5f, 6.5f, 5.5f, 4.5f };
                    changed |= Combo("motor", s.motorTurns, winds, nullptr, IM_ARRAYSIZE(winds), "%.1fT");
                    ImGui::SetItemTooltip("ROAR sensored brushless wind. kV ~ 38500 / turns, resistance ~ turns^2.");
                    changed |= SliderStep("timing", s.motorTiming, 0.0f, 60.0f, 1.0f, s.motorTiming > 0 ? "%.0f deg" : "blinky");
                    changed |= SliderStep("battery", s.batteryVoltage, 6.6f, 8.4f, 0.05f, "%.2f V");
                    changed |= SliderStep("current limit", s.currentLimit, 40.0f, 300.0f, 5.0f, "%.0f A");
                    ImGui::SetItemTooltip("Motor current at full throttle. Part throttle gets its share of it:\nthe trigger sets the torque, the duty only caps the speed.");
                    changed |= SliderStep("drag brake", s.dragBrake, 0.0f, 1.0f, 0.01f, "%.2f");
                    ImGui::SetItemTooltip("Braking current at neutral, as a share of the current limit.\nAlso the most a part-throttle lift slows the car (no regen beyond it).\nIn the air it stops the wheels and drops the nose.");
                    changed |= SliderStep("brake", s.brakeStrength, 0.0f, 1.0f, 0.01f, "%.2f");
                    ImGui::SetItemTooltip("Braking current at full brake, as a share of the current limit.\nThe trigger is proportional below it; the motor brakes the rear (2WD) only.");
                    changed |= SliderStep("reverse", s.reverseStrength, 0.0f, 1.0f, 0.05f, "%.2f");
                    changed |= SliderStep("punch", s.escPunch, 0.0f, 0.5f, 0.01f, s.escPunch > 0 ? "%.2f s to full" : "instant");
                    ImGui::SetItemTooltip("ESC punch: how long the throttle takes to ramp from neutral to full.\nSofter (longer) lets the weight reach the rear before the torque -- less wheelspin.\nLifting and braking are immediate.");
                    ImGui::SeparatorText("steering");
                    changed |= SliderStep("throw (EPA)", s.steeringThrow, 10.0f, 35.0f, 0.5f, "%.1f deg");
                    changed |= SliderStep("servo speed", s.servoSpeed, 0.03f, 0.2f, 0.005f, "%.3f s/60");
                }
                if (setupTab == 4)
                {
                    static const float surfaces[] = { 1.0f, 0.9f, 0.8f, 0.65f, 0.5f };
                    static const char* surfaceNames[] = { "carpet (CRC black)", "astro turf", "high-grip clay", "loose dirt", "dusty / cold" };
                    changed |= Combo("surface", s.surfaceGrip, surfaces, surfaceNames, IM_ARRAYSIZE(surfaces));
                    changed |= SliderStep("front grip", s.tireGripFront, 0.6f, 3.0f, 0.05f, "%.2f");
                    ImGui::SetItemTooltip("Peak friction at 0.15 N per mm of tread (a 21 mm front at its static load).\nLess pressure grips more: a wide rear, an unloaded inside tire.");
                    changed |= SliderStep("rear grip", s.tireGripRear, 0.6f, 3.0f, 0.05f, "%.2f");
                    bool sizeEdit = SliderStep("front tire width", s.tireWidthFront, 10.0f, 80.0f, 0.5f, "%.1f mm");
                    sizeEdit |= SliderStep("rear tire width", s.tireWidthRear, 10.0f, 80.0f, 0.5f, "%.1f mm");
                    ImGui::SetItemTooltip("Tire width: contact pressure (wider = more grip per newton), cornering stiffness\n(wider peaks at a smaller slip angle), the wheel colliders. The 3D wheel is scaled to it.");
                    sizeEdit |= SliderStep("front diameter", s.tireDiameterFront, 50.0f, 120.0f, 0.5f, "%.1f mm");
                    sizeEdit |= SliderStep("rear diameter", s.tireDiameterRear, 50.0f, 120.0f, 0.5f, "%.1f mm");
                    ImGui::SetItemTooltip("Outside diameter of wheel + tire: the rolling radius (gearing, wheel torque, ride geometry).\nThe 3D wheel is scaled to it.");
                    if (sizeEdit && car.Has<Components::State>())
                        car.Get<Components::State>().flags |= Components::State::Flags::physicsDirty;     // tire cylinders
                    changed |= sizeEdit;
                    changed |= SliderStep("front tire rate", s.tireRateFront, 2.0f, 15.0f, 0.5f, "%.1f N/mm");
                    changed |= SliderStep("rear tire rate", s.tireRateRear, 2.0f, 15.0f, 0.5f, "%.1f N/mm");
                    changed |= SliderStep("peak slip angle", s.tirePeakSlipAngle, 5.0f, 30.0f, 0.5f, "%.1f deg");
                    ImGui::SetItemTooltip("Where cornering force peaks, averaged over the car. Each end scales with\ntire rate / (width x radius): the wide rears peak earlier than the narrow fronts.\nLower = a stiffer, more responsive tire -- and the more static toe fights itself.");
                    changed |= SliderStep("peak slip ratio", s.tirePeakSlipRatio, 0.05f, 0.5f, 0.01f, "%.2f");
                    changed |= SliderStep("slide grip", s.tireSlideGrip, 0.5f, 0.99f, 0.01f, "%.2f");
                    ImGui::SetItemTooltip("Share of the peak grip a fully sliding tire keeps -- spinning, locked or sideways.\nCarpet tires barely fall off (0.9+), dirt and dust fall off more (0.7-0.8).");
                    changed |= SliderStep("front rolling drag", s.rollingResistanceFront, 0.0f, 0.2f, 0.005f, "%.3f");
                    ImGui::SetItemTooltip("Force it takes to roll the tire, as a share of its load.");
                    changed |= SliderStep("rear rolling drag", s.rollingResistanceRear, 0.0f, 0.2f, 0.005f, "%.3f");
                    ImGui::SetItemTooltip("Force it takes to roll the tire, as a share of its load.\nPins digging into the carpet cost more than a smooth or ribbed front.");
                    static const float wings[] = { 0.0f, 3.0f, 6.0f };
                    static const char* wingNames[] = { "0 deg", "3 deg", "6 deg" };
                    changed |= Combo("wing angle", s.wingAngle, wings, wingNames, 3);
                    changed |= SliderStep("unsprung front", s.unsprungMassFront, 30.0f, 120.0f, 1.0f, "%.0f g");
                    changed |= SliderStep("unsprung rear", s.unsprungMassRear, 30.0f, 140.0f, 1.0f, "%.0f g");
                    changed |= SliderStep("front shock mass", s.shockMassFront, 5.0f, 40.0f, 1.0f, "%.0f g");
                    ImGui::SetItemTooltip("One shock with its spring and oil. It counts where the shock sits:\nlaid inboard, the car yaws and pitches easier. Half of it is in the unsprung mass.");
                    changed |= SliderStep("rear shock mass", s.shockMassRear, 5.0f, 40.0f, 1.0f, "%.0f g");
                }
                if (setupTab == 5)
                    CollisionSection(car);
            }
            ImGui::PopItemWidth();

            // under the fields: the selected point / constraint and the legend, then the curves and loads
            const bool built = rt != nullptr && rt->built;
            const int viewMode = setupTab <= 1 ? setupTab : collisionTab ? 3 : 2;
            ImGui::Spacing();
            ImGui::Separator();
            changed |= DrawCarViews(car, rt, viewMode, 0.0f, true);
            if (!collisionTab && built)
            {
                ImGui::Separator();
                Curves(*rt, viewEnd);
                Loads(*rt);
                const RCBuggy::EndParams& E = rt->P.end[viewEnd];
                double wheelRate = E.springRate * E.motionRatio * E.motionRatio;
                ImGui::TextWrapped("camber link %.1f mm, preload %.1f N, wheel rate %.0f N/m%s", E.table.camberLinkLength * 1000.0, E.springForceStatic, wheelRate,
                    viewEnd == 0 ? std::format(", steering link {:.1f} mm, lock {:.0f}/{:.0f} deg", E.table.tieRodLength * 1000.0, E.table.steerAtFullLock[0] * 180 / RCBuggy::pi, -E.table.steerAtFullLock[1] * 180 / RCBuggy::pi).c_str() : "");
            }

            ImGui::TableSetColumnIndex(2);
            changed |= DrawCarViews(car, rt, viewMode, collisionTab ? 300.0f : 0.0f, false);
            ImGui::EndTable();
        }

        if (changed && car.Has<Components::State>())
            car.Get<Components::State>().flags |= Components::State::Flags::vehicleDirty;

        ImGui::End();
    }
};
RCSetupWindow rcSetupWindow;
}

// The selected car's suspension geometry over the 3D view: the RC Setup views' lines (the same
// points through the same pose, the same segments -- RCSetupWindow::CornerPoints / CornerLines), in
// the LIVE pose, i.e. where WritePart puts the meshes right now, through the chassis' world matrix.
// A small cross marks every ball / pin centre, so a link eye off its ballstud, a shock eye off its
// mount or a wheel off its axle shows on the meshes. Feeds Physics' debug line list (drawn without
// depth): call it after Physics::DrawDebug cleared the list and before the renderer uploads it -- the
// editor's SelectionSync does, so the lines are there while the editor is. True when a car was drawn.
bool RCBuggyDrawGeometry3D(World::Entity selected)
{
#ifdef JPH_DEBUG_RENDERER
    Physics& physics = world.GetSystem<Physics>();
    if (physics.debugRenderer == nullptr || !selected.IsValid())
        return false;
    // the car: the selection, one of its parts, or a mesh somewhere below them
    World::Entity car;
    World::Entity e = selected;
    for (int depth = 0; depth < 16 && e.IsValid(); depth++)
    {
        car = RCBuggyChassisOf(e);
        if (car.IsValid() || !e.Has<Components::Parent>())
            break;
        World::Entity parent = World::Entity(e.Get<Components::Parent>().entity);
        if (parent.id == entityInvalid.id)
            break;
        e = parent;
    }
    if (!car.IsValid() || !car.Has<Components::RCBuggyGeometry>())
        return false;

    using RCKin::V3;
    const Components::RCBuggyGeometry& g = car.Get<Components::RCBuggyGeometry>();
    const RCBuggy::Runtime* rt = world.GetSystem<RCBuggy::Manager>().Find(car);
    RCBuggy::RCSetupWindow::GeoPose pose[4];
    for (int c = 0; c < 4; c++)
        pose[c] = RCBuggy::RCSetupWindow::PoseOf(rt, c >> 1, 0.0, true, true, (c & 1) ? 1 : -1);
    double radius[2], width[2];
    RCBuggy::RCSetupWindow::TireSize(car, g, radius, width);
    RCBuggy::RCSetupWindow::CornerDraw cd[4];
    RCBuggy::RCSetupWindow::CornerPoints(g, pose, radius, cd);

    const float4x4 m = ComputeWorldMatrix(car);
    auto& lines = physics.debugRenderer->lines;
    auto push = [&](const V3& p, ImU32 col)
    {
        float w[4];
        store(mul(float4((float)p.x, (float)p.y, (float)p.z, 1.0f), m), w);
        PhysicsDebugVertex v;
        v.px = w[0]; v.py = w[1]; v.pz = w[2];
        v.cr = ((col >> IM_COL32_R_SHIFT) & 0xFF) / 255.0f;
        v.cg = ((col >> IM_COL32_G_SHIFT) & 0xFF) / 255.0f;
        v.cb = ((col >> IM_COL32_B_SHIFT) & 0xFF) / 255.0f;
        lines.push_back(v);
    };
    auto seg = [&](const V3& p, const V3& q, ImU32 col, float) { push(p, col); push(q, col); };
    const ImU32 cPoint = IM_COL32(255, 230, 80, 255);
    auto cross = [&](const V3& p)
    {
        const double h = 0.0015;
        seg(p - V3(h, 0, 0), p + V3(h, 0, 0), cPoint, 1.0f);
        seg(p - V3(0, h, 0), p + V3(0, h, 0), cPoint, 1.0f);
        seg(p - V3(0, 0, h), p + V3(0, 0, h), cPoint, 1.0f);
    };
    for (int c = 0; c < 4; c++)
    {
        const int end = c >> 1;
        const RCBuggy::RCSetupWindow::CornerDraw& k = cd[c];
        RCBuggy::RCSetupWindow::CornerLines(k, end, radius[end], width[end], seg);
        for (const V3* p : { &k.lowerInner, &k.lowerOuter, &k.upperInner, &k.upperOuter, &k.wheel, &k.shockTop, &k.shockBottom })
            cross(*p);
        if (k.rocker)
            for (const V3* p : { &k.pushrodOuter, &k.pushrodInner, &k.rockerPivot })
                cross(*p);
        if (end == 0)
            for (const V3* p : { &k.kpTop, &k.kpBottom, &k.tieInner, &k.tieOuter, &k.crank })
                cross(*p);
        else
            cross(k.driveshaft);
    }
    return true;
#else
    (void)selected;
    return false;
#endif
}

// "New Entity > RC Buggy": the chassis plus every moving part as a child entity, ready for the
// in-place meshes. fourWD picks the B84.1 numbers over the B7.1 ones.
Components::RCBuggyGeometry RCBuggyReferenceGeometry();
void MakeRCBuggyParts(World::Entity chassis);
World::Entity MakeRCBuggyPart(World::Entity chassis, uint corner, uint part);

void MakeRCBuggy(bool fourWD)
{
    World::Entity chassis;
    chassis.Make(Components::Transform::mask | Components::RigidBody::mask | Components::CollisionShape::mask
        | Components::RCBuggy::mask | Components::RCBuggyGeometry::mask, fourWD ? "RC10B84.1" : "RC10B7.1");

    // Model origin is the ground plane of the design pose, whose chassis sits 22.3 mm up; at 13 mm
    // ride height the origin is 9.3 mm BELOW the ground. Start 10 mm above that and let it settle.
    auto& transform = chassis.Get<Components::Transform>();
    transform.position = float3(0, 0.013f - 0.0223f + 0.010f, 0);
    transform.rotation = quaternion::identity();
    transform.scale = float3(1);
    transform.version = 0;

    auto& rigidBody = chassis.Get<Components::RigidBody>();
    rigidBody.motionType = 2;
    rigidBody.objectLayer = 0;
    rigidBody.mass = fourWD ? 1.650f : 1.492f;      // B7.1 sheet: 1492 g ready to run
    rigidBody.friction = 0.3f;                      // body / chassis plate on the track, not the tires
    rigidBody.restitution = 0.1f;
    rigidBody.linearDamping = 0.0f;                 // aero is modelled
    rigidBody.angularDamping = 0.01f;
    rigidBody.gravityFactor = 1.0f;
    rigidBody.allowSleeping = 0;                    // a sleeping chassis would freeze the step listener
    rigidBody.isSensor = 0;

    // Chassis tub + body shell as one box; the centre of mass where the battery, motor and
    // electronics put it, not at the middle of the box: 28 mm off the ground at ride height,
    // ~38/62 front/rear for the mid-motor 2WD, ~47/53 for the 4WD.
    auto& shape = chassis.Get<Components::CollisionShape>();
    shape.shapeType = 0;
    shape.mesh = Components::Handle<Components::Mesh>{ entityInvalid };
    shape.halfExtent = float3(0.058f, 0.039f, 0.158f);
    shape.offset = float3(0, 0.061f, 0.008f);
    shape.convexRadius = 0.015f;                    // rounded tub, see RCBuggy::ChassisCompound
    shape.overrideCenterOfMass = 1;
    shape.centerOfMass = float3(0, 0.0373f, fourWD ? 0.0043f : -0.0204f);

    Components::RCBuggy setup;
    setup.fourWheelDrive = fourWD ? 1 : 0;
    if (fourWD)
    {
        // B84.1-ish: slipper on, diffs front and rear, more steering, a bit more front spring.
        setup.slipperTorque = 0.6f;
        setup.frontDiffType = 0;
        setup.frontDiffOil = 10000.0f;
        setup.rearDiffOil = 5000.0f;
        setup.springRateFront = 4.0f;
        setup.antiRollBarFront = 1.2f;
        setup.tireGripFront = 1.7f;
        setup.unsprungMassFront = 75.0f;
    }
    chassis.Get<Components::RCBuggy>() = setup;

    Components::RCBuggyGeometry g = RCBuggyReferenceGeometry();
    if (fourWD)
    {
        g.wheelWidthFront = 0.040f;
        g.wheelRadiusFront = 0.0430f;
    }
    chassis.Get<Components::RCBuggyGeometry>() = g;
    MakeRCBuggyParts(chassis);
}

// Measured off BuggyRef.blend (Team Associated B5M), converted from Blender (+X left, -Y forward,
// +Z up, mm) to the model frame. The new-car default AND the pose the visual model files are
// authored in (RCBuggyVisual::Refit moves each part from here to the car's own hardpoints).
Components::RCBuggyGeometry RCBuggyReferenceGeometry()
{
    auto mm = [](float x, float y, float z) { return float3(x * 1e-3f, y * 1e-3f, z * 1e-3f); };
    Components::RCBuggyGeometry g;
    g.frontLowerInner = mm(19.0f, 32.7f, 163.0f);
    g.frontLowerAxis = float3(0.0f, 0.5f, 0.866f);          // 30 deg kick-up
    g.frontLowerOuter = mm(91.25f, 36.95f, 158.1f);
    g.frontUpperInner = mm(25.5f, 62.0f, 166.0f);
    g.frontUpperOuter = mm(90.2f, 60.1f, 149.7f);
    g.frontKingpinTop = mm(102.1f, 58.0f, 143.3f);
    g.frontKingpinBottom = mm(102.3f, 29.0f, 164.0f);
    g.frontTieInner = mm(20.75f, 41.8f, 142.4f);
    g.frontTieOuter = mm(91.2f, 40.45f, 127.97f);
    g.frontBellcrankPivot = mm(12.7f, 39.4f, 119.1f);
    g.frontBellcrankAxis = float3(0, 1, 0);
    // Wheel centres and axles measured off the tire meshes themselves (axis of symmetry), not
    // assumed: the wheel MESH is spun about this axle, so any mismatch shows as a wobble. The rear
    // wheels are modelled with ~6 deg of camber and ~2.8 deg of toe-in in the design pose.
    g.frontWheelCenter = mm(107.45f, 42.8f, 149.76f);
    g.frontAxle = float3(1.0f, 0.0068f, 0.0006f);
    g.frontShockTop = mm(27.5f, 87.2f, 138.5f);
    g.frontShockBottom = mm(59.0f, 33.5f, 158.9f);
    g.rearLowerInner = mm(17.35f, 29.05f, -136.3f);
    g.rearLowerAxis = float3(0.05f, -0.011f, -0.999f);      // ~3 deg toe-in, ~0.6 deg anti-squat
    g.rearLowerOuter = mm(90.15f, 36.15f, -126.3f);
    g.rearUpperInner = mm(26.8f, 57.0f, -143.0f);
    g.rearUpperOuter = mm(76.1f, 61.5f, -129.6f);
    g.rearWheelCenter = mm(99.86f, 43.74f, -124.68f);
    g.rearAxle = float3(0.9933f, 0.105f, 0.0486f);
    g.rearShockTop = mm(34.7f, 98.0f, -160.7f);
    g.rearShockBottom = mm(68.0f, 35.0f, -137.0f);
    g.driveshaftInner = mm(28.0f, 43.75f, -124.7f);
    return g;
}

// Moving parts. Names follow the corner, so the hierarchy reads like the setup sheet.
void MakeRCBuggyParts(World::Entity chassis)
{
    for (uint corner = 0; corner < 4; corner++)
        for (uint part = 0; part < RCBuggyPartCount; part++)
            if (RCBuggyHasPart(chassis, corner, part))
                MakeRCBuggyPart(chassis, corner, part);

    editorState.selectedObject = chassis;
    world.StructureChanged();
}

World::Entity MakeRCBuggyPart(World::Entity chassis, uint corner, uint part)
{
    World::Entity e;
    e.Make(Components::Transform::mask | Components::Parent::mask | Components::RCBuggyPart::mask, RCBuggyPartName(corner, part));
    e.Get<Components::Parent>().entity.Set(chassis);
    auto& t = e.Get<Components::Transform>();
    t.position = float3(0, 0, 0);
    t.rotation = quaternion::identity();
    t.scale = float3(1);
    t.version = 0;
    auto& info = e.Get<Components::RCBuggyPart>();
    info.corner = corner;
    info.part = part;
    return e;
}
