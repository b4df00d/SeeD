#pragma once

// Lap counter + timer: a start/finish line component, the ECS system that times every car across
// it, and the in-game HUD (a GameWindow, UI.h) that shows the player's laps.


namespace Components
{
    // A start/finish gate. Centred on the entity's local X axis, from `below` under the entity's
    // origin (local y = 0) up to `height` above it; you drive through it along local +Z. Scale is
    // ignored: all sizes are metres. Only the first StartLine in the world is used.
    // The origin sits on the floor: it is also where a car reset to this gate is put back.
    struct StartLine : ComponentBase<StartLine>
    {
        float width = 4.0f;     // across the track (local X), centred on the entity. Metres, scale is ignored @drag(0.05, 0.1, 1000) @format(%.2f m)
        float height = 2.0f;    // above the entity origin (local Y). Drive through along the entity's local +Z (the arrow) for a lap to count @drag(0.05, 0.1, 1000) @format(%.2f m)
        float below = 0.5f;     // under the entity origin: a car whose reference point dips under the floor (suspension, landing a jump) still crosses @drag(0.01, 0, 100) @format(%.2f m)
        bool resetInPlace = false;  // a reset puts the car back on its wheels where it stands, not at the last gate it validated
    };

    // A gate a lap must go through, in index order, between two crossings of the StartLine: a lap that
    // skipped one does not count. Those with the same index are different ways to go: any one of them counts.
    // Same shape as a StartLine. The track generator (Track.h) places them every Track::checkpointSpacing metres.
    // No checkpoint at all = only the start line counts.
    struct Checkpoint : ComponentBase<Checkpoint>
    {
        uint index = 1;         // order along the lap, 1 = first after the start line @drag(0.1, 1, 10000)
        float width = 4.0f;     // across the track (local X) @drag(0.05, 0.1, 1000) @format(%.2f m)
        float height = 2.0f;    // above the entity origin (local Y) @drag(0.05, 0.1, 1000) @format(%.2f m)
        float below = 0.5f;     // under the entity origin (see StartLine::below) @drag(0.01, 0, 100) @format(%.2f m)
        bool shortcut = false;  // a car reset after this one goes back to the checkpoint of the same index on the main way
    };
}

// A start line or checkpoint gate in world space.
struct LapGate
{
    float3 origin, x, y, z;     // unit axes
    float halfWidth = 0.0f, height = 0.0f, below = 0.0f;
    bool shortcut = false;      // Checkpoint::shortcut

    LapGate() {}
    LapGate(World::Entity ent, float width, float h, float under)
    {
        below = std::max(under, 0.0f);
        float4x4 world = ComputeWorldMatrix(ent);
        origin = world[3].xyz;
        x = normalize(world[0].xyz);
        y = normalize(world[1].xyz);
        z = normalize(world[2].xyz);
        halfWidth = width * 0.5f;
        height = h;
    }

    // Where a car reset to this gate goes: centred on the gate, `lift` above its floor, facing through it.
    void ResetPose(float lift, float3& position, quaternion& rotation) const
    {
        position = origin + y * lift;
        rotation = normalize(MatrixToQuaternion(float3x3(
            (float)x.x, (float)x.y, (float)x.z,
            (float)y.x, (float)y.y, (float)y.z,
            (float)z.x, (float)z.y, (float)z.z)));
    }

    // +1 when the segment p0 -> p1 goes through the gate forward (along +z), -1 backward, 0 when it misses it.
    // Forward, the gate is `margin` wider on each side.
    int Crossing(float3 p0, float3 p1, float margin) const
    {
        p0 = p0 - origin;
        p1 = p1 - origin;
        float z0 = (float)dot(p0, z);
        float z1 = (float)dot(p1, z);
        bool forward = z0 < 0.0f && z1 >= 0.0f;
        bool backward = z0 >= 0.0f && z1 < 0.0f;
        if (!forward && !backward)
            return 0;
        // where the segment pierces the gate plane: inside the rectangle?
        float t = z0 / (z0 - z1);
        float3 hit = p0 + (p1 - p0) * t;
        float hx = (float)dot(hit, x);
        float hy = (float)dot(hit, y);
        if (fabsf(hx) > halfWidth + (forward ? margin : 0.0f) || hy < -below || hy > height)
            return 0;
        return forward ? 1 : -1;
    }
};

// The gate as world-space lines (rectangle + direction arrow), for the editor gizmo (Editor.h).
template<typename DrawLine>
static void StartLineGizmo(World::Entity ent, DrawLine drawLine)
{
    bool isStart = ent.Has<Components::StartLine>();
    float width = isStart ? ent.Get<Components::StartLine>().width : ent.Get<Components::Checkpoint>().width;
    float height = isStart ? ent.Get<Components::StartLine>().height : ent.Get<Components::Checkpoint>().height;
    float below = isStart ? ent.Get<Components::StartLine>().below : ent.Get<Components::Checkpoint>().below;
    float4x4 world = ComputeWorldMatrix(ent);
    float3 origin = world[3].xyz;
    float3 x = normalize(world[0].xyz) * (width * 0.5f);
    float3 y = normalize(world[1].xyz) * height;
    float3 yb = normalize(world[1].xyz) * below;
    float3 z = normalize(world[2].xyz);

    const ImU32 gateCol = isStart ? IM_COL32(255, 200, 60, 255) : IM_COL32(80, 200, 255, 255);
    const ImU32 arrowCol = IM_COL32(90, 255, 120, 255);
    float3 a = origin - x - yb, b = origin + x - yb, c = origin + x + y, d = origin - x + y;
    drawLine(origin - x, origin + x, gateCol);     // the floor line
    drawLine(a, b, gateCol);
    drawLine(b, c, gateCol);
    drawLine(c, d, gateCol);
    drawLine(d, a, gateCol);

    float arrowLength = std::max(0.5f, width * 0.25f);
    float3 tail = origin + y * 0.5f;
    float3 tip = tail + z * arrowLength;
    float3 side = normalize(x) * (arrowLength * 0.25f);
    drawLine(tail, tip, arrowCol);
    drawLine(tip, tip - z * (arrowLength * 0.3f) + side, arrowCol);
    drawLine(tip, tip - z * (arrowLength * 0.3f) - side, arrowCol);
}

namespace RCBuggy
{
    bool OnTrackJump(float3 position, float3 forward);      // TrackPath.h, included after this file

    // Times every car (RC buggy chassis) across the first StartLine, one record per car
    // so AI opponents / other players get their own. A lap counts when the car crosses the line
    // forward with nothing voiding it since the previous crossing:
    //  - a reset (Driver::ResetVehicle: R, the pad's reset button, falling off the world),
    //  - crossing the line backwards.
    // The voided lap is dropped and the next forward crossing starts a fresh one. Stopping play
    // also drops the running lap (the car may get moved in the editor meanwhile).
    //
    // runAfter Driver: Driver reads the reset input and teleports the car through its Transform this
    // frame, so reading the pose and Driver::resetsThisFrame in parallel with it would race.
    struct LapTimer : SystemBase
    {
        LapTimer(Engine& engine, std::vector<SystemBase*> runAfter) : SystemBase(engine, SystemTypeId<LapTimer>(), runAfter) {}

        static constexpr uint maxShownLaps = 10;

        struct CarLaps
        {
            World::Entity car;
            std::deque<double> laps;        // seconds, newest first, at most maxShownLaps
            double best = 0.0;              // over every valid lap since Reset, 0 = none yet
            double sum = 0.0;
            uint count = 0;                 // valid laps since Reset (average = sum / count)
            bool lapRunning = false;        // crossed the line at least once, a lap is being timed
            bool lapValid = false;          // false once the running lap was voided
            double lapStart = 0.0;          // on LapTimer::now
            float3 prevPos = float3(0, 0, 0);
            bool prevValid = false;
            uint nextCheckpoint = 0;        // the checkpoint this lap waits for
            bool inShortcut = false;        // the last checkpoint validated was a Checkpoint::shortcut
            double missedAt = 0.0;          // last lap dropped for a missed checkpoint (HUD message)
            bool missed = false;
            // the last gate this car validated (the start line when its lap started, then every
            // checkpoint in order): where Driver::ResetVehicle puts it back
            bool hasRespawn = false;
            float3 respawnPos = float3(0, 0, 0);
            quaternion respawnRot = quaternion::identity();
            bool respawned = false;         // this frame's reset went to respawnPos: the lap goes on

            double Average() const { return count > 0 ? sum / count : 0.0; }
        };

        double now = 0.0;       // seconds played: the simulation's, which a hitch does not advance by its full length
        std::unordered_map<uint, CarLaps> cars;     // by entity id; the stored entity's rev is checked
        bool hasStartLine = false;
        LapGate startGate;                          // when there is one
        bool resetInPlace = false;                  // the StartLine's
        std::vector<std::pair<uint, LapGate>> checkpoints;  // order on the lap (0 first) and gate; refilled by each Update
        uint checkpointCount = 0;
        float nextGateOpacity = 0.0f;               // of the line the HUD draws across the gate the player's car goes to next, 0 = none
        bool wasPlaying = false;

        // The HUD, owned and fed by the system.
        struct Window : GameWindow
        {
            void Update() override;
        };
        Window window;

        void On() override
        {
            world.GetSystem<RCBuggy::Driver>().resetPose = [this](World::Entity vehicle, bool toGate, float3& position, quaternion& rotation)
            {
                return RespawnPose(vehicle, toGate, position, rotation);
            };
            GameWindow::Register(&window);
        }

        void Off() override
        {
            GameWindow::Unregister(&window);
            world.GetSystem<RCBuggy::Driver>().resetPose = nullptr;
        }

        // Clears every car's results and drops the laps being timed (they restart at the next crossing).
        void Reset()
        {
            for (auto& [id, car] : cars)
            {
                World::Entity keep = car.car;
                float3 pos = car.prevPos;
                bool posValid = car.prevValid;
                car = CarLaps();
                car.car = keep;
                car.prevPos = pos;
                car.prevValid = posValid;
            }
        }

        // Driver::resetPose: the car goes back to the last gate it validated, and its lap stays valid
        // (it lost the time, and skipped nothing). False, to right it where it stands, when it validated none
        // yet or on a StartLine::resetInPlace (unless toGate or in a shortcut). A car that fell off the world goes to its gate or the start line.
        bool RespawnPose(World::Entity vehicle, bool toGate, float3& position, quaternion& rotation)
        {
            auto found = cars.find(vehicle.id);
            if (found == cars.end() || found->second.car.rev != vehicle.rev)
                return false;
            CarLaps& car = found->second;
            car.respawned = car.hasRespawn;
            PhysicsGetWorldPose(vehicle, position, rotation);
            bool fell = (float)position.y < RCBuggy::Driver::fallOffHeight;
            if (!fell && ((resetInPlace && !toGate && !car.inShortcut) || !car.hasRespawn))
                return false;
            car.inShortcut = false;
            if (car.hasRespawn)
            {
                position = car.respawnPos;
                rotation = car.respawnRot;
            }
            else if (hasStartLine)
                startGate.ResetPose(0.1f, position, rotation);
            return car.hasRespawn || hasStartLine;
        }

        // The gate just validated becomes the car's respawn point, at the height the car crossed it
        // (its reference point above the floor, which depends on the car) plus a little.
        // Not one on a jump: a car put down there rests on the ramp's edge and cannot leave.
        static void SetRespawn(CarLaps& car, const LapGate& crossed, const LapGate& gate, float3 position)
        {
            if (OnTrackJump(gate.origin, gate.z))
                return;
            float height = std::min(std::max((float)dot(position - crossed.origin, crossed.y), 0.0f), 1.0f);
            gate.ResetPose(height + 0.1f, car.respawnPos, car.respawnRot);
            car.hasRespawn = true;
        }

        // The checkpoint of the main way for the same step of the lap, `gate` itself when it is on it.
        const LapGate& MainWay(uint step, const LapGate& gate) const
        {
            for (const auto& [order, other] : checkpoints)
                if (gate.shortcut && order == step && !other.shortcut)
                    return other;
            return gate;
        }

        // The record of the car the player drives (as of this frame's Update), or null.
        World::Entity playerVehicle;
        const CarLaps* PlayerCar()
        {
            World::Entity vehicle = playerVehicle;
            if (vehicle.id == entityInvalid.id || !vehicle.IsValid())
                return nullptr;
            auto found = cars.find(vehicle.id);
            return found != cars.end() && found->second.car.rev == vehicle.rev ? &found->second : nullptr;
        }

        // The gate `car` has to go through next: the lap's next checkpoint, else the start line.
        // Where the lap has different ways to go, the closest one.
        const LapGate& NextGate(const CarLaps& car) const
        {
            const LapGate* next = &startGate;
            float closest = FLT_MAX;
            for (const auto& [order, gate] : checkpoints)
            {
                float distance = (float)length(gate.origin - car.prevPos);
                if (!car.lapRunning || !car.lapValid || order != car.nextCheckpoint || distance >= closest)
                    continue;
                closest = distance;
                next = &gate;
            }
            return *next;
        }

        void Update(World* world) override
        {
            ZoneScoped;

            if (!playing)
            {
                wasPlaying = false;
                return;
            }
            bool playStarted = !wasPlaying;
            wasPlaying = true;
            now += Physics::StepSeconds();
            playerVehicle = world->GetSystem<RCBuggy::Driver>().FindVehicle(world);

            // The first StartLine.
            World::EntityList lines = world->Query(Components::StartLine::mask, 0, true);
            hasStartLine = !lines.empty();
            if (hasStartLine)
            {
                World::Entity line = lines[0];
                const Components::StartLine& sl = line.Get<Components::StartLine>();
                resetInPlace = sl.resetInPlace;
                startGate = LapGate(line, sl.width, sl.height, sl.below);
            }

            // The checkpoints, in lap order.
            checkpoints.clear();
            World::EntityList checkpointEntities = world->Query(Components::Checkpoint::mask, 0, true);
            for (World::Entity& ent : checkpointEntities)
            {
                World::Entity e = ent;
                const Components::Checkpoint& cp = e.Get<Components::Checkpoint>();
                checkpoints.push_back({ cp.index, LapGate(e, cp.width, cp.height, cp.below) });
                checkpoints.back().second.shortcut = cp.shortcut;
            }
            std::sort(checkpoints.begin(), checkpoints.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
            checkpointCount = 0;
            uint index = 0;
            for (auto& [order, gate] : checkpoints)
            {
                if (checkpointCount == 0 || order != index)
                    checkpointCount++;
                index = order;
                order = checkpointCount - 1;
            }

            // Every car (RC buggy chassis).
            World::EntityList vehicles = world->Query(Components::RCBuggy::mask);

            // Drop the records of cars that are gone (or whose slot was reused).
            for (auto it = cars.begin(); it != cars.end();)
            {
                bool alive = false;
                for (const World::Entity& v : vehicles)
                    if (v.id == it->first && v.rev == it->second.car.rev) { alive = true; break; }
                it = alive ? std::next(it) : cars.erase(it);
            }

            for (World::Entity& vehicle : vehicles)
            {
                CarLaps& car = cars[vehicle.id];
                car.car = vehicle;

                if (playStarted)
                {
                    car.lapRunning = false;
                    car.lapValid = false;
                    car.prevValid = false;
                    car.hasRespawn = false;
                    car.respawned = false;
                }

                // Reset: no crossing test across the teleport -- a reset right behind the line must
                // neither finish nor start a lap. Back to the last validated gate, the lap goes on;
                // reset anywhere else (no gate validated yet), it is void.
                if (world->GetSystem<RCBuggy::Driver>().WasResetThisFrame(vehicle))
                {
                    if (!car.respawned)
                        car.lapValid = false;
                    car.respawned = false;
                    car.prevValid = false;
                    continue;
                }

                float3 position;
                quaternion rotation;
                PhysicsGetWorldPose(vehicle, position, rotation);

                // The gate the car goes to next is a car width wider on each side. The start line is not while a
                // checkpoint is left: passing close to it on another part of the track would drop the lap.
                float margin = CarWidth(vehicle);

                // the next checkpoint, forward: one more step of the lap (the others are not checked:
                // driving through a later one first is a shortcut, and the lap will miss this one)
                for (const auto& [order, gate] : checkpoints)
                {
                    if (!car.prevValid || !car.lapRunning || !car.lapValid || order != car.nextCheckpoint
                        || gate.Crossing(car.prevPos, position, margin) <= 0)
                        continue;
                    SetRespawn(car, gate, MainWay(order, gate), position);
                    car.inShortcut = gate.shortcut;
                    car.nextCheckpoint++;
                    break;
                }

                int crossing = hasStartLine && car.prevValid ? startGate.Crossing(car.prevPos, position, &NextGate(car) == &startGate ? margin : 0.0f) : 0;
                if (crossing > 0)
                {
                    if (car.lapRunning && car.lapValid)
                    {
                        if (car.nextCheckpoint >= checkpointCount)
                        {
                            double lap = now - car.lapStart;
                            car.laps.push_front(lap);
                            if (car.laps.size() > maxShownLaps)
                                car.laps.pop_back();
                            car.sum += lap;
                            car.count++;
                            if (car.best == 0.0 || lap < car.best)
                                car.best = lap;
                            car.missed = false;
                        }
                        else
                        {
                            car.missed = true;      // dropped: a checkpoint was skipped
                            car.missedAt = now;
                        }
                    }
                    car.lapStart = now;
                    car.lapRunning = true;
                    car.lapValid = true;
                    car.nextCheckpoint = 0;
                    SetRespawn(car, startGate, startGate, position);
                }
                else if (crossing < 0)
                {
                    car.lapValid = false;
                }

                car.prevPos = position;
                car.prevValid = true;
            }
        }
    };
}

// "1:23.456" (or "23.456" under a minute)
static void FormatLapTime(double seconds, char* out, size_t size)
{
    if (seconds < 0.0) seconds = 0.0;
    uint totalMs = (uint)(seconds * 1000.0 + 0.5);
    uint minutes = totalMs / 60000;
    uint secs = (totalMs / 1000) % 60;
    uint ms = totalMs % 1000;
    if (minutes > 0)
        snprintf(out, size, "%u:%02u.%03u", minutes, secs, ms);
    else
        snprintf(out, size, "%u.%03u", secs, ms);
}

void RCBuggy::LapTimer::Window::Update()
{
    LapTimer& timer = world.GetSystem<RCBuggy::LapTimer>();
    const CarLaps* car = timer.PlayerCar();
    if (!timer.hasStartLine && (car == nullptr || car->count == 0))
        return;     // nothing to time on this track

    if (timer.nextGateOpacity > 0.0f && timer.hasStartLine && car != nullptr)
    {
        const LapGate& gate = timer.NextGate(*car);
        ImVec4 color = GameStyle::green;
        color.w = timer.nextGateOpacity;
        DrawWorldLine(gate.origin - gate.x * gate.halfWidth, gate.origin + gate.x * gate.halfWidth, ImGui::GetColorU32(color), 4.0f);
    }

    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - 24.0f, viewport->WorkPos.y + 24.0f),
        ImGuiCond_FirstUseEver, ImVec2(1.0f, 0.0f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(260.0f, 0.0f), ImVec2(FLT_MAX, FLT_MAX));
    if (!ImGui::Begin("Lap Timer##game", nullptr, GameWindow::baseFlags | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::End();
        return;
    }

    char buffer[32];
    char buffer2[32];

    // ---- current lap, big
    {
        bool pushed = GameStyle::PushFont(GameStyle::fontLarge, 2.2f);
        if (car == nullptr || !car->lapRunning)
        {
            ImGui::TextColored(GameStyle::dim, "--:--.---");
        }
        else
        {
            FormatLapTime(timer.now - car->lapStart, buffer, sizeof(buffer));
            ImGui::TextColored(car->lapValid ? GameStyle::text : GameStyle::dim, "%s", buffer);
        }
        GameStyle::PopFont(pushed);
    }

    bool smallFont = GameStyle::PushFont(GameStyle::fontSmall, 1.25f);

    if (!timer.hasStartLine)
        ImGui::TextColored(GameStyle::red, "No start line");
    else if (car == nullptr)
        ImGui::TextColored(GameStyle::dim, "No car");
    else if (!car->lapRunning)
        ImGui::TextColored(GameStyle::dim, "Cross the line to start");
    else if (!car->lapValid)
        ImGui::TextColored(GameStyle::red, "INVALID - car reset / wrong way");
    else if (!timer.checkpoints.empty())
        ImGui::TextColored(GameStyle::dim, "LAP %u   CP %u/%u", car->count + 1, car->nextCheckpoint, timer.checkpointCount);
    else
        ImGui::TextColored(GameStyle::dim, "LAP %u", car->count + 1);
    if (car != nullptr && car->missed && timer.now - car->missedAt < 3.0)
        ImGui::TextColored(GameStyle::red, "LAP NOT COUNTED - missed a checkpoint");

    ImGui::Separator();

    // ---- best / average
    if (car != nullptr && car->count > 0)
    {
        FormatLapTime(car->best, buffer, sizeof(buffer));
        FormatLapTime(car->Average(), buffer2, sizeof(buffer2));
        ImGui::TextColored(GameStyle::dim, "BEST");
        ImGui::SameLine(90.0f);
        ImGui::TextColored(GameStyle::gold, "%s", buffer);
        ImGui::TextColored(GameStyle::dim, "AVG");
        ImGui::SameLine(90.0f);
        ImGui::Text("%s", buffer2);
        ImGui::SameLine();
        ImGui::TextColored(GameStyle::dim, "(%u laps)", car->count);
    }
    else
    {
        ImGui::TextColored(GameStyle::dim, "BEST");
        ImGui::SameLine(90.0f);
        ImGui::TextColored(GameStyle::dim, "-");
        ImGui::TextColored(GameStyle::dim, "AVG");
        ImGui::SameLine(90.0f);
        ImGui::TextColored(GameStyle::dim, "-");
    }

    // ---- last laps, newest first
    if (car != nullptr && !car->laps.empty())
    {
        ImGui::Separator();
        if (ImGui::BeginTable("laps", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit))
        {
            for (uint i = 0; i < (uint)car->laps.size(); i++)
            {
                double lap = car->laps[i];
                bool isBest = lap == car->best;
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextColored(GameStyle::dim, "%u", car->count - i);
                ImGui::TableSetColumnIndex(1);
                FormatLapTime(lap, buffer, sizeof(buffer));
                ImGui::TextColored(isBest ? GameStyle::gold : GameStyle::text, "%s", buffer);
                ImGui::TableSetColumnIndex(2);
                if (isBest)
                    ImGui::TextColored(GameStyle::gold, "best");
                else
                {
                    FormatLapTime(lap - car->best, buffer, sizeof(buffer));
                    ImGui::TextColored(GameStyle::red, "+%s", buffer);
                }
            }
            ImGui::EndTable();
        }
    }

    ImGui::Spacing();
    if (ImGui::Button("Reset"))
        timer.Reset();

    GameStyle::PopFont(smallFont);
    ImGui::End();
}
