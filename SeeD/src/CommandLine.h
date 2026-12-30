#pragma once

// SeeD.exe ["project path"] [-name] [-name=value] ...
// Every engine option given at launch comes from here, never from environment variables.
// A value with spaces is quoted: "-rcBenchPick=Lego Defender 42110 4WD;Lego Peugeot 9X8 4WD".
//   -noRT, -noDLSS              the fallbacks of GPUs without raytracing / DLSS (GPU.h)
//   -keepRT                     raytracing on battery too, instead of the noRT render (GPU::RestsRaytracing)
//   -profileTasks               time every task of the frame graph (Profiling.h, profile_cpu skill)
//   -allocTrace=count           call sites of the allocations in <count> frames, once assets settle (Profiling.h)
//   -openAllWindows             editor shown with every window open (UI.h)
//   -rcBench*                   the RC test bench's scripted runs (RCTestBench.h)
//   -cullingBench[=scene,...]   score the GPU culling on the test scenes, then quit (CullingBench.h)
//   -physicsSubSteps=n          Jolt sub-steps per 60 Hz frame, over the project's setting (Project.h)
//   -aiDrive[=seconds]          play with the AI driving the car, laps logged, quit after <seconds> (AIDriver.h)
//   -aiFast                     fixed frame time and no vsync: a scripted run takes less time (AIDriver.h)
//   -aiLearn                    a new learning session, as from the game's menu (AIDriver.h)
//   -aiForget                   the AI starts with nothing learned of the tracks, and saves nothing (AIDriver.h)
//   -aiOpponents=n, -aiLevel=x  AI cars to race against and the power on their speeds, over the player's options (GameOptions.h)
//   -aiSet=name=value,...       the AI driver's tuning at launch, names as in its panel (AIDriver.h)
struct CommandLine
{
    std::string project;
    std::map<std::string, std::string> options;     // "-name=value" -> options["name"] = "value"

    void Parse()
    {
        int count = 0;
        LPWSTR* args = CommandLineToArgvW(GetCommandLineW(), &count);
        for (int i = 1; i < count; i++)
        {
            std::string arg = std::filesystem::path(args[i]).string();
            if (arg.empty())
                continue;
            if (arg[0] != '-')
            {
                project = arg;
                continue;
            }
            size_t equal = arg.find('=');
            options[arg.substr(1, equal - 1)] = equal == std::string::npos ? "" : arg.substr(equal + 1);
        }
        LocalFree(args);
    }

    bool Has(const char* name) const { return options.contains(name); }

    // The option's value, nullptr when the option is not on the command line.
    const char* Get(const char* name) const
    {
        auto it = options.find(name);
        return it == options.end() ? nullptr : it->second.c_str();
    }
};
inline CommandLine commandLine;
