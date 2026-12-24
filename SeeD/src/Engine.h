#pragma once

// Brings everything up and down, and builds and runs the frame graph. The subsystems are globals
// defined next to their class. The ECS systems are not: WinMain declares them after the engine, and
// each one adds itself to World::systems by construction (SystemBase), in declaration order. The
// engine knows no system type: it turns that list on and off and schedules it, and the systems find
// each other through World::GetSystem<T>.
// Included after the last engine header; a game's files come after it.
class Engine
{
public:
    void On()
    {
        ZoneScoped;
        NameWorkerThreads();
        CpuProfile::On();
        engineTime.On();
        ios.On();
        world.On();
        gpu.On(&ios.window);
        assetLibrary.On();
        profiler.On();
        renderer.On(uint2(gpu.backBuffer.Get().GetResource()->GetDesc().Width, gpu.backBuffer.Get().GetResource()->GetDesc().Height));
        ui.On(&ios.window, gpu.device, gpu.swapChain);

        // What the engine runs gets the engine: the windows to play, stop or quit, the systems through SystemBase.
        for (EditorWindow* window : EditorWindow::guiWindows)
            window->engine = this;
        for (GameWindow* window : GameWindow::gameWindows)
            window->engine = this;
        for (Systems::SystemBase* system : world.systems)
        {
            system->On();
            if (playing)
                system->Start();
        }
    }

    void Loop()
    {
        while (IsRunning())
        {
            ZoneScoped;

            engineTime.Update();
            gpu.FrameStart();
            ui.FrameStart();
            ios.ProcessMessages();

            if (ScheduleKey() != builtScheduleKey)
                BuildSchedule();

            RUN();

            shaderStats.Update(assetLibrary.LoadedThisFrame(AssetCatalog::AssetType::shader) > 0);
            CpuProfile::EndFrame();
            AllocTrace::EndFrame(assetLibrary.IsIdle());

            FrameMark;
        }
    }

    void Off()
    {
        ZoneScoped;
        renderer.WaitFrame(); // wait previous frame
        gpu.FrameStart();
        renderer.WaitFrame(); // wait current frame

        CLEAR(); // its module tasks point at worldFlow/rendererFlow

        for (auto it = world.systems.rbegin(); it != world.systems.rend(); ++it)
            (*it)->Off();
        world.systems.clear();

        ui.Off();
        profiler.Off();
        renderer.Off();
        world.Off();
        assetLibrary.Off();
        gpu.Off();
        ios.Off();
        engineTime.Off();
    }

    // Play mode: every system starts or stops with it (SystemBase::Start / Stop), and the game
    // windows show only while playing.
    void Play(bool on)
    {
        if (on == playing)
            return;
        playing = on;
        for (Systems::SystemBase* system : world.systems)
            on ? system->Start() : system->Stop();
    }
    bool Playing() const { return playing; }

    // Ends the loop after this frame.
    void Quit() { quitRequested = true; }

private:
#ifdef SEED_DEPLOY
    bool playing = true;    // a deployed game starts in play mode
#else
    bool playing = false;
#endif
    bool quitRequested = false;
    // the frame graph is built once and re-run (SysCommonIncludes.h): these are its persistent sub-graphs
    tf::Taskflow worldFlow;
    tf::Taskflow rendererFlow;
    size_t builtScheduleKey = ~size_t(0);

    // Everything the frame graph's shape depends on. A system's task reads systems[i] at run time,
    // so only the count matters, not which systems they are. The main view schedules other passes
    // for the albedo fallback.
    size_t ScheduleKey()
    {
        return world.systems.size() * 2 + (renderer.mainView.albedoFallback ? 1 : 0);
    }

    void BuildSchedule()
    {
        ZoneScoped;
        CLEAR();
        worldFlow.clear();
        rendererFlow.clear();

        ScheduleWorld(worldFlow);
        renderer.Schedule(world, rendererFlow);

        TASK(UpdateWindow);
        tf::Task Inputs = taskflow.emplace([]() { ios.Update(); }).name("Inputs");
        tf::Task LoadAssets = taskflow.emplace([]() { assetLibrary.Open(); }).name("Loading"); // immediate loads record in it
        MODULE(WorldModule, worldFlow);
        tf::Task GameWindows = taskflow.emplace([this]() { if (playing) GameWindow::UpdateWindows(); }).name("GameUI");
        tf::Task EditorWindows = taskflow.emplace([]() { EditorWindow::UpdateWindows(); }).name("Editor");
        MODULE(RendererModule, rendererFlow);

        UpdateWindow.precede(Inputs);
        UpdateWindow.precede(LoadAssets); // a dropped file imports there, writing the catalog Loading reads
        Inputs.precede(WorldModule);
        WorldModule.succeed(LoadAssets);
        // Game UI reads what the systems wrote, then the editor draws on top of it (and ImGui is
        // single-threaded, so the two are chained, never parallel).
        WorldModule.precede(GameWindows);
        GameWindows.precede(EditorWindows);
        RendererModule.succeed(EditorWindows, LoadAssets);

        builtScheduleKey = ScheduleKey();
    }

    void UpdateWindow()
    {
        ZoneScoped;
        if (ios.Resize())
        {
            renderer.WaitFrame();
            gpu.Resize(&ios.window);
        }
        if (ios.DropFile())
        {
            assetLibrary.LoadScene(ios.window.dropFile);
        }
    }

    void ScheduleWorld(tf::FlowBuilder& flow)
    {
        ZoneScoped;

        // exclusive systems (streaming, track builder) -> DeferredRelease -> parallel systems
        // (the afterRender ones are scheduled by the renderer, Renderer::Schedule)
        tf::Task deferredReleaseTask = flow.emplace([this]() { world.DeferredRelease(); }).name("DeferredRelease");
        tf::Task lastExclusive = world.Schedule(flow, deferredReleaseTask);
        if (!lastExclusive.empty())
            lastExclusive.precede(deferredReleaseTask);
    }

    bool IsRunning()
    {
        if (quitRequested)
            return false; // Quit: the game menu's Exit button, the end of a calibration or -aiDrive run

        bool consumed = false;
        for (auto& window : EditorWindow::guiWindows)
        {
            if (window->isOpen && window->KeyEvent()) { consumed = true; break; }
        }
        for (GameWindow* window : GameWindow::gameWindows)
        {
            if (consumed || !playing) break;
            consumed = window->KeyEvent();
        }

        if (!consumed && ios.keys.pressed[VK_ESCAPE])
            return false; // no window had anything left to dismiss (SelectionSync clears the selection first) -> quit
        return true;
    }
};
