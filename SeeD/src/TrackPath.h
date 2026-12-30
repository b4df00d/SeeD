#pragma once

// A built track (Track.h) or a scene's racing line as something to drive along: its centerline samples in the
// driving direction, and its jumps. In the track's local XZ plane. Read by the AI driver and the opponents' grid.
namespace Components
{
    // One point of the line the AI drives in a scene that is not a Track: closed, in index order, a few metres
    // apart. Tools\Neighbourhood\racing.py writes them.
    struct RacingPoint : ComponentBase<RacingPoint>
    {
        uint index = 0;         // order along the lap @drag(0.1, 0, 10000)
        float width = 4.0f;     // of the road, centred on the line @drag(0.05, 0.1, 1000) @format(%.2f m)
        float jumpFrom = 0.0f;  // a jump: from here... @drag(0.05, -100, 100) @format(%.2f m)
        float jumpTo = 0.0f;    // ...to here, metres after this point along the line. Equal: none @drag(0.05, -100, 100) @format(%.2f m)
    };
}

namespace RCBuggy
{
// Joins the world's RacingPoints into a curve, in the form of a built track. Again when their number changes and when play starts.
struct RacingLine : SystemBase
{
    RacingLine(Engine& engine) : SystemBase(engine, SystemTypeId<RacingLine>(), {}, Phase::exclusive) {}

    std::shared_ptr<TrackGen::Build> build;     // in world space, null without points

    void OnWorldCleared() override { build = nullptr; pointCount = 0; }
    void Start() override
    {
        SystemBase::Start();
        pointCount = 0;
    }

    void Update(World* world) override
    {
        ZoneScoped;
        World::EntityList points = world->Query(Components::RacingPoint::mask | Components::Transform::mask);
        if (points.size() == pointCount)
            return;
        pointCount = points.size();
        build = pointCount >= 4 ? Join(world, points) : nullptr;
    }

private:
    static constexpr float sampleSpacing = 0.2f;    // m
    size_t pointCount = 0;

    struct Point { uint index; float3 position; float halfWidth, jumpFrom, jumpTo; };

    static std::shared_ptr<TrackGen::Build> Join(World* world, World::EntityList& entities)
    {
        std::vector<Point> points;
        for (World::Entity e : entities)
        {
            const Components::RacingPoint& p = e.Get<Components::RacingPoint>();
            points.push_back({ p.index, float3(ComputeWorldMatrix(e)[3].xyz), 0.5f * p.width, p.jumpFrom, p.jumpTo });
        }
        std::sort(points.begin(), points.end(), [](const Point& a, const Point& b) { return a.index < b.index; });

        auto build = std::make_shared<TrackGen::Build>();
        std::vector<float> pointArc = Sample(points, *build);
        for (size_t i = 0; i < points.size(); i++)
            if (points[i].jumpTo > points[i].jumpFrom)
                AddJump(*build, points[i], pointArc[i]);

        World::EntityList lines = world->Query(Components::StartLine::mask, 0, true);
        if (!lines.empty())
        {
            const Components::StartLine& line = World::Entity(lines[0]).Get<Components::StartLine>();
            LapGate gate(lines[0], line.width, line.height, line.below);
            build->hasStart = true;
            build->startPos = { gate.origin.x, gate.origin.z };
            build->startDir = TrackGen::Normalize(TrackGen::V2{ gate.z.x, gate.z.z });
            build->startHalfWidth = gate.halfWidth;
        }
        build->cyclic = build->ok = true;
        return build;
    }

    // Catmull-Rom through the points, in even steps. Returns the metres along it of each point.
    static std::vector<float> Sample(const std::vector<Point>& points, TrackGen::Build& build)
    {
        const int fineSteps = 32;
        int n = (int)points.size();
        std::vector<float4> fine;                   // position, half width
        std::vector<float> arc, pointArc;
        for (int i = 0; i <= n; i++)
        {
            const Point& a = points[(i + n - 1) % n], & b = points[i % n], & c = points[(i + 1) % n], & d = points[(i + 2) % n];
            for (int k = 0; k < (i < n ? fineSteps : 1); k++)
            {
                float t = (float)k / fineSteps;
                float3 p = (b.position * 2.0f + (c.position - a.position) * t + (a.position * 2.0f - b.position * 5.0f + c.position * 4.0f - d.position) * (t * t)
                    + (b.position * 3.0f - a.position - c.position * 3.0f + d.position) * (t * t * t)) * 0.5f;
                float2 step = fine.empty() ? float2(0.0f, 0.0f) : float2(p.x - fine.back().x, p.z - fine.back().z);
                arc.push_back(fine.empty() ? 0.0f : arc.back() + (float)length(step));
                fine.push_back(float4(p, b.halfWidth + (c.halfWidth - b.halfWidth) * t));
                if (k == 0 && i < n)
                    pointArc.push_back(arc.back());
            }
        }
        int count = std::max(4, (int)lroundf(arc.back() / sampleSpacing));
        build.total = arc.back();
        build.ds = arc.back() / count;
        size_t at = 0;
        for (int i = 0; i < count; i++)
        {
            float s = i * build.ds;
            while (arc[at + 1] < s)
                at++;
            float4 p = lerp(fine[at], fine[at + 1], (s - arc[at]) / std::max(arc[at + 1] - arc[at], 1.0e-6f));
            build.pts.push_back({ p.x, p.z });
            build.heights.push_back(p.y);
            build.hws.push_back(p.w);
        }
        for (int i = 0; i < count; i++)
        {
            build.tans.push_back(TrackGen::Normalize(build.pts[(i + 1) % count] - build.pts[(i + count - 1) % count]));
            build.nors.push_back(TrackGen::Left(build.tans[i]));
        }
        return pointArc;
    }

    static void AddJump(TrackGen::Build& build, const Point& point, float arc)
    {
        if (build.jumps.size() >= TRACK_MAX_JUMPS)
            return;
        int n = (int)build.pts.size();
        int middle = (int)lroundf((arc + 0.5f * (point.jumpFrom + point.jumpTo)) / build.ds);
        middle = (middle % n + n) % n;
        TrackGen::JumpPreview jump;
        jump.index = (uint)build.jumps.size();
        jump.centre = build.pts[middle];
        jump.dir = build.tans[middle];
        TrackGen::V2 along = jump.dir * (0.5f * (point.jumpTo - point.jumpFrom)), across = TrackGen::Left(jump.dir) * point.halfWidth;
        TrackGen::V2 corners[4] = { jump.centre - along - across, jump.centre + along - across, jump.centre + along + across, jump.centre - along + across };
        std::copy(std::begin(corners), std::end(corners), jump.corners);
        build.jumps.push_back(jump);
    }
};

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

struct TrackPath
{
    std::shared_ptr<TrackGen::Build> build;
    World::Entity track;            // none on a racing line
    float3 origin, axisX, axisZ;    // track local XZ -> world (the axes may carry a uniform scale)
    int dir = 1;                    // +1: along the sample order, -1: against it

    // The built track, or racing line, whose centerline passes closest to a car, in the direction its start line
    // points, else the way the car faces. False without any.
    bool Find(float3 position, float3 forward)
    {
        build = nullptr;
        float best = FLT_MAX;
        auto closest = [&](const TrackPath& candidate)
        {
            TrackGen::V2 car = candidate.PointToTrack(position);
            TrackGen::V2 d = car - candidate.build->pts[candidate.Nearest(car)];
            float distance = TrackGen::Dot(d, d);
            if (distance < best)
            {
                best = distance;
                *this = candidate;
            }
        };
        for (auto& [key, rec] : world.GetSystem<RCBuggy::TrackBuilder>().records)
        {
            if (rec.gym || !rec.build || !rec.build->ok || rec.build->pts.size() < 2 || !rec.track.IsValid())
                continue;
            TrackPath candidate;
            candidate.build = rec.build;
            candidate.track = rec.track;
            float4x4 m = ComputeWorldMatrix(rec.track);
            candidate.origin = float3(m[3].xyz);
            candidate.axisX = float3(m[0].xyz);
            candidate.axisZ = float3(m[2].xyz);
            closest(candidate);
        }
        if (const auto& line = world.GetSystem<RacingLine>().build)
        {
            TrackPath candidate;
            candidate.build = line;
            candidate.origin = float3(0, 0, 0);
            candidate.axisX = float3(1, 0, 0);
            candidate.axisZ = float3(0, 0, 1);
            closest(candidate);
        }
        if (!build)
            return false;
        const TrackGen::Build& b = *build;
        TrackGen::V2 wanted = b.hasStart ? b.startDir : ToTrack(forward);
        int at = Nearest(b.hasStart ? b.startPos : PointToTrack(position));
        dir = TrackGen::Dot(b.tans[at], wanted) >= 0.0f ? 1 : -1;
        return true;
    }

    TrackGen::V2 ToTrack(float3 v) const
    {
        float x = (float)dot(v, axisX) / std::max((float)dot(axisX, axisX), 1.0e-12f);
        float z = (float)dot(v, axisZ) / std::max((float)dot(axisZ, axisZ), 1.0e-12f);
        return { x, z };
    }
    TrackGen::V2 PointToTrack(float3 p) const { return ToTrack(p - origin); }
    float3 ToWorld(TrackGen::V2 v) const { return axisX * v.x + axisZ * v.y; }
    // A point of the road next to `sample`.
    float3 PointToWorld(TrackGen::V2 p, int sample) const { return origin + ToWorld(p) + float3(0, build->heights.empty() ? 0.0f : build->heights[sample], 0); }

    int SampleCount() const { return (int)build->pts.size(); }

    // `steps` samples further along the driving direction: wraps on a closed track, -1 past the ends of an open one.
    int Step(int i, int steps) const
    {
        int n = SampleCount();
        int j = i + dir * steps;
        if (build->cyclic)
            return (j % n + n) % n;
        return j >= 0 && j < n ? j : -1;
    }

    int Steps(float metres) const { return (int)(metres / std::max(build->ds, 1.0e-3f) + 0.5f); }

    // The sample `metres` further along the driving direction (stops at the ends of an open track).
    int Ahead(int i, float metres) const
    {
        int j = Step(i, Steps(metres));
        return j >= 0 ? j : (metres > 0.0f) == (dir > 0) ? SampleCount() - 1 : 0;
    }

    int Nearest(TrackGen::V2 p) const { return NearestOf(p, 0, 0, SampleCount() - 1, 1); }

    // Nearest sample within `metres` of sample `from`, both ways along the centerline.
    int NearestAround(TrackGen::V2 p, int from, float metres) const
    {
        int steps = std::min(Steps(metres) + 1, SampleCount() / 2);
        return NearestOf(p, from, -steps, steps, dir);
    }

    // Metres to drive from sample i to sample j, the short way round on a closed track: < 0 = j is behind.
    float ArcAhead(int i, int j) const
    {
        int n = SampleCount();
        int steps = (j - i) * dir;
        if (build->cyclic)
        {
            steps = (steps % n + n) % n;
            if (steps > n / 2)
                steps -= n;
        }
        return steps * build->ds;
    }

    // Metres left of the centerline, driving along it.
    float Offset(TrackGen::V2 p, int sample) const
    {
        return TrackGen::Cross(build->tans[sample], p - build->pts[sample]) * dir;
    }
    TrackGen::V2 Left(int sample) const { return TrackGen::Left(build->tans[sample]) * (float)dir; }

    JumpBox Box(const TrackGen::JumpPreview& jump) const
    {
        JumpBox box;
        box.sample = Nearest(jump.centre);
        float sign = TrackGen::Dot(jump.dir, build->tans[box.sample]) * dir >= 0.0f ? 1.0f : -1.0f;
        box.centre = jump.centre;
        box.axis = jump.dir * sign;
        float a = TrackGen::Dot(jump.corners[0] - jump.centre, box.axis);
        float c = TrackGen::Dot(jump.corners[1] - jump.centre, box.axis);
        box.start = std::min(a, c);
        box.end = std::max(a, c);
        box.halfWidth = fabsf(TrackGen::Dot(jump.corners[3] - jump.centre, TrackGen::Left(jump.dir)));
        box.straightEnd = box.end;
        if (const Components::Track* t = TrackSettings())
        {
            uint type = t->jumpType[jump.index];
            float takeOff = sign > 0.0f ? t->jumpUpLength[jump.index] : t->jumpDownLength[jump.index];
            if (type == TrackGen::jumpTabletop || type == TrackGen::jumpSteps)
                box.straightEnd = std::min(box.start + takeOff, box.end);
        }
        return box;
    }

    // A kicker small enough to drive like the road.
    bool IsRoad(const TrackGen::JumpPreview& jump) const
    {
        const float smallKicker = 0.2f;     // m
        const Components::Track* t = TrackSettings();
        return t && t->jumpType[jump.index] == TrackGen::jumpKicker && t->jumpHeight[jump.index] < smallKicker;
    }

    // Over a jump, or so close before it that a car standing there rests on its foot.
    bool OnJump(float3 position) const
    {
        const float carLength = 0.5f;   // m
        TrackGen::V2 p = PointToTrack(position);
        for (const TrackGen::JumpPreview& jump : build->jumps)
            if (jump.index < TRACK_MAX_JUMPS && Box(jump).Covers(p, 0.0f, carLength))
                return true;
        return false;
    }

private:
    const Components::Track* TrackSettings() const
    {
        World::Entity owner = track;
        return owner.IsValid() ? &owner.Get<Components::Track>() : nullptr;
    }

    // The sample nearest p among from + k * way, k in [first, last].
    int NearestOf(TrackGen::V2 p, int from, int first, int last, int way) const
    {
        int n = SampleCount();
        int best = from;
        float bestDistance = FLT_MAX;
        for (int k = first; k <= last; k++)
        {
            int i = from + k * way;
            if (build->cyclic)
                i = (i % n + n) % n;
            else if (i < 0 || i >= n)
                continue;
            TrackGen::V2 d = p - build->pts[i];
            float distance = TrackGen::Dot(d, d);
            if (distance < bestDistance)
            {
                bestDistance = distance;
                best = i;
            }
        }
        return best;
    }
};

bool OnTrackJump(float3 position, float3 forward)
{
    TrackPath path;
    return path.Find(position, forward) && path.OnJump(position);
}
}
