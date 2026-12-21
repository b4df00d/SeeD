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
    // Chase camera zoom: FollowCamera::distanceMin / fovMin and distanceMax / fovMax of the
    // player's camera, in metres and degrees.
    float chaseDistanceNear = 0.0f;
    float chaseFovNear = 90.0f;
    float chaseDistanceFar = 15.0f;
    float chaseFovFar = 30.0f;
    // Driver view: FollowCamera::leadTime (seconds), leadZoom and leadSmoothTime (seconds).
    float chaseLeadTime = 0.3f;
    float chaseLeadZoom = 1.0f;
    float chaseLeadSmooth = 0.15f;

    // Arrow keys: seconds for throttle / steering to ramp from 0 to full (RCBuggy::Driver). 0 is instant.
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
            if (key == "chaseDistanceNear") chaseDistanceNear = value;
            else if (key == "chaseFovNear") chaseFovNear = value;
            else if (key == "chaseDistanceFar") chaseDistanceFar = value;
            else if (key == "chaseFovFar") chaseFovFar = value;
            else if (key == "chaseLeadTime") chaseLeadTime = value;
            else if (key == "chaseLeadZoom") chaseLeadZoom = value;
            else if (key == "chaseLeadSmooth") chaseLeadSmooth = value;
            else if (key == "keyThrottleRamp") keyThrottleRamp = value;
            else if (key == "keySteeringRamp") keySteeringRamp = value;
#ifdef _DEBUG
            else IOs::Log("Game options: unknown key {} in {}", key.c_str(), path.c_str());
#endif
        }
    }

    void Apply()
    {
        if (world.HasSystem<RCBuggy::Driver>())
        {
            RCBuggy::Driver& driver = world.GetSystem<RCBuggy::Driver>();
            driver.keyThrottleRampTime = keyThrottleRamp;
            driver.keySteeringRampTime = keySteeringRamp;
        }
        World::Entity cam = world.HasSystem<Systems::FlyCamera>() ? world.GetSystem<Systems::FlyCamera>().camera : World::Entity();
        if (!cam.IsValid() || !cam.Has<Components::FollowCamera>())
            return;
        Components::FollowCamera& follow = cam.Get<Components::FollowCamera>();
        follow.distanceMin = chaseDistanceNear;
        follow.fovMin = chaseFovNear;
        follow.distanceMax = chaseDistanceFar;
        follow.fovMax = chaseFovFar;
        follow.leadTime = chaseLeadTime;
        follow.leadZoom = chaseLeadZoom;
        follow.leadSmoothTime = chaseLeadSmooth;
    }

    void Save()
    {
        std::ofstream f(filePath.c_str());
        if (!f.is_open())
        {
            IOs::Log("Game options: cannot write {}", filePath.c_str());
            return;
        }
        f << "chaseDistanceNear " << chaseDistanceNear << "\n";
        f << "chaseFovNear " << chaseFovNear << "\n";
        f << "chaseDistanceFar " << chaseDistanceFar << "\n";
        f << "chaseFovFar " << chaseFovFar << "\n";
        f << "chaseLeadTime " << chaseLeadTime << "\n";
        f << "chaseLeadZoom " << chaseLeadZoom << "\n";
        f << "chaseLeadSmooth " << chaseLeadSmooth << "\n";
        f << "keyThrottleRamp " << keyThrottleRamp << "\n";
        f << "keySteeringRamp " << keySteeringRamp << "\n";
    }

private:
    String filePath;
};
GameOptions gameOptions;
}
