#pragma once

// The main menu's "Street level" entry (GameMenu.h): clears the world, loads the scene of
// Tools\Neighbourhood\build.py with its colliders, puts an RC car behind the starting line and plays.
// Each glTF is imported once, then read back from a .seed in the project's Generated folder until build.py writes a new one.
// A deployed game only has these .seed files.
// -cricketHollow on the command line presses it.
namespace RCBuggy
{
struct CricketHollow : SystemBase
{
    CricketHollow(Engine& engine) : SystemBase(engine, SystemTypeId<CricketHollow>(), {}, Phase::exclusive) {}

    void Open()
    {
        for (const char* part : { scenePart, collidersPart })
            if (!std::filesystem::exists(SeedOf(part)) && !std::filesystem::exists(SourceOf(part)))
            {
                IOs::Log("Cricket Hollow: no {}, run Tools\\Neighbourhood\\build.py", part);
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
    static constexpr const char* scenePart = "CricketHollow";
    static constexpr const char* collidersPart = "CricketHollowColliders";
    uint framesToOpen = projectFrames, framesToLoad = 0, framesToPlay = 0;

    static std::filesystem::path SeedOf(const std::string& part)
    {
        return std::filesystem::path(project.GeneratedDirAbs().c_str()) / (part + ".seed");
    }

    static std::filesystem::path SourceOf(const std::string& part)
    {
#ifdef SEED_DEPLOY
        return {};      // a deployed game has no import sources
#else
        return std::filesystem::absolute("..\\..\\Tools\\Neighbourhood\\Source\\CricketHollow") / (part + ".gltf");
#endif
    }

    bool Load()
    {
        World::Entity start = Find(LoadPart(scenePart, SolidScene), "Start");
        if (!start.IsValid() || !start.Has<Components::StartLine>())
        {
            IOs::Log("Cricket Hollow: no Start node in {}", scenePart);
            return false;
        }
        LoadPart(collidersPart, HiddenColliders);
        const Components::StartLine& line = start.Get<Components::StartLine>();
        PlaceCar(LapGate(start, line.width, line.height, line.below));
        editorState.selectedObject = {};
        editorState.dirtyHierarchy = true;
        return true;
    }

    World::Entity LoadPart(const char* part, void (*prepare)(World::Entity root))
    {
        std::filesystem::path source = SourceOf(part);
        String seed = String(SeedOf(part).string());
        std::error_code missing;        // a missing file is older than any other
        if (std::filesystem::last_write_time(seed.c_str(), missing) > std::filesystem::last_write_time(source, missing))
        {
            World::LoadResult loaded = world.Load(seed);
            if (assetLibrary.HasMeshes(loaded) || !std::filesystem::exists(source))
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
