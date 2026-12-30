#pragma once

// The player's options for the RC game: not the engine's (Project.h), nor a track's or a car's.
// Saved next to the project file, <project>\gameOptions.txt, as soon as one changes in the Options
// window (GameMenu.h). One line per option, "<key> <value>"; a missing line keeps the default.
// The systems know nothing of them: Apply writes them over the components they override, every
// frame while playing, so an edit of those fields in the editor only holds out of play mode.
namespace RCBuggy
{
class GameOptions
{
public:
    // Chase camera: the near and far sets of the player's camera (FollowCamera), blended by the
    // distance to the car. Metres, degrees and seconds.
    struct ChaseSet
    {
        float distance;
        float fov;
        float leadTime = 0.3f;
        float leadZoom = 0.5f;
        float leadSmooth = 0.15f;
    };
    ChaseSet chaseNear = { 0.0f, 90.0f };
    ChaseSet chaseFar = { 15.0f, 30.0f };
    float chaseDistancePower = 2.0f;    // the blend's curve: 1 is linear, higher brings the far set earlier

    bool keyboardDrive = true;      // the arrow keys drive the car (RCBuggy::Driver)
    // Arrow keys: seconds for throttle / steering to ramp from 0 to full (RCBuggy::Driver). 0 is instant.
    float keyThrottleRamp = 0.25f;
    float keySteeringRamp = 0.15f;

    float opponents = 0.0f;         // AI cars to race against (RCBuggy::Opponents), a whole number
    float opponentLevel = 1.15f;    // AIDriver::opponentLevel: 1 is the fastest, higher is slower

    float nextCheckpointOpacity = 0.0f;     // of the green line across the next checkpoint (RCBuggy::LapTimer). 0 is off

    void Load(String path)
    {
        filePath = path;
        std::ifstream f(path.c_str());
        if (!f.is_open())
            return;
        std::string key;
        float value;
        while (f >> key >> value)
        {
            bool known = false;
            for (const Switch& option : switches)
                if (key == option.key)
                {
                    *option.value = value != 0.0f;
                    known = true;
                }
            for (const Option& option : options)
            {
                // a key saved before the near and far sets were split sets both
                if (key == option.key || key + "Near" == option.key || key + "Far" == option.key)
                {
                    *option.value = value;
                    known = true;
                }
            }
#ifdef _DEBUG
            if (!known)
                IOs::Log("Game options: unknown key {} in {}", key.c_str(), path.c_str());
#endif
        }
    }

    void Apply()
    {
        if (world.HasSystem<RCBuggy::Driver>())
        {
            RCBuggy::Driver& driver = world.GetSystem<RCBuggy::Driver>();
            driver.keyboardDrive = keyboardDrive;
            driver.keyThrottleRampTime = keyThrottleRamp;
            driver.keySteeringRampTime = keySteeringRamp;
        }
        if (world.HasSystem<RCBuggy::LapTimer>())
            world.GetSystem<RCBuggy::LapTimer>().nextGateOpacity = nextCheckpointOpacity;
        // the command line wins, for scripted runs
        const char* count = commandLine.Get("aiOpponents");
        const char* level = commandLine.Get("aiLevel");
        bool learning = world.GetSystem<AIDriver>().session.on;     // with all the cars there are
        world.GetSystem<Opponents>().wanted = count ? atoi(count) : learning ? Opponents::maxCount : (uint)opponents;
        world.GetSystem<AIDriver>().opponentLevel = level ? (float)atof(level) : opponentLevel;
        World::Entity cam = world.HasSystem<Systems::FlyCamera>() ? world.GetSystem<Systems::FlyCamera>().camera : World::Entity();
        if (!cam.IsValid() || !cam.Has<Components::FollowCamera>())
            return;
        Components::FollowCamera& follow = cam.Get<Components::FollowCamera>();
        follow.distanceNear = chaseNear.distance;
        follow.fovNear = chaseNear.fov;
        follow.leadTimeNear = chaseNear.leadTime;
        follow.leadZoomNear = chaseNear.leadZoom;
        follow.leadSmoothTimeNear = chaseNear.leadSmooth;
        follow.distanceFar = chaseFar.distance;
        follow.fovFar = chaseFar.fov;
        follow.leadTimeFar = chaseFar.leadTime;
        follow.leadZoomFar = chaseFar.leadZoom;
        follow.leadSmoothTimeFar = chaseFar.leadSmooth;
        follow.distancePower = chaseDistancePower;
    }

    void Save()
    {
        std::ofstream f(filePath.c_str());
        if (!f.is_open())
        {
            IOs::Log("Game options: cannot write {}", filePath.c_str());
            return;
        }
        for (const Option& option : options)
            f << option.key << " " << *option.value << "\n";
        for (const Switch& option : switches)
            f << option.key << " " << (*option.value ? 1 : 0) << "\n";
    }

private:
    struct Option { const char* key; float* value; };
    const Option options[16] =
    {
        { "chaseDistanceNear", &chaseNear.distance },
        { "chaseFovNear", &chaseNear.fov },
        { "chaseLeadTimeNear", &chaseNear.leadTime },
        { "chaseLeadZoomNear", &chaseNear.leadZoom },
        { "chaseLeadSmoothNear", &chaseNear.leadSmooth },
        { "chaseDistanceFar", &chaseFar.distance },
        { "chaseFovFar", &chaseFar.fov },
        { "chaseLeadTimeFar", &chaseFar.leadTime },
        { "chaseLeadZoomFar", &chaseFar.leadZoom },
        { "chaseLeadSmoothFar", &chaseFar.leadSmooth },
        { "chaseDistancePower", &chaseDistancePower },
        { "keyThrottleRamp", &keyThrottleRamp },
        { "keySteeringRamp", &keySteeringRamp },
        { "nextCheckpointOpacity", &nextCheckpointOpacity },
        { "opponents", &opponents },
        { "opponentLevel", &opponentLevel },
    };
    struct Switch { const char* key; bool* value; };
    const Switch switches[1] =
    {
        { "keyboardDrive", &keyboardDrive },
    };
    String filePath;
};
GameOptions gameOptions;
}
