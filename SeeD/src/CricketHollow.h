#pragma once

// The main menu's "Street level" entry (GameMenu.h): clears the world, loads the scene of
// Tools\Neighbourhood\build.py with its colliders, puts an RC car behind the starting line and plays.
// Each glTF is imported once, then read back from a .seed in the project's Generated folder until build.py writes a new one.
// -cricketHollow on the command line presses it.
namespace RCBuggy
{
struct CricketHollow : SystemBase
{
    CricketHollow(Engine& engine) : SystemBase(engine, SystemTypeId<CricketHollow>(), {}, Phase::exclusive) {}

    void Open()
    {
        folder = std::filesystem::absolute("..\\..\\Tools\\Neighbourhood\\Source\\CricketHollow");
        if (!std::filesystem::exists(folder / "CricketHollow.gltf"))
        {
            IOs::Log("Cricket Hollow: {} is empty, run Tools\\Neighbourhood\\build.py", folder.string());
            return;
        }
        engine.Play(false);
        editorState.selectedObject = {};
        editorState.currentWorldPath = "";      // Save World must not write over the world just closed
        ImGui::SetWindowFocus(nullptr);         // the clicked window would keep the keyboard from the game
        world.Clear();
        framesToLoad = releaseFrames;
        framesToPlay = 0;
    }

    void Update(World*) override
    {
        if (framesToOpen > 0 && --framesToOpen == 0 && commandLine.Has("cricketHollow"))
            Open();
        if (framesToLoad > 0 && --framesToLoad == 0 && Load())
            framesToPlay = settleFrames;
        else if (framesToPlay > 0 && --framesToPlay == 0)
            engine.Play(true);
    }

private:
    static constexpr uint releaseFrames = 3;        // World::Clear defers the release of the entities
    static constexpr uint settleFrames = 3;         // the physics makes the colliders' bodies
    static constexpr uint projectFrames = 60;       // the project opens its own world first
    static constexpr float behindLine = 0.5f;       // the lap starts when the car crosses the line
    static constexpr float lift = 0.03f;
    std::filesystem::path folder;
    uint framesToOpen = projectFrames, framesToLoad = 0, framesToPlay = 0;

    bool Load()
    {
        World::Entity start = Find(LoadPart("CricketHollow", SolidScene), "Start");
        if (!start.IsValid() || !start.Has<Components::StartLine>())
        {
            IOs::Log("Cricket Hollow: no Start node in {}", folder.string());
            return false;
        }
        LoadPart("CricketHollowColliders", HiddenColliders);
        const Components::StartLine& line = start.Get<Components::StartLine>();
        PlaceCar(LapGate(start, line.width, line.height, line.below));
        editorState.selectedObject = {};
        editorState.dirtyHierarchy = true;
        return true;
    }

    World::Entity LoadPart(const std::string& name, void (*prepare)(World::Entity root))
    {
        std::filesystem::path source = folder / (name + ".gltf");
        String seed = project.GeneratedDirAbs() + String((name + ".seed").c_str());
        std::error_code missing;
        if (std::filesystem::last_write_time(seed.c_str(), missing) > std::filesystem::last_write_time(source) && !missing)
        {
            World::LoadResult loaded = world.Load(seed);
            if (assetLibrary.HasMeshes(loaded))
                return loaded.root;
            world.Unload(loaded);
        }
        World::Entity root = assetLibrary.LoadScene(String(source.string())).root;
        prepare(root);
        world.SavePrefab(root, seed);
        return root;
    }

    static void SolidScene(World::Entity root)
    {
        World::Entity solid = Find(root, "Solid");
        if (solid.IsValid())
            SetPhysicsPresetRecursive(solid, 0 /*Static*/, 5 /*Mesh*/);
    }

    // Jumps, driveways and small objects are hit through smooth stand-ins, never drawn.
    static void HiddenColliders(World::Entity root)
    {
        SetPhysicsPresetRecursive(root, 0 /*Static*/, 5 /*Mesh*/);
        for (EntityBase& e : world.CollectHierarchy(root))
            if (World::Entity(e).Has<Components::Instance>())
                World::Entity(e).Get<Components::Instance>().hidden = true;
    }

    static World::Entity Find(World::Entity root, const char* name)
    {
        for (EntityBase& e : world.CollectHierarchy(root))
            if (World::Entity(e).Has<Components::Name>() && strcmp(World::Entity(e).Get<Components::Name>().name, name) == 0)
                return e;
        return {};
    }

    // The project's RC10B7.1, or the bare chassis when it has none.
    static void PlaceCar(const LapGate& gate)
    {
        MakeRCBuggy(false);
        carPicker.Pick("RC10B7.1");
        World::Entity car = world.GetSystem<RCBuggy::Driver>().FindVehicle(&world);
        Components::Transform& transform = car.Get<Components::Transform>();
        quaternion rotation;
        float3 position;
        gate.ResetPose(lift, position, rotation);
        transform.position = position - gate.z * behindLine;
        transform.rotation = rotation;
        transform.version++;

        World::Entity camera = world.GetSystem<Systems::FlyCamera>().camera;
        if (!camera.IsValid())
            return;
        Components::Transform& view = camera.Get<Components::Transform>();
        view.position = transform.position - gate.z * 2.0f + gate.y * 0.8f;
        view.rotation = rotation;
        if (camera.Has<Components::FollowCamera>())
            camera.Get<Components::FollowCamera>().mode = Components::FollowCamera::Mode::follow;
    }
};

void OpenCricketHollow() { world.GetSystem<CricketHollow>().Open(); }
}
