#pragma once

// In-game window (a GameWindow, UI.h), opened from the game menu: the cars the player can drive.
// A car is a prefab (World::SavePrefab) in <project>\RCSetups, <name>.seed. Picking one loads it in
// place of the driven car (the car this window loaded before goes with everything its load created,
// World::Unload), dropped from 20 cm, pitched 15-25 and rolled 20-30 degrees to a random side.
// The cars of a subfolder (RCSetups\Lego) are listed under its name, closed until clicked.
// Outside Deploy, a .rcsetup whose header comments name its visual, relative to the project,
//   # visual: Source\Lego\LandRover42110_RC.fbx
// gets a Refresh button: RC Setup's "Load setup..." then "Load visual..." (RCBuggy.h) on the driven
// car, which is then saved as <name>.seed next to it. Picking a car whose prefab is older than its setup or visual
// refreshes it the same way. Deploy ships no Source, only the prefabs.
// While it is open the camera orbits the car (RCBuggy::Player::orbit): left drag turns, wheel zooms.
namespace RCBuggy
{
class CarPicker : public GameWindow
{
public:
    bool isOpen = false;

    void Toggle()
    {
        isOpen = !isOpen;
        if (isOpen)
            Scan();
    }

    void Update() override
    {
        if (world.HasSystem<RCBuggy::Player>())
            world.GetSystem<RCBuggy::Player>().orbit = isOpen;
        if (!isOpen)
            return;
        ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + 24.0f, viewport->WorkPos.y + 100.0f), ImGuiCond_Appearing);
        if (!ImGui::Begin("Cars##game", &isOpen, GameWindow::baseFlags | ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::End();
            return;
        }

        bool font = GameStyle::PushFont(GameStyle::fontSmall, 1.25f);
        World::Entity car = world.GetSystem<RCBuggy::Driver>().FindVehicle(&world);
        if (!car.IsValid())
            ImGui::TextDisabled("No car to drive in this scene.");
        else if (cars.empty())
            ImGui::TextDisabled("No car prefab (.seed) in RCSetups.");
        else
        {
            bool sectionOpen = true;
            String section;     // the cars out of any subfolder come first
            for (Car& c : cars)
            {
                if (c.section != section)
                {
                    section = c.section;
                    sectionOpen = ImGui::TreeNodeEx(section.c_str(), ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_SpanAvailWidth);
                }
                if (!sectionOpen)
                    continue;
                ImGui::PushID(c.name.c_str());
                bool selected = picked == car && pickedName == c.name;
                ImGui::BeginDisabled(c.prefab.empty());
                if (ImGui::Selectable(c.name.c_str(), selected, 0, ImVec2(360.0f, 0.0f)))
                    Pick(car, c);
                ImGui::EndDisabled();
#ifndef SEED_DEPLOY
                if (!c.setup.empty())
                {
                    ImGui::SameLine();
                    if (ImGui::SmallButton("Refresh"))
                        Refresh(car, c);
                    ImGui::SetItemTooltip("Load %s and its visual on this car, then save it as the prefab.", c.setup.c_str());
                }
#endif
                ImGui::PopID();
            }
        }
        if (!status.empty())
            ImGui::TextColored(GameStyle::dim, "%s", status.c_str());
        GameStyle::PopFont(font);
        ImGui::End();
    }

    // The car prefabs out of any subfolder, absolute paths.
    std::vector<String> TopPrefabs()
    {
        Scan();
        std::vector<String> files;
        for (const Car& c : cars)
            if (c.section.empty() && !c.prefab.empty())
                files.push_back(project.SceneAbs(c.prefab));
        return files;
    }

    // Picks the car named `name` for the driven car, as a click in the window does.
    bool Pick(const String& name)
    {
        Scan();
        World::Entity car = world.GetSystem<RCBuggy::Driver>().FindVehicle(&world);
        for (Car& c : cars)
            if (c.name == name && car.IsValid() && !c.prefab.empty())
            {
                Pick(car, c);
                return true;
            }
        IOs::Log("Car picker: no car prefab named {}", name.c_str());
        return false;
    }

private:
    struct Car { String name, section, prefab, setup, visual; };     // files project-relative; empty when there is none
    std::vector<Car> cars;
    World::Entity picked;
    String pickedName;
    World::LoadResult pickedLoad;   // the last car this window loaded: released with it on the next pick
    String status;

    static constexpr float spawnHeight = 0.2f;     // metres above the old car
    static constexpr float degrees = 3.14159265f / 180.0f;
    static constexpr float spawnRoll[2] = { 20.0f * degrees, 30.0f * degrees };    // either side, about the forward axis
    static constexpr float spawnPitch[2] = { 15.0f * degrees, 25.0f * degrees };   // nose up or down
    std::mt19937 random{ std::random_device{}() };

    // An angle in [range[0], range[1]], on a random side.
    float RandomTilt(const float range[2])
    {
        float angle = std::uniform_real_distribution<float>(range[0], range[1])(random);
        return std::bernoulli_distribution(0.5)(random) ? angle : -angle;
    }

    void Scan()
    {
        namespace fs = std::filesystem;
        fs::path folder = fs::path(project.SceneAbs("RCSetups").c_str());
        std::map<std::pair<std::string, std::string>, Car> byName;     // by section, then name
        std::error_code ec;
        for (const fs::directory_entry& entry : fs::recursive_directory_iterator(folder, ec))
        {
            fs::path file = entry.path().lexically_relative(folder);
            std::pair key(file.parent_path().string(), file.stem().string());
            String relative = String(("RCSetups\\" + file.string()).c_str());
            if (file.extension() == ".seed")
                byName[key].prefab = relative;
#ifndef SEED_DEPLOY
            else if (file.extension() == ".rcsetup")
            {
                String visual = RCSetupFile::VisualOf(String(entry.path().string().c_str()));
                if (!visual.empty())
                {
                    byName[key].setup = relative;
                    byName[key].visual = visual;
                }
            }
#endif
        }
        cars.clear();
        for (auto& [key, c] : byName)
        {
            c.section = String(key.first.c_str());
            c.name = String(key.second.c_str());
            cars.push_back(c);
        }
    }

    void Pick(World::Entity car, Car& c)
    {
        World::LoadResult loaded = world.Load(project.SceneAbs(c.prefab));
        World::Entity next = loaded.root;
        if (!next.IsValid() || !next.Has<Components::RCBuggy>() || !next.Has<Components::Transform>())
        {
            world.Unload(loaded);
            status = std::format("{} is not a car prefab", c.prefab.c_str());
            IOs::Log("Car picker: {}", status.c_str());
            return;
        }

        // At the old car's place and heading, 20 cm up, pitched and rolled at random in the car's own
        // frame. Heading only: a car picked while on its roof lands on its wheels.
        // Row-vector matrices (p' = p * M): tilt in the car's frame first, then the heading.
        float4x4 from = ComputeWorldMatrix(car);
        float yaw = atan2f((float)from[2].x, (float)from[2].z);
        float pitch = RandomTilt(spawnPitch), roll = RandomTilt(spawnRoll);
        float3x3 pitchM = float3x3(1, 0, 0, 0, cosf(pitch), sinf(pitch), 0, -sinf(pitch), cosf(pitch));
        float3x3 rollM = float3x3(cosf(roll), sinf(roll), 0, -sinf(roll), cosf(roll), 0, 0, 0, 1);
        float3x3 yawM = float3x3(cosf(yaw), 0, -sinf(yaw), 0, 1, 0, sinf(yaw), 0, cosf(yaw));
        Components::Transform& to = next.Get<Components::Transform>();
        to.position = from[3].xyz + float3(0, spawnHeight, 0);
        to.rotation = normalize(MatrixToQuaternion(mul(mul(pitchM, rollM), yawM)));
        to.version++;
        // The old car: its hierarchy (also what was added under it since), and when this window
        // loaded it, everything that load created -- its asset entities are not in the hierarchy.
        for (auto& e : world.CollectHierarchy(car))
            World::Entity(e).Release();
        if (World::Entity(pickedLoad.root) == car)
            world.Unload(pickedLoad);
        pickedLoad = loaded;

        if (!c.visual.empty())
            RCBuggyVisual::SetFile(next, c.visual);     // prefabs saved before the car carried it
        world.GetSystem<RCBuggy::Driver>().vehicle = next;
        world.StructureChanged();
        picked = next;
        pickedName = c.name;
        status = "";
#ifndef SEED_DEPLOY
        if (Stale(c))
            Refresh(next, c);
#endif
    }

#ifndef SEED_DEPLOY
    // The prefab is older than its setup or its visual: one of them was edited since it was saved.
    bool Stale(const Car& c)
    {
        namespace fs = std::filesystem;
        if (c.setup.empty())
            return false;
        std::error_code ec;
        auto time = [&](const String& file) { return fs::last_write_time(fs::path(project.SceneAbs(file).c_str()), ec); };
        fs::file_time_type prefab = time(c.prefab);
        return time(c.setup) > prefab || time(c.visual) > prefab;
    }

    void Refresh(World::Entity car, Car& c)
    {
        String report;
        if (!RCSetupFile::Load(car, project.SceneAbs(c.setup), report) || !RCBuggyVisual::Load(car, project.SceneAbs(c.visual), report))
        {
            status = report;
            IOs::Log("Car picker: {}", report.c_str());
            return;
        }
        c.prefab = String(std::filesystem::path(c.setup.c_str()).replace_extension(".seed").string().c_str());
        world.SavePrefab(car, project.SceneAbs(c.prefab));
        picked = car;
        pickedName = c.name;
        status = std::format("Saved {}", c.prefab.c_str());
    }
#endif
};
CarPicker carPicker;
}
