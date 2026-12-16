#pragma once

// CPU_PROFILE("name"): a Tracy zone that also times its scope. At the end of every frame that ran a
// marker, one line per name goes to ..\cpuProfile.csv (the repo root, from the working dir SeeD\)
// and to the log:
//   frame,name,calls,totalMs,maxMs
// The file starts over with each run. Markers are for an investigation: put them in, measure,
// take them out (the profile_cpu skill). In Deploy a marker is only the Tracy zone.
// -profileTasks on the command line also times every task of the frame graph, by its name (Tasks.h).
namespace CpuProfile
{
    struct Stat { uint calls = 0; double totalMs = 0, maxMs = 0; };

    inline std::mutex lock;
    inline std::map<std::string, Stat> frameStats;
    inline uint frame = 0;
    inline bool fileStarted = false;

    inline double Milliseconds(LARGE_INTEGER start)
    {
        LARGE_INTEGER end, frequency;
        QueryPerformanceCounter(&end);
        QueryPerformanceFrequency(&frequency);
        return double(end.QuadPart - start.QuadPart) * 1000.0 / double(frequency.QuadPart);
    }

    inline void Add(const std::string& name, double ms)
    {
        std::lock_guard<std::mutex> lk(lock);
        Stat& s = frameStats[name];
        s.calls++;
        s.totalMs += ms;
        s.maxMs = std::max(s.maxMs, ms);
    }

    struct Scope
    {
        const char* name;
        LARGE_INTEGER start;

        Scope(const char* name) : name(name) { QueryPerformanceCounter(&start); }
        ~Scope() { Add(name, Milliseconds(start)); }
    };

    inline void EndFrame()
    {
        std::lock_guard<std::mutex> lk(lock);
        frame++;
        if (frameStats.empty())
            return;
        std::ofstream out("..\\cpuProfile.csv", fileStarted ? std::ios::app : std::ios::trunc);
        if (!fileStarted)
            out << "frame,name,calls,totalMs,maxMs\n";
        fileStarted = true;
        for (auto& [name, s] : frameStats)
        {
            out << std::format("{},{},{},{:.3f},{:.3f}\n", frame, name, s.calls, s.totalMs, s.maxMs);
            IOs::Log("CPU_PROFILE frame {} {}: {} calls, {:.3f} ms (max {:.3f})", frame, name, s.calls, s.totalMs, s.maxMs);
        }
        frameStats.clear();
    }
}

#define CPU_PROFILE_JOIN2(a, b) a##b
#define CPU_PROFILE_JOIN(a, b) CPU_PROFILE_JOIN2(a, b)
#ifdef SEED_DEPLOY
#define CPU_PROFILE(name) ZoneScopedN(name)
#else
#define CPU_PROFILE(name) ZoneScopedN(name); CpuProfile::Scope CPU_PROFILE_JOIN(cpuProfileScope, __LINE__)(name)
#endif
