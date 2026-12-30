#pragma once

// =================================================================================================
// RC test bench: scripted, repeatable drives of the driven RC buggy on a flat test pad, and the
// numbers that matter for setup and tire-model work.
// =================================================================================================
//   launch     full throttle from rest: 0-20 / 0-30 km/h, peak acceleration, rear slip ratio
//   lateral    holds a speed, ramps the steering in: the lateral limit and which end lets go
//   slide      starts the car sideways, no input: the sliding friction the tires actually deliver
//   brakeTurn  holds a speed, then brakes and steers together: does it spin
//   jump       the track's kicker (Track.h, 0.1 m high and 1 m long unless told otherwise), at a speed and
//              an approach angle, with its own throttle on the ramp and in the air, turning or not. Every phase (approach,
//              ramp, lip, flight, landing) reports what pushed the car, see JumpPhase
//   accelLift  full throttle, then back to neutral (drag brake): ride height and pitch on and off power
//   drop       released above the pad, pitched, rolling forward, no input: what the landing gives back
//              (rebound) and any roll / yaw / sideways speed, which a straight drop must not get
//   idle       left alone on the scene's own ground, no input: how far it creeps, which must be nowhere
//   roof       released upside down just above the pad, sliding: how far it goes on its shell, wing and skids
//
// The pad is a pair of static Jolt bodies (an 140 m square at y = 0 and a kicker) made for the run
// far from the scene's origin, and removed after. The tests drive through RCBuggy::Driver::autopilot,
// so they keep running with the editor hidden (F1); the chase camera is switched to follow for the
// run, and the car goes back where it was.
//
// Batch mode, for scripted checks (no clicks): -rcBench="launch;lateral 25 1 4;slide 15" runs
// those tests once the scene is up, then exits. Each test is "name [speed km/h] [a] [b] ...", see
// Defaults. -rcBenchOut=<dir> receives summary.txt, the car's setup and one CSV per test;
// -rcBenchSetup=<file.rcsetup> and -rcBenchSet="tireGripRear=2,surfaceGrip=0.9"
// (RCBuggy fields) are applied first, in that order. -rcBenchFast: every frame is 1/60 s of physics,
// rendered as fast as it goes: quicker, and the same run gives the same numbers.
// -rcBenchPick="<car>;<car>": the Cars window's pick of each car prefab in turn, 60 frames
// apart, then exits. For timing a spawn with CPU_PROFILE (Profiling.h).

namespace RCBench
{
    enum class Kind : uint { launch, lateral, slide, brakeTurn, jump, accelLift, stepSteer, powerExit, drop, idle, roof, count };
    static const char* kindNames[] = { "launch", "lateral", "slide", "brakeTurn", "jump", "accelLift", "stepSteer", "powerExit", "drop", "idle", "roof" };

    // speed: km/h. a, b, c, d, e, f: per kind, see Defaults.
    struct Test { Kind kind = Kind::launch; float speed = 0, a = 0, b = 0, c = 0, d = 0, e = 0, f = 0; };

    static constexpr float holdThrottle = 2.0f;     // jump's b, c: whatever throttle keeps the speed

    static Test Defaults(Kind k)
    {
        switch (k)
        {
        case Kind::launch:    return { k, 0.0f, 1.0f, 3.0f };    // a: throttle, b: seconds
        case Kind::lateral:   return { k, 35.0f, 0.5f, 3.0f };   // speed held; a: final steering (sign = side), b: ramp seconds
        case Kind::slide:     return { k, 15.0f, 0.0f, 0.0f };   // speed: sideways, to the right
        case Kind::brakeTurn: return { k, 30.0f, 0.6f, 0.8f };   // speed held, then a: brake, b: steering, for 2 s
        case Kind::jump:      return { k, 25.0f, 0.0f, holdThrottle, 0.0f, 0.1f, 1.0f, 0.0f };   // a: approach angle deg, + = heading right; throttle b: on the ramp, c: in the air; d: height, e: length m; f: steering, held from 1 m before the ramp to the landing
        case Kind::accelLift: return { k, 0.0f, 1.0f, 2.0f };    // a: throttle, b: seconds of it, then 4 s at neutral
        case Kind::stepSteer: return { k, 35.0f, 0.6f, 1.5f };   // speed held; a: steering snapped in (servo speed), b: seconds held
        case Kind::powerExit: return { k, 25.0f, 0.7f, 1.0f };   // speed held; a: steering, 1 s to settle in the corner, then b: throttle for 1.5 s
        case Kind::drop:      return { k, 0.0f, 0.3f, 0.0f };    // speed: forward at release; a: height m; b: pitch deg, + = nose down
        case Kind::idle:      return { k, 0.0f, 10.0f, 0.0f, 0.0f, 0.0f };   // a: seconds; b, c: metres along world x, z from where the car stood; d: heading deg
        case Kind::roof:      return { k, 20.0f, 0.0f };         // speed: at release, upside down just above the pad; a: direction of travel deg, 0 = nose first
        default:              return { k };
        }
    }
    static std::string ThrottleName(float t) { return t >= holdThrottle ? "hold" : std::format("{:+.1f}", t); }
    static std::string Describe(const Test& t)
    {
        switch (t.kind)
        {
        case Kind::launch:    return std::format("launch thr {:.2f} {:.1f} s", t.a, t.b);
        case Kind::lateral:   return std::format("lateral {:.0f} km/h steer 0->{:+.2f} in {:.1f} s", t.speed, t.a, t.b);
        case Kind::slide:     return std::format("slide {:.0f} km/h sideways", t.speed);
        case Kind::brakeTurn: return std::format("brakeTurn {:.0f} km/h brake {:.2f} steer {:+.2f}", t.speed, t.a, t.b);
        case Kind::jump:      return std::format("jump {:.0f} km/h at {:+.0f} deg, thr {} ramp {} air, steer {:+.2f}, {:.2f} x {:.2f} m", t.speed, t.a, ThrottleName(t.b), ThrottleName(t.c), t.f, t.d, t.e);
        case Kind::accelLift: return std::format("accelLift thr {:.2f} for {:.1f} s, then neutral", t.a, t.b);
        case Kind::stepSteer: return std::format("stepSteer {:.0f} km/h steer {:+.2f} held {:.1f} s", t.speed, t.a, t.b);
        case Kind::powerExit: return std::format("powerExit {:.0f} km/h steer {:+.2f} then thr {:.2f}", t.speed, t.a, t.b);
        case Kind::drop:      return std::format("drop {:.2f} m pitch {:+.0f} deg at {:.0f} km/h", t.a, t.b, t.speed);
        case Kind::idle:      return std::format("idle {:.0f} s at {:+.1f} {:+.1f} m, heading {:.0f} deg", t.a, t.b, t.c, t.d);
        case Kind::roof:      return std::format("roof {:.0f} km/h towards {:.0f} deg", t.speed, t.a);
        default:              return "?";
        }
    }
    // "name [speed] [a] [b] ...", missing numbers keep the defaults
    static bool Parse(const std::string& text, Test& out)
    {
        std::istringstream in(text);
        std::string name;
        if (!(in >> name)) return false;
        for (uint k = 0; k < (uint)Kind::count; k++)
        {
            if (_stricmp(name.c_str(), kindNames[k]) != 0) continue;
            out = Defaults((Kind)k);
            for (float* v : { &out.speed, &out.a, &out.b, &out.c, &out.d, &out.e, &out.f })
                if (float read; in >> read) *v = read;
            return true;
        }
        return false;
    }

    // A jump's phases, by where the wheels are: the front ones reach the ramp's foot, then its lip; the
    // rear ones clear the lip; then a tire touches down.
    enum class JumpPhase : uint { approach, ramp, lip, flight, landing, count };
    static const char* jumpPhaseNames[] = { "approach", "ramp", "lip", "flight", "landing" };
    static const char* partNames[RCBuggy::partCount] = { "tub", "skid", "tire", "shell", "wing" };

    struct Sample
    {
        float t;                    // s since the drive began (settling excluded)
        float thr, steer;
        float px, py, pz;           // chassis origin
        float vx, vy, vz;           // world velocity of the centre of mass
        float fx, fz, rx, rz;       // chassis forward / right, flattened onto the ground plane
        float fwd, lat;             // chassis-frame speeds, m/s
        float yawRate, pitchRate, rollRate;   // deg/s
        float pitch, roll, upY;     // deg, deg, chassis up . world up
        float current;
        bool slipping, air;
        float load[4], kappa[4], alpha[4], force[4], mu[4];     // N, -, deg, N, -
        float fy[4], travel[4], jackN[4], jackX[4], jackY[4];     // lateral tire force (N, + = to the chassis' right), wheel travel from static (mm, + = bump)
        int probes = 0; float probeDepth = 0; bool colliders = false;    // chassis floor probes touching / deepest mm, Jolt tub+skids on
        // Jolt's contacts since the last sample (Runtime::ContactEffect), and the worst of them
        float push = 0, spin = 0, shift = 0, pushX = 0, pushY = 0, pushZ = 0;     // m/s, deg/s, mm, m/s
        uint touching[RCBuggy::partCount] = {};
        int worstPart = -1; float worstUp = 0;
        float peakLoad = 0, peakStop = 0;     // N, highest tire load / shock stop force since the last sample
        JumpPhase phase = JumpPhase::approach;
        float ax = 0, ay = 0;       // filled after the run: g, chassis frame, 0.2 s central difference
    };

    struct Result
    {
        Test test;
        std::string name, setup, outcome;
        std::vector<std::pair<std::string, float>> metrics;
        std::vector<Sample> trace;
        float peakSlipRatio = 0.15f;
    };

    static const char* wheelNames[4] = { "FL", "FR", "RL", "RR" };
}

namespace RCBuggy
{
class RCTestBench
{
public:
    // ---- what to run, and options (the window edits these)
    RCBench::Test edit[(uint)RCBench::Kind::count];
    bool followCamera = true;
    bool returnCar = true;

    // ---- state
    std::vector<RCBench::Test> queue;
    int current = -1;
    bool running = false;
    bool stopRequested = false;
    std::string status;
    std::vector<RCBench::Result> results;
    int selected = -1;

    // batch mode
    bool batch = false;
    std::string batchOut;

    RCTestBench()
    {
        for (uint k = 0; k < (uint)RCBench::Kind::count; k++)
            edit[k] = RCBench::Defaults((RCBench::Kind)k);
    }

    // ---------------------------------------------------------------------------------------------
    // Start: from the UI thread (it may add the FollowCamera component).
    void Start(Engine& engine, World::Entity car, const std::vector<RCBench::Test>& tests)
    {
        if (running || tests.empty() || !car.IsValid())
            return;
        queue = tests;
        current = 0;
        running = true;
        stopRequested = false;
        phase = Phase::place;
        phaseTime = 0;
        this->car = car;
        wasPlaying = engine.Playing();
        engine.Play(true);
        PhysicsGetWorldPose(car, startPosition, startRotation);

        Systems::FlyCamera& fly = world.GetSystem<Systems::FlyCamera>();
        cameraTouched = false;
        if (followCamera && fly.camera.IsValid())
        {
            hadFollow = fly.camera.Has<Components::FollowCamera>();
            if (!hadFollow)
                fly.camera.Add(Components::FollowCamera::mask);
            else
                savedFollow = fly.camera.Get<Components::FollowCamera>();
            Components::FollowCamera& f = fly.camera.Get<Components::FollowCamera>();
            f.mode = Components::FollowCamera::Mode::follow;
            if (commandLine.Get("rcBenchCam"))
            {
                f.mode = Components::FollowCamera::Mode::targetOnly;   // parked at each test's start (Phase::place)
                f.fovByDistance = false;
            }
            cameraTouched = true;
        }

        RCBuggy::Driver& driver = world.GetSystem<RCBuggy::Driver>();
        driver.vehicle = car;
        driver.autopilot = [this](World::Entity vehicle, float dt) { return Tick(vehicle, dt); };
        status = "starting";
    }

    void Stop() { if (running) stopRequested = true; }

    // From the UI thread, every frame: the clean-up that may change the world's structure.
    void UpdateUI(Engine& engine)
    {
        // -rcBenchCam="right,up,forward": the camera rides at that offset (metres, car yaw
        // frame) and only aims at the car (targetOnly) -- wheel close-ups for window captures.
        if (const char* cam = running ? commandLine.Get("rcBenchCam") : nullptr)
        {
            Systems::FlyCamera& fly = world.GetSystem<Systems::FlyCamera>();
            if (fly.camera.IsValid() && car.IsValid())
            {
                float3 o = float3(0.6f, 0.15f, 0.0f);
                sscanf_s(cam, "%f,%f,%f", &o.x, &o.y, &o.z);
                float4x4 m = ComputeWorldMatrix(car);
                float3 fwd = normalize(float3((float)m[2].x, 0.0f, (float)m[2].z));
                float3 right = float3((float)fwd.z, 0.0f, -(float)fwd.x);
                auto& t = fly.camera.Get<Components::Transform>();
                t.position = m[3].xyz + right * o.x + float3(0, o.y, 0) + fwd * o.z;
                t.version++;
            }
        }
        if (running && !engine.Playing())
        {
            // play stopped under us: Tick no longer runs
            stopRequested = true;
            Finish("play stopped");
        }
        if (!running && restorePending)
        {
            restorePending = false;
            world.GetSystem<RCBuggy::Driver>().autopilot = nullptr;
            Systems::FlyCamera& fly = world.GetSystem<Systems::FlyCamera>();
            if (cameraTouched && fly.camera.IsValid())
            {
                if (hadFollow && fly.camera.Has<Components::FollowCamera>())
                    fly.camera.Get<Components::FollowCamera>() = savedFollow;
                else if (!hadFollow && fly.camera.Has<Components::FollowCamera>())
                    fly.camera.Remove(Components::FollowCamera::mask);
            }
            cameraTouched = false;
            if (!wasPlaying)
                engine.Play(false);
            if (batch)
            {
                WriteBatch();
                IOs::Log("RC bench: batch done");
                TerminateProcess(GetCurrentProcess(), 0);
            }
        }
    }

    // ---------------------------------------------------------------------------------------------
    // RCBuggy::Driver::autopilot, parallel phase: inputs, teleports and body velocities only.
    bool Tick(World::Entity vehicle, float dt)
    {
        if (!running)
            return false;
        if (vehicle.id != car.id || vehicle.rev != car.rev)
        {
            Finish("the driven car changed");
            return false;
        }
        RCBuggy::Runtime* rt = world.GetSystem<RCBuggy::Manager>().Find(car);
        JPH::BodyInterface& bi = world.GetSystem<Physics>().physicsSystem.GetBodyInterface();
        if (stopRequested)
        {
            Finish("stopped");
            return true;
        }
        if (rt == nullptr || !rt->built)
        {
            RCBuggySetInput(car, 0, 0);
            status = "waiting for the car to build";
            return true;
        }
        const RCBench::Test& test = queue[current];
        const bool jump = test.kind == RCBench::Kind::jump;
        MakePad(bi, jump ? test.d : kickerHeight, jump ? test.e : kickerLength);

        DrawPad(jump);

        float thr = 0, steer = 0;
        switch (phase)
        {
        case Phase::place:
        {
            float3 p = float3(padCenter.x + laneX, 0.0f, padCenter.z + startZ);
            float heading = 0.0f;
            if (jump)
            {
                // aimed at the middle of the lip, from far enough to reach the speed
                heading = test.a / 57.2958f;
                float runUp = 6.0f + 1.4f * test.speed / 3.6f;
                p = float3(padCenter.x + kickerX - sinf(heading) * runUp, 0.0f, padCenter.z + kickerLength - cosf(heading) * runUp);
            }
            if (test.kind == RCBench::Kind::idle)
            {
                heading = test.d / 57.2958f;
                p = startPosition + float3(test.b, 0.02f, test.c);
            }
            PhysicsSetWorldPose(car, p, quaternion(0, sinf(0.5f * heading), 0, cosf(0.5f * heading)));
            world.GetSystem<Physics>().StopBody(car);
            rt->resetRequested = true;
            phase = Phase::settle;
            phaseTime = 0;
            result = RCBench::Result();
            result.test = test;
            result.name = RCBench::Describe(test);
            result.setup = SetupSummary(car.Get<Components::RCBuggy>(), rt->P);
            result.peakSlipRatio = (float)rt->P.tirePeakSlipRatio;
            holdReachedAt = -1;
            steadyThrottle = -1;
            jumpPhase = RCBench::JumpPhase::approach; landedAt = -1;
            status = std::format("{}/{} {}: settling", current + 1, queue.size(), result.name);
            break;
        }
        case Phase::settle:
            phaseTime += dt;
            if (phaseTime >= settleTime)
            {
                phase = Phase::drive;
                phaseTime = 0;
                if (test.kind == RCBench::Kind::slide)
                {
                    JPH::Vec3 right = bi.GetRotation(rt->body) * JPH::Vec3::sAxisX();
                    right.SetY(0);
                    bi.SetLinearVelocity(rt->body, right.NormalizedOr(JPH::Vec3::sAxisX()) * (test.speed / 3.6f));
                    bi.ActivateBody(rt->body);
                }
                if (test.kind == RCBench::Kind::drop)
                {
                    JPH::Quat pitch = JPH::Quat::sRotation(JPH::Vec3::sAxisX(), test.b / 57.2958f);
                    JPH::Quat rot = bi.GetRotation(rt->body) * pitch;
                    bi.SetPositionAndRotation(rt->body, bi.GetPosition(rt->body) + JPH::RVec3(0, test.a, 0), rot, JPH::EActivation::Activate);
                    bi.SetLinearAndAngularVelocity(rt->body, rot * JPH::Vec3::sAxisZ() * (test.speed / 3.6f), JPH::Vec3::sZero());
                }
                if (test.kind == RCBench::Kind::roof)
                {
                    JPH::Quat rot = bi.GetRotation(rt->body);
                    JPH::Vec3 travel = rot * JPH::Quat::sRotation(JPH::Vec3::sAxisY(), test.a / 57.2958f) * JPH::Vec3::sAxisZ();
                    travel.SetY(0);
                    JPH::RVec3 at = bi.GetPosition(rt->body);
                    at.SetY(roofHeight);
                    bi.SetPositionAndRotation(rt->body, at, rot * JPH::Quat::sRotation(JPH::Vec3::sAxisZ(), JPH::JPH_PI), JPH::EActivation::Activate);
                    bi.SetLinearAndAngularVelocity(rt->body, travel.NormalizedOr(JPH::Vec3::sAxisZ()) * (test.speed / 3.6f), JPH::Vec3::sZero());
                }
                rt->steered = false;    // this velocity is the test's, not a contact's
                ClearEffects(*rt);
                status = std::format("{}/{} {}: driving", current + 1, queue.size(), result.name);
            }
            break;
        case Phase::drive:
        {
            phaseTime += dt;
            RCBench::Sample s = Measure(*rt, bi);
            s.t = (float)phaseTime;
            if (jump) s.phase = jumpPhase = NextJumpPhase(*rt, bi, s);
            bool done = Drive(test, s, thr, steer);
            s.thr = thr; s.steer = steer;
            result.trace.push_back(s);
            if (done)
            {
                Analyse(result);
                results.push_back(std::move(result));
                selected = (int)results.size() - 1;
                current++;
                phase = Phase::place;
                thr = 0; steer = 0;
                if (current >= (int)queue.size())
                {
                    RCBuggySetInput(car, 0, 0);
                    Finish("done");
                    return true;
                }
            }
            break;
        }
        }
        RCBuggySetInput(car, thr, steer);
        bi.ActivateBody(rt->body);
        return true;
    }

    // ---------------------------------------------------------------------------------------------
    static std::string SetupSummary(const Components::RCBuggy& s, const RCBuggy::Params& P)
    {
        return std::format("{:.1f}T {}/{} FDR {:.2f} {:.0f} A punch {:.2f} s slipper {:.2f} efficiency {:.2f} | rolling F {:.3f} R {:.3f} | grip F {:.2f} R {:.2f} x surface {:.2f}, slide {:.2f} | width F {:.0f} R {:.0f} mm | peak {:.1f} deg (F {:.1f} R {:.1f}) / {:.2f} | wing {:.0f} | {:.3f} kg",
            s.motorTurns, s.pinion, s.spur, P.gearTotal, s.currentLimit, s.escPunch, s.slipperTorque, 1.0 - P.drivetrainLoss, P.end[0].rollingResistance, P.end[1].rollingResistance, s.tireGripFront, s.tireGripRear, s.surfaceGrip, s.tireSlideGrip,
            s.tireWidthFront, s.tireWidthRear, s.tirePeakSlipAngle, atan(P.end[0].tirePeakTanAlpha) * 57.2958, atan(P.end[1].tirePeakTanAlpha) * 57.2958, s.tirePeakSlipRatio, s.wingAngle, P.totalMass);
    }

    static std::string CsvHeader()
    {
        std::string h = "t,thr,steer,x,y,z,speed_kmh,fwd,lat,ax_g,ay_g,yawRate,pitchRate,rollRate,pitch,roll,upY,current,slipping,air,probes,probeDepth,colliders,phase,push,spin,shift,pushX,pushY,pushZ,worst,worstUp,peakLoad,peakStop";
        for (const char* part : RCBench::partNames)
            h += std::format(",touch_{}", part);
        for (int i = 0; i < 4; i++)
            h += std::format(",load{0},kappa{0},alpha{0},force{0},mu{0},fy{0},travel{0},jackN{0},jackX{0},jackY{0}", RCBench::wheelNames[i]);
        return h + "\n";
    }
    static std::string Csv(const RCBench::Result& r)
    {
        std::string out = std::format("# {}\n# {}\n# {}\n", r.name, r.setup, r.outcome) + CsvHeader();
        for (const RCBench::Sample& s : r.trace)
        {
            out += std::format("{:.4f},{:.3f},{:.3f},{:.3f},{:.4f},{:.3f},{:.2f},{:.3f},{:.3f},{:.3f},{:.3f},{:.1f},{:.1f},{:.1f},{:.2f},{:.2f},{:.3f},{:.1f},{},{}",
                s.t, s.thr, s.steer, s.px, s.py, s.pz, sqrtf(s.vx * s.vx + s.vz * s.vz) * 3.6f, s.fwd, s.lat, s.ax, s.ay, s.yawRate, s.pitchRate, s.rollRate,
                s.pitch, s.roll, s.upY, s.current, s.slipping ? 1 : 0, s.air ? 1 : 0);
            out += std::format(",{},{:.2f},{}", s.probes, s.probeDepth, s.colliders ? 1 : 0);
            out += std::format(",{},{:.4f},{:.2f},{:.2f},{:.4f},{:.4f},{:.4f},{},{:.2f},{:.1f},{:.1f}", RCBench::jumpPhaseNames[(uint)s.phase], s.push, s.spin, s.shift,
                s.pushX, s.pushY, s.pushZ, s.worstPart < 0 ? "-" : RCBench::partNames[s.worstPart], s.worstUp, s.peakLoad, s.peakStop);
            for (uint touching : s.touching)
                out += std::format(",{}", touching);
            for (int i = 0; i < 4; i++)
                out += std::format(",{:.3f},{:.4f},{:.2f},{:.3f},{:.3f},{:.3f},{:.2f},{:.3f},{:.3f},{:.3f}", s.load[i], s.kappa[i], s.alpha[i], s.force[i], s.mu[i], s.fy[i], s.travel[i], s.jackN[i], s.jackX[i], s.jackY[i]);
            out += "\n";
        }
        return out;
    }
    static std::string SummaryLine(const RCBench::Result& r)
    {
        std::string out = std::format("{} | {} |", r.name, r.outcome);
        for (auto& m : r.metrics)
            out += std::format(" {}={:.3f}", m.first, m.second);
        return out;
    }

    // Every result as CSV + a summary, in `dir`.
    bool WriteAll(const std::filesystem::path& dir, std::string& error)
    {
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        std::string summary;
        for (size_t i = 0; i < results.size(); i++)
        {
            const RCBench::Result& r = results[i];
            summary += std::format("[{}] {}\n    {}\n", i, SummaryLine(r), r.setup);
            std::ofstream f(dir / std::format("{:02}_{}.csv", i, RCBench::kindNames[(uint)r.test.kind]), std::ios::binary);
            if (!f) { error = std::format("cannot write in {}", dir.string()); return false; }
            f << Csv(r);
        }
        std::ofstream f(dir / "summary.txt", std::ios::binary);
        if (!f) { error = std::format("cannot write in {}", dir.string()); return false; }
        f << summary;
        return true;
    }

private:
    enum class Phase { place, settle, drive };
    Phase phase = Phase::place;
    double phaseTime = 0;
    static constexpr double settleTime = 1.0;
    World::Entity car;
    RCBench::Result result;
    float3 startPosition; quaternion startRotation;
    bool wasPlaying = false;
    bool restorePending = false;
    bool cameraTouched = false, hadFollow = false;
    Components::FollowCamera savedFollow;

    // test pad, far from the scene's origin
    const float3 padCenter = float3(600.0f, 0.0f, 0.0f);
    static constexpr float padHalf = 70.0f, laneX = -30.0f, startZ = -62.0f, kickerX = 30.0f, kickerHalfWidth = 2.0f;
    JPH::BodyID padBody, kickerBody;
    float kickerHeight = 0.1f, kickerLength = 1.0f;

    // per-test drive state
    double holdReachedAt = -1;
    float steadyThrottle = -1;          // stepSteer / powerExit: the throttle at turn-in, then held -- a driver does not floor it mid-corner
    RCBench::JumpPhase jumpPhase = RCBench::JumpPhase::approach; double landedAt = -1;
    float pastFoot = 0;                 // jump: m, the front wheels past the ramp's foot

    void MakePad(JPH::BodyInterface& bi, float height, float length)
    {
        if (padBody.IsInvalid())
        {
            JPH::BodyCreationSettings pad(new JPH::BoxShape(JPH::Vec3(padHalf, 0.5f, padHalf)), JPH::RVec3(padCenter.x, -0.5, padCenter.z), JPH::Quat::sIdentity(), JPH::EMotionType::Static, PhysicsLayers::nonMoving);
            pad.mFriction = 0.6f;
            padBody = bi.CreateAndAddBody(pad, JPH::EActivation::DontActivate);
        }
        if (kickerBody.IsInvalid() || height != kickerHeight || length != kickerLength)
        {
            RemoveBody(bi, kickerBody);
            kickerHeight = height;
            kickerLength = length;
            JPH::BodyCreationSettings kicker(KickerShape(height, length), JPH::RVec3(padCenter.x + kickerX, 0.0, padCenter.z), JPH::Quat::sIdentity(), JPH::EMotionType::Static, PhysicsLayers::nonMoving);
            kicker.mFriction = 0.6f;
            kickerBody = bi.CreateAndAddBody(kicker, JPH::EActivation::DontActivate);
        }
    }
    // The pad and the kicker have no mesh: their outline, in the debug lines Physics cleared this frame.
    void DrawPad(bool withKicker) const
    {
#ifdef JPH_DEBUG_RENDERER
        JPH::DebugRenderer* lines = world.GetSystem<Physics>().debugRenderer;
        auto line = [&](float x0, float y0, float z0, float x1, float y1, float z1, JPH::ColorArg color)
        {
            const float ox = (float)padCenter.x, oz = (float)padCenter.z;
            lines->DrawLine(JPH::RVec3(ox + x0, y0, oz + z0), JPH::RVec3(ox + x1, y1, oz + z1), color);
        };
        for (float at = -padHalf; at <= padHalf; at += 2.0f)
        {
            line(at, 0, -padHalf, at, 0, padHalf, JPH::Color::sGrey);
            line(-padHalf, 0, at, padHalf, 0, at, JPH::Color::sGrey);
        }
        if (!withKicker)
            return;
        const float left = kickerX - kickerHalfWidth, right = kickerX + kickerHalfWidth;
        for (int i = 0; i <= 10; i++)
        {
            const float k = i / 10.0f, x = left + (right - left) * k;
            line(left, kickerHeight * k, kickerLength * k, right, kickerHeight * k, kickerLength * k, JPH::Color::sYellow);
            line(x, 0, 0, x, kickerHeight, kickerLength, JPH::Color::sYellow);
            line(x, 0, kickerLength, x, kickerHeight, kickerLength, JPH::Color::sRed);
        }
#endif
    }
    // The mesh a track gives its kickers, unworn: 4 m wide, its foot at the origin, rising towards +z.
    static JPH::ShapeRefC KickerShape(float height, float length)
    {
        Components::Track track;
        track.jumpType[0] = TrackGen::jumpKicker;
        track.jumpHeight[0] = height;
        track.jumpUpLength[0] = length;
        track.jumpSmooth[0] = false;
        TrackGen::MeshSet mesh, inside;
        TrackGen::JumpMesh(mesh, inside, TrackGen::JumpProfiles(track, 0), kickerHalfWidth, track.surfaceResolution, TrackGen::Wear(), TrackGen::Relief(), false, 0.0f,
                           { 0.0f, 0.5f * length }, { 0.0f, 1.0f }, { 1.0f, 0.0f });
        JPH::TriangleList triangles;
        auto corner = [&](uint k) { const TrackGen::V3& p = mesh.pos[mesh.corners[k]]; return JPH::Float3(p.x, p.y, p.z); };
        for (const TrackGen::MeshSet::Face& f : mesh.faces)
            for (uint k = 1; k + 1 < f.count; k++)
                triangles.push_back(JPH::Triangle(corner(f.first), corner(f.first + k), corner(f.first + k + 1)));
        return JPH::MeshShapeSettings(triangles).Create().Get();
    }
    static void RemoveBody(JPH::BodyInterface& bi, JPH::BodyID& id)
    {
        if (id.IsInvalid()) return;
        if (bi.IsAdded(id)) bi.RemoveBody(id);
        bi.DestroyBody(id);
        id = JPH::BodyID();
    }

    void Finish(const std::string& why)
    {
        if (!running) return;
        running = false;
        RCBuggySetInput(car, 0, 0);
        JPH::BodyInterface& bi = world.GetSystem<Physics>().physicsSystem.GetBodyInterface();
        if (returnCar && car.IsValid())
        {
            PhysicsSetWorldPose(car, startPosition, startRotation);
            world.GetSystem<Physics>().StopBody(car);
            if (RCBuggy::Runtime* rt = world.GetSystem<RCBuggy::Manager>().Find(car))
                rt->resetRequested = true;
        }
        RemoveBody(bi, padBody);
        RemoveBody(bi, kickerBody);
        status = std::format("{} ({} result{})", why, results.size(), results.size() == 1 ? "" : "s");
        IOs::Log("RC bench: {}", status.c_str());
        restorePending = true;
    }

    static void ClearEffects(RCBuggy::Runtime& rt)
    {
        rt.contactEffect = {};
        rt.peakLoad = rt.peakStop = 0;
    }

    RCBench::JumpPhase NextJumpPhase(const RCBuggy::Runtime& rt, JPH::BodyInterface& bi, const RCBench::Sample& s)
    {
        using RCBench::JumpPhase;
        float first = -1e9f, last = 1e9f;       // the wheels' centres along the ramp, from its foot
        for (const RCBuggy::Corner& c : rt.corner)
        {
            const RCKin::V3 wheel = rt.P.end[c.end].geometry.wheelCenter;
            JPH::RVec3 p = bi.GetPosition(rt.body) + bi.GetRotation(rt.body) * JPH::Vec3((float)wheel.x * c.side, (float)wheel.y, (float)wheel.z);
            first = std::max(first, (float)p.GetZ() - (float)padCenter.z);
            last = std::min(last, (float)p.GetZ() - (float)padCenter.z);
        }
        pastFoot = first;
        switch (jumpPhase)
        {
        case JumpPhase::approach: return first > 0.0f ? JumpPhase::ramp : JumpPhase::approach;
        case JumpPhase::ramp:     return first > kickerLength ? JumpPhase::lip : JumpPhase::ramp;
        case JumpPhase::lip:      return last < kickerLength + 0.05f ? JumpPhase::lip : s.air ? JumpPhase::flight : JumpPhase::landing;
        case JumpPhase::flight:   return s.air ? JumpPhase::flight : JumpPhase::landing;
        default:                  return JumpPhase::landing;
        }
    }

    RCBench::Sample Measure(RCBuggy::Runtime& rt, JPH::BodyInterface& bi) const
    {
        RCBench::Sample s = {};
        rt.MeasureContacts(JPH::Vec3(bi.GetCenterOfMassPosition(rt.body)), bi.GetLinearVelocity(rt.body), bi.GetAngularVelocity(rt.body));
        const RCBuggy::Runtime::ContactEffect& e = rt.contactEffect;
        s.push = e.push; s.spin = e.spin * 57.2958f; s.shift = e.shift * 1000.0f;
        s.pushX = e.velocity.GetX(); s.pushY = e.velocity.GetY(); s.pushZ = e.velocity.GetZ();
        s.peakLoad = rt.peakLoad; s.peakStop = rt.peakStop;
        ClearEffects(rt);
        const RCBuggy::CollisionDebug& seen = RCBuggy::collisionDebug;
        std::copy(std::begin(seen.lastTouching), std::end(seen.lastTouching), s.touching);
        s.worstPart = seen.lastWorst.part; s.worstUp = seen.lastWorst.up;
        JPH::Vec3 v = bi.GetLinearVelocity(rt.body), w = bi.GetAngularVelocity(rt.body);
        JPH::Quat q = bi.GetRotation(rt.body);
        JPH::RVec3 p = bi.GetPosition(rt.body);
        JPH::Vec3 fwd = q * JPH::Vec3::sAxisZ(), up = q * JPH::Vec3::sAxisY(), right = q * JPH::Vec3::sAxisX();
        s.px = (float)p.GetX(); s.py = (float)p.GetY(); s.pz = (float)p.GetZ();
        s.vx = v.GetX(); s.vy = v.GetY(); s.vz = v.GetZ();
        JPH::Vec3 ff = JPH::Vec3(fwd.GetX(), 0, fwd.GetZ()).NormalizedOr(JPH::Vec3::sAxisZ());
        JPH::Vec3 rf = JPH::Vec3(right.GetX(), 0, right.GetZ()).NormalizedOr(JPH::Vec3::sAxisX());
        s.fx = ff.GetX(); s.fz = ff.GetZ(); s.rx = rf.GetX(); s.rz = rf.GetZ();
        s.fwd = v.Dot(fwd); s.lat = v.Dot(right);
        s.yawRate = w.Dot(up) * 57.2958f; s.pitchRate = w.Dot(right) * 57.2958f; s.rollRate = w.Dot(fwd) * 57.2958f;
        s.pitch = asinf(Clamp(fwd.GetY(), -1.0f, 1.0f)) * 57.2958f;
        s.roll = asinf(Clamp(right.GetY(), -1.0f, 1.0f)) * 57.2958f;
        s.upY = up.GetY();
        s.current = rt.motorCurrent;
        s.slipping = rt.slipping;
        s.air = true;
        s.probes = rt.probesTouching; s.probeDepth = rt.probeDeepest * 1000.0f; s.colliders = rt.chassisColliders.load(std::memory_order_relaxed);
        for (int i = 0; i < 4; i++)
        {
            const RCBuggy::Corner& c = rt.corner[i];
            s.air &= c.load <= 0.0f;
            s.load[i] = c.load; s.kappa[i] = c.slipRatio; s.alpha[i] = c.slipAngle * 57.2958f;
            s.force[i] = sqrtf(c.fx * c.fx + c.fy * c.fy); s.mu[i] = c.mu;
            s.fy[i] = c.fy; s.travel[i] = c.travel; s.jackN[i] = c.jackNormal; s.jackX[i] = c.jackLong; s.jackY[i] = c.jackLat;
        }
        return s;
    }
    static float Clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

    // Throttle that holds `target` m/s: a plain proportional ESC hand.
    static float Hold(float target, float fwd) { return Clamp(1.0f * (target - fwd), -0.4f, 1.0f); }

    // One frame of the test's program. Returns true when the test is over.
    bool Drive(const RCBench::Test& t, const RCBench::Sample& s, float& thr, float& steer)
    {
        const double time = phaseTime;
        const float target = t.speed / 3.6f;
        float sideslip = fabsf(s.fwd) > 1.0f ? atan2f(s.lat, fabsf(s.fwd)) * 57.2958f : 0.0f;
        bool spun = fabsf(sideslip) > 35.0f || s.upY < 0.3f;
        auto reached = [&]()
        {
            if (holdReachedAt < 0 && ((time > 1.5 && fabsf(s.fwd - target) < 0.3f) || time > 6.0))
                holdReachedAt = time;
            return holdReachedAt >= 0;
        };
        // Getting up to speed is not what these tests measure: part throttle off the line, opening up
        // with speed (duty also caps the speed, so it must reach 1), so a car that cannot launch at
        // full throttle -- the launch test's job -- still reaches the corner.
        auto runUp = [&]()
        {
            float k = target > 0.1f ? Clamp(s.fwd / target, 0.0f, 1.0f) : 1.0f;
            return std::min(Hold(target, s.fwd), runUpThrottle + (1.0f - runUpThrottle) * k * k);
        };
        switch (t.kind)
        {
        case RCBench::Kind::launch:
            thr = t.a;
            return time >= (t.b > 0.5f ? t.b : 3.0f);
        case RCBench::Kind::lateral:
        {
            thr = runUp();
            if (!reached()) return false;
            thr = Hold(target, s.fwd);
            double ramp = t.b > 0.1f ? t.b : 4.0;
            double k = (time - holdReachedAt) / ramp;
            steer = t.a * (float)(k < 1.0 ? k : 1.0);
            if (spun) { thr = 0; steer = 0; return true; }
            return time - holdReachedAt > ramp + 0.75;
        }
        case RCBench::Kind::slide:
        {
            float speed = sqrtf(s.vx * s.vx + s.vz * s.vz);
            return time >= 2.5 || (time > 0.2 && speed < 0.2f);
        }
        case RCBench::Kind::brakeTurn:
        {
            thr = runUp();
            if (!reached()) return false;
            thr = -t.a; steer = t.b;
            float speed = sqrtf(s.vx * s.vx + s.vz * s.vz);
            return time - holdReachedAt > 2.5 || (time - holdReachedAt > 0.3 && speed < 0.2f);
        }
        case RCBench::Kind::jump:
        {
            using RCBench::JumpPhase;
            const float program = s.phase == JumpPhase::approach ? RCBench::holdThrottle : s.phase <= JumpPhase::lip ? t.b : s.phase == JumpPhase::flight ? t.c : 0.0f;
            thr = program >= RCBench::holdThrottle ? runUp() : program;
            steer = pastFoot > -1.0f && s.phase != JumpPhase::landing ? t.f : 0.0f;
            if (s.phase == JumpPhase::landing && landedAt < 0) landedAt = time;
            return (landedAt >= 0 && time - landedAt > 1.2) || time > 12.0;
        }
        case RCBench::Kind::drop:
            return time >= 2.5;
        case RCBench::Kind::idle:
            return time >= t.a;
        case RCBench::Kind::roof:
            return time >= 6.0 || (time > 0.3 && sqrtf(s.vx * s.vx + s.vz * s.vz) < 0.1f);
        case RCBench::Kind::accelLift:
            thr = time < t.b ? t.a : 0.0f;
            return time >= t.b + 4.0 || (time > t.b + 0.3 && fabsf(s.fwd) < 0.05f);
        case RCBench::Kind::stepSteer:
        {
            // A snap of the wheel at speed, the way a driver turns in: the servo is the only ramp.
            thr = runUp();
            if (!reached()) return false;
            if (steadyThrottle < 0) steadyThrottle = Hold(target, s.fwd);
            thr = steadyThrottle;
            steer = t.a;
            if (spun) { thr = 0; steer = 0; return true; }
            return time - holdReachedAt > (t.b > 0.2f ? t.b : 1.5f);
        }
        case RCBench::Kind::powerExit:
        {
            // Corner at a held speed, then the throttle while still turned: the 2WD corner exit.
            thr = runUp();
            if (!reached()) return false;
            double k = time - holdReachedAt;
            steer = t.a;
            if (steadyThrottle < 0) steadyThrottle = Hold(target, s.fwd);
            thr = k < powerExitSettle ? steadyThrottle : t.b;
            if (spun) { thr = 0; steer = 0; return true; }
            return k > powerExitSettle + 1.5;
        }
        default:
            return true;
        }
    }
    static constexpr float runUpThrottle = 0.6f;
    static constexpr double powerExitSettle = 1.0;
    static constexpr float roofHeight = 0.15f;      // m, the car's origin above the pad when it starts upside down
    static constexpr float rogueGhost = 0.05f, rogueKick = 0.5f;      // m/s before the landing: beyond either a jump is suspicious
    static bool Touching(const RCBench::Sample& s) { return std::any_of(std::begin(s.touching), std::end(s.touching), [](uint n) { return n > 0; }); }

    // ---------------------------------------------------------------------------------------------
    static void Analyse(RCBench::Result& r)
    {
        using namespace RCBench;
        std::vector<Sample>& tr = r.trace;
        const float g = 9.81f;
        // accelerations: 0.2 s central difference of the world velocity, in the chassis' flat frame
        for (size_t i = 0, a = 0, b = 0; i < tr.size(); i++)
        {
            while (a < i && tr[i].t - tr[a].t > 0.1f) a++;
            while (b + 1 < tr.size() && tr[b + 1].t - tr[i].t <= 0.1f) b++;
            if (b < i) b = i;
            float dt = tr[b].t - tr[a].t;
            if (dt < 1e-3f) continue;
            float ax = (tr[b].vx - tr[a].vx) / dt, az = (tr[b].vz - tr[a].vz) / dt;
            tr[i].ax = (ax * tr[i].fx + az * tr[i].fz) / g;
            tr[i].ay = (ax * tr[i].rx + az * tr[i].rz) / g;
        }
        auto speed = [](const Sample& s) { return sqrtf(s.vx * s.vx + s.vz * s.vz); };
        auto rearKappa = [](const Sample& s) { return 0.5f * (s.kappa[2] + s.kappa[3]); };
        auto coef = [](const Sample& s, int a, int b) { float l = s.load[a] + s.load[b]; return l > 0.1f ? (s.force[a] + s.force[b]) / l : 0.0f; };
        auto use = [](const Sample& s, int a, int b)
        {
            float u = 0; int n = 0;
            for (int i = a; i <= b; i++) if (s.load[i] > 0.05f && s.mu[i] > 0) { u += s.force[i] / (s.mu[i] * s.load[i]); n++; }
            return n ? u / n : 0.0f;
        };
        auto sideslip = [](const Sample& s) { return fabsf(s.fwd) > 1.0f ? atan2f(s.lat, fabsf(s.fwd)) * 57.2958f : 0.0f; };
        auto add = [&](const std::string& n, float v) { r.metrics.push_back({ n, v }); };
        if (tr.empty()) { r.outcome = "no samples"; return; }

        switch (r.test.kind)
        {
        case Kind::launch:
        {
            float t20 = -1, t30 = -1, peakAx = 0, kMean = 0, kMax = 0, useMean = 0, coefMean = 0, top = 0, peakI = 0;
            int n1 = 0, past = 0, n15 = 0, slip = 0;
            for (const Sample& s : tr)
            {
                float v = s.fwd * 3.6f;
                if (t20 < 0 && v >= 20) t20 = s.t;
                if (t30 < 0 && v >= 30) t30 = s.t;
                top = std::max(top, v);
                peakI = std::max(peakI, s.current);
                if (s.t <= 1.5f) { peakAx = std::max(peakAx, s.ax); n15++; past += rearKappa(s) > r.peakSlipRatio ? 1 : 0; slip += s.slipping ? 1 : 0; }
                if (s.t <= 1.0f) { kMean += rearKappa(s); useMean += use(s, 2, 3); coefMean += coef(s, 2, 3); n1++; }
                kMax = std::max(kMax, rearKappa(s));
            }
            if (n1) { kMean /= n1; useMean /= n1; coefMean /= n1; }
            add("t0_20kmh_s", t20); add("t0_30kmh_s", t30); add("peakAccel_g", peakAx);
            add("rearSlipRatio_mean_0_1s", kMean); add("rearSlipRatio_max", kMax);
            add("rearPastPeak_pct_0_1.5s", n15 ? 100.0f * past / n15 : 0); add("slipperSlipping_pct_0_1.5s", n15 ? 100.0f * slip / n15 : 0);
            add("rearForcePerLoad_mean_0_1s", coefMean); add("rearGripUse_mean_0_1s", useMean);
            add("topSpeed_kmh", top); add("peakCurrent_A", peakI);
            r.outcome = n15 && past > n15 / 4 ? "wheelspin past the tire's peak" : "hooks up";
            break;
        }
        case Kind::lateral:
        {
            // the lateral limit: best 0.25 s average of |ay| while steering
            size_t best = 0; float bestAy = 0;
            for (size_t i = 0, a = 0; i < tr.size(); i++)
            {
                while (tr[i].t - tr[a].t > 0.25f) a++;
                if (tr[i].steer == 0) continue;
                float sum = 0; int n = 0;
                for (size_t j = a; j <= i; j++) { sum += fabsf(tr[j].ay); n++; }
                if (n && sum / n > bestAy) { bestAy = sum / n; best = i; }
            }
            const Sample& m = tr[best];
            add("maxLateral_g", bestAy); add("atSteer", m.steer); add("atSpeed_kmh", m.fwd * 3.6f);
            add("atSideslip_deg", sideslip(m)); add("atYawRate_dps", m.yawRate);
            add("atFrontSlip_deg", 0.5f * (m.alpha[0] + m.alpha[1])); add("atRearSlip_deg", 0.5f * (m.alpha[2] + m.alpha[3]));
            add("atFrontGripUse", use(m, 0, 1)); add("atRearGripUse", use(m, 2, 3));
            add("atFrontForcePerLoad", coef(m, 0, 1)); add("atRearForcePerLoad", coef(m, 2, 3));
            add("atRoll_deg", m.roll);
            const Sample& e = tr.back();
            float ss = sideslip(e);
            if (fabsf(ss) > 35.0f || e.upY < 0.3f) r.outcome = std::format("spun / rolled at steer {:+.2f} (oversteer limit)", e.steer);
            else if (use(e, 0, 1) > use(e, 2, 3) + 0.1f) r.outcome = "front saturated first (understeer limit)";
            else r.outcome = "held";
            break;
        }
        case Kind::slide:
        {
            float v0 = speed(tr.front()), t0 = -1, t1 = -1, maxRoll = 0, c = 0, u = 0;
            int n = 0;
            for (const Sample& s : tr)
            {
                float v = speed(s);
                if (t0 < 0 && v <= 0.85f * v0) t0 = s.t;
                if (t1 < 0 && v <= 0.35f * v0) t1 = s.t;
                maxRoll = std::max(maxRoll, fabsf(s.roll));
                if (t0 >= 0 && t1 < 0) { c += 0.5f * (coef(s, 0, 1) + coef(s, 2, 3)); u += 0.5f * (use(s, 0, 1) + use(s, 2, 3)); n++; }
            }
            float decel = (t0 >= 0 && t1 > t0) ? 0.5f * v0 / (t1 - t0) / g : 0.0f;
            add("initialSpeed_kmh", v0 * 3.6f); add("slidingDecel_g", decel);
            add("forcePerLoad_mean", n ? c / n : 0); add("gripUse_mean", n ? u / n : 0); add("maxRoll_deg", maxRoll);
            r.outcome = maxRoll > 60.0f ? "rolled over" : std::format("{:.2f} g sliding", decel);
            break;
        }
        case Kind::brakeTurn:
        {
            float yaw = 0, maxSs = 0, startT = -1, dist = 0;
            for (size_t i = 1; i < tr.size(); i++)
            {
                const Sample& s = tr[i];
                if (s.thr >= 0 && startT < 0) continue;
                if (startT < 0) startT = s.t;
                float dt = s.t - tr[i - 1].t;
                yaw += s.yawRate * dt;
                maxSs = std::max(maxSs, fabsf(sideslip(s)));
                dist += speed(s) * dt;
            }
            add("yawChange_deg", yaw); add("maxSideslip_deg", maxSs); add("distance_m", dist); add("endSpeed_kmh", speed(tr.back()) * 3.6f);
            r.outcome = maxSs > 35.0f ? "spun" : "stayed pointed";
            break;
        }
        case Kind::jump:
        {
            // per phase: what Jolt's contacts did, how much of it while no collider touched anything in that
            // frame or the next (the ghost push: a rogue force, counted beyond 1.5x the car's weight so a car
            // lying still is not one), the hardest single frame (the kick), and how hard the tires and shock stops were hit
            std::string rogue;
            for (uint p = 0; p < (uint)JumpPhase::count; p++)
            {
                float push = 0, kick = 0, ghost = 0, spin = 0, shift = 0, load = 0, stop = 0, rateJump = 0;
                bool touched[RCBuggy::partCount] = {};
                for (size_t i = 1; i < tr.size(); i++)
                {
                    const Sample& s = tr[i];
                    if ((uint)s.phase != p) continue;
                    push += s.push; kick = std::max(kick, s.push); spin += s.spin; shift += s.shift;
                    if (!Touching(s) && (i + 1 == tr.size() || !Touching(tr[i + 1]))) ghost += std::max(0.0f, s.push - 1.5f * 9.81f * (s.t - tr[i - 1].t));
                    load = std::max(load, s.peakLoad); stop = std::max(stop, s.peakStop);
                    rateJump = std::max(rateJump, std::max(fabsf(s.pitchRate - tr[i - 1].pitchRate), std::max(fabsf(s.yawRate - tr[i - 1].yawRate), fabsf(s.rollRate - tr[i - 1].rollRate))));
                    for (int k = 0; k < RCBuggy::partCount; k++) touched[k] |= s.touching[k] > 0;
                }
                const std::string name = jumpPhaseNames[p];
                add(name + "_ghostPush_ms", ghost); add(name + "_contactKick_ms", kick); add(name + "_contactPush_ms", push); add(name + "_contactSpin_dps", spin); add(name + "_contactShift_mm", shift);
                add(name + "_peakTireLoad_N", load); add(name + "_peakShockStop_N", stop); add(name + "_rateJump_dps", rateJump);
                std::string parts;
                for (int k = 0; k < RCBuggy::partCount; k++)
                    if (touched[k]) parts += std::format(" {}", partNames[k]);
                if ((JumpPhase)p != JumpPhase::landing && (ghost > rogueGhost || kick > rogueKick))
                    rogue += std::format(", {} pushed {:.2f} m/s with nothing touching, {:.2f} m/s in one frame", name, ghost, kick);
                if (!parts.empty())
                    rogue += std::format(", {} touched:{}", name, parts);
            }

            float take = 0, takeUp = 0, takeRoll = 0, takeYaw = 0, air = 0, pLand = 0, unexplained = 0, rebound = 0, rollMax = 0, upMin = 1, landSpeed = -1;
            for (size_t i = 1; i < tr.size(); i++)
            {
                const Sample& s = tr[i], &q = tr[i - 1];
                float dt = s.t - q.t;
                if (s.phase == JumpPhase::flight)
                {
                    if (q.phase != JumpPhase::flight) { take = speed(s) * 3.6f; takeUp = s.vy; takeRoll = s.rollRate; takeYaw = s.yawRate; }
                    else if (dt > 1e-4f)
                        unexplained = std::max(unexplained, sqrtf((s.vx - q.vx) * (s.vx - q.vx) + (s.vy - q.vy + g * dt) * (s.vy - q.vy + g * dt) + (s.vz - q.vz) * (s.vz - q.vz)) / dt / g);
                    air += dt;
                }
                if (s.phase == JumpPhase::landing)
                {
                    if (landSpeed < 0) { pLand = s.pitch; landSpeed = speed(q) * 3.6f; }
                    rebound = std::max(rebound, s.vy);
                    rollMax = std::max(rollMax, fabsf(s.roll));
                    upMin = std::min(upMin, s.upY);
                }
            }
            add("takeoff_kmh", take); add("takeoffUp_ms", takeUp); add("takeoffRollRate_dps", takeRoll); add("takeoffYawRate_dps", takeYaw);
            add("airTime_s", air); add("flightNonGravity_g", unexplained); add("pitchAtLanding_deg", pLand); add("landing_kmh", landSpeed);
            add("landingMaxUp_ms", rebound); add("landingMaxRoll_deg", rollMax);
            r.outcome = (rogue.find(" pushed ") != std::string::npos ? "SUSPICIOUS" : "clean") + std::string(landSpeed < 0 ? ", never landed" : upMin < 0.3f ? ", flipped" : "") + rogue;
            break;
        }
        case Kind::drop:
        {
            // from the first frame a tire or the chassis is on the pad
            size_t first = 0;
            float restY = tr.back().py;
            for (size_t i = 1; i < tr.size() && !first; i++)
                if (!tr[i].air || tr[i].vy > tr[i - 1].vy + 0.5f) first = i;
            if (!first) { r.outcome = "never landed"; break; }
            float rebound = 0, upSpeed = 0, pitchRate = 0, roll = 0, yawRate = 0, lat = 0, accel = 0;
            for (size_t i = first; i < tr.size(); i++)
            {
                const Sample& s = tr[i];
                rebound = std::max(rebound, s.py - restY);
                upSpeed = std::max(upSpeed, s.vy);
                pitchRate = std::max(pitchRate, fabsf(s.pitchRate));
                roll = std::max(roll, fabsf(s.roll));
                yawRate = std::max(yawRate, fabsf(s.yawRate));
                lat = std::max(lat, fabsf(s.lat));
                float dt = s.t - tr[i - 1].t;
                if (dt > 1e-4f) accel = std::max(accel, fabsf(s.vy - tr[i - 1].vy) / dt / g);
            }
            add("impactSpeed_ms", -tr[first - 1].vy); add("rebound_mm", rebound * 1000.0f); add("maxUpSpeed_ms", upSpeed);
            add("peakVertAccel_g", accel); add("maxPitchRate_dps", pitchRate);
            add("maxRoll_deg", roll); add("maxYawRate_dps", yawRate); add("maxLateral_ms", lat);
            add("endSpeed_kmh", tr.back().fwd * 3.6f);
            r.outcome = tr.back().upY < 0.3f ? "flipped" : (roll > 2.0f || yawRate > 20.0f || lat > 0.1f ? "kicked sideways" : "landed straight");
            break;
        }
        case Kind::idle:
        {
            const Sample& first = tr.front(), &last = tr.back();
            float yaw = 0, fastest = 0;
            for (size_t i = 1; i < tr.size(); i++)
            {
                yaw += tr[i].yawRate * (tr[i].t - tr[i - 1].t);
                fastest = std::max(fastest, speed(tr[i]));
            }
            float ahead = (last.px - first.px) * first.fx + (last.pz - first.pz) * first.fz;
            float aside = (last.px - first.px) * first.rx + (last.pz - first.pz) * first.rz;
            float drift = sqrtf(ahead * ahead + aside * aside) * 1000.0f;
            add("drift_mm", drift); add("ahead_mm", ahead * 1000.0f); add("aside_mm", aside * 1000.0f); add("turn_deg", yaw);
            add("maxSpeed_mms", fastest * 1000.0f); add("endSpeed_mms", speed(last) * 1000.0f); add("pitch_deg", first.pitch); add("roll_deg", first.roll);
            r.outcome = drift > 1.0f ? "creeps" : "holds";
            break;
        }
        case Kind::roof:
        {
            const Sample& first = tr.front(), &last = tr.back();
            float distance = hypotf(last.px - first.px, last.pz - first.pz), v0 = speed(first), maxUp = -1;
            bool touched[RCBuggy::partCount] = {};
            for (const Sample& s : tr)
            {
                maxUp = std::max(maxUp, s.upY);
                for (int k = 0; k < RCBuggy::partCount; k++) touched[k] |= s.touching[k] > 0;
            }
            add("distance_m", distance); add("time_s", last.t); add("decel_g", distance > 0.01f ? v0 * v0 / (2.0f * distance) / g : 0.0f);
            add("endSpeed_kmh", speed(last) * 3.6f); add("maxUpY", maxUp); add("endUpY", last.upY);
            r.outcome = maxUp > 0.0f ? "rolled over, touched:" : "stayed on its roof, touched:";
            for (int k = 0; k < RCBuggy::partCount; k++)
                if (touched[k]) r.outcome += std::format(" {}", partNames[k]);
            break;
        }
        case Kind::accelLift:
        {
            // ride height change = mean wheel travel, + = chassis lower (wheel up into the arch)
            auto avg = [&](float lo, float hi, int a, int b)
            {
                float sum = 0; int n = 0;
                for (const Sample& s : tr) if (s.t >= lo && s.t < hi) { for (int i = a; i <= b; i++) sum += s.travel[i]; n += b - a + 1; }
                return n ? sum / n : 0.0f;
            };
            auto pitchAvg = [&](float lo, float hi) { float sum = 0; int n = 0; for (const Sample& s : tr) if (s.t >= lo && s.t < hi) { sum += s.pitch; n++; } return n ? sum / n : 0.0f; };
            auto fyAvg = [&](float lo, float hi, int i) { float sum = 0; int n = 0; for (const Sample& s : tr) if (s.t >= lo && s.t < hi) { sum += s.fy[i]; n++; } return n ? sum / n : 0.0f; };
            float tb = r.test.b, end = tr.back().t;
            add("rearTravel_onPower_mm", avg(tb - 0.5f, tb, 2, 3)); add("frontTravel_onPower_mm", avg(tb - 0.5f, tb, 0, 1));
            add("pitch_onPower_deg", pitchAvg(tb - 0.5f, tb));
            add("rearTravel_lift_0.5_1s_mm", avg(tb + 0.5f, tb + 1.0f, 2, 3)); add("frontTravel_lift_0.5_1s_mm", avg(tb + 0.5f, tb + 1.0f, 0, 1));
            add("pitch_lift_0.5_1s_deg", pitchAvg(tb + 0.5f, tb + 1.0f));
            add("rearTravel_end_mm", avg(end - 0.3f, end + 1.0f, 2, 3)); add("pitch_end_deg", pitchAvg(end - 0.3f, end + 1.0f));
            add("rearFy_RL_lift_N", fyAvg(tb + 0.5f, tb + 1.0f, 2)); add("rearFy_RR_lift_N", fyAvg(tb + 0.5f, tb + 1.0f, 3));
            add("speed_atLift_kmh", 0); for (const Sample& s : tr) if (s.t >= tb) { r.metrics.back().second = s.fwd * 3.6f; break; }
            add("speed_end_kmh", tr.back().fwd * 3.6f);
            r.outcome = std::format("rear {:+.1f} mm on power, {:+.1f} mm 0.5-1 s after the lift", avg(tb - 0.5f, tb, 2, 3), avg(tb + 0.5f, tb + 1.0f, 2, 3));
            break;
        }
        case Kind::stepSteer:
        case Kind::powerExit:
        {
            // the part being judged: from the steering snap (stepSteer) / the throttle (powerExit) on
            float from = -1;
            for (const Sample& s : tr)
                if (s.steer != 0) { from = s.t; break; }
            if (from < 0) { r.outcome = "never got to the test (run-up)"; break; }
            if (r.test.kind == Kind::powerExit)
            {
                from += (float)powerExitSettle;
                if (tr.back().t < from)
                {
                    add("maxSideslip_deg", 0); for (const Sample& s : tr) r.metrics.back().second = std::max(r.metrics.back().second, fabsf(sideslip(s)));
                    r.outcome = "spun in the corner, before the throttle";
                    break;
                }
            }
            float peakAy = 0, peakYaw = 0, maxSs = 0, peakRearUse = 0, minInsideRear = 1e9f, kMean = 0, useF = 0, useR = 0;
            float yawEnd = 0, ayEnd = 0, v0 = -1, v1 = 0, yaw0 = 0, ssEnd = 0;
            int n = 0, nEnd = 0;
            const float endT = tr.back().t;
            const int inside = r.test.a > 0 ? 3 : 2;    // steering right (+) = the right wheels inside
            for (const Sample& s : tr)
            {
                if (s.t < from) { yaw0 = s.yawRate; continue; }
                if (v0 < 0) v0 = s.fwd * 3.6f;
                v1 = s.fwd * 3.6f;
                peakAy = std::max(peakAy, fabsf(s.ay));
                peakYaw = std::max(peakYaw, fabsf(s.yawRate));
                maxSs = std::max(maxSs, fabsf(sideslip(s)));
                peakRearUse = std::max(peakRearUse, use(s, 2, 3));
                minInsideRear = std::min(minInsideRear, s.load[inside]);
                kMean += rearKappa(s); useF += use(s, 0, 1); useR += use(s, 2, 3); n++;
                if (s.t > endT - 0.4f) { yawEnd += fabsf(s.yawRate); ayEnd += fabsf(s.ay); ssEnd += sideslip(s); nEnd++; }
            }
            if (n) { kMean /= n; useF /= n; useR /= n; }
            if (nEnd) { yawEnd /= nEnd; ayEnd /= nEnd; ssEnd /= nEnd; }
            add("peakLateral_g", peakAy); add("peakYawRate_dps", peakYaw); add("endYawRate_dps", yawEnd);
            add("yawOvershoot", yawEnd > 1 ? peakYaw / yawEnd : 0); add("endLateral_g", ayEnd);
            add("maxSideslip_deg", maxSs); add("endSideslip_deg", ssEnd);
            add("meanFrontGripUse", useF); add("meanRearGripUse", useR); add("peakRearGripUse", peakRearUse);
            add("rearSlipRatio_mean", kMean); add("minInsideRearLoad_N", minInsideRear);
            add("speedStart_kmh", v0); add("speedEnd_kmh", v1);
            if (r.test.kind == Kind::powerExit) add("yawRateBeforeThrottle_dps", fabsf(yaw0));
            const Sample& e = tr.back();
            if (fabsf(sideslip(e)) > 35.0f || e.upY < 0.3f) r.outcome = "spun";
            else if (maxSs > 15.0f) r.outcome = "big slide, caught";
            else if (r.test.kind == Kind::powerExit && kMean > r.peakSlipRatio) r.outcome = "wheelspin on exit";
            else if (useF > useR + 0.1f) r.outcome = "front-limited (push)";
            else r.outcome = "held";
            break;
        }
        default: break;
        }
        float probeMax = 0; int probeFrames = 0, colliderFrames = 0;
        for (const Sample& s : tr) { probeMax = std::max(probeMax, s.probeDepth); probeFrames += s.probes > 0; colliderFrames += s.colliders; }
        add("probe_deepest_mm", probeMax);
        add("probe_frames", (float)probeFrames);
        add("collider_frames", (float)colliderFrames);
    }

    void WriteBatch()
    {
        if (batchOut.empty()) return;
        std::string error;
        if (!WriteAll(batchOut, error))
            IOs::Log("RC bench: {}", error.c_str());
        if (car.IsValid())
        {
            String err;
            RCSetupFile::Save(car, String((std::filesystem::path(batchOut) / "car.rcsetup").string().c_str()), err);
        }
    }
};
RCTestBench rcTestBench;

// =================================================================================================
// "RC Test Bench" window
// =================================================================================================
class RCTestBenchWindow : public EditorWindow
{
public:
    RCTestBenchWindow() : EditorWindow("RC Test Bench") {}
    int batchFrames = 0;
    int pickFrames = 0;
    std::string fileStatus;
    int plot = 0;

    World::Entity dumpCar;
    int dumpFrames = -1;
    int visual2Frames = -1;
    int dump2Frames = -1;
    // -rcBenchDump: what hangs under the car, and every rim instance in the world (Load visual leftovers)
    void DumpVisual(World::Entity car, const char* when)
    {
        std::ofstream dump(commandLine.Get("rcBenchDump"), std::ios::app);
            // direct children of the car: name, part?, how many mesh instances below
            World::EntityList all = world.Query(Components::Parent::mask);
            for (uint i = 0; i < all.size(); i++)
            {
                World::Entity e = all[i].Get<Components::Entity>();
                if (World::Entity(e.Get<Components::Parent>().entity) != car) continue;
                uint inst = 0;
                for (auto& d : world.CollectHierarchy(e)) inst += World::Entity(d).Has<Components::Instance>();
                std::string nm = e.Has<Components::Name>() ? e.Get<Components::Name>().name : "";
                dump << (std::format("VISDUMP {} child {} '{}' part {} instances {}\n", when, (uint)e.id, nm, e.Has<Components::RCBuggyPart>(), inst));
            }
            World::EntityList inst = world.Query(Components::Instance::mask);
            dump << std::format("VISDUMP {} counts world instances {} renderer instances {}\n", when, inst.size(), renderer.mainView.viewWorld.instances.Size());
            for (uint i = 0; i < inst.size(); i++)
            {
                World::Entity e = inst[i].Get<Components::Entity>();
                const char* n = e.Has<Components::Name>() ? e.Get<Components::Name>().name : "";
                if (strncmp(n, "2735-04", 7) && strncmp(n, "2736-04", 7)) continue;
                World::Entity p = e.Has<Components::Parent>() ? World::Entity(e.Get<Components::Parent>().entity) : World::Entity();
                std::string pn = p.IsValid() && p.Has<Components::Name>() ? p.Get<Components::Name>().name : "-";
                dump << (std::format("VISDUMP {} rim {} '{}' parent '{}' transient {}\n", when, (uint)e.id, n, pn,
                    (e.Get<Components::State>().flags & Components::State::Flags::transient) != 0));
            }
    }

    void BatchStart()
    {
        const char* spec = commandLine.Get("rcBench");
        if (!spec || rcTestBench.batch || rcTestBench.running) return;
        if (++batchFrames < 60) return;      // let the scene and its bodies come up
        World::Entity car = world.GetSystem<RCBuggy::Driver>().FindVehicle(&world);
        if (!car.IsValid()) { IOs::Log("RC bench: no car"); TerminateProcess(GetCurrentProcess(), 1); }
        if (const char* file = commandLine.Get("rcBenchSetup")) { String rep; RCSetupFile::Load(car, String(file), rep); }
        if (commandLine.Get("rcBenchDump")) DumpVisual(car, "before");
        if (const char* file = commandLine.Get("rcBenchVisual")) { String rep; RCBuggyVisual::Load(car, String(file), rep); }   // "Load visual..." (re-import)
        dumpCar = car; dumpFrames = 10; visual2Frames = 1800;   // the "after" dump, once the released entities are gone
        if (const char* set = commandLine.Get("rcBenchSet"))
        {
            std::string text = "[RCBuggy]\n" + std::string(set);
            std::replace(text.begin(), text.end(), ',', '\n');
            std::istringstream in(text);
            String rep;
            RCSetupFile::Apply(car, in, "-rcBenchSet", rep);
        }
        std::vector<RCBench::Test> tests;
        std::string all = spec;
        size_t a = 0;
        while (a <= all.size())
        {
            size_t b = all.find(';', a);
            if (b == std::string::npos) b = all.size();
            RCBench::Test t;
            if (RCBench::Parse(all.substr(a, b - a), t)) tests.push_back(t);
            a = b + 1;
        }
        if (const char* out = commandLine.Get("rcBenchOut")) rcTestBench.batchOut = out;
        rcTestBench.batch = true;
        if (commandLine.Has("rcBenchFast"))
        {
            engineTime.fixedDeltaSeconds = Physics::fixedDeltaSeconds;
            gpu.features.vSync = false;
        }
        rcTestBench.Start(*engine, car, tests);
        if (commandLine.Get("rcBenchHideEditor")) editorState.show = false;    // a clean 3D view, for window captures
    }

    // Batch mode and the bench's clean-up run even with the window closed or the editor hidden.
    void BatchPick()
    {
        const char* spec = commandLine.Get("rcBenchPick");
        if (!spec || ++pickFrames % 60)
            return;
        std::vector<std::string> names;
        std::istringstream in(spec);
        for (std::string name; std::getline(in, name, ';');)
            if (!name.empty())
                names.push_back(name);
        size_t index = pickFrames / 60 - 1;
        if (index >= names.size())
        {
            IOs::Log("RC bench: picks done");
            TerminateProcess(GetCurrentProcess(), 0);
        }
        carPicker.Pick(String(names[index].c_str()));
    }

    void Background() override final
    {
        BatchStart();
        BatchPick();
        if (dumpFrames >= 0 && dumpFrames-- == 0 && commandLine.Get("rcBenchDump") && dumpCar.IsValid()) DumpVisual(dumpCar, "after");
        // -rcBenchVisual2: a second "Load visual" ~1800 frames in, while the parts move (leftover-mesh check)
        if (visual2Frames >= 0 && visual2Frames-- == 0 && dumpCar.IsValid())
            if (const char* file = commandLine.Get("rcBenchVisual2")) { if (commandLine.Get("rcBenchDump")) DumpVisual(dumpCar, "before2"); String rep; RCBuggyVisual::Load(dumpCar, String(file), rep); dump2Frames = 120; }
        if (dump2Frames >= 0 && dump2Frames-- == 0 && commandLine.Get("rcBenchDump") && dumpCar.IsValid()) DumpVisual(dumpCar, "after2");
        rcTestBench.UpdateUI(*engine);
    }

    void Update() override final
    {
        ZoneScoped;
        if (!ImGui::Begin("RC Test Bench", &isOpen, ImGuiWindowFlags_None))
        {
            ImGui::End();
            return;
        }
        RCTestBench& b = rcTestBench;
        World::Entity car = world.GetSystem<RCBuggy::Driver>().FindVehicle(&world);
        if (!car.IsValid())
        {
            ImGui::TextDisabled("No RC buggy in the scene.");
            ImGui::End();
            return;
        }
        ImGui::Text("%s", car.Has<Components::Name>() ? car.Get<Components::Name>().name : "RC buggy");
        if (RCBuggy::Runtime* rt = world.GetSystem<RCBuggy::Manager>().Find(car))
            ImGui::TextDisabled("%s", RCTestBench::SetupSummary(car.Get<Components::RCBuggy>(), rt->P).c_str());

        ImGui::BeginDisabled(b.running);
        ImGui::Checkbox("follow camera", &b.followCamera);
        ImGui::SameLine();
        ImGui::Checkbox("put the car back after", &b.returnCar);
        if (ImGui::BeginTable("tests", 9, ImGuiTableFlags_SizingFixedFit))
        {
            struct Arg { const char* name; float lo, hi; };
            static const Arg args[(uint)RCBench::Kind::count][6] =
            {
                { { "throttle", -1, 1 }, { "seconds", 0, 30 } },
                { { "steer", -1, 1 }, { "ramp s", 0, 30 } },
                {},
                { { "brake", -1, 1 }, { "steer", -1, 1 } },
                { { "angle deg", -45, 45 }, { "ramp thr", -1, 2 }, { "air thr", -1, 2 }, { "height m", 0.01f, 1 }, { "length m", 0.05f, 5 }, { "steer", -1, 1 } },
                { { "throttle", -1, 1 }, { "seconds", 0, 30 } },
                { { "steer", -1, 1 }, { "hold s", 0, 30 } },
                { { "steer", -1, 1 }, { "throttle", -1, 1 } },
                { { "height m", 0, 1 }, { "pitch deg", -30, 30 } },
                { { "seconds", 0, 60 }, { "x m", -20, 20 }, { "z m", -20, 20 }, { "heading", -180, 180 } },
                { { "travel deg", -180, 180 } },
            };
            for (uint k = 0; k < (uint)RCBench::Kind::count; k++)
            {
                RCBench::Test& t = b.edit[k];
                ImGui::PushID(k);
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                if (ImGui::Button(RCBench::kindNames[k], ImVec2(80, 0)))
                    b.Start(*engine, car, { t });
                ImGui::TableSetColumnIndex(1);
                ImGui::SetNextItemWidth(70);
                if (k != (uint)RCBench::Kind::launch && k != (uint)RCBench::Kind::accelLift && k != (uint)RCBench::Kind::idle)
                    ImGui::DragFloat("km/h", &t.speed, 0.5f, 2.0f, 60.0f, "%.0f");
                float* values[6] = { &t.a, &t.b, &t.c, &t.d, &t.e, &t.f };
                for (int v = 0; v < 6; v++)
                {
                    ImGui::TableSetColumnIndex(2 + v);
                    ImGui::SetNextItemWidth(70);
                    if (args[k][v].name) ImGui::DragFloat(args[k][v].name, values[v], 0.01f, args[k][v].lo, args[k][v].hi, "%.2f");
                }
                ImGui::TableSetColumnIndex(8);
                ImGui::TextDisabled("%s", RCBench::Describe(t).c_str());
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        if (ImGui::Button("Run all"))
        {
            std::vector<RCBench::Test> all(std::begin(b.edit), std::end(b.edit));
            b.Start(*engine, car, all);
        }
        ImGui::SameLine();
        if (ImGui::Button("Defaults"))
            for (uint k = 0; k < (uint)RCBench::Kind::count; k++) b.edit[k] = RCBench::Defaults((RCBench::Kind)k);
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!b.running);
        if (ImGui::Button("Stop")) b.Stop();
        ImGui::EndDisabled();
        if (!b.status.empty())
            ImGui::Text("%s", b.status.c_str());

        ImGui::SeparatorText("results");
        ImGui::BeginDisabled(b.results.empty() || b.running);
        if (ImGui::Button("Save CSVs"))
        {
            auto now = std::chrono::system_clock::now();
            std::string stamp = std::format("{:%Y%m%d_%H%M%S}", std::chrono::floor<std::chrono::seconds>(now));
            std::filesystem::path dir = std::filesystem::path(project.projectDir.c_str()) / "RCTests" / stamp;
            std::string error;
            fileStatus = b.WriteAll(dir, error) ? std::format("saved in {}", dir.string()) : error;
        }
        ImGui::SameLine();
        if (ImGui::Button("Clear")) { b.results.clear(); b.selected = -1; }
        ImGui::EndDisabled();
        if (!fileStatus.empty())
            ImGui::TextDisabled("%s", fileStatus.c_str());

        for (int i = (int)b.results.size() - 1; i >= 0; i--)
        {
            const RCBench::Result& r = b.results[i];
            ImGui::PushID(i);
            bool open = ImGui::TreeNodeEx("r", (i == b.selected ? ImGuiTreeNodeFlags_DefaultOpen : 0) | ImGuiTreeNodeFlags_SpanAvailWidth, "%d  %s -- %s", i, r.name.c_str(), r.outcome.c_str());
            if (ImGui::IsItemClicked()) b.selected = i;
            if (open)
            {
                ImGui::TextDisabled("%s", r.setup.c_str());
                if (ImGui::BeginTable("m", 2, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg))
                {
                    for (auto& m : r.metrics)
                    {
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0); ImGui::TextUnformatted(m.first.c_str());
                        ImGui::TableSetColumnIndex(1); ImGui::Text("%.3f", m.second);
                    }
                    ImGui::EndTable();
                }
                Plots(r);
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
        ImGui::End();
    }

    void Plots(const RCBench::Result& r)
    {
        if (r.trace.size() < 2) return;
        static const char* names[] = { "speed km/h", "long g", "lat g", "rear slip ratio", "front / rear slip deg", "pitch deg", "grip use rear" };
        ImGui::SetNextItemWidth(160);
        ImGui::Combo("plot", &plot, names, IM_ARRAYSIZE(names));
        std::vector<float> a, b2;
        a.reserve(r.trace.size());
        for (const RCBench::Sample& s : r.trace)
        {
            switch (plot)
            {
            case 0: a.push_back(sqrtf(s.vx * s.vx + s.vz * s.vz) * 3.6f); break;
            case 1: a.push_back(s.ax); break;
            case 2: a.push_back(s.ay); break;
            case 3: a.push_back(0.5f * (s.kappa[2] + s.kappa[3])); break;
            case 4: a.push_back(0.5f * (s.alpha[0] + s.alpha[1])); b2.push_back(0.5f * (s.alpha[2] + s.alpha[3])); break;
            case 5: a.push_back(s.pitch); break;
            case 6:
            {
                float u = 0; int n = 0;
                for (int i = 2; i < 4; i++) if (s.load[i] > 0.05f && s.mu[i] > 0) { u += s.force[i] / (s.mu[i] * s.load[i]); n++; }
                a.push_back(n ? u / n : 0); break;
            }
            }
        }
        float lo = *std::min_element(a.begin(), a.end()), hi = *std::max_element(a.begin(), a.end());
        if (!b2.empty()) { lo = std::min(lo, *std::min_element(b2.begin(), b2.end())); hi = std::max(hi, *std::max_element(b2.begin(), b2.end())); }
        if (hi - lo < 1e-3f) hi = lo + 1;
        ImVec2 size(ImGui::GetContentRegionAvail().x, 110);
        ImVec2 p0 = ImGui::GetCursorScreenPos();
        ImGui::PlotLines("##a", a.data(), (int)a.size(), 0, std::format("{} {:.2f}..{:.2f} over {:.1f} s", names[plot], lo, hi, r.trace.back().t).c_str(), lo, hi, size);
        if (!b2.empty())
        {
            // second series drawn over the first
            ImDrawList* dl = ImGui::GetWindowDrawList();
            for (size_t i = 1; i < b2.size(); i++)
            {
                float x0 = p0.x + size.x * (i - 1) / (b2.size() - 1), x1 = p0.x + size.x * i / (b2.size() - 1);
                float y0 = p0.y + size.y * (1 - (b2[i - 1] - lo) / (hi - lo)), y1 = p0.y + size.y * (1 - (b2[i] - lo) / (hi - lo));
                dl->AddLine(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(255, 140, 60, 255));
            }
            ImGui::TextDisabled("white: front, orange: rear");
        }
    }
};
RCTestBenchWindow rcTestBenchWindow;
}

void RCTestBenchOpen() { RCBuggy::rcTestBenchWindow.Open(); }
