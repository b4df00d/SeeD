#pragma once

class Project
{
public:

    String filePath;     // absolute path to project.seedproj
    String projectDir;   // absolute dir containing it, trailing separator
    String imguiIniPath; // absolute; owned here so ImGui's io.IniFilename can point at it

    // [settings]
    String sourceDir = "Source";     // relative to projectDir
    String cacheDir = "Cache";       // relative to projectDir
    String startupScene = "";        // relative .seed to load on open (optional)
    uint windowWidth = 2800;
    uint windowHeight = 1575;
    bool vsync = false;
    bool fullscreen = false;
    bool asyncCompute = true;
    bool frontToBackSort = false;
    float sortMaxDistance = 512.0f;
    float lodDistanceMultiplier = 0.05f;
    float distanceCullingValue = 6.0f;
    float distanceCullingValueRT = 6.0f;

    bool shaderStatsCsv = false;
    bool playerSystem = true;
    int physicsSubSteps = Physics::maxSubSteps;

    // saved camera (fed to Systems::FlyCamera on load, SetupCamera). rotation is a quaternion (xyzw).
    bool hasCamera = false;
    float cameraPos[3] = { 0, 1, -2 };
    float cameraRot[4] = { 0, 0, 0, 1 };
    // [settings] lines the engine does not read, for the game: written back as they are, after the
    // systems had their say (SystemBase::OnProjectSave).
    std::vector<std::pair<std::string, std::string>> values;

    const std::string* Value(const std::string& key) const
    {
        for (const auto& kv : values)
            if (kv.first == key)
                return &kv.second;
        return nullptr;
    }

    void SetValue(const std::string& key, const std::string& value)
    {
        for (auto& kv : values)
            if (kv.first == key)
            {
                kv.second = value;
                return;
            }
        values.push_back({ key, value });
    }

    // game controller / RC radio (IOs::controllerSettings). Lines:
    //   controller <enabled> <device>
    //   controllerXInput|controllerJoystick <steering axis map> <throttle axis map> <resetButton>
    //   with an axis map = axis invert min center max deadzone expo
    IOs::ControllerSettings controller;

    static void WriteAxisMap(std::ostream& f, const IOs::ControllerAxisMap& m)
    {
        f << " " << m.axis << " " << (m.invert ? 1 : 0) << " " << m.min << " " << m.center << " " << m.max
          << " " << m.deadzone << " " << m.expo;
    }
    static void WriteMapping(std::ostream& f, const char* key, const IOs::ControllerMapping& m)
    {
        f << key;
        WriteAxisMap(f, m.steering);
        WriteAxisMap(f, m.throttle);
        f << " " << m.resetButton << "\n";
    }
    static void ReadAxisMap(std::istream& ss, IOs::ControllerAxisMap& m)
    {
        int invert = m.invert ? 1 : 0;
        ss >> m.axis >> invert >> m.min >> m.center >> m.max >> m.deadzone >> m.expo;
        m.invert = invert != 0;
    }
    static void ReadMapping(const std::string& val, IOs::ControllerMapping& m)
    {
        IOs::ControllerMapping read = m;
        std::istringstream ss(val);
        ReadAxisMap(ss, read.steering);
        ReadAxisMap(ss, read.throttle);
        ss >> read.resetButton;
        if (!ss.fail()) m = read;   // a truncated line keeps the defaults rather than half of it
    }

    // [calibration] : offline render captures, run in order at startup and then the
    // app exits. Empty for every normal project, which is what keeps this free.
    // One line each: capture <name> <scene> <output> <directOnly> <warmupFrames> [cameraSpeed m/frame [px py pz tx ty tz fovY]]
    // Paths are project-relative and, like every other key here, may not contain
    // spaces. Kept relative here so Save() round-trips what was written; Setup()
    // Calibration::On takes its own copy with the paths resolved.
    struct CaptureEntry
    {
        String name;
        String scene;        // .seed, or .usd*/.gltf/.glb/.fbx to import
        String output;       // .exr / .hdr / .dds / .png
        bool directOnly = false;
        uint warmupFrames = 120;
        float cameraSpeed = 0.0f; // m per frame along world X during warmup, ending on the view: exercises motion vectors / temporal reuse
        bool hasView = false;     // the camera to use instead of the scene's. Consecutive entries of one scene load it once
        float view[7] = {};       // position, target, vertical field of view in degrees
    };
    std::vector<CaptureEntry> captures;

    // [uilayout] : editor window open-states (replaces UILayout.txt)
    struct WindowState { String name; bool open; };
    std::vector<WindowState> windows;

    String SourceDirAbs() { return projectDir + sourceDir + "\\"; } // trailing sep: loaders do format("{}{}.mesh", path, id)
    String CacheDirAbs() { return projectDir + cacheDir + "\\"; }
    String GeneratedDirAbs() { return projectDir + "Generated\\"; } // .seed files the engine writes by itself
    String SceneAbs(String rel) { return projectDir + rel; }
    // abs relative to the project dir, "" when outside it
    String Relative(String abs)
    {
        namespace fs = std::filesystem;
        fs::path rel = fs::path(abs.c_str()).lexically_normal().lexically_relative(fs::path(projectDir.c_str()).parent_path());
        return rel.empty() || *rel.begin() == ".." ? String() : String(rel.string().c_str());
    }

    bool WindowOpen(String name, bool def)
    {
        for (auto& w : windows) if (w.name == name) return w.open;
        return def;
    }
    void SetWindowOpen(String name, bool open)
    {
        for (auto& w : windows) if (w.name == name) { w.open = open; return; }
        windows.push_back({ name, open });
    }

    bool Load(String pathOrDir)
    {
        namespace fs = std::filesystem;

        std::string arg = Trim((std::string)pathOrDir);

        fs::path file;
        std::error_code ec;
        if (arg.empty())
            file = fs::current_path() / "project.seedproj";
        else
        {
            fs::path p = arg;
            if (fs::is_directory(p, ec))
            {
                // a dir: its project.seedproj, else the first .seedproj in it (a deployed game's project\)
                file = p / "project.seedproj";
                if (!fs::exists(file, ec))
                    for (auto& entry : fs::directory_iterator(p, ec))
                        if (entry.path().extension() == ".seedproj")
                        {
                            file = entry.path();
                            break;
                        }
            }
            else file = p;
        }
        file = fs::absolute(file);
        filePath = file.string();
        projectDir = file.parent_path().string() + "\\";
        imguiIniPath = projectDir + "imgui.ini";

        bool parsed = Parse(file.string());

#ifndef SEED_DEPLOY // a deployed game ships only Cache, no import sources
        fs::create_directories((std::string)SourceDirAbs(), ec);
        fs::create_directories((std::string)GeneratedDirAbs(), ec);
#endif
        fs::create_directories((std::string)CacheDirAbs(), ec);
        return parsed;
    }

    void Save()
    {
        windows.clear();
        for (EditorWindow* ew : EditorWindow::guiWindows)
        {
            windows.push_back({ ew->name, ew->isOpen });
        }

        std::ofstream f(filePath);
        if (!f.is_open()) { IOs::Log("Fail to write project {}", filePath.c_str()); return; }
        f << "SEEDPROJ 1\n";
        f << "[settings]\n";
        f << "sourceDir " << sourceDir << "\n";
        f << "cacheDir " << cacheDir << "\n";
        f << "startupScene " << startupScene << "\n";

        auto& window = ios.window;
        f << "windowWidth " << window.windowResolution.x << "\n";
        f << "windowHeight " << window.windowResolution.y << "\n";
        f << "vsync " << (gpu.features.vSync ? 1 : 0) << "\n";
        f << "fullscreen " << (window.fullScreen ? 1 : 0) << "\n";
        f << "asyncCompute " << (gpu.asyncCompute ? 1 : 0) << "\n";

        f << "frontToBackSort " << (options.frontToBackSort ? 1 : 0) << "\n";
        f << "sortMaxDistance " << options.sortMaxDistance << "\n";
        f << "lodDistanceMultiplier " << options.lodDistanceMultiplier << "\n";
        f << "distanceCullingValue " << options.distanceCullingValue << "\n";
        f << "distanceCullingValueRT " << options.distanceCullingValueRT << "\n";

        const RenderSettings& rt = renderSettings;
        f << "rayHitTextures " << (rt.rayHitTextures ? 1 : 0) << "\n";
        f << "SHARCSceneScale " << rt.SHARCSceneScale << "\n";
        f << "SHARCRadianceScale " << rt.SHARCRadianceScale << "\n";
        f << "SHARCRoughnessThreshold " << rt.SHARCRoughnessThreshold << "\n";
        f << "SHARCSamplesPerPixel " << rt.SHARCSamplesPerPixel << "\n";
        f << "SHARCAccumulationFrameNum " << rt.SHARCAccumulationFrameNum << "\n";

        f << "upscalingTechnique " << (uint)rt.upscaling << "\n";
        f << "dlssQuality " << (int)rt.dlssQuality << "\n";
        f << "dlssPreset " << (int)rt.dlssPreset << "\n";
        f << "dlssdPreset " << (int)rt.dlssdPreset << "\n";

        // no player system (playerSystem 0): the camera saved last time stays as it was
        World::Entity cam = world.HasSystem<Systems::FlyCamera>() ? world.GetSystem<Systems::FlyCamera>().camera : World::Entity();
        if (cam.IsValid() && cam.Has<Components::Transform>())
        {
            auto& trans = cam.Get<Components::Transform>();
            store(trans.position, cameraPos);
            for (uint i = 0; i < 4; i++) cameraRot[i] = trans.rotation.f32[i];
            hasCamera = true;
        }
        f << "camera " << cameraPos[0] << " " << cameraPos[1] << " " << cameraPos[2]
          << " " << cameraRot[0] << " " << cameraRot[1] << " " << cameraRot[2] << " " << cameraRot[3] << "\n";

        f << "shaderStatsCsv " << (shaderStats.writeCsv ? 1 : 0) << "\n";
        f << "playerSystem " << (playerSystem ? 1 : 0) << "\n";
        if (world.HasSystem<Physics>())
            physicsSubSteps = world.GetSystem<Physics>().subSteps;
        f << "physicsSubSteps " << physicsSubSteps << "\n";
        for (Systems::SystemBase* system : world.systems)
            system->OnProjectSave();
        for (const auto& kv : values)
            f << kv.first << " " << kv.second << "\n";

        const IOs::ControllerSettings& pad = ios.controllerSettings;
        f << "controller " << (pad.enabled ? 1 : 0) << " " << pad.device << "\n";
        WriteMapping(f, "controllerXInput", pad.xinput);
        WriteMapping(f, "controllerJoystick", pad.joystick);

        // Written back verbatim: Save() rewrites the whole file, so skipping this
        // would quietly drop the calibration setup the next time the editor saves.
        if (!captures.empty())
        {
            f << "[calibration]\n";
            for (auto& c : captures)
            {
                f << "capture " << c.name << " " << c.scene << " " << c.output
                  << " " << (c.directOnly ? 1 : 0) << " " << c.warmupFrames;
                if (c.cameraSpeed != 0.0f || c.hasView) f << " " << c.cameraSpeed;
                if (c.hasView)
                    for (float v : c.view) f << " " << v;
                f << "\n";
            }
        }

        f << "[uilayout]\n";
        for (auto& w : windows) f << w.name << " " << (w.open ? 1 : 0) << "\n";

        IOs::Log("Project saved to {}", filePath.c_str());
    }

    // DLSS settings live on state DLSS::On() initialises unconditionally (view->upscaling,
    // perf_quality), so they are applied straight after Engine::On(). The ray tracing
    // tunables are NOT here: Setup() hands them to the RayTracingContext once, before On(),
    // and from then on that context owns them (ImGui edits them, Save() reads them back).
    void SetupRenderSettings()
    {
    }

    // Where the camera starts, and whether there is one (playerSystem) (WinMain, before Engine::On).
    void SetupCamera(Systems::FlyCamera& fly)
    {
        fly.position = float3(cameraPos[0], cameraPos[1], cameraPos[2]);
        fly.rotation = quaternion(cameraRot[0], cameraRot[1], cameraRot[2], cameraRot[3]);
        fly.enabled = playerSystem;
    }

    void SetupPhysics(Physics& physics)
    {
        int steps = physicsSubSteps;
        if (const char* value = commandLine.Get("physicsSubSteps"))
            steps = atoi(value);
        physics.subSteps = std::clamp(steps, 1, Physics::maxSubSteps);
    }

    void Setup()
    {

        auto& window = ios.window;
        gpu.features.vSync = vsync;
        window.fullScreen = fullscreen;
        gpu.asyncCompute = asyncCompute;
        window.windowResolution = uint2(windowWidth, windowHeight);

        options.frontToBackSort = frontToBackSort;
        options.sortMaxDistance = sortMaxDistance;
        options.lodDistanceMultiplier = lodDistanceMultiplier;
        options.distanceCullingValue = distanceCullingValue;
        options.distanceCullingValueRT = distanceCullingValueRT;
        shaderStats.writeCsv = shaderStatsCsv;

        ios.controllerSettings = controller;


        AssetLibrary& al = assetLibrary;
        al.assetsPath = CacheDirAbs();
        al.importPath = SourceDirAbs();


        ui.imguiIniPath = imguiIniPath;
        for (EditorWindow* ew : EditorWindow::guiWindows)
        {
            for (const auto& w : windows)
            {
                if (ew->name == w.name)
                {
                    ew->isOpen = w.open;
                    break;
                }
            }
        }
    }

private:
    static std::string Trim(std::string s)
    {
        while (!s.empty() && (s.front() == ' ' || s.front() == '"' || s.front() == '\t')) s.erase(s.begin());
        while (!s.empty() && (s.back() == ' ' || s.back() == '"' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n')) s.pop_back();
        return s;
    }

    bool Parse(std::string path)
    {
        std::ifstream f(path);
        if (!f.is_open()) return false; // no file yet -> defaults; created on first Save
        values.clear();
        std::string line, section;
        while (std::getline(f, line))
        {
            while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
            if (line.empty()) continue;
            if (line.rfind("SEEDPROJ", 0) == 0) continue; // magic/version line
            if (line.front() == '[') { section = line.substr(1, line.find(']') - 1); continue; }

            if (section == "settings")
            {
                size_t sp = line.find(' ');
                if (sp == std::string::npos) continue;
                std::string key = line.substr(0, sp);
                std::string val = line.substr(sp + 1);
                if (key == "sourceDir") sourceDir = val;
                else if (key == "cacheDir") cacheDir = val;
                else if (key == "startupScene") startupScene = val;
                else if (key == "windowWidth") windowWidth = (uint)std::stoul(val);
                else if (key == "windowHeight") windowHeight = (uint)std::stoul(val);
                else if (key == "vsync") vsync = std::stoi(val) != 0;
                else if (key == "fullscreen") fullscreen = std::stoi(val) != 0;
                else if (key == "asyncCompute") asyncCompute = std::stoi(val) != 0;
                else if (key == "frontToBackSort") frontToBackSort = std::stoi(val) != 0;
                else if (key == "sortMaxDistance") sortMaxDistance = std::stof(val);
                else if (key == "lodDistanceMultiplier") lodDistanceMultiplier = std::stof(val);
                else if (key == "distanceCullingValue") distanceCullingValue = std::stof(val);
                else if (key == "distanceCullingValueRT") distanceCullingValueRT = std::stof(val);
                else if (key == "rayHitTextures") renderSettings.rayHitTextures = std::stoi(val) != 0;
                else if (key == "SHARCSceneScale") renderSettings.SHARCSceneScale = std::stof(val);
                else if (key == "SHARCRadianceScale") renderSettings.SHARCRadianceScale = std::stof(val);
                else if (key == "SHARCRoughnessThreshold") renderSettings.SHARCRoughnessThreshold = std::stof(val);
                else if (key == "SHARCSamplesPerPixel") renderSettings.SHARCSamplesPerPixel = (uint)std::stoul(val);
                else if (key == "SHARCAccumulationFrameNum") renderSettings.SHARCAccumulationFrameNum = (uint)std::stoul(val);
                else if (key == "upscalingTechnique") renderSettings.upscaling = (HLSL::Upscaling)std::stoul(val);
                else if (key == "dlssQuality") renderSettings.dlssQuality = (NVSDK_NGX_PerfQuality_Value)std::stoi(val);
                else if (key == "dlssPreset") renderSettings.dlssPreset = (NVSDK_NGX_DLSS_Hint_Render_Preset)std::stoi(val);
                else if (key == "dlssdPreset") renderSettings.dlssdPreset = (NVSDK_NGX_RayReconstruction_Hint_Render_Preset)std::stoi(val);
                else if (key == "shaderStatsCsv") shaderStatsCsv = std::stoi(val) != 0;
                else if (key == "playerSystem") playerSystem = std::stoi(val) != 0;
                else if (key == "physicsSubSteps") physicsSubSteps = std::stoi(val);
                else if (key == "controller")
                {
                    std::istringstream ss(val);
                    int enabled = 1, device = IOs::controllerAuto;
                    ss >> enabled >> device;
                    controller.enabled = enabled != 0;
                    controller.device = device;
                }
                else if (key == "controllerXInput") ReadMapping(val, controller.xinput);
                else if (key == "controllerJoystick") ReadMapping(val, controller.joystick);
                else if (key == "camera")
                {
                    std::istringstream ss(val);
                    ss >> cameraPos[0] >> cameraPos[1] >> cameraPos[2]
                       >> cameraRot[0] >> cameraRot[1] >> cameraRot[2] >> cameraRot[3];
                    hasCamera = true;
                }
                else values.push_back({ key, val });
            }
            else if (section == "calibration")
            {
                size_t sp = line.find(' ');
                if (sp == std::string::npos) continue;
                if (line.substr(0, sp) != "capture") continue;
                std::istringstream ss(line.substr(sp + 1));
                CaptureEntry e;
                std::string name, scene, output;
                int directOnly = 0;
                uint warmup = e.warmupFrames;
                float cameraSpeed = 0.0f;
                ss >> name >> scene >> output >> directOnly >> warmup;
                if (!(ss >> cameraSpeed)) cameraSpeed = 0.0f;
                e.hasView = true;
                for (float& v : e.view)
                    e.hasView = e.hasView && (bool)(ss >> v);
                if (name.empty() || scene.empty() || output.empty()) continue;
                e.name = name;
                e.scene = scene;
                e.output = output;
                e.directOnly = directOnly != 0;
                e.warmupFrames = warmup;
                e.cameraSpeed = cameraSpeed;
                captures.push_back(e);
            }
            else if (section == "uilayout")
            {
                size_t sp = line.rfind(' ');
                if (sp == std::string::npos) continue;
                windows.push_back({ String(line.substr(0, sp)), std::stoi(line.substr(sp + 1)) != 0 });
            }
        }
        return true;
    }
};
Project project;
