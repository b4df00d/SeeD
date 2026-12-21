#pragma once

// Profiling tools: CPU timings (CpuProfile, CPU_PROFILE) and heap allocations (AllocTrace).

// CPU_PROFILE("name"): a Tracy zone that also times its scope. At the end of every frame that ran a
// marker, one line per name goes to ..\..\cpuProfile.csv (the repo root, from the working dir x64\<Cfg>\)
// and to the log:
//   frame,name,calls,totalMs,maxMs
// The file starts over with each run. Markers are for an investigation: put them in, measure,
// take them out (the profile_cpu skill). In Deploy a marker is only the Tracy zone.
// -profileTasks on the command line also times every task of the frame graph, by its name.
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

    // -profileTasks: every frame task's time, by task name (Add). A worker can run a task inside
    // another (corun), hence a stack per thread.
    class TaskTimes : public tf::ObserverInterface
    {
    public:
        void set_up(size_t) override {}
        void on_entry(tf::WorkerView, tf::TaskView) override
        {
            LARGE_INTEGER start;
            QueryPerformanceCounter(&start);
            Starts().push_back(start);
        }
        void on_exit(tf::WorkerView, tf::TaskView task) override
        {
            double ms = Milliseconds(Starts().back());
            Starts().pop_back();
            Add(task.name().empty() ? std::string("task (unnamed)") : "task " + task.name(), ms);
        }
    private:
        static std::vector<LARGE_INTEGER>& Starts()
        {
            thread_local std::vector<LARGE_INTEGER> starts;
            return starts;
        }
    };

    inline void On()
    {
#ifndef SEED_DEPLOY
        if (commandLine.Has("profileTasks"))
            executor.make_observer<TaskTimes>();
#endif
    }

    inline void EndFrame()
    {
        std::lock_guard<std::mutex> lk(lock);
        frame++;
        if (frameStats.empty())
            return;
        std::ofstream out("..\\..\\cpuProfile.csv", fileStarted ? std::ios::app : std::ios::trunc);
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

// Every heap allocation through operator new goes to Tracy (its memory view), and can be traced:
// -allocTrace=<frame count> (e.g. -allocTrace=200) waits as calibration does before a capture: the
// asset library idle for idleFramesRequired frames in a row, then warmupFrames more for the rendering
// to converge. It then records the call stack of every allocation made in the next <frame count>
// frames, and writes ..\..\allocTrace.csv (the repo root, from the working
// dir x64\<Cfg>\), one line per call site, most frequent first:
//   allocsPerFrame,bytesPerFrame,site,stack
// site is the first two frames of the stack in SeeD's own sources (a helper such as StringFormat,
// then its caller); stack the frames from operator new's caller to 3 callers above the site, inlined
// ones included. The engine keeps running: end the run
// yourself (the audit skill). Only operator new is seen: ImGui, Jolt and D3D allocate with malloc
// or their own heaps.
#pragma comment(lib, "dbghelp.lib")
#include <dbghelp.h>

namespace AllocTrace
{
    constexpr uint maxDepth = 24;
    constexpr uint maxSites = 8192;

    struct Site
    {
        uint64_t hash = 0;
        void* stack[maxDepth];
        uint depth = 0;
        uint64_t count = 0;
        uint64_t bytes = 0;
    };

    inline Site sites[maxSites];
    inline uint droppedSites = 0;
    inline SRWLOCK lock = SRWLOCK_INIT;
    inline std::atomic<bool> recording = false;
    inline thread_local bool inside = false;
    constexpr uint idleFramesRequired = 30;    // Calibration::idleFramesRequired
    constexpr uint warmupFrames = 120;         // Calibration's default warmupFrames
    inline uint frameCount = 0;
    inline uint idleFrames = 0;
    inline uint warmedFrames = 0;
    inline uint recordedFrames = 0;

    inline void Record(size_t size)
    {
        if (!recording.load(std::memory_order_relaxed) || inside)
            return;
        inside = true;
        void* stack[maxDepth];
        uint depth = CaptureStackBackTrace(2, maxDepth, stack, nullptr);
        uint64_t hash = 14695981039346656037ull;
        for (uint i = 0; i < depth; i++)
            hash = (hash ^ (uint64_t)stack[i]) * 1099511628211ull;
        hash |= 1;

        AcquireSRWLockExclusive(&lock);
        uint i = hash % maxSites;
        uint probes = 0;
        while (sites[i].hash != 0 && sites[i].hash != hash && probes < maxSites)
        {
            i = (i + 1) % maxSites;
            probes++;
        }
        if (probes == maxSites)
            droppedSites++;
        else
        {
            Site& s = sites[i];
            if (s.hash == 0)
            {
                s.hash = hash;
                s.depth = depth;
                memcpy(s.stack, stack, depth * sizeof(void*));
            }
            s.count++;
            s.bytes += size;
        }
        ReleaseSRWLockExclusive(&lock);
        inside = false;
    }

    inline bool IsSeeDSource(const char* file)
    {
        return strstr(file, "\\SeeD\\src\\") != nullptr;
    }

    struct Frame { std::string name; bool seed; };

    // One "function (file:line)" per frame, inlined frames first (innermost to outermost).
    inline void Symbolize(HANDLE process, void* address, std::vector<Frame>& frames)
    {
        DWORD64 addr = (DWORD64)address - 1; // the call instruction, not the return address
        alignas(SYMBOL_INFO) char buffer[sizeof(SYMBOL_INFO) + 512];
        SYMBOL_INFO* symbol = (SYMBOL_INFO*)buffer;
        auto add = [&](BOOL found, BOOL hasLine, const IMAGEHLP_LINE64& line)
        {
            std::string name = found ? symbol->Name : "?";
            std::string file = hasLine ? line.FileName : "";
            if (hasLine)
                name += std::format(" ({}:{})", std::filesystem::path(file).filename().string(), line.LineNumber);
            frames.push_back({ name, hasLine && IsSeeDSource(line.FileName) });
        };

        DWORD inlineCount = SymAddrIncludeInlineTrace(process, addr);
        DWORD context = 0, index = 0;
        if (inlineCount > 0 && SymQueryInlineTrace(process, addr, 0, addr, addr, &context, &index))
        {
            for (DWORD i = 0; i < inlineCount; i++, context++)
            {
                symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
                symbol->MaxNameLen = 512;
                IMAGEHLP_LINE64 line{ sizeof(IMAGEHLP_LINE64) };
                DWORD displacement = 0;
                BOOL found = SymFromInlineContext(process, addr, context, nullptr, symbol);
                BOOL hasLine = SymGetLineFromInlineContext(process, addr, context, 0, &displacement, &line);
                add(found, hasLine, line);
            }
        }
        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        symbol->MaxNameLen = 512;
        IMAGEHLP_LINE64 line{ sizeof(IMAGEHLP_LINE64) };
        DWORD displacement = 0;
        BOOL found = SymFromAddr(process, addr, nullptr, symbol);
        BOOL hasLine = SymGetLineFromAddr64(process, addr, &displacement, &line);
        add(found, hasLine, line);
    }

    inline void Write()
    {
        HANDLE process = GetCurrentProcess();
        SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
        SymInitialize(process, nullptr, TRUE);

        // Call paths that differ only below the site (Taskflow's workers) count as one site.
        struct Line { uint64_t count = 0, bytes = 0; std::string stack; };
        std::map<std::string, Line> lines;
        for (Site& s : sites)
        {
            if (s.hash == 0 || s.depth == 0)
                continue;
            std::vector<Frame> frames;
            for (uint i = 0; i < s.depth; i++)
                Symbolize(process, s.stack[i], frames);
            std::string site, stack;
            uint seedFrames = 0, callersShown = 0;
            for (Frame& f : frames)
            {
                stack += (stack.empty() ? "" : " <- ") + f.name;
                if (f.seed && seedFrames < 2)
                {
                    site += (site.empty() ? "" : " <- ") + f.name;
                    seedFrames++;
                }
                else if (seedFrames > 0 && ++callersShown >= 3)
                    break;
            }
            Line& line = lines[site.empty() ? "(outside SeeD) " + frames.front().name : site];
            line.count += s.count;
            line.bytes += s.bytes;
            if (line.stack.empty())
                line.stack = stack;
        }
        std::vector<std::pair<std::string, Line>> sorted(lines.begin(), lines.end());
        std::sort(sorted.begin(), sorted.end(), [](auto& a, auto& b) { return a.second.count > b.second.count; });

        std::ofstream out("..\\..\\allocTrace.csv", std::ios::trunc);
        out << "allocsPerFrame,bytesPerFrame,site,stack\n";
        auto quote = [](std::string text) { std::replace(text.begin(), text.end(), '"', '\''); return "\"" + text + "\""; };
        for (auto& [site, line] : sorted)
            out << std::format("{:.2f},{:.0f},{},{}\n", double(line.count) / frameCount, double(line.bytes) / frameCount,
                quote(site), quote(line.stack));
        if (droppedSites > 0)
            out << std::format("0,0,\"{} allocations dropped: more than {} call sites\",\"\"\n", droppedSites, maxSites);
        SymCleanup(process);
    }

    inline void EndFrame(bool assetsIdle)
    {
        static const char* spec = commandLine.Get("allocTrace");
        if (!spec || recordedFrames > frameCount)
            return;
        if (idleFrames < idleFramesRequired)
        {
            idleFrames = assetsIdle ? idleFrames + 1 : 0;
            return;
        }
        if (!recording)
        {
            frameCount = (uint)atoi(spec);
            recording = ++warmedFrames == warmupFrames && frameCount > 0;
            return;
        }
        if (++recordedFrames == frameCount)
        {
            recording = false;
            recordedFrames++;
            inside = true;
            Write();
            inside = false;
        }
    }
}

#ifdef TRACY_ENABLE
void* operator new(std::size_t count)
{
    AllocTrace::Record(count);
    auto ptr = malloc(count);
    TracyAlloc(ptr, count);
    return ptr;
}
void operator delete(void* ptr) noexcept
{
    TracyFree(ptr);
    free(ptr);
}
#endif
