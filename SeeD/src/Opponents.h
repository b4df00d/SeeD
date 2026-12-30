#pragma once

// The cars the player races against: `wanted` of them while playing, taken in turn from the car prefabs
// at the top of <project>\RCSetups (the Cars window's first ones), each put on a free place of a grid
// behind the start line. The AI driver (AIDriver.h) drives them. They need a track with a start line
// (TrackPath.h). Loading them changes the world's structure, hence an exclusive system.
namespace RCBuggy
{
struct Opponents : SystemBase
{
    Opponents(Engine& engine, std::vector<SystemBase*> runAfter) : SystemBase(engine, SystemTypeId<Opponents>(), runAfter, Phase::exclusive) {}

    static constexpr uint maxCount = 7;
    uint wanted = 0;            // set by the player's options (GameOptions.h)

    struct Opponent
    {
        World::LoadResult load;
        World::Entity car;
        String name;            // of its prefab
    };
    std::vector<Opponent> cars;

    void Off() override { RemoveDownTo(0); }
    void OnWorldCleared() override { cars.clear(); }

    // One car at most per frame: loading one takes a few milliseconds.
    void Update(World* world) override
    {
        ZoneScoped;
        std::erase_if(cars, [](Opponent& o) { return !o.car.IsValid(); });
        uint count = playing ? std::min(wanted, maxCount) : 0;
        RemoveDownTo(count);
        if (cars.size() < count)
            Add(world);
    }

private:
    std::vector<String> prefabs;

    void RemoveDownTo(uint count)
    {
        for (; cars.size() > count; cars.pop_back())
            world.Unload(cars.back().load);
    }

    void Add(World* world)
    {
        // From here on the player's car is this one, not just the first car of the world.
        Driver& driver = world->GetSystem<Driver>();
        driver.vehicle = driver.FindVehicle(world);
        LapGate place;
        if (!driver.vehicle.IsValid() || !FreePlace(world, driver.vehicle, place))
            return;
        if (prefabs.empty())
            prefabs = carPicker.TopPrefabs();
        if (prefabs.empty())
        {
            wanted = 0;
            IOs::Log("Opponents: no car prefab (.seed) in RCSetups");
            return;
        }

        const String& file = prefabs[cars.size() % prefabs.size()];
        Opponent opponent;
        opponent.load = world->Load(file);
        opponent.car = opponent.load.root;
        opponent.name = String(std::filesystem::path(file.c_str()).stem().string());
        if (!opponent.car.IsValid() || !opponent.car.Has<Components::RCBuggy>() || !opponent.car.Has<Components::Transform>())
        {
            IOs::Log("Opponents: {} is not a car prefab", file.c_str());
            world->Unload(opponent.load);
            prefabs.erase(std::find(prefabs.begin(), prefabs.end(), file));
            return;
        }
        for (EntityBase& created : opponent.load.created)      // never saved with the scene
            if (World::Entity(created).Has<Components::State>())
                World::Entity(created).Get<Components::State>().flags |= Components::State::Flags::transient;
        Components::Transform& transform = opponent.car.Get<Components::Transform>();
        place.ResetPose(gridLift, transform.position, transform.rotation);
        transform.version++;
        cars.push_back(opponent);
        world->StructureChanged();
    }

    static constexpr float gridLift = 0.05f;        // m above the floor
    static constexpr float gridFirstRow = 0.8f;     // m behind the start line
    static constexpr float gridRowSpacing = 0.8f;   // m
    static constexpr float gridClear = 0.6f;        // m around a place without another car
    static constexpr uint gridPlaces = 32;

    // The first place of the grid, two abreast behind the start line, with no car on it and no jump under it.
    static bool FreePlace(World* world, World::Entity player, LapGate& place)
    {
        float3 position;
        quaternion rotation;
        PhysicsGetWorldPose(player, position, rotation);
        TrackPath path;
        if (!path.Find(position, float3(0, 0, 1)) || !path.build->hasStart)
            return false;
        const TrackGen::Build& b = *path.build;
        World::EntityList cars = world->Query(Components::RCBuggy::mask);
        int start = path.Nearest(b.startPos);
        for (uint k = 0; k < gridPlaces; k++)
        {
            int sample = path.Ahead(start, -(gridFirstRow + gridRowSpacing * (k / 2)));
            TrackGen::V2 at = b.pts[sample] + path.Left(sample) * (b.hws[sample] * (k % 2 ? -0.4f : 0.4f));
            bool free = true;
            for (const TrackGen::JumpPreview& jump : b.jumps)
                free = free && (jump.index >= TRACK_MAX_JUMPS || !path.Box(jump).Covers(at, 0.0f, gridClear));
            place.origin = path.PointToWorld(at, sample);
            for (World::Entity car : cars)
            {
                PhysicsGetWorldPose(car, position, rotation);
                free = free && (float)length(position - place.origin) > gridClear;
            }
            if (!free)
                continue;
            place.y = float3(0, 1, 0);
            place.z = normalize(path.ToWorld(b.tans[sample] * (float)path.dir));
            place.x = cross(place.y, place.z);
            return true;
        }
        return false;
    }
};
}
