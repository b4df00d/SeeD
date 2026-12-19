#pragma once

// The player's options for the RC game: not the engine's (Project.h), nor a track's or a car's.
// Saved next to the project file, <project>\gameOptions.txt, as soon as one changes in the Options
// window (GameMenu.h). One line per option, "<key> <value>"; a missing line keeps the default.
// The systems know nothing of them: Apply writes them over the components they override, every
// frame while playing, so an edit of those fields in the editor only holds out of play mode.
class GameOptions
{
public:
    // Chase camera zoom: FollowCamera::fovMin / fovMax of the player's camera, in degrees.
    float chaseFovNear = 90.0f;
    float chaseFovFar = 30.0f;

    // Arrow keys: seconds for throttle / steering to ramp from 0 to full (Systems::Driver). 0 is instant.
    float keyThrottleRamp = 0.25f;
    float keySteeringRamp = 0.15f;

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
            if (key == "chaseFovNear") chaseFovNear = value;
            else if (key == "chaseFovFar") chaseFovFar = value;
            else if (key == "keyThrottleRamp") keyThrottleRamp = value;
            else if (key == "keySteeringRamp") keySteeringRamp = value;
#ifdef _DEBUG
            else IOs::Log("Game options: unknown key {} in {}", key.c_str(), path.c_str());
#endif
        }
    }

    void Apply()
    {
        if (world.HasSystem<Systems::Driver>())
        {
            Systems::Driver& driver = world.GetSystem<Systems::Driver>();
            driver.keyThrottleRampTime = keyThrottleRamp;
            driver.keySteeringRampTime = keySteeringRamp;
        }
        World::Entity cam = world.HasSystem<Systems::Player>() ? world.GetSystem<Systems::Player>().camera : World::Entity();
        if (!cam.IsValid() || !cam.Has<Components::FollowCamera>())
            return;
        Components::FollowCamera& follow = cam.Get<Components::FollowCamera>();
        follow.fovMin = chaseFovNear;
        follow.fovMax = chaseFovFar;
    }

    void Save()
    {
        std::ofstream f(filePath.c_str());
        if (!f.is_open())
        {
            IOs::Log("Game options: cannot write {}", filePath.c_str());
            return;
        }
        f << "chaseFovNear " << chaseFovNear << "\n";
        f << "chaseFovFar " << chaseFovFar << "\n";
        f << "keyThrottleRamp " << keyThrottleRamp << "\n";
        f << "keySteeringRamp " << keySteeringRamp << "\n";
    }

private:
    String filePath;
};
GameOptions gameOptions;
