
// Owns the ECS systems and brings everything up and down. The other subsystems are globals defined
// next to their class; the systems are not, they find each other through World::GetSystem<T>.
// Also builds and runs the frame graph.
class Engine
{
public:
    Systems::Player player;
    Systems::Driver driver;
    Systems::LapTimer lapTimer;
    Systems::PrefabStreaming prefabStreaming;
    Systems::TerrainStreaming terrainStreaming;
    Systems::TrackBuilder trackBuilder;
    Physics physics;
    Systems::PhysicsStep physicsStep;
    RCBuggySim::Manager rcBuggyManager;
    // the frame graph is built once and re-run (see Tasks.h): these are its persistent sub-graphs
    tf::Taskflow worldFlow;
    tf::Taskflow rendererFlow;
    size_t builtScheduleKey = ~size_t(0);

    void On()
    {
        ZoneScoped;
        NameWorkerThreads();
        engineTime.On();
        ios.On();
        world.On();
        gpu.On(&ios.window);
        assetLibrary.On();
        profiler.On();
        renderer.On(uint2(gpu.backBuffer.Get().GetResource()->GetDesc().Width, gpu.backBuffer.Get().GetResource()->GetDesc().Height));
        ui.On(&ios.window, gpu.device, gpu.swapChain);

        // Parallel systems. Whoever reads or moves a simulated pose runs after the physics sync.
        player.runAfter = { &physics };
        driver.runAfter = { &rcBuggyManager };
        project.SetupPlayer(player);
        if (options.playerSystem) world.Register(player);
        world.Register(driver);
        world.Register(lapTimer);      // after driver: it runsAfter it
        GameWindow::Register(&carHud);
        GameWindow::Register(&gameMenu);
        GameWindow::Register(&carPicker);
        GameWindow::Register(&gameOptionsWindow);
        GameWindow::Register(&gameTrackEditor);
        aiDriver.On();
        // Physics: the sync (parallel) and the step (afterRender, scheduled by the renderer). Before
        // the systems that hook into it (TrackBuilder's carpet shape, RC buggy).
        world.Register(physics);
        world.Register(physicsStep);
        // Exclusive systems, chained in this order: streaming first, then the track pieces built on
        // top of it -- all before the parallel phase, so their static bodies are synced the frame
        // they appear
        world.Register(prefabStreaming);
        terrainStreaming.runAfter = { &prefabStreaming };
        world.Register(terrainStreaming);
        trackBuilder.runAfter = { &terrainStreaming };
        world.Register(trackBuilder);
        rcBuggyManager.runAfter = { &physics };
        world.Register(rcBuggyManager);
        calibration.On();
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

            calibration.Update(renderer);
            CpuProfile::EndFrame();
            AllocTrace::EndFrame(assetLibrary.IsIdle());

            if (options.stepMotion)
                Sleep(100);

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

    // Everything the frame graph's shape depends on. A system's task reads systems[i] at run time,
    // so only the count matters, not which systems they are.
    size_t ScheduleKey()
    {
        return world.systems.size();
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
        tf::Task GameWindows = taskflow.emplace([]() { GameWindow::UpdateWindows(); }).name("GameUI");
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
        if (calibration.Finished())
            return false; // every [calibration] capture is written; quit
        if (engineState.quitRequested)
            return false; // the game menu's Exit button (GameMenu.h)

        bool consumed = false;
        for (auto& window : EditorWindow::guiWindows)
        {
            if (window->isOpen && window->KeyEvent()) { consumed = true; break; }
        }
        for (GameWindow* window : GameWindow::gameWindows)
        {
            if (consumed || !engineState.playing) break;
            consumed = window->KeyEvent();
        }

        if (!consumed && ios.keys.pressed[VK_ESCAPE])
            return false; // no window had anything left to dismiss (SelectionSync clears the selection first) -> quit
        return true;
    }
};