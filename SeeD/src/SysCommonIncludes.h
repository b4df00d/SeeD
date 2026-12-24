#pragma once

#include "CommandLine.h"     // launch options: SeeD.exe ["project"] [-name[=value]] ...
#include "String.h"

#ifdef _X86_
#define BreakPoint()        _asm { int 3h }
#else
#define BreakPoint()        DebugBreak()
#endif

#ifdef _DEBUG
#define seedAssert(condition) if(!(condition)) BreakPoint();
#else
#define seedAssert(condition) (void)0
#endif

// Folder holding the running exe, trailing separator. The runtime files the build ships with the exe
// (bin\, and Deploy's shaders\ and project\) are found from here, never from the working directory.
const String& ExeDir()
{
    static String dir = []()
        {
            wchar_t exe[MAX_PATH]{};
            GetModuleFileNameW(nullptr, exe, MAX_PATH);
            return String(std::filesystem::path(exe).parent_path().string() + "\\");
        }();
    return dir;
}

// Every runtime DLL lives in <exe>\bin\ (SeeD.vcxproj), and all of them are delay-loaded, so this
// runs before the first one is needed. Default dirs = exe dir + System32 + the AddDllDirectory ones;
// it applies to LoadLibrary calls made inside those DLLs too (dxcompiler -> dxil, dstorage -> dstoragecore).
void SetupDllDirectory()
{
    std::filesystem::path bin = std::filesystem::path((std::string)(ExeDir() + "bin"));
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    AddDllDirectory(bin.wstring().c_str());
    // Exception: dstorage.dll looks for DStorageCore.dll next to the exe only (DStorageGetFactory
    // then fails and returns no factory). Loaded here first, by full path, it finds it already in.
    LoadLibraryExW((bin / L"dstoragecore.dll").wstring().c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
}

#include "Containers.h"

// ---- tasks: the executors and the frame graph (Taskflow)

static tf::Executor executor;
static tf::Taskflow taskflow;

// Asset loading. Taskflow neither prioritizes nor preempts, so a long loading job on
// `executor` would delay the frame tasks queued behind it: loading gets its own workers, below
// normal priority, and the OS hands them the cores the frame leaves idle. Two of them: until loading
// can be held back by a real priority, it never takes more than two cores from the frame.
static tf::Executor loadingExecutor(2);

// Names each worker in Tracy on its first task ("Frame 3", "Loading 0"); one group per executor so
// its workers sit together in the timeline.
class TracyWorkerNames : public tf::ObserverInterface
{
    const char* prefix;
    int32_t group;
public:
    TracyWorkerNames(const char* prefix, int32_t group) : prefix(prefix), group(group) {}
    void set_up(size_t) override {}
    void on_exit(tf::WorkerView, tf::TaskView) override {}
    void on_entry(tf::WorkerView worker, tf::TaskView) override
    {
        thread_local bool named = false;
        if (named)
            return;
        named = true;
        std::string name = std::format("{} {}", prefix, worker.id());
        tracy::SetThreadNameWithHint(name.c_str(), group);
    }
};

inline void NameWorkerThreads()
{
    tracy::SetThreadNameWithHint("Main", 0);
    executor.make_observer<TracyWorkerNames>("Frame", 1);
    loadingExecutor.make_observer<TracyWorkerNames>("Loading", 2);
}

// COM for WIC image decoding, once per thread.
inline void EnterComThread()
{
    thread_local bool ready = false;
    if (ready)
        return;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ready = true;
}

// First thing in every loading job: the worker's priority, and COM.
inline void EnterLoadingThread()
{
    thread_local bool ready = false;
    if (ready)
        return;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    EnterComThread();
    ready = true;
}

// Runs job(i) for i in [0, count) on the frame workers and waits, for work the frame waits on
// anyway (a scene import). From a frame task, the calling worker joins in instead of blocking.
template<typename F>
void ParallelFor(uint count, F&& job)
{
    tf::Taskflow flow;
    flow.for_each_index(0u, count, 1u, [&job](uint i) { EnterComThread(); job(i); });
    if (executor.this_worker_id() >= 0)
        executor.corun(flow);
    else
        executor.run(flow).wait();
}

// Two separate phases, easy to conflate:
//  1. BUILD (every line that calls TASK/MODULE/flow.emplace/.precede()/.succeed()): only registers
//     task nodes and graph edges -- none of the task bodies (the lambdas) execute yet.
//  2. RUN() (executor.run(taskflow).wait()): this is the ONLY point anything actually executes.
//     The executor runs whatever nodes currently have every predecessor satisfied, across worker
//     threads, in whatever order dependencies allow -- NOT the order tasks were registered in
//     during the build phase.
// So a task's C++ function body runs later than, and independently of, where its TASK(...) line
// appears in the code -- ordering between two tasks is decided ENTIRELY by .succeed()/.precede()
// edges, never by their registration order.
//
// The frame graph is built ONCE and re-run every frame (Engine::BuildSchedule): rebuilding it each
// frame (and the subflows it used to spawn, which Taskflow clears and re-emplaces on every run)
// was a node + std::function + name allocation per task per frame. It is rebuilt only when its
// shape changes (Engine::ScheduleKey: the ECS system count, the main view's albedo fallback).
// Consequences for anything that
// builds into it:
//  - no per-frame work in a Schedule function body: it runs once, at build. Per-frame setup
//    (queries, Reserve, Reset, ...) goes in its own task with edges to whatever consumes it.
//  - no per-frame values captured by value in a task lambda: capture `this` / references, and
//    keep frame values in members written by an upstream task. A for_each_index whose range
//    changes per frame takes its end through std::ref(member) (Taskflow reads it at run time).
//  - a group of tasks that must complete as a unit (what a subflow join used to give) is a
//    persistent tf::Taskflow added with MODULE()/composed_of: the module task completes only once
//    its whole graph has.
//
// Preferred style in this codebase: express real ordering requirements between operations as
// explicit tasks + .succeed()/.precede() edges (see Engine::ScheduleWorld for prefab/terrain
// streaming -> DeferredRelease -> ECS systems), not as sequential C++ calls inside one task's
// body that happen to work due to some other task's timing.

#define TASK_(namef, function) tf::Task namef = taskflow.emplace([this](){this->function();}).name(#namef)
#define TASK(function) TASK_(function, function)

// a persistent tf::Taskflow run as one task of the frame graph (not copied: it must outlive the graph)
#define MODULE(namef, flow) tf::Task namef = taskflow.composed_of(flow).name(#namef)

// NEED a tf::FlowBuilder& flow variable that exist via function parameter (likely)
#define SUBTASK_(namef, function) tf::Task namef = flow.emplace([this](){this->function();}).name(#namef)
#define SUBTASK(function) SUBTASK_(function, function)

#define SUBTASKWINDOW(window) tf::Task window##Task = flow.emplace([window](){window->Update();}).name(wstringToconstchar(window->name))

//#define LINK(S, T, P) T.succeed(S); P.succeed(T)
#define LINK(S, T) T.succeed(S)
// A task that throws makes taskflow cancel the rest of the graph, and wait() alone says nothing: the
// frame is silently cut short (the first visible symptom is ImGui's "Forgot to call Render()" assert
// next frame, since the UI pass never ran). get() rethrows the task's exception, so name it here.
#define RUN() {ZoneScoped; tf::Future<void> frameRun = executor.run(taskflow); frameRun.wait(); \
    try { frameRun.get(); } \
    catch (const std::exception& e) { IOs::Log("A frame task threw, the rest of the frame was skipped: {}", e.what()); seedAssert(false); } \
    catch (...) { IOs::Log("A frame task threw a non-std exception, the rest of the frame was skipped"); seedAssert(false); } }
#define CLEAR() {ZoneScoped;taskflow.clear();}
