
class Engine
{
public:

    Time time;
    GPU gpu;
    Profiler profiler;
    IOs ios;
    AssetLibrary assetLibrary;
    World world;
    Renderer renderer;
    UI ui;
    MeshLoader meshLoader;
    SceneLoader sceneLoader;
    TextureLoader textureLoader;
    ShaderLoader shaderLoader;
    OMMBaker ommBaker;

    Systems::Player player;
    Systems::Driver driver;
    Systems::LapTimer lapTimer;
    Systems::PrefabStreaming prefabStreaming;
    Systems::TerrainStreaming terrainStreaming;
    Systems::TrackBuilder trackBuilder;
    Physics physics;
    Calibration calibration;

    // the frame graph is built once and re-run (see Tasks.h): these are its persistent sub-graphs
    tf::Taskflow worldFlow;
    tf::Taskflow rendererFlow;
    size_t builtScheduleKey = ~size_t(0);

    void On()
    {
        ZoneScoped;
        time.On();
        ios.On();
        world.On();
        gpu.On(&ios.window);
        assetLibrary.On();
        profiler.On();
        meshLoader.On();
        sceneLoader.On();
        textureLoader.On();
        shaderLoader.On();
        ommBaker.On();
        renderer.On(uint2(gpu.backBuffer.Get().GetResource()->GetDesc().Width, gpu.backBuffer.Get().GetResource()->GetDesc().Height));
        ui.On(&ios.window, gpu.device, gpu.swapChain);

        // Parallel systems. Whoever reads or moves a simulated pose runs after the physics sync.
        player.runAfter = { &physics };
        driver.runAfter = { &physics };
        if (options.playerSystem) world.Register(&player);
        world.Register(&driver);
        world.Register(&lapTimer);      // after driver: it runsAfter Driver::instance
        // Exclusive systems, chained in this order: streaming first, then the track pieces built on
        // top of it -- all before the parallel phase, so their static bodies are synced the frame
        // they appear
        world.Register(&prefabStreaming);
        terrainStreaming.runAfter = { &prefabStreaming };
        world.Register(&terrainStreaming);
        trackBuilder.runAfter = { &terrainStreaming };
        world.Register(&trackBuilder);
        // Physics: the sync (parallel) and the step (afterRender, scheduled by the renderer)
        world.Register(&physics);
        world.Register(&physics.stepSystem);
        calibration.On();
    }

    void Loop()
    {
        while (IsRunning())
        {
            ZoneScoped;

            world.structureChanged = false;

            Time::instance->Update();
            gpu.FrameStart();
            ui.FrameStart();
            ios.ProcessMessages();

            if (ScheduleKey() != builtScheduleKey)
                BuildSchedule();

            RUN();

            if (ShaderStatsCollector::instance)
                ShaderStatsCollector::instance->Update();

            calibration.Update(renderer);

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

        shaderLoader.Off();
        ommBaker.Off();
        textureLoader.Off();
        meshLoader.Off();
        sceneLoader.Off();
        ui.Off();
        profiler.Off();
        renderer.Off();
        world.Off();
        assetLibrary.Off();
        gpu.Off();
        ios.Off();
        time.Off();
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
        TASK_(Inputs, ios.Update);
        tf::Task LoadAssets = taskflow.emplace([]() { AssetLibrary::instance->Open(); AssetLibrary::instance->LoadAssets(); }).name("Loading");
        MODULE(WorldModule, worldFlow);
        tf::Task GameWindows = taskflow.emplace([]() { GameWindow::UpdateWindows(); }).name("GameUI");
        tf::Task EditorWindows = taskflow.emplace([]() { EditorWindow::UpdateWindows(); }).name("Editor");
        MODULE(RendererModule, rendererFlow);

        UpdateWindow.precede(Inputs);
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
            world.Load(ios.window.dropFile);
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

        bool consumed = false;
        for (auto& window : EditorWindow::guiWindows)
        {
            if (window->isOpen && window->KeyEvent()) { consumed = true; break; }
        }

        if (!consumed && ios.keys.pressed[VK_ESCAPE])
        {
            if (editorState.selectedObject != entityInvalid)
                editorState.selectedObject = entityInvalid;
            else
                return false; // nothing left to dismiss -> quit
        }
        return true;
    }
};