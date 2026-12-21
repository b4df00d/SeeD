#pragma once

// AI driver: drives the player's car along the track's centerline. I toggles it while playing.
// Everything about the AI lives in this file; it plugs into the game through RCBuggy::Driver::autopilot
// (the same hook as the RC test bench). A system, runs before RCBuggy::Driver; its panel is AIDriverWindow.
//
//   steering: pure pursuit -- aim at the centerline point `lookahead` metres ahead, turn on the arc
//             through it (curvature 2 * lateral / distance^2), steering = curvature * fullLockRadius,
//             plus `centering` x the distance off the line, back toward it (a Stanley cross-track term).
//   throttle: a speed profile along the centerline -- the corner speed sqrt(grip / |curvature|),
//             lowered before each corner so the car can brake down to it (backward pass) --
//             followed with feedforward (target / top speed) + a proportional term. The target is
//             the lowest speed of the next `speed preview` seconds of track, so the car lifts early
//             for what is coming, and the throttle is smoothed over `throttle smoothing` seconds.
//             The buggy brakes on its rear wheels only, so the car slows down by lifting and coasting:
//             up to `coast margin` over its target the throttle is just 0; past that it brakes, capped
//             at `max brake` (half that at full lock) so braking never takes the rear's grip. While steering,
//             throttle rises over up to `throttle ramp` seconds (at full lock; none straight), it
//             drops (lift off, brake) at once.
//             Traction control: while a driven wheel on the ground spins past `traction slip` x the tire's
//             peak slip ratio under throttle, the throttle is capped lower and lower; the cap comes back
//             up once they grip.
//             Whoops (TrackGen::jumpWhoops) cap the speed over their footprint: taken fast they throw the car.
//   jumps:    from `jump approach time` x speed (at least `jump approach` metres) before a jump, pursue the jump's own axis instead of the
//             centerline, over its footprint too, and hold the wheels straight while airborne: a jump
//             is taken straight on. On the ground, `jump heading` also turns the car to face the axis.
//             Kickers under `smallKicker` high are driven like the road; tabletops and steps only up
//             to the end of their take-off ramp (they are often laid in corners).
//   R, falling off and being stuck reset the car through RCBuggy::Driver::ResetVehicle.
//   The car's place on the centerline is followed from frame to frame (`trackWindow` metres around
//   the last one), so a nearby stretch of another part of the track is never taken for it. A full
//   search only when starting, after a reset and when the track is rebuilt.
//
// -aiDrive[=seconds]: starts play with the AI driving and the editor hidden, logs every lap (also to aiDrive.txt at the repo root), quits after that many seconds.
// -aiSet=name=value,...: tuning values at launch, named as in the panel ("-aiSet=max speed=15,cornering grip=1.2").
// -aiAdapt (or the panel's checkbox): every setting is a blend between a slow set (each setting's `slow`)
//   and the fast one (the values when it starts). The blend starts at 0; a lap without a crash (a reset,
//   or a rigid contact on the tires or the tub: a wall) moves it half way to the ceiling (1 at first); a
//   crash lowers the ceiling to the blend it happened at, and takes back half of the last move up.
//   Within 1% of the ceiling, the next clean lap lifts it back to 1: the limit is tried again.
//
// Pure pursuit: R. C. Coulter, "Implementation of the Pure Pursuit Path Tracking Algorithm", CMU-RI-TR-92-01, 1992.
namespace RCBuggy
{
class AIDriver : public Systems::SystemBase
{
    friend class AIDriverWindow;
public:
    AIDriver(Engine& engine) : SystemBase(engine, Systems::SystemTypeId<AIDriver>(), {}) {}

    // tuning, shown in the panel while the AI drives
    float maxSpeed = 12.0f;         // m/s
    float lateralGrip = 1.66f;      // g, cornering
    float brakeDecel = 1.3f;        // g, planned slowing down (mostly coasting)
    float fullLockRadius = 3.0f;    // m, turning radius at full steering: the steering gain (steering = curvature x this)
    float lookaheadTime = 0.42f;    // s of travel
    float centering = 0.0f;         // steering per metre off the centerline, on top of pure pursuit
    float minLookahead = 0.6f;      // m
    float speedGain = 0.3f;         // throttle per m/s of speed error
    float speedPreview = 0.2f;      // s of travel: the target is the lowest speed over that much track ahead
    float throttleSmoothing = 0.08f;  // s, time constant of the throttle filter
    float maxBrake = 0.6f;          // brake input cap, 0..1 (halved at full lock)
    float coastMargin = 2.5f;       // m/s over the target speed that is coasted off, not braked
    float whoopsSpeed = 7.0f;       // m/s, over whoops
    float jumpApproach = 1.5f;      // m before a jump where the car lines up on its axis, at least
    float jumpApproachTime = 0.65f;  // s of travel before a jump where the car lines up on its axis
    float jumpHeading = 1.0f;       // steering per radian between the car's heading and a jump's axis
    float throttleRamp = 0.3f;      // s from 0 to full throttle at full lock, scaled down with the steering
    float tractionSlip = 1.5f;      // x the tire's peak slip ratio: a driven wheel spinning past it cuts the throttle

    // `slow`: the value at blend 0 of -aiAdapt (the 28.8 s lap setup of the 2026-12-19 tuning)
    struct Setting { const char* name; float* value; float min, max; const char* format; float slow; };
    static constexpr int settingCount = 18;
    Setting settings[settingCount] = {
        { "max speed", &maxSpeed, 1.0f, 30.0f, "%.1f m/s", 12.0f },
        { "cornering grip", &lateralGrip, 0.1f, 3.0f, "%.2f g", 1.6f },
        { "braking", &brakeDecel, 0.1f, 3.0f, "%.2f g", 1.0f },
        { "whoops speed", &whoopsSpeed, 0.5f, 15.0f, "%.1f m/s", 3.0f },
        { "jump approach", &jumpApproach, 0.0f, 5.0f, "%.2f m", 1.5f },
        { "jump approach time", &jumpApproachTime, 0.0f, 2.0f, "%.2f s", 0.5f },
        { "jump heading", &jumpHeading, 0.0f, 3.0f, "%.2f /rad", 1.0f },
        { "full lock radius", &fullLockRadius, 0.2f, 6.0f, "%.2f m", 0.7f },
        { "lookahead", &lookaheadTime, 0.05f, 1.5f, "%.2f s", 0.35f },
        { "centering", &centering, 0.0f, 2.0f, "%.2f /m", 0.0f },
        { "min lookahead", &minLookahead, 0.1f, 3.0f, "%.2f m", 0.6f },
        { "speed gain", &speedGain, 0.0f, 2.0f, "%.2f /(m/s)", 0.3f },
        { "speed preview", &speedPreview, 0.0f, 2.0f, "%.2f s", 0.2f },
        { "throttle smoothing", &throttleSmoothing, 0.0f, 1.0f, "%.2f s", 0.08f },
        { "max brake", &maxBrake, 0.0f, 1.0f, "%.2f", 0.6f },
        { "coast margin", &coastMargin, 0.0f, 5.0f, "%.1f m/s", 1.0f },
        { "throttle ramp", &throttleRamp, 0.0f, 1.0f, "%.2f s", 0.2f },
        { "traction slip", &tractionSlip, 0.5f, 10.0f, "%.2f x peak", 1.5f },
    };

    bool driving = false;

    // readouts
    float targetSpeed = 0.0f, speed = 0.0f, offset = 0.0f, throttle = 0.0f, steering = 0.0f;
    const char* status = "";

    void On() override
    {
        if (commandLine.Has("aiDrive"))
            engine.Play(true);
        adaptive = commandLine.Has("aiAdapt");
        if (const char* values = commandLine.Get("aiSet"))
            ApplySettings(values);
    }

    void ApplySettings(std::string values)
    {
        std::replace(values.begin(), values.end(), ',', '\n');
        std::istringstream in(values);
        std::string line;
        while (std::getline(in, line))
        {
            size_t equal = line.find('=');
            Setting* found = nullptr;
            for (Setting& setting : settings)
                if (equal != std::string::npos && line.substr(0, equal) == setting.name)
                    found = &setting;
            if (found)
                *found->value = (float)atof(line.c_str() + equal + 1);
            else
                IOs::Log("AI driver: unknown setting '{}'", line);
        }
    }

    // While playing only. The AI stays on across stop / play until I is pressed again.
    void Update(World*) override
    {
        if (!playing)
            return;
        RCBuggy::Driver& driver = world.GetSystem<RCBuggy::Driver>();
        if (driving && !driver.autopilot)     // the test bench took the car and gave it back
            driving = false;
        if (const char* seconds = commandLine.Get("aiDrive"))
            LaunchOption(driver, seconds);
        if (ios.keys.pressed[VK_I] && !ImGui::GetIO().WantCaptureKeyboard)
        {
            if (driving)
                Stop(driver);
            else if (!driver.autopilot)    // the test bench may have the car
                Start(driver);
        }
        if (driving && adaptive)
            Adapt(driver);
    }

private:
    // ---- -aiAdapt
    bool adaptive = false;
    bool adaptStarted = false;
    float blend = 0.0f, lastBump = 0.0f, ceiling = 1.0f;
    float fast[settingCount] = {};
    uint lapsSeen = 0, crashesSeen = 0;
    bool lapClean = true;
    std::atomic<uint> crashes = 0;      // counted by Tick: resets and new wall contacts
    const char* crashWhy = "";
    float crashAt = 0.0f;
    bool touchingWall = false;

    void StartAdapt()
    {
        for (int i = 0; i < settingCount; i++)
            fast[i] = *settings[i].value;
        blend = lastBump = 0.0f;
        ceiling = 1.0f;
        crashesSeen = crashes;
        lapsSeen = CountLaps();
        lapClean = true;
        adaptStarted = true;
        ApplyBlend();
        Log("AI driver: adaptive, blend 0.000 (slow)");
    }

    void StopAdapt()
    {
        for (int i = 0; i < settingCount; i++)
            *settings[i].value = fast[i];
        adaptStarted = false;
    }

    void ApplyBlend()
    {
        for (int i = 0; i < settingCount; i++)
            *settings[i].value = settings[i].slow + (fast[i] - settings[i].slow) * blend;
    }

    uint CountLaps()
    {
        World::Entity vehicle = world.GetSystem<RCBuggy::Driver>().FindVehicle(&world);
        auto& cars = world.GetSystem<RCBuggy::LapTimer>().cars;
        auto car = vehicle.IsValid() ? cars.find(vehicle.id) : cars.end();
        return car != cars.end() ? car->second.count : 0;
    }

    // Bisection: a crash makes its blend the ceiling and takes back half of the last move up; a lap
    // without one moves half way to the ceiling.
    void Adapt(RCBuggy::Driver& driver)
    {
        if (!adaptStarted)
            StartAdapt();
        if (crashes != crashesSeen)
        {
            crashesSeen = crashes;
            ceiling = std::min(ceiling, blend);
            blend = std::max(0.0f, blend - 0.5f * lastBump);
            lapClean = false;
            ApplyBlend();
            Log("AI driver: crash ({} at {:.1f} m), blend {:.3f}, ceiling {:.3f}", crashWhy, crashAt, blend, ceiling);
        }
        uint laps = CountLaps();
        if (laps > lapsSeen)
        {
            lapsSeen = laps;
            if (lapClean)
            {
                if (ceiling - blend < 0.01f * ceiling && ceiling < 1.0f)
                {
                    ceiling = 1.0f;
                    Log("AI driver: at the ceiling, lifted to 1");
                }
                lastBump = 0.5f * (ceiling - blend);
                blend += lastBump;
                ApplyBlend();
                Log("AI driver: clean lap, blend {:.3f}", blend);
            }
            lapClean = true;
        }
    }

    // One crash per incident: touches within `crashGap` seconds of the last one are the same crash.
    static constexpr float crashGap = 1.0f;
    float sinceCrash = 1.0e9f;

    void Crash(const char* why, float at)
    {
        if (sinceCrash < crashGap)
            return;
        sinceCrash = 0.0f;
        crashWhy = why;
        crashAt = at;
        crashes++;
    }

    // A rigid contact on the tires or the body (tub, shell, wing), as the collision code counted them last frame: walls,
    // another car, the car on its side. Floor contacts (the tire model's ground, the tub bottoming
    // out on a landing) are not in it.
    // Penetrating, or speculative within `wallGap`: Jolt often stops a hit before the shapes overlap.
    // The counts are for every car together: one car on track for now.
    static constexpr float wallGap = 0.002f;    // m
    // nullptr, or what touched: "tire", "tub", "shell", "wing", each maybe "(near)"
    static const char* TouchesWall()
    {
        const RCBuggy::CollisionDebug& d = RCBuggy::collisionDebug;
        const int parts[4] = { RCBuggy::partTire, RCBuggy::partTub, RCBuggy::partShell, RCBuggy::partWing };
        const char* touchNames[4] = { "tire", "tub", "shell", "wing" };
        const char* nearNames[4] = { "tire (near)", "tub (near)", "shell (near)", "wing (near)" };
        for (int i = 0; i < 4; i++)
            if (d.lastWallTouching[parts[i]] > 0) return touchNames[i];
        for (int i = 0; i < 4; i++)
            if (d.lastWallGap[parts[i]] < wallGap) return nearNames[i];
        return nullptr;
    }

    struct Path
    {
        std::shared_ptr<TrackGen::Build> build;
        World::Entity track;
        float3 origin, axisX, axisZ;    // track local XZ -> world
        int dir = 1;                    // +1: along the sample order, -1: against it
    };

    std::vector<float> profile;     // target speed per centerline sample
    float stuckTime = 0.0f;
    float smoothDemand = 0.0f;      // the throttle demand after the smoothing filter
    float tractionCap = 1.0f;       // traction control's throttle ceiling
    float lowestCap = 1.0f;         // its lowest since the last -aiDrive report
    uint resets = 0;
    const char* resetWhy = "";
    float arc = 0.0f, resetAt = 0.0f;     // metres along the centerline from sample 0
    int lastNearest = -1;                   // -1: search the whole centerline
    const TrackGen::Build* lastBuild = nullptr;
    static constexpr float trackWindow = 3.0f;
    static constexpr float smallKicker = 0.2f;     // m

    // -aiDrive
    bool launched = false;
    uint lapsLogged = 0;
    uint resetsLogged = 0;
    int lastReport = -1;
    std::chrono::steady_clock::time_point launchTime;
    std::ofstream launchLog;

    template<typename... Args>
    void Log(std::string_view format, Args&&... args)
    {
        std::string line = std::vformat(format, std::make_format_args(args...));
        IOs::Log(line);
        launchLog << line << std::endl;
    }

    // -aiDrive: the track's jumps, once per build (written by Tick, logged by LaunchOption).
    std::string jumpList;
    std::atomic<bool> jumpListReady = false;

    void DescribeJumps(const TrackGen::Build& b, const Components::Track& track)
    {
        if (jumpListReady)
            return;
        jumpList.clear();
        for (const TrackGen::JumpPreview& jump : b.jumps)
        {
            if (jump.index >= TRACK_MAX_JUMPS)
                continue;
            uint type = std::min(track.jumpType[jump.index], (uint)TrackGen::jumpTypeCount - 1);
            bool straight = !(type == TrackGen::jumpKicker && track.jumpHeight[jump.index] < smallKicker);
            bool takeOffOnly = type == TrackGen::jumpTabletop || type == TrackGen::jumpSteps;
            jumpList += std::format("AI driver: jump {} {} {:.2f} m high at {:.1f} m{}\n", jump.index, TrackGen::jumpTypeNames[type],
                track.jumpHeight[jump.index], Nearest(b, jump.centre) * b.ds,
                !straight ? "" : takeOffOnly ? ", taken straight up to the take-off" : ", taken straight");
        }
        jumpListReady = true;
    }

    void LaunchOption(RCBuggy::Driver& driver, const char* seconds)
    {
        if (jumpListReady)
        {
            launchLog << jumpList;
            IOs::Log(jumpList);
            jumpListReady = false;
        }
        if (!launched)
        {
            launched = true;
            launchTime = std::chrono::steady_clock::now();
            launchLog.open("..\\..\\aiDrive.txt");
            editorState.show = false;
        }
        if (!driving && !driver.autopilot)
            Start(driver);

        World::Entity vehicle = driver.FindVehicle(&world);
        auto& cars = world.GetSystem<RCBuggy::LapTimer>().cars;
        auto car = vehicle.IsValid() ? cars.find(vehicle.id) : cars.end();
        if (car != cars.end() && car->second.count > lapsLogged)
        {
            lapsLogged = car->second.count;
            Log("AI driver: lap {} {:.3f} s (best {:.3f} s, resets {})", lapsLogged, car->second.laps.front(), car->second.best, resets);
        }

        if (resets > resetsLogged)
        {
            resetsLogged = resets;
            Log("AI driver: reset at {:.1f} m ({})", resetAt, resetWhy);
        }

        double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - launchTime).count();
        if ((int)elapsed / 5 != lastReport)
        {
            lastReport = (int)elapsed / 5;
            Log("AI driver: {:.0f} s {} speed {:.1f} / {:.1f} m/s offset {:+.2f} m at {:.1f} m, traction cap down to {:.2f}", elapsed, status, speed, targetSpeed, offset, arc, lowestCap);
            lowestCap = 1.0f;
        }
        if (*seconds != 0 && elapsed > atof(seconds))
        {
            Log("AI driver: {} laps in {:.0f} s, resets {}{}", lapsLogged, elapsed, resets, adaptive ? std::format(", blend {:.3f}", blend) : std::string());
            engine.Quit();
        }
    }

    void Start(RCBuggy::Driver& driver)
    {
        driving = true;
        stuckTime = 0.0f;
        lastNearest = -1;
        driver.autopilot = [this](World::Entity vehicle, float dt) { return Tick(vehicle, dt); };
    }

    void Stop(RCBuggy::Driver& driver)
    {
        driving = false;
        driver.autopilot = nullptr;
    }

    // The throttle ceiling: down while a driven wheel on the ground spins past tractionSlip x the
    // tire's peak slip ratio under throttle, back up while they grip.
    float TractionControl(const RCBuggy::Runtime& rt, float dt)
    {
        const float cutRate = 4.0f, recoverRate = 2.0f, floor = 0.2f;     // per second, per second, lowest cap
        float limit = tractionSlip * (float)rt.P.tirePeakSlipRatio;
        bool spinning = false;
        for (int i = rt.P.fourWD ? 0 : 2; i < 4; i++)
            spinning |= rt.corner[i].contact && rt.corner[i].slipRatio > limit;
        tractionCap = spinning && throttle > 0.0f ? std::max(floor, tractionCap - cutRate * dt) : std::min(1.0f, tractionCap + recoverRate * dt);
        lowestCap = std::min(lowestCap, tractionCap);
        return tractionCap;
    }

    // RCBuggy::Driver::autopilot, parallel phase: reads the car and the track, writes the inputs.
    bool Tick(World::Entity vehicle, float dt)
    {
        RCBuggy::Driver& driver = world.GetSystem<RCBuggy::Driver>();
        RCBuggy::Runtime* rt = world.GetSystem<RCBuggy::Manager>().Find(vehicle);
        if (rt == nullptr || !rt->built)
            return Idle(vehicle, "waiting for the car");

        float3 position;
        quaternion rotation;
        PhysicsGetWorldPose(vehicle, position, rotation);
        float4x4 matrix = float4x4(normalize(rotation));
        float3 forward3 = float3((float)matrix[2].x, (float)matrix[2].y, (float)matrix[2].z);

        speed = rt->forwardSpeed;
        sinceCrash += dt;
        stuckTime = fabsf(speed) < 1.0f && throttle > 0.5f ? stuckTime + dt : 0.0f;    // pushing, not moving
        const char* reset = ios.keys.pressed[VK_R] || ios.controller.reset ? "asked"
            : (float)position.y < RCBuggy::Driver::fallOffHeight ? "fell off"
            : stuckTime > 2.0f ? "stuck" : nullptr;
        if (reset)
        {
            resetWhy = reset;
            resetAt = arc;
            Crash(reset, arc);
            driver.ResetVehicle(vehicle);
            stuckTime = 0.0f;
            lastNearest = -1;
            resets++;
            return Idle(vehicle, "reset");
        }

        Path path;
        if (!FindPath(position, path))
            return Idle(vehicle, "no track");
        const TrackGen::Build& b = *path.build;

        TrackGen::V2 car = ToTrack(path, position - path.origin);
        TrackGen::V2 heading = TrackGen::Normalize(ToTrack(path, forward3));
        if (lastBuild != &b || lastNearest >= (int)b.pts.size())
        {
            lastNearest = -1;
            if (launched)
                DescribeJumps(b, path.track.Get<Components::Track>());
        }
        lastBuild = &b;
        int nearest = lastNearest < 0 ? Nearest(b, car) : NearestAround(b, car, lastNearest, trackWindow);
        lastNearest = nearest;

        // drive the way the start line points, else the way the car faces
        TrackGen::V2 wanted = b.hasStart ? b.startDir : heading;
        int at = b.hasStart ? Nearest(b, b.startPos) : nearest;
        path.dir = TrackGen::Dot(b.tans[at], wanted) >= 0.0f ? 1 : -1;

        const Components::Track& track = path.track.Get<Components::Track>();
        BuildProfile(b, track, path.dir);

        arc = nearest * b.ds;
        const char* wall = TouchesWall();
        if (wall && !touchingWall)
            Crash(wall, arc);
        touchingWall = wall != nullptr;
        offset = TrackGen::Cross(b.tans[nearest], car - b.pts[nearest]);

        float lookahead = std::max(minLookahead, lookaheadTime * fabsf(speed));
        TrackGen::V2 target = b.pts[Ahead(b, nearest, path.dir, lookahead)];
        bool onJump = false, overJump = false;
        TrackGen::V2 jumpAxis = heading;
        float approach = std::max(jumpApproach, jumpApproachTime * fabsf(speed));
        for (const TrackGen::JumpPreview& jump : b.jumps)
        {
            if (jump.index >= TRACK_MAX_JUMPS || (track.jumpType[jump.index] == TrackGen::jumpKicker && track.jumpHeight[jump.index] < smallKicker))
                continue;
            JumpBox box = Box(b, track, jump, path.dir);
            box.end = box.straightEnd;
            float along = TrackGen::Dot(car - box.centre, box.axis);
            float reach = box.end - box.start + approach;     // this stretch of the track, not one passing nearby
            if (ArcDistance(b, nearest, box.sample) > reach || !box.Covers(car, b.hws[nearest], approach))
                continue;
            onJump = true;
            jumpAxis = box.axis;
            overJump = along >= box.start;
            target = box.centre + box.axis * (along + lookahead);
        }
        bool airborne = true;
        for (const RCBuggy::Corner& corner : rt->corner)
            airborne = airborne && !corner.contact;
        float offLine = offset * (float)path.dir;     // metres left of the line, driving the way the car goes
        if (onJump)
            offLine = 0.0f;     // the jump's axis, not the centerline
        TrackGen::V2 right = { heading.y, -heading.x };
        float headingError = atan2f(TrackGen::Dot(jumpAxis, right), TrackGen::Dot(jumpAxis, heading));    // + = the axis is to the right
        steering = overJump && airborne ? 0.0f
            : std::clamp(Pursue(car, heading, target) + centering * offLine + jumpHeading * headingError, -1.0f, 1.0f);

        targetSpeed = LowestAhead(b, nearest, path.dir, speedPreview * fabsf(speed));
        float topSpeed = TopSpeed(rt->P);
        float over = speed - targetSpeed;
        float demand = over <= 0.0f ? std::min(1.0f, targetSpeed / topSpeed - speedGain * over)
            : over < coastMargin || speed < 0.5f ? 0.0f    // coast; never reverse
            : std::max(-1.0f, -speedGain * (over - coastMargin));
        demand = std::max(demand, -maxBrake * (1.0f - 0.5f * fabsf(steering)));
        smoothDemand += (demand - smoothDemand) * (throttleSmoothing > dt ? dt / throttleSmoothing : 1.0f);
        float ramp = throttleRamp * fabsf(steering);
        float rise = ramp > 0.0f ? dt / ramp : 2.0f;
        throttle = std::min(smoothDemand, std::max(throttle, 0.0f) + rise);
        throttle = std::min(throttle, TractionControl(*rt, dt));

        status = "driving";
        RCBuggy::Driver::SetInput(vehicle, throttle, steering);
        return true;
    }

    // Pure pursuit: steering for the arc from the car, along its heading, through the target.
    float Pursue(TrackGen::V2 car, TrackGen::V2 heading, TrackGen::V2 target) const
    {
        TrackGen::V2 toTarget = target - car;
        TrackGen::V2 right = { heading.y, -heading.x };
        float lateral = TrackGen::Dot(toTarget, right);
        float along = TrackGen::Dot(toTarget, heading);
        float distance2 = std::max(TrackGen::Dot(toTarget, toTarget), 1.0e-4f);
        float curvature = along > 0.0f ? 2.0f * lateral / distance2 : (lateral >= 0.0f ? 1.0f : -1.0f) / fullLockRadius;
        return std::clamp(curvature * fullLockRadius, -1.0f, 1.0f);
    }

    bool Idle(World::Entity vehicle, const char* why)
    {
        status = why;
        throttle = steering = smoothDemand = 0.0f;
        tractionCap = 1.0f;
        RCBuggy::Driver::SetInput(vehicle, 0.0f, 0.0f);
        return true;
    }

    // The built track whose centerline passes closest to the car.
    static bool FindPath(float3 position, Path& path)
    {
        float best = FLT_MAX;
        for (auto& [key, rec] : world.GetSystem<RCBuggy::TrackBuilder>().records)
        {
            if (rec.gym || !rec.build || !rec.build->ok || rec.build->pts.size() < 2 || !rec.track.IsValid())
                continue;
            float4x4 m = ComputeWorldMatrix(rec.track);
            Path candidate;
            candidate.build = rec.build;
            candidate.track = rec.track;
            candidate.origin = float3(m[3].xyz);
            candidate.axisX = float3(m[0].xyz);
            candidate.axisZ = float3(m[2].xyz);
            TrackGen::V2 car = ToTrack(candidate, position - candidate.origin);
            const TrackGen::Build& b = *rec.build;
            TrackGen::V2 d = car - b.pts[Nearest(b, car)];
            float distance = TrackGen::Dot(d, d);
            if (distance < best)
            {
                best = distance;
                path = candidate;
            }
        }
        return path.build != nullptr;
    }

    // world offset -> track local XZ (the axes may carry a uniform scale)
    static TrackGen::V2 ToTrack(const Path& path, float3 v)
    {
        float x = (float)dot(v, path.axisX) / std::max((float)dot(path.axisX, path.axisX), 1.0e-12f);
        float z = (float)dot(v, path.axisZ) / std::max((float)dot(path.axisZ, path.axisZ), 1.0e-12f);
        return { x, z };
    }

    static int Nearest(const TrackGen::Build& b, TrackGen::V2 p)
    {
        int best = 0;
        float bestDistance = FLT_MAX;
        for (int i = 0; i < (int)b.pts.size(); i++)
        {
            TrackGen::V2 d = p - b.pts[i];
            float distance = TrackGen::Dot(d, d);
            if (distance < bestDistance)
            {
                bestDistance = distance;
                best = i;
            }
        }
        return best;
    }

    // The lowest target speed from sample i to `metres` ahead.
    float LowestAhead(const TrackGen::Build& b, int i, int dir, float metres) const
    {
        int n = (int)b.pts.size();
        int steps = std::min((int)(metres / std::max(b.ds, 1.0e-3f)) + 1, n);
        float lowest = profile[i];
        for (int k = 1; k <= steps; k++)
        {
            int j = i + dir * k;
            if (b.cyclic)
                j = (j % n + n) % n;
            else if (j < 0 || j >= n)
                break;
            lowest = std::min(lowest, profile[j]);
        }
        return lowest;
    }

    // Nearest sample within `metres` of sample `from`, both ways along the centerline.
    static int NearestAround(const TrackGen::Build& b, TrackGen::V2 p, int from, float metres)
    {
        int n = (int)b.pts.size();
        int steps = std::min((int)(metres / std::max(b.ds, 1.0e-3f)) + 1, n / 2);
        int best = from;
        float bestDistance = FLT_MAX;
        for (int k = -steps; k <= steps; k++)
        {
            int i = b.cyclic ? ((from + k) % n + n) % n : from + k;
            if (i < 0 || i >= n)
                continue;
            TrackGen::V2 d = p - b.pts[i];
            float distance = TrackGen::Dot(d, d);
            if (distance < bestDistance)
            {
                bestDistance = distance;
                best = i;
            }
        }
        return best;
    }

    // Metres along the centerline between two samples, the short way round on a closed track.
    static float ArcDistance(const TrackGen::Build& b, int i, int j)
    {
        int n = (int)b.pts.size();
        int steps = abs(i - j);
        if (b.cyclic)
            steps = std::min(steps, n - steps);
        return steps * b.ds;
    }

    // The sample `metres` further along the driving direction (wraps on a closed track, stops at the ends of an open one).
    static int Ahead(const TrackGen::Build& b, int i, int dir, float metres)
    {
        int n = (int)b.pts.size();
        int steps = (int)(metres / std::max(b.ds, 1.0e-3f) + 0.5f);
        int j = i + dir * steps;
        return b.cyclic ? ((j % n) + n) % n : std::clamp(j, 0, n - 1);
    }

    // Corner speed per sample, capped over whoops, then a backward pass (against the driving direction)
    // so each sample is slow enough to brake down to the next one: v^2 <= v_next^2 + 2 a ds. Twice
    // around a closed track.
    void BuildProfile(const TrackGen::Build& b, const Components::Track& track, int dir)
    {
        const float g = 9.81f;
        int n = (int)b.pts.size();
        profile.resize(n);
        for (int i = 0; i < n; i++)
        {
            float k = fabsf(b.curv[i]);
            profile[i] = k > 1.0e-4f ? std::min(maxSpeed, sqrtf(lateralGrip * g / k)) : maxSpeed;
        }
        for (const TrackGen::JumpPreview& jump : b.jumps)
            if (jump.index < TRACK_MAX_JUMPS && track.jumpType[jump.index] == TrackGen::jumpWhoops)
            {
                JumpBox box = Box(b, track, jump, dir);
                for (int i = 0; i < n; i++)
                    if (box.Covers(b.pts[i], b.hws[i], 0.0f))
                        profile[i] = std::min(profile[i], whoopsSpeed);
            }
        if (!b.cyclic)
            profile[dir > 0 ? n - 1 : 0] = 0.0f;

        float brake2 = 2.0f * brakeDecel * g * b.ds;
        int passes = b.cyclic ? 2 * n : n - 1;
        int i = dir > 0 ? n - 1 : 0;
        for (int step = 0; step < passes; step++)
        {
            int previous = b.cyclic ? (i - dir + n) % n : i - dir;
            profile[previous] = std::min(profile[previous], sqrtf(profile[i] * profile[i] + brake2));
            i = previous;
        }
    }

    // A jump's footprint in its own frame, its axis pointing the way the car drives over it.
    struct JumpBox
    {
        TrackGen::V2 centre, axis;
        int sample = 0;                                         // the centerline sample nearest its centre
        float start = 0.0f, end = 0.0f, halfWidth = 0.0f;     // along the axis, from the centre
        float straightEnd = 0.0f;                               // where taking it straight on ends

        // p (a point of the road `roadHalfWidth` wide there) is over the footprint or less than `before` metres ahead of it
        bool Covers(TrackGen::V2 p, float roadHalfWidth, float before) const
        {
            float along = TrackGen::Dot(p - centre, axis);
            float across = TrackGen::Dot(p - centre, TrackGen::Left(axis));
            return along >= start - before && along <= end && fabsf(across) <= halfWidth + roadHalfWidth;
        }
    };

    static JumpBox Box(const TrackGen::Build& b, const Components::Track& track, const TrackGen::JumpPreview& jump, int dir)
    {
        JumpBox box;
        box.sample = Nearest(b, jump.centre);
        float sign = TrackGen::Dot(jump.dir, b.tans[box.sample]) * dir >= 0.0f ? 1.0f : -1.0f;
        box.centre = jump.centre;
        box.axis = jump.dir * sign;
        float a = TrackGen::Dot(jump.corners[0] - jump.centre, box.axis);
        float c = TrackGen::Dot(jump.corners[1] - jump.centre, box.axis);
        box.start = std::min(a, c);
        box.end = std::max(a, c);
        box.halfWidth = fabsf(TrackGen::Dot(jump.corners[3] - jump.centre, TrackGen::Left(jump.dir)));
        uint type = track.jumpType[jump.index];
        float takeOff = sign > 0.0f ? track.jumpUpLength[jump.index] : track.jumpDownLength[jump.index];
        box.straightEnd = type == TrackGen::jumpTabletop || type == TrackGen::jumpSteps ? std::min(box.start + takeOff, box.end) : box.end;
        return box;
    }

    // no-load speed at full throttle: motor kv x battery, through the gearing, on the rear tires
    static float TopSpeed(const RCBuggy::Params& P)
    {
        double v = P.kvRad * P.batteryVoltage / std::max(P.gearTotal, 1.0e-3) * P.end[1].radius;
        return (float)std::max(v, 1.0);
    }

};

// The AI's readouts and tuning, while it drives.
class AIDriverWindow : public GameWindow
{
    AIDriver& ai;
public:
    AIDriverWindow(AIDriver& ai) : ai(ai) {}

    void Update() override
    {
        if (!ai.driving)
            return;
        ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - 24.0f, viewport->WorkPos.y + viewport->WorkSize.y - 24.0f),
            ImGuiCond_Always, ImVec2(1.0f, 1.0f));
        if (!ImGui::Begin("AI driver##game", nullptr, GameWindow::baseFlags | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove))
        {
            ImGui::End();
            return;
        }
        bool font = GameStyle::PushFont(GameStyle::fontSmall, 1.25f);
        ImGui::TextColored(GameStyle::gold, "AI driving (I to stop): %s", ai.status);
        ImGui::Text("speed %5.1f / %5.1f m/s   offset %+5.2f m", ai.speed, ai.targetSpeed, ai.offset);
        ImGui::Text("throttle %+5.2f   steering %+5.2f   traction cap %.2f", ai.throttle, ai.steering, ai.tractionCap);
        if (ImGui::Checkbox("adaptive (slow -> fast)", &ai.adaptive) && !ai.adaptive && ai.adaptStarted)
            ai.StopAdapt();
        if (ai.adaptive)
            ImGui::Text("blend %.3f / ceiling %.3f   last crash: %s at %.1f m", ai.blend, ai.ceiling, ai.crashWhy, ai.crashAt);
        else
            for (AIDriver::Setting& setting : ai.settings)
            {
                ImGui::SetNextItemWidth(220.0f);
                ImGui::SliderFloat(setting.name, setting.value, setting.min, setting.max, setting.format);
            }
        GameStyle::PopFont(font);
        ImGui::End();
    }
};
}
