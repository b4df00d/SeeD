#pragma once

// AI drivers: they drive the opponents (Opponents.h) and, once I is pressed, the player's car along the
// track's centerline. Everything about the AI lives in this file. A system, runs after RCBuggy::Driver,
// which hands the player's car over through its autopilot hook. The panel is AIDriverWindow.
//
//   steering: pure pursuit -- aim at the centerline point `lookahead` metres ahead, turn on the arc
//             through it (curvature 2 * lateral / distance^2), steering = curvature * fullLockRadius,
//             plus `centering` x the distance off the line, back toward it (a Stanley cross-track term).
//   throttle: a speed profile along the centerline -- `max speed` x what was learned there (below),
//             lowered before each slow place so the car can brake down to it (backward pass) --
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
//   learning: every speed is learned, from half the max speed (LearnedTrack), 0..1: less on the way to where the car's rear slid
//             out, where it hit a wall or left the road, where it had to be reset; more where it held the learned
//             speed without trouble. Nothing is planned from the track's shape.
//             Only in a learning session, or in the first run of a car on a track (LearnedTrack::learning), at level 0.
//             The player is warned until the track had a proper session (AIDriver::Taught).
//             A jump learns which take-off speeds clear it instead (LearnedTrack::Jump): slower can be worse there.
//   level:    0 drives at the learned speed. A higher one is slower in the corners, down to `slowestShare` of what was
//             learned there and never less, and keeps its speed flat out and on the jumps (LearnedTrack::LevelShare).
//   mistakes: the higher the level, the more often a driver makes one. In a corner it turns too little or too much,
//             then often slows down a little while it corrects; on a straight it goes too fast or too slow for a moment.
//             A car that is learning makes none.
//   jumps:    from `jump approach time` x speed (at least `jump approach` metres) before a jump, pursue the jump's own axis instead of the
//             centerline, over its footprint too, and hold the wheels straight while airborne: a jump
//             is taken straight on. On the ground, `jump heading` also turns the car to face the axis.
//             Kickers under `smallKicker` high are driven like the road; tabletops and steps only up
//             to the end of their take-off ramp (they are often laid in corners).
//   The AI does not see the other cars, and they pass through each other (RCBuggy::NoCarFilter).
//   Falling off and being stuck reset a car through RCBuggy::Driver::ResetVehicle, as R does the player's.
//   The car's place on the centerline is followed from frame to frame (`trackWindow` metres around
//   the last one), so a nearby stretch of another part of the track is never taken for it. A full
//   search only when starting, after a reset and when the track is rebuilt.
//
// -aiDrive[=seconds]: starts play with the AI driving the player's car and the editor hidden, logs every lap and crash (also to
//   aiDrive.txt at the repo root), quits after that many seconds of driving.
// -aiFast: fixed 1/60 s frames without vsync, as fast as they render: a long -aiDrive takes less time.
// -aiSet=name=value,...: tuning values at launch, named as in the panel ("-aiSet=max speed=15,braking=1.2").
// -aiForget: starts with nothing learned, and does not save what is.
//
// Pure pursuit: R. C. Coulter, "Implementation of the Pure Pursuit Path Tracking Algorithm", CMU-RI-TR-92-01, 1992.
namespace RCBuggy
{
struct AITuning
{
    float maxSpeed = 12.0f;         // m/s
    float brakeDecel = 1.3f;        // g, planned slowing down (mostly coasting)
    float fullLockRadius = 3.0f;    // m, turning radius at full steering: the steering gain (steering = curvature x this)
    float lookaheadTime = 0.52f;    // s of travel; 0.45 to 0.55 suits every car, less or more is worse for all of them
    float centering = 0.0f;         // steering per metre off the centerline, on top of pure pursuit
    float minLookahead = 0.6f;      // m
    float speedGain = 0.3f;         // throttle per m/s of speed error
    float speedPreview = 0.2f;      // s of travel: the target is the lowest speed over that much track ahead
    float throttleSmoothing = 0.08f;  // s, time constant of the throttle filter
    float maxBrake = 0.6f;          // brake input cap, 0..1 (halved at full lock)
    float coastMargin = 2.5f;       // m/s over the target speed that is coasted off, not braked
    float jumpApproach = 1.5f;      // m before a jump where the car lines up on its axis, at least
    float jumpApproachTime = 0.65f;  // s of travel before a jump where the car lines up on its axis
    float jumpHeading = 1.0f;       // steering per radian between the car's heading and a jump's axis
    float throttleRamp = 0.3f;      // s from 0 to full throttle at full lock, scaled down with the steering
    float tractionSlip = 1.5f;      // x the tire's peak slip ratio: a driven wheel spinning past it cuts the throttle
    float mistakes = 0.0133f;       // per second and level of the opponents: Expert, level 0, makes none

    struct Setting { const char* name; float* value; float min, max; const char* format; };
    const Setting settings[17] = {
        { "max speed", &maxSpeed, 1.0f, 30.0f, "%.1f m/s" },
        { "braking", &brakeDecel, 0.1f, 3.0f, "%.2f g" },
        { "jump approach", &jumpApproach, 0.0f, 5.0f, "%.2f m" },
        { "jump approach time", &jumpApproachTime, 0.0f, 2.0f, "%.2f s" },
        { "jump heading", &jumpHeading, 0.0f, 3.0f, "%.2f /rad" },
        { "full lock radius", &fullLockRadius, 0.2f, 6.0f, "%.2f m" },
        { "lookahead", &lookaheadTime, 0.05f, 1.5f, "%.2f s" },
        { "centering", &centering, 0.0f, 2.0f, "%.2f /m" },
        { "min lookahead", &minLookahead, 0.1f, 3.0f, "%.2f m" },
        { "speed gain", &speedGain, 0.0f, 2.0f, "%.2f /(m/s)" },
        { "speed preview", &speedPreview, 0.0f, 2.0f, "%.2f s" },
        { "throttle smoothing", &throttleSmoothing, 0.0f, 1.0f, "%.2f s" },
        { "max brake", &maxBrake, 0.0f, 1.0f, "%.2f" },
        { "coast margin", &coastMargin, 0.0f, 5.0f, "%.1f m/s" },
        { "throttle ramp", &throttleRamp, 0.0f, 1.0f, "%.2f s" },
        { "traction slip", &tractionSlip, 0.5f, 10.0f, "%.2f x peak" },
        { "mistakes", &mistakes, 0.0f, 0.5f, "%.4f /s" },
    };

    AITuning() {}
    AITuning(const AITuning&) = delete;     // settings points into this one

    // "name=value,name=value"
    void Apply(std::string values)
    {
        std::replace(values.begin(), values.end(), ',', '\n');
        std::istringstream in(values);
        std::string line;
        while (std::getline(in, line))
        {
            size_t equal = line.find('=');
            const Setting* found = nullptr;
            for (const Setting& setting : settings)
                if (equal != std::string::npos && line.substr(0, equal) == setting.name)
                    found = &setting;
            if (found)
                *found->value = (float)atof(line.c_str() + equal + 1);
            else
                IOs::Log("AI driver: unknown setting '{}'", line);
        }
    }
};

// The speeds along a track and over its jumps.
struct LearnedSpeeds
{
    static constexpr int pointCount = 64;
    struct Point
    {
        float pace = 0.5f;              // slowest..1: starts careful, and clean passes speed it up quickly until the first trouble
        float ceiling = 1.0f;           // just under the speed that led to trouble
        float calm = 1.0f;              // x the steps over the ceiling, halved by each trouble: the pace settles
        int clean = 0;                  // passes without trouble in a row
    };
    Point points[pointCount];

    // What came of each take-off speed at one jump. Slower is not safer there: too slow falls short of
    // the landing, too fast flies past it.
    struct Jump
    {
        static constexpr int speedCount = 16;       // 1 m/s apart
        static constexpr float crashTime = 6.0f;    // s lost by a crash
        static constexpr float memory = 0.9f;       // of what was tried, per try: an old crash is worth another go
        static constexpr float runUp = 3.0f;        // m driven at about the take-off speed
        float clean[speedCount] = {}, crashed[speedCount] = {};

        // The speed expected to lose the least time. One never tried is taken for clean, one next to a crash for half as bad.
        float Best() const
        {
            int best = speedCount - 1;
            float least = FLT_MAX;
            for (int v = speedCount - 1; v >= 2; v--)
            {
                float good = clean[v], bad = crashed[v];
                for (int k : { v - 1, std::min(v + 1, speedCount - 1) })
                {
                    good += 0.5f * clean[k];
                    bad += 0.5f * crashed[k];
                }
                float lost = crashTime * bad / (good + bad + 1.0f) + runUp / (float)v;
                if (lost < least)
                {
                    least = lost;
                    best = v;
                }
            }
            return (float)best;
        }

        // Taken at `speed` when `asked` was wanted: what is between them cannot be had, and gave the same.
        void Tried(float speed, float asked, float cleanShare, float crashShare)
        {
            int from = std::clamp((int)lroundf(std::min(speed, asked)), 0, speedCount - 1);
            int to = std::clamp((int)lroundf(std::max(speed, asked)), 0, speedCount - 1);
            for (int v = 0; v < speedCount; v++)
            {
                clean[v] *= memory;
                crashed[v] *= memory;
            }
            for (int v = from; v <= to; v++)
            {
                clean[v] += cleanShare;
                crashed[v] += crashShare;
            }
        }
    };
    Jump jumps[TRACK_MAX_JUMPS];
};

// What the AI knows of one track with one car: at points evenly spread along the lap, the speed it may
// carry there, 0..1 of the max speed. Kept in <project>\AILearned, a text file per car and
// track shape. Every AI driving that car on that track learns into the same one.
// `lap` is a place on the centerline, 0..1 along its samples.
struct LearnedTrack : LearnedSpeeds
{
    static constexpr float slowest = 0.15f;
    static constexpr float lowestCarried = 0.5f;    // x the learned pace: a car slower than that was held up, not driving to it
    static constexpr float ceilingCut = 0.3f;       // of the cut, off the speed that led to trouble: the new ceiling
    static constexpr float knownLead = 0.5f;        // of the slowed way to a crash: the part nearest to it, where the ceiling comes down too
    static constexpr float firstLaps = 5.0f;        // driven by a car learning on its own: races do not change it any more
    static constexpr float comeBack = 0.3f;         // of the way back to the ceiling, per clean pass
    static constexpr float step = 0.003f;           // over the ceiling
    static constexpr float slowestShare = 0.6f;     // of the learned pace, what the slowest driver keeps in the slowest corner

    // What a driver of `level` keeps of the learned pace: all of it flat out or at level 0.
    static float LevelShare(float pace, float level) { return slowestShare + (1.0f - slowestShare) * powf(pace, level); }

    LearnedSpeeds best;                 // those the fastest lap was driven at: what is kept of the learning
    float bestLap = FLT_MAX;            // s, while learning
    std::string file;
    uint64_t track = 0;                 // its shape
    bool changed = false;
    float laps = 0.0f;                  // driven while learning
    bool taught = false;                // by a proper learning session
    bool learning = true;               // for this run: it knew too little when it was loaded

    // Between the two points around `lap`.
    float Pace(float lap) const
    {
        float x = lap * pointCount;
        int i = (int)x;
        float t = x - (float)i;
        return points[i % pointCount].pace * (1.0f - t) + points[(i + 1) % pointCount].pace * t;
    }

    static int PointAt(float lap) { return (int)(lap * pointCount + 0.5f) % pointCount; }

    // How much of a slowdown applies `before` a crash (1 = the lead): not at its own place, in full from a third of the lead, fading out by 1.5.
    static float Approach(float before) { return std::clamp(std::min(3.0f * before, 3.0f - 2.0f * before), 0.0f, 1.0f); }

    // Slows by `cut` (0..1) the way to a crash, `lead` (fraction of the lap) long, not the crash's own place: the speed that
    // caused it was carried in from before. The far part of it comes back to its speed in a few laps, the near part remembers.
    // `carried`: the pace the car had at each point. The cut is from there when it was under the learned one,
    // which on a straight is often more than the motor can do.
    void Slow(float lap, float lead, int dir, float cut, const float (&carried)[pointCount])
    {
        for (int i = 0; i < pointCount; i++)
        {
            float before = (lap - (float)i / pointCount) * dir;
            before = (before - floorf(before)) / lead;     // driven from the point to the crash
            float slowed = Approach(before), known = Approach(before / knownLead);
            if (slowed <= 0.0f)
                continue;
            Point& p = points[i];
            float held = std::max(carried[i], lowestCarried * p.pace);
            p.pace = std::max(slowest, p.pace + (std::min(held, p.pace) * (1.0f - cut) - p.pace) * slowed);
            p.ceiling = std::max(p.pace, p.ceiling + (std::min(held, p.ceiling) * (1.0f - ceilingCut * cut) - p.ceiling) * known);
            p.calm *= 1.0f - 0.5f * known;
            if (slowed > 0.5f)
                p.clean = 0;
            changed = true;
        }
    }

    // A pass without trouble: most of the way back to the ceiling in a few laps, then over it in steps
    // that grow with each clean pass in a row, smaller where there was trouble often.
    void Raise(int point)
    {
        Point& p = points[point];
        p.clean++;
        p.pace = std::min(1.0f, p.pace + std::max(comeBack * (p.ceiling - p.pace), step * p.calm * (float)p.clean));
        p.ceiling = std::max(p.ceiling, p.pace);
        changed = true;
    }

    bool Load()
    {
        std::ifstream in(file);
        Point read[pointCount];
        for (Point& p : read)
            if (!(in >> p.pace >> p.ceiling >> p.calm >> p.clean))
                return false;
        std::copy(std::begin(read), std::end(read), points);
        for (Jump& jump : jumps)
            for (int v = 0; v < Jump::speedCount; v++)
                in >> jump.clean[v] >> jump.crashed[v];
        if (!(in >> laps >> taught))
            laps = firstLaps;       // a file from before they were written
        learning = laps < firstLaps;
        return true;
    }

    void Save()
    {
        if (!changed)
            return;
        changed = false;
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::path(file).parent_path(), ec);
        std::ofstream out(file);
        const LearnedSpeeds& kept = bestLap < FLT_MAX ? best : *this;
        for (const Point& p : kept.points)
            out << p.pace << " " << p.ceiling << " " << p.calm << " " << p.clean << "\n";
        for (const Jump& jump : kept.jumps)
        {
            for (int v = 0; v < Jump::speedCount; v++)
                out << jump.clean[v] << " " << jump.crashed[v] << " ";
            out << "\n";
        }
        out << laps << " " << taught << "\n";
        if (!out)
            IOs::Log("AI driver: cannot write {}", file);
    }

    void Forget()
    {
        std::fill(std::begin(points), std::end(points), Point());
        std::fill(std::begin(jumps), std::end(jumps), Jump());
        laps = 0.0f;
        bestLap = FLT_MAX;
        taught = false;
        learning = changed = true;
    }
};

// One AI at the wheel of one car.
class AICar
{
public:
    World::Entity vehicle;
    std::string name;
    float level = 0.0f;             // 0 as fast as it learned to, higher is slower
    float clumsiness = 0.0f;        // x the rate of mistakes
    std::minstd_rand random;        // of its mistakes
    bool playerCar = false;         // R and the pad reset it
    LearnedTrack* learned = nullptr;
    bool learning = false;          // it changes what is learned, else it only drives by it
    LearnedSpeeds lapSpeeds;        // when it started its lap: learning only changes a place once the car is past it
    double lapStart = -1.0;         // on the lap timer, -1: not looked at yet
    uint laps = 0;                  // timed
    TrackPath path;                 // of the last Drive

    // readouts
    float targetSpeed = 0.0f, speed = 0.0f, offset = 0.0f, throttle = 0.0f, steering = 0.0f, arc = 0.0f;
    float tractionCap = 1.0f;       // traction control's throttle ceiling
    const char* status = "";
    uint slides = 0, walls = 0, resets = 0;
    uint incidents = 0;             // troubles, those that follow from one another counted once
    std::string event;              // the troubles and mistakes of the last Drive, for the log

    // Reads the car and the track, writes the car's inputs and what it learns.
    void Drive(const AITuning& tuning, float dt)
    {
        RCBuggy::Driver& driver = world.GetSystem<RCBuggy::Driver>();
        RCBuggy::Runtime* rt = world.GetSystem<RCBuggy::Manager>().Find(vehicle);
        if (rt == nullptr || !rt->built)
            return Idle("waiting for the car");

        float3 position;
        quaternion rotation;
        PhysicsGetWorldPose(vehicle, position, rotation);
        float3 forward = float3(float4x4(normalize(rotation))[2].xyz);
        speed = rt->forwardSpeed;
        if (!path.Find(position, forward))
            return Idle("no track");
        const TrackGen::Build& b = *path.build;
        TrackGen::V2 car = path.PointToTrack(position);
        TrackGen::V2 heading = TrackGen::Normalize(path.ToTrack(forward));
        if (lastBuild != &b)
            nearest = -1;
        lastBuild = &b;
        nearest = nearest < 0 ? path.Nearest(car) : path.NearestAround(car, nearest, trackWindow);
        arc = nearest * b.ds;
        offset = path.Offset(car, nearest);

        if (learned == nullptr)
            return Idle("waiting for the learned track");
        CollectJumps();
        BuildProfile(tuning);

        bool stuck = Stuck(position, dt);
        bool asked = playerCar && (ios.keys.pressed[VK_R] || ios.controller.reset);
        const char* crash = (float)position.y < RCBuggy::Driver::fallOffHeight ? "fell off" : stuck ? "stuck" : nullptr;
        if (asked || crash)
        {
            if (crash)
                Trouble(crash, crashCut);
            driver.ResetVehicle(vehicle, crash != nullptr);
            passes.clear();
            nearest = lastPoint = jumping = lastSample = -1;
            sinceTrouble = troubleGap;
            sinceReset = 0.0f;
            resets++;
            return Idle("reset");
        }

        MakeMistakes(tuning.mistakes * clumsiness * dt);
        sinceMistake += dt;
        FollowJump(*rt, car, dt);
        Learn(*rt, position, float4x4(normalize(rotation))[1].y, dt);

        // where to aim: the centerline, or the axis of the jump the car is on or about to take
        float lookahead = std::max(tuning.minLookahead, tuning.lookaheadTime * fabsf(speed));
        int ahead = path.Ahead(nearest, lookahead);
        TrackGen::V2 target = b.pts[ahead];
        bool onJump = false, overJump = false;
        TrackGen::V2 jumpAxis = heading;
        float approach = std::max(tuning.jumpApproach, tuning.jumpApproachTime * fabsf(speed));
        for (const auto& [index, wholeBox] : jumps)
        {
            JumpBox box = wholeBox;
            box.end = box.straightEnd;
            float along = TrackGen::Dot(car - box.centre, box.axis);
            float reach = box.end - box.start + approach;     // this stretch of the track, not one passing nearby
            if (fabsf(path.ArcAhead(nearest, box.sample)) > reach || !box.Covers(car, b.hws[nearest], approach))
                continue;
            onJump = true;
            jumpAxis = box.axis;
            overJump = along >= box.start;
            target = box.centre + box.axis * (along + lookahead);
        }
        bool airborne = true;
        for (const RCBuggy::Corner& corner : rt->corner)
            airborne = airborne && !corner.contact;
        float offLine = onJump ? 0.0f : offset;
        TrackGen::V2 right = { heading.y, -heading.x };
        float headingError = atan2f(TrackGen::Dot(jumpAxis, right), TrackGen::Dot(jumpAxis, heading));    // + = the axis is to the right
        steering = overJump && airborne ? 0.0f
            : std::clamp(Pursue(tuning, car, heading, target) + tuning.centering * offLine + tuning.jumpHeading * headingError, -1.0f, 1.0f);

        targetSpeed = LowestAhead(tuning.speedPreview * fabsf(speed));
        if (!onJump && sinceMistake < mistakeTime)
        {
            steering = std::clamp(steering * steeringError, -1.0f, 1.0f);
            targetSpeed = std::min(maxSpeed, targetSpeed * speedError);
        }
        else if (!onJump && sinceMistake < mistakeTime + correctionTime)
            targetSpeed *= correctionSpeed;
        float over = speed - targetSpeed;
        float demand = over <= 0.0f ? std::min(1.0f, targetSpeed / TopSpeed(rt->P) - tuning.speedGain * over)
            : over < tuning.coastMargin || speed < 0.5f ? 0.0f    // coast; never reverse
            : std::max(-1.0f, -tuning.speedGain * (over - tuning.coastMargin));
        demand = std::max(demand, -tuning.maxBrake * (1.0f - 0.5f * fabsf(steering)));
        smoothDemand += (demand - smoothDemand) * (tuning.throttleSmoothing > dt ? dt / tuning.throttleSmoothing : 1.0f);
        float ramp = tuning.throttleRamp * fabsf(steering);
        float rise = ramp > 0.0f ? dt / ramp : 2.0f;
        throttle = std::min(smoothDemand, std::max(throttle, 0.0f) + rise);
        throttle = std::min(throttle, TractionControl(tuning, *rt, dt));

        status = "driving";
        RCBuggy::Driver::SetInput(vehicle, throttle, steering);
    }

private:
    static constexpr float trackWindow = 3.0f;      // m
    static constexpr float stuckTime = 1.5f;        // s under power, moving less than stuckDistance: stuck
    static constexpr float stuckDistance = 0.4f;    // m
    // off the pace, 0..1
    static constexpr float slideCut = 0.075f;       // the rear slid out
    static constexpr float wallCut = 0.15f;         // a wall touched, or the road left
    static constexpr float crashCut = 0.3f;         // it rolled over, even back onto its wheels, or ended in a reset
    static constexpr float rolledUp = 0.5f;         // upY of a car tipped 60 degrees
    static constexpr float slideAngle = 0.5f;       // rad between where both rear tires point and where they go: the rear is lost
    static constexpr float slideSpeed = 2.0f;       // m/s, at least
    static constexpr float troubleGap = 1.0f;       // s without trouble: the next one is another incident
    static constexpr float upToSpeedShare = 0.7f;   // x the target speed: the car is back in its lap
    static constexpr float rolling = 4.0f;          // m/s: so is one that fast, whatever the target
    static constexpr float provenTime = 2.0f;       // s without trouble after a place driven at its speed: it can take more
    static constexpr float settleTime = 0.5f;       // s after a reset, the car dropping on its wheels
    static constexpr float leadTime = 1.2f;         // s before trouble that led to it: what is slowed down
    static constexpr float minLead = 2.5f;          // m, at least
    static constexpr float heldSpeed = 0.95f;       // x the learned speed: reached, the place was driven at it

    std::vector<float> profile;         // the same for this driver's level, slowing down in time for each corner
    float3 stuckFrom = float3(0, 0, 0); // where the car was `sinceMoved` seconds under power ago
    float sinceMoved = 0.0f;
    float smoothDemand = 0.0f;          // the throttle demand after the smoothing filter
    int nearest = -1;                   // the car's centerline sample, -1: search the whole centerline
    const TrackGen::Build* lastBuild = nullptr;

    struct TrackJump { uint index; JumpBox box; };
    std::vector<TrackJump> jumps;       // of the track, without the kickers small enough to drive like the road
    void CollectJumps()
    {
        jumps.clear();
        for (const TrackGen::JumpPreview& jump : path.build->jumps)
            if (jump.index < TRACK_MAX_JUMPS && !path.IsRoad(jump))
                jumps.push_back({ jump.index, path.Box(jump) });
    }

    // The jump being taken, from its take-off ramp until the car has rolled `landedTime` after it: what
    // happens in between comes from the take-off speed.
    static constexpr float landedTime = 0.4f;
    int jumping = -1, troubleJump = -1; // index of the jump, and of the one the incident came from
    float takeOff = 0.0f, askedTakeOff = 0.0f, sinceJump = 0.0f;
    void FollowJump(const RCBuggy::Runtime& rt, TrackGen::V2 car, float dt)
    {
        bool airborne = true;
        for (const RCBuggy::Corner& corner : rt.corner)
            airborne = airborne && !corner.contact;
        sinceJump = airborne ? 0.0f : sinceJump + dt;
        for (const auto& [index, box] : jumps)
        {
            bool onRamp = !airborne && TrackGen::Dot(car - box.centre, box.axis) <= box.straightEnd
                && box.Covers(car, path.build->hws[nearest], 0.0f) && fabsf(path.ArcAhead(nearest, box.sample)) <= box.end - box.start;
            if (!onRamp || (jumping >= 0 && jumping != (int)index))
                continue;
            if (jumping < 0)
            {
                jumping = index;
                takeOff = 0.0f;
                askedTakeOff = upToSpeed ? learned->jumps[index].Best() : -1.0f;
            }
            takeOff = std::max(takeOff, speed);
            sinceJump = 0.0f;
        }
        if (jumping >= 0 && sinceJump > landedTime)
        {
            JumpEnded(jumping, 1.0f, 0.0f);
            jumping = -1;
        }
    }

    // A car still getting back up to speed was not driving to the asked one: only its own speed is to judge.
    void JumpEnded(int jump, float cleanShare, float crashShare)
    {
        if (learning)
        {
            learned->jumps[jump].Tried(takeOff, askedTakeOff < 0.0f ? takeOff : askedTakeOff, cleanShare, crashShare);
            learned->changed = true;
        }
        if (crashShare > 0.0f)
            event += std::format("{}after jump {} taken at {:.1f} m/s", event.empty() ? "" : ", ", jump, takeOff);
    }

    // ---- mistakes
    static constexpr float mistakeTime = 1.0f;      // s
    static constexpr float correctionTime = 1.5f;   // s after it
    static constexpr float mistakeWake = 2.0f;      // s after it: trouble still comes from it
    static constexpr float cornerSteering = 0.2f;   // turning more than that: a mistake is one of steering
    float sinceMistake = FLT_MAX;
    float steeringError = 1.0f;         // x the steering
    float speedError = 1.0f;            // x the target speed
    float correctionSpeed = 1.0f;       // x the target speed, while correcting
    float Random(float from, float to) { return std::uniform_real_distribution<float>(from, to)(random); }
    bool Mistaken() const { return sinceMistake < mistakeTime + mistakeWake; }

    void MakeMistakes(float chance)
    {
        if (Mistaken() || !upToSpeed || jumping >= 0 || Random(0.0f, 1.0f) >= chance)
            return;
        sinceMistake = 0.0f;
        steeringError = speedError = correctionSpeed = 1.0f;
        bool less = Random(0.0f, 1.0f) < 0.5f, careful = Random(0.0f, 1.0f) < 0.75f;
        if (fabsf(steering) < cornerSteering)
            speedError = less ? Random(0.4f, 0.7f) : Random(1.4f, 1.8f);
        else
        {
            steeringError = less ? Random(0.0f, 0.5f) : Random(1.7f, 2.5f);
            correctionSpeed = careful ? 0.6f : 1.0f;
        }
        event += std::format("{}mistake at {:.1f} m: speed x{:.2f}, steering x{:.2f}", event.empty() ? "" : ", ", arc, speedError, steeringError);
    }

    // ---- learning
    int lastPoint = -1;                 // the learned point the car is at
    bool pointHeld = false;             // the car reached the speed it wanted around it
    struct Pass { int point; float age = 0.0f; };
    std::deque<Pass> passes;            // the places just driven at the wanted speed, oldest first, until provenTime or trouble
    float carried[LearnedTrack::pointCount] = {};   // the pace it had at each point, the last time
    float approachSpeed = 0.0f;         // m/s, the highest of the last moments: a car that lost it is already slower
    // One incident: a slide, the wall it ends in and the reset. It is learned where it began, as its worst part.
    float sinceTrouble = troubleGap;
    float troubleArc = 0.0f, troubleCut = 0.0f;
    bool blamed = false;                // on the speed: something to learn
    float sinceReset = 0.0f;
    int lastSample = -1;
    bool upToSpeed = false;             // since the last incident: before that, no speed is to blame for the next one
    float3 lastPosition = float3(0, 0, 0);

    // Asking for power and getting nowhere, whatever the wheels do: against a wall, on its roof, spinning
    // on the spot. The demand, not the throttle: traction control cuts that one while the wheels spin.
    bool Stuck(float3 position, float dt)
    {
        if ((float)length(position - stuckFrom) > stuckDistance)
        {
            stuckFrom = position;
            sinceMoved = 0.0f;
        }
        else if (smoothDemand > 0.05f)
            sinceMoved += dt;
        return sinceMoved > stuckTime;
    }

    float Lap(int sample) const { return (float)sample / (float)path.SampleCount(); }

    // upY: 1 = the car is level, 0 = on its side
    void Learn(const RCBuggy::Runtime& rt, float3 position, float upY, float dt)
    {
        float travel = (float)length(position - lastPosition) / std::max(dt, 1.0e-4f);
        lastPosition = position;
        approachSpeed = std::max(travel < 50.0f ? travel : 0.0f, approachSpeed - 5.0f * dt);
        sinceTrouble += dt;
        sinceReset += dt;
        if (sinceReset < settleTime)
            return;

        upToSpeed = upToSpeed || (sinceTrouble >= troubleGap && speed > std::min(rolling, upToSpeedShare * targetSpeed));

        // The borders are too low for the contact filter, which takes many hits on them for the ground's
        // (RCBuggyValidateContact): the car's side over the road's edge counts as well.
        bool offRoad = fabsf(offset) + 0.5f * RCBuggy::CarWidth(vehicle) > path.build->hws[nearest];
        if (upY < rolledUp)
            Trouble("rolled", crashCut);
        else if (rt.hitWall || offRoad)
            Trouble(rt.hitWall ? "wall" : "off the road", wallCut);
        else if (travel > slideSpeed && RearLost(rt))
            Trouble("slide", slideCut);
        if (!learning)
            return;

        if (lastSample >= 0)
            learned->laps += path.ArcAhead(lastSample, nearest) / (path.SampleCount() * path.build->ds);
        lastSample = nearest;

        int point = LearnedTrack::PointAt(Lap(nearest));
        if (point != lastPoint)
        {
            if (lastPoint >= 0 && pointHeld)
                passes.push_back({ lastPoint });
            lastPoint = point;
            carried[point] = travel / maxSpeed;
            pointHeld = false;
        }
        // Flat out the motor sets the speed: nothing more to learn there.
        float pace = learned->Pace(Lap(nearest));
        if (sinceTrouble < troubleGap)
            pointHeld = false;
        else if (pace < 0.99f)
            pointHeld = pointHeld || speed > heldSpeed * maxSpeed * pace;

        for (Pass& pass : passes)
            pass.age += dt;
        while (!passes.empty() && passes.front().age >= provenTime)
        {
            learned->Raise(passes.front().point);
            passes.pop_front();
        }
    }

    static bool RearLost(const RCBuggy::Runtime& rt)
    {
        const RCBuggy::Corner& left = rt.corner[2];
        const RCBuggy::Corner& right = rt.corner[3];
        return left.contact && right.contact && std::min(fabsf(left.slipAngle), fabsf(right.slipAngle)) > slideAngle;
    }

    void Trouble(const char* why, float cut)
    {
        if (sinceTrouble >= troubleGap)
        {
            troubleArc = arc;
            troubleCut = 0.0f;
            blamed = upToSpeed;
            incidents++;
            troubleJump = jumping;
            jumping = -1;
        }
        upToSpeed = false;
        sinceTrouble = 0.0f;
        passes.clear();
        if (cut <= troubleCut)
            return;
        float more = cut - troubleCut;
        troubleCut = cut;
        slides += cut == slideCut;
        walls += cut == wallCut;
        event += std::format("{}{} at {:.1f} m{}", event.empty() ? "" : ", ", why, arc, Mistaken() ? " by mistake" : blamed ? "" : " getting back up to speed");
        if (troubleJump >= 0)
            return JumpEnded(troubleJump, 0.0f, more / crashCut);
        if (!learning || !blamed)
            return;
        int sample = std::min((int)(troubleArc / path.build->ds), path.SampleCount() - 1);
        float lead = std::max(minLead, leadTime * approachSpeed);
        learned->Slow(Lap(sample), std::min(lead / (path.SampleCount() * path.build->ds), 0.5f), path.dir, more, carried);
    }

    // The throttle ceiling: down while a driven wheel on the ground spins past tractionSlip x the
    // tire's peak slip ratio under throttle, back up while they grip.
    float TractionControl(const AITuning& tuning, const RCBuggy::Runtime& rt, float dt)
    {
        const float cutRate = 4.0f, recoverRate = 2.0f;     // per second
        // From a standstill any spin is a huge slip ratio, and a car reset at the foot of a ramp needs its torque.
        const float floor = fabsf(speed) < 1.5f ? 0.6f : 0.2f;
        float limit = tuning.tractionSlip * (float)rt.P.tirePeakSlipRatio;
        bool spinning = false;
        for (int i = rt.P.fourWD ? 0 : 2; i < 4; i++)
            spinning |= rt.corner[i].contact && rt.corner[i].slipRatio > limit;
        tractionCap = spinning && throttle > 0.0f ? std::max(std::min(floor, tractionCap + recoverRate * dt), tractionCap - cutRate * dt) : std::min(1.0f, tractionCap + recoverRate * dt);
        return tractionCap;
    }

    // Pure pursuit: steering for the arc from the car, along its heading, through the target.
    static float Pursue(const AITuning& tuning, TrackGen::V2 car, TrackGen::V2 heading, TrackGen::V2 target)
    {
        TrackGen::V2 toTarget = target - car;
        TrackGen::V2 right = { heading.y, -heading.x };
        float lateral = TrackGen::Dot(toTarget, right);
        float along = TrackGen::Dot(toTarget, heading);
        float distance2 = std::max(TrackGen::Dot(toTarget, toTarget), 1.0e-4f);
        float curvature = along > 0.0f ? 2.0f * lateral / distance2 : (lateral >= 0.0f ? 1.0f : -1.0f) / tuning.fullLockRadius;
        return std::clamp(curvature * tuning.fullLockRadius, -1.0f, 1.0f);
    }

    void Idle(const char* why)
    {
        status = why;
        throttle = steering = smoothDemand = sinceMoved = 0.0f;
        tractionCap = 1.0f;
        RCBuggy::Driver::SetInput(vehicle, 0.0f, 0.0f);
    }

    // The lowest target speed from the car to `metres` ahead.
    float LowestAhead(float metres) const
    {
        int steps = std::min((int)(metres / std::max(path.build->ds, 1.0e-3f)) + 1, path.SampleCount());
        float lowest = profile[nearest];
        for (int k = 1; k <= steps; k++)
        {
            int j = path.Step(nearest, k);
            if (j < 0)
                break;
            lowest = std::min(lowest, profile[j]);
        }
        return lowest;
    }

    // Per sample: the learned share of the max speed, as this driver's level drives it, then a backward pass
    // (against the driving direction) so each sample is slow enough to brake down to the next one: v^2 <= v_next^2 + 2 a ds. Twice around a closed track.
    float maxSpeed = 1.0f;              // m/s, the tuning's, of the last profile
    void BuildProfile(const AITuning& tuning)
    {
        const float g = 9.81f;
        const TrackGen::Build& b = *path.build;
        int n = path.SampleCount();
        maxSpeed = tuning.maxSpeed;
        profile.resize(n);
        for (int i = 0; i < n; i++)
        {
            float pace = learned->Pace(Lap(i));
            profile[i] = maxSpeed * pace * LearnedTrack::LevelShare(pace, level);
        }
        // a jump is driven at the speed that clears it, whatever the level, and nothing learned on the way there holds the car back from it:
        // the ways there first, as one can start on the jump before
        for (bool onJump : { false, true })
        {
            for (const auto& [index, box] : jumps)
            {
                float wanted = learned->jumps[index].Best();
                float approach = tuning.jumpApproachTime * wanted;
                for (int i = 0; i < n; i++)
                {
                    float along = TrackGen::Dot(b.pts[i] - box.centre, box.axis);
                    if ((along >= box.start) == onJump && along <= box.straightEnd && box.Covers(b.pts[i], b.hws[i], approach) && fabsf(path.ArcAhead(i, box.sample)) < box.end - box.start + approach)
                        profile[i] = onJump ? std::min(maxSpeed, wanted) : maxSpeed;
                }
            }
        }
        if (!b.cyclic)
            profile[path.dir > 0 ? n - 1 : 0] = 0.0f;

        float brake2 = 2.0f * tuning.brakeDecel * g * b.ds;
        int passes = b.cyclic ? 2 * n : n - 1;
        int i = path.dir > 0 ? n - 1 : 0;
        for (int step = 0; step < passes; step++)
        {
            int previous = path.Step(i, -1);
            profile[previous] = std::min(profile[previous], sqrtf(profile[i] * profile[i] + brake2));
            i = previous;
        }
    }

    // no-load speed at full throttle: motor kv x battery, through the gearing, on the rear tires
    static float TopSpeed(const RCBuggy::Params& P)
    {
        double v = P.kvRad * P.batteryVoltage / std::max(P.gearTotal, 1.0e-3) * P.end[1].radius;
        return (float)std::max(v, 1.0);
    }
};

class AIDriver : public Systems::SystemBase
{
    friend class AIDriverWindow;
public:
    AIDriver(Engine& engine, std::vector<SystemBase*> runAfter) : SystemBase(engine, Systems::SystemTypeId<AIDriver>(), runAfter) {}

    AITuning tuning;                // of every AI, shown in the panel
    float opponentLevel = 0.0f;     // AICar::level of the first opponent, the next ones are a little slower. Set by the player's options (GameOptions.h)
    bool driving = false;           // the player's car too

    // A learning session: every car the project has, the player's too, learns the track from nothing, at full level.
    // Without vsync it goes as fast as frames render, one physics step each, and raytracing rests.
    struct Session
    {
        bool on = false;
        float driven = 0.0f;                // s, of the simulation
        std::vector<float> incidents;       // of all the cars, per minute of it
        uint incidentsBefore = 0;
        uint lapsBefore = 0;                // the lap timer's count last frame: its Reset button starts it again
        uint laps = 0;
        float best = 0.0f;                  // s, 0: no lap yet
        bool Proper() const { return driven >= 60.0f * properMinutes; }
    };
    static constexpr int properMinutes = 10;    // of driving: after that the speeds hardly change
    Session session;
    static constexpr const char* learningTooltip = "Plays, with every car learning this track from nothing. With vsync off it runs faster than real time, without raytracing.";

    static constexpr const char* untaught = "The AI had no proper learning session on this track";

    // What is missing to learn here, null when nothing is.
    const char* MissingToLearn()
    {
        World::Entity car = world.GetSystem<RCBuggy::Driver>().FindVehicle(&world);
        if (!car.IsValid())
            return "There is no car in this scene.";
        float3 position;
        quaternion rotation;
        PhysicsGetWorldPose(car, position, rotation);
        TrackPath path;
        return path.Find(position, float3(0, 0, 1)) ? nullptr : "There is no track in this scene.";
    }

    // The track the player's car is on had a proper learning session, with any car.
    bool Taught()
    {
        World::Entity car = world.GetSystem<RCBuggy::Driver>().FindVehicle(&world);
        if (!car.IsValid())
            return false;
        float3 position;
        quaternion rotation;
        PhysicsGetWorldPose(car, position, rotation);
        TrackPath path;
        if (!path.Find(position, float3(0, 0, 1)))
            return false;
        uint64_t track = ShapeOf(*path.build);
        if (track == lookedUpTrack)
            return lookedUpTaught;
        lookedUpTrack = track;
        lookedUpTaught = false;
        std::error_code missing;
        for (auto& entry : std::filesystem::directory_iterator((std::string)project.SceneAbs("AILearned"), missing))
        {
            LearnedTrack learned;
            learned.file = entry.path().string();
            if (learned.file.ends_with(std::format(" {:016x}.txt", track)) && learned.Load())
                lookedUpTaught = lookedUpTaught || learned.taught;
        }
        return lookedUpTaught;
    }

    void StartLearning()
    {
        if (session.on || MissingToLearn())
            return;
        engine.Play(true);
        SaveLearned();
        learnedTracks.clear();
        cars.clear();
        session = Session();
        session.on = true;
        world.GetSystem<RCBuggy::LapTimer>().Reset();
        if (!driving)
            TakeOver(world.GetSystem<RCBuggy::Driver>(), true);
    }

    // A session that did not get a car around once is dropped: what was known before is worth more.
    void StopLearning()
    {
        if (!session.on)
            return;
        session.on = false;
        RunFast(false);
        if (session.laps > 0)
        {
            for (auto& [file, learned] : learnedTracks)
                learned.taught = session.Proper();
            SaveLearned();
        }
        learnedTracks.clear();
        cars.clear();
        if (driving)
            TakeOver(world.GetSystem<RCBuggy::Driver>(), false);
    }

    void On() override
    {
        if (commandLine.Has("aiDrive"))
            engine.Play(true);
        if (const char* values = commandLine.Get("aiSet"))
            tuning.Apply(values);
        if (commandLine.Has("aiFast"))
        {
            engineTime.fixedDeltaSeconds = Physics::fixedDeltaSeconds;
            gpu.features.vSync = false;
        }
    }
    void Off() override
    {
        StopLearning();
        SaveLearned();
    }
    void OnWorldCleared() override { StopLearning(); }

    // While playing only. The AI stays on across stop / play until I is pressed again.
    void Stop() override
    {
        SystemBase::Stop();
        StopLearning();
        SaveLearned();
        learnedTracks.clear();      // the first run on a track ends here
        cars.clear();
    }

    void Update(World* world) override
    {
        ZoneScoped;
        if (!playing)
            return;
        RCBuggy::Driver& driver = world->GetSystem<RCBuggy::Driver>();
        if (driving && !driver.autopilot)     // the test bench took the car and gave it back
            driving = false;
        if (!driving)
            StopLearning();
        if (commandLine.Has("aiLearn"))
            StartLearning();
        bool pressed = ios.keys.pressed[VK_I] && !ImGui::GetIO().WantCaptureKeyboard;
        bool launch = commandLine.Has("aiDrive") && !driving;
        if (session.on && pressed)
            StopLearning();
        else if (driving && pressed)
            TakeOver(driver, false);
        else if (!driver.autopilot && (pressed || launch))    // the test bench may have the car
            TakeOver(driver, true);

        CollectCars(world);
        float dt = Physics::StepSeconds();
        for (AICar& car : cars)
        {
            car.learned = LearnedFor(car);
            car.learning = session.on || (car.learned && car.learned->learning);
            car.event.clear();
            car.Drive(tuning, dt);
            if (car.learning)
                KeepBestLap(car);
        }
        playerHandedOver = {};
        RunFast(session.on && !gpu.features.vSync);
        if (session.on)
            FollowSession(dt);
        if (commandLine.Has("aiDrive"))
            Report(dt);
    }

private:
    static constexpr float levelStep = 0.1f;    // between one opponent and the next: they spread out

    std::vector<AICar> cars;
    std::map<std::string, LearnedTrack> learnedTracks;     // by file; the cars point into it
    World::Entity playerHandedOver;     // the player's car, the frames RCBuggy::Driver leaves it to the AI

    void TakeOver(RCBuggy::Driver& driver, bool on)
    {
        driving = on;
        driver.autopilot = nullptr;
        if (on)
            driver.autopilot = [this](World::Entity vehicle, float) { playerHandedOver = vehicle; return true; };
    }

    // ---- the learning session
    bool fast = false;
    float usualFrameTime = 0.0f;
    void RunFast(bool on)
    {
        if (on == fast)
            return;
        fast = on;
        gpu.pauseRaytracing = on;
        if (on)
            usualFrameTime = engineTime.fixedDeltaSeconds;
        engineTime.fixedDeltaSeconds = on ? Physics::fixedDeltaSeconds : usualFrameTime;
    }

    static uint CountLaps()
    {
        uint laps = 0;
        for (auto& [id, car] : world.GetSystem<RCBuggy::LapTimer>().cars)
            laps += car.count;
        return laps;
    }

    void KeepBestLap(AICar& car)
    {
        auto& timed = world.GetSystem<RCBuggy::LapTimer>().cars;
        auto found = timed.find(car.vehicle.id);
        if (found == timed.end() || !car.learned || found->second.lapStart == car.lapStart)
            return;
        const RCBuggy::LapTimer::CarLaps& laps = found->second;
        if (car.lapStart >= 0.0 && laps.count > car.laps && laps.laps.front() < car.learned->bestLap)
        {
            car.learned->bestLap = (float)laps.laps.front();
            car.learned->best = car.lapSpeeds;
        }
        car.laps = laps.count;
        car.lapStart = laps.lapStart;
        car.lapSpeeds = *car.learned;
    }

    void FollowSession(float dt)
    {
        session.driven += dt;
        size_t minute = (size_t)(session.driven / 60.0f);
        if (minute >= session.incidents.size())
        {
            session.incidents.resize(minute + 1);
            session.incidentsBefore = CountIncidents();
        }
        session.incidents[minute] = (float)(CountIncidents() - session.incidentsBefore);
        uint laps = CountLaps();
        uint newLaps = laps > session.lapsBefore ? laps - session.lapsBefore : 0;
        session.lapsBefore = laps;
        if (newLaps == 0)
            return;
        session.laps += newLaps;
        for (auto& [id, car] : world.GetSystem<RCBuggy::LapTimer>().cars)
            if (!car.laps.empty() && (session.best == 0.0f || car.laps.front() < session.best))
                session.best = (float)car.laps.front();
    }

    uint CountIncidents() const
    {
        uint count = 0;
        for (const AICar& car : cars)
            count += car.incidents;
        return count;
    }

    AICar& Take(World::Entity vehicle)
    {
        for (AICar& car : cars)
            if (car.vehicle == vehicle)
                return car;
        AICar car;
        car.vehicle = vehicle;
        car.random.seed(vehicle.id + 1);       // each its own mistakes
        cars.push_back(car);
        return cars.back();
    }

    // One AICar per car to drive this frame: the player's when handed over, and the opponents.
    void CollectCars(World* world)
    {
        std::vector<Opponents::Opponent>& opponents = world->GetSystem<Opponents>().cars;
        std::erase_if(cars, [&](AICar& car)
        {
            bool opponent = std::any_of(opponents.begin(), opponents.end(), [&](Opponents::Opponent& o) { return o.car == car.vehicle; });
            return !car.vehicle.IsValid() || (!opponent && !(car.vehicle == playerHandedOver));
        });
        if (playerHandedOver.IsValid())
        {
            AICar& car = Take(playerHandedOver);
            car.playerCar = true;
            if (car.name.empty())
                car.name = car.vehicle.Has<Components::Name>() ? car.vehicle.Get<Components::Name>().name : "car";
        }
        for (uint i = 0; i < (uint)opponents.size(); i++)
        {
            AICar& car = Take(opponents[i].car);
            car.name = opponents[i].name.c_str();
            car.level = car.learning ? 0.0f : opponentLevel + levelStep * i;
            car.clumsiness = car.learning ? 0.0f : opponentLevel;
        }
    }

    // ---- what was learned
    uint64_t lookedUpTrack = 0;     // the last answer of Taught
    bool lookedUpTaught = false;

    // Another track, or an edited one, is learned from the start.
    static uint64_t ShapeOf(const TrackGen::Build& build)
    {
        uint64_t hash = 14695981039346656037ull;
        for (const TrackGen::V2& p : build.pts)
            for (float v : { p.x, p.y })
                hash = (hash ^ (uint64_t)(int64_t)lroundf(v * 1000.0f)) * 1099511628211ull;
        return hash;
    }

    // The learned track of the car's own path (its last Drive), read from its file the first time.
    LearnedTrack* LearnedFor(const AICar& car)
    {
        if (!car.path.build)
            return nullptr;
        uint64_t hash = ShapeOf(*car.path.build);
        std::string file = (std::string)project.SceneAbs("AILearned\\") + std::format("{} {:016x}.txt", car.name, hash);
        auto [entry, isNew] = learnedTracks.try_emplace(file);
        LearnedTrack& learned = entry->second;
        if (isNew)
        {
            learned.file = file;
            learned.track = hash;
            bool known = !commandLine.Has("aiForget") && !session.on && learned.Load();
            // a car new to the track starts from what another one learned there
            for (auto& [otherFile, other] : learnedTracks)
                if (!known && &other != &learned && other.track == hash)
                {
                    (LearnedSpeeds&)learned = other;
                    known = true;
                }
        }
        return &learned;
    }

    void SaveLearned()
    {
        lookedUpTrack = 0;
        if (!commandLine.Has("aiForget"))
            for (auto& [file, learned] : learnedTracks)
                learned.Save();
    }

    // ---- -aiDrive
    struct Reported { uint laps = 0; };
    std::unordered_map<uint, Reported> reported;    // by car entity id
    double driven = 0.0;
    int lastReport = -1;
    std::ofstream launchLog;

    template<typename... Args>
    void Log(std::string_view format, Args&&... args)
    {
        std::string line = std::vformat(format, std::make_format_args(args...));
        IOs::Log(line);
        launchLog << line << std::endl;
    }

    void Report(float dt)
    {
        if (!launchLog.is_open())
        {
            launchLog.open("..\\..\\aiDrive.txt");
            editorState.show = false;
            if (!Taught())
                Log("{}", untaught);
        }
        driven += dt;
        auto& laps = world.GetSystem<RCBuggy::LapTimer>().cars;
        for (AICar& car : cars)
        {
            std::string who = car.name + (car.playerCar ? " (player)" : "");
            if (!car.event.empty())
                Log("{:6.1f} s {}: {}", driven, who, car.event);
            auto timed = laps.find(car.vehicle.id);
            uint count = timed != laps.end() ? timed->second.count : 0;
            uint& seen = reported[car.vehicle.id].laps;
            if (count > seen)
                Log("{:6.1f} s {}: lap {} {:.3f} s (best {:.3f} s), {} slides, {} walls, {} resets", driven, who, count,
                    timed->second.laps.front(), timed->second.best, car.slides, car.walls, car.resets);
            seen = count;
        }
        const char* seconds = commandLine.Get("aiDrive");
        if (*seconds != 0 && driven > atof(seconds))
        {
            for (auto& [file, learned] : learnedTracks)
            {
                std::string paces;
                for (const LearnedTrack::Point& p : learned.points)
                    paces += std::format(" {:.2f}", p.pace);
                Log("{}:{}", std::filesystem::path(file).stem().string(), paces);
            }
            engine.Quit();
        }
    }
};

// The learned pace along the track, and the AI's readouts and tuning while it drives the player's car.
class AIDriverWindow : public GameWindow
{
    AIDriver& ai;
public:
    AIDriverWindow(AIDriver& ai) : ai(ai) {}

    void Update() override
    {
        if (ai.session.on && !ai.cars.empty())
            DrawLearned(ai.cars.front());
        DrawWarning();
        auto player = std::find_if(ai.cars.begin(), ai.cars.end(), [](const AICar& car) { return car.playerCar; });
        if (player != ai.cars.end())
            DrawPanel(*player);     // may stop the session, which empties ai.cars
    }

private:
    // Green 1 (and over), blue 0.5, red 0.
    static ImU32 PaceColor(float pace)
    {
        float t = std::clamp(pace, 0.0f, 1.0f) * 2.0f;
        ImVec4 color = t < 1.0f ? ImVec4(1.0f - t, 0.0f, t, 1.0f) : ImVec4(0.0f, t - 1.0f, 2.0f - t, 1.0f);
        return ImGui::GetColorU32(color);
    }

    static void DrawLearned(const AICar& car)
    {
        if (!car.path.build || car.learned == nullptr)
            return;
        const float height = 0.03f, spacing = 0.25f;      // m
        const TrackPath& path = car.path;
        int n = path.SampleCount();
        int step = std::max(1, path.Steps(spacing));
        int last = path.build->cyclic ? n : n - 1;
        for (int i = 0; i < last; i += step)
        {
            int next = std::min(i + step, last);
            DrawWorldLine(path.PointToWorld(path.build->pts[i], i) + float3(0, height, 0), path.PointToWorld(path.build->pts[next % n], next % n) + float3(0, height, 0),
                PaceColor(car.learned->Pace((float)i / n)), 4.0f);
        }
    }

    // Racing on a track that had no proper learning session.
    void DrawWarning()
    {
        if (ai.session.on || ai.cars.empty() || ai.Taught())
            return;
        ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f, viewport->WorkPos.y + 24.0f), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
        if (ImGui::Begin("AI warning##game", nullptr, GameWindow::baseFlags | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoInputs))
        {
            bool font = GameStyle::PushFont(GameStyle::fontSmall, 1.25f);
            bool learning = std::any_of(ai.cars.begin(), ai.cars.end(), [](const AICar& car) { return car.learning; });
            ImGui::TextColored(GameStyle::gold, "%s", AIDriver::untaught);
            ImGui::TextColored(GameStyle::dim, learning ? "The cars learn it during this first run. Main menu > AI learning does it properly." : "Main menu > AI learning does it properly.");
            GameStyle::PopFont(font);
        }
        ImGui::End();
    }

    void DrawPanel(AICar& car)
    {
        ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - 24.0f, viewport->WorkPos.y + viewport->WorkSize.y - 24.0f),
            ImGuiCond_Always, ImVec2(1.0f, 1.0f));
        if (!ImGui::Begin("AI driver##game", nullptr, GameWindow::baseFlags | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove))
        {
            ImGui::End();
            return;
        }
        bool font = GameStyle::PushFont(GameStyle::fontSmall, 1.25f);
        if (ai.session.on)
            DrawSession();
        else
            DrawDriving(car);
        GameStyle::PopFont(font);
        ImGui::End();
    }

    void DrawSession()
    {
        const AIDriver::Session& session = ai.session;
        int seconds = (int)session.driven;
        ImGui::TextColored(GameStyle::gold, "The AI is learning this track (I to stop)");
        ImGui::Text("%d min %02d s driven, at %.1f x real time", seconds / 60, seconds % 60, engineTime.deltaSeconds * ImGui::GetIO().Framerate);
        if (gpu.features.vSync)
            ImGui::TextColored(GameStyle::dim, "Faster with vsync off");
        if (!session.Proper())
            ImGui::TextColored(GameStyle::dim, "A proper session takes %d min of driving", AIDriver::properMinutes);
        if (session.laps > 0)
            ImGui::Text("%u laps, best %.2f s", session.laps, session.best);
        else
            ImGui::TextUnformatted("no lap yet");
        ImGui::Text("Slides, walls and crashes, per minute driven:");
        // the running minute only counts once over
        int minutes = (int)session.incidents.size() - 1;
        if (minutes > 0)
            ImGui::PlotHistogram("##incidents", session.incidents.data(), minutes, 0, std::format("{:.0f}", session.incidents[minutes - 1]).c_str(), 0.0f, FLT_MAX, ImVec2(420.0f, 90.0f));
        else
            ImGui::TextColored(GameStyle::dim, "after the first minute");
        if (ImGui::Button("Stop learning"))
            ai.StopLearning();
        ImGui::SetItemTooltip("%s", session.laps > 0 ? "Keeps the speeds of each car's best lap." : "No lap yet: what the AI knew before is kept.");
    }

    void DrawDriving(AICar& car)
    {
        ImGui::TextColored(GameStyle::gold, "AI driving (I to stop): %s", car.status);
        ImGui::Text("speed %5.1f / %5.1f m/s   offset %+5.2f m", car.speed, car.targetSpeed, car.offset);
        ImGui::Text("throttle %+5.2f   steering %+5.2f   traction cap %.2f", car.throttle, car.steering, car.tractionCap);
        ImGui::Text("slides %u   walls %u   resets %u", car.slides, car.walls, car.resets);
        if (car.learned != nullptr)
        {
            ImGui::SameLine();
            if (ImGui::Button("Forget this track"))
                car.learned->Forget();
        }
        for (const AITuning::Setting& setting : ai.tuning.settings)
        {
            ImGui::SetNextItemWidth(220.0f);
            ImGui::SliderFloat(setting.name, setting.value, setting.min, setting.max, setting.format);
        }
    }
};

// Declared in Track.h: the editor's button.
void LearningButton()
{
    AIDriver& ai = world.GetSystem<AIDriver>();
    if (ai.session.on)
    {
        if (ImGui::Button("Stop AI learning"))
            ai.StopLearning();
        return;
    }
    const char* missing = ai.MissingToLearn();
    ImGui::BeginDisabled(missing != nullptr);
    if (ImGui::Button("New AI learning session"))
        ai.StartLearning();
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s", missing ? missing : AIDriver::learningTooltip);
    if (missing || ai.Taught())
        return;
    ImGui::PushStyleColor(ImGuiCol_Text, GameStyle::gold);
    ImGui::TextWrapped("%s", AIDriver::untaught);
    ImGui::PopStyleColor();
}
}
