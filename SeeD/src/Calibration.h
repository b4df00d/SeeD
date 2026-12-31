#pragma once
// Offline render capture, driven by the [calibration] section of the .seedproj.
//
// A project with capture entries renders each one and then exits; a project
// without them never touches any of this. There is deliberately no command-line
// flag and no calibration-specific enforcement of render settings -- everything
// a capture needs (resolution, upscaling, vsync) is already a project setting.
//
// Per entry: unload whatever is loaded, load the entry's scene (unless it is there already and the
// entry brings its own camera), wait for
// streaming to settle, warm up, grab one frame, write it. One frame is enough
// because DLSS-RR does the denoising; the warmup is what matters, since DLSS-RR
// and the SHARC cache both converge from scratch.
//
// The captured image is linear HDR from before tonemapping, which is the whole
// point: it can be compared against a path tracer without a display transform in
// the way. The tonemapped frame is written next to it (<output>_display.exr,
// sRGB-encoded 0-1 values) so the display transform can be compared as well.
// See Tools/Calibration/ for the Blender side and the scoring.
//
// An exclusive system: it clears the world and loads scenes, single threaded, before the
// rest of the frame. The capture reads back the previous frame's image, once the GPU is
// done with it (Renderer::WaitFrame). On() takes the capture list from the project, with
// the paths resolved. The project knows nothing of this: Deploy leaves the header out,
// and the [calibration] section is only data there. When every capture is written it
// quits the engine; WinMain returns ExitCode.

class Calibration : public Systems::SystemBase
{
public:
    using CaptureEntry = Project::CaptureEntry;

    Calibration(Engine& engine) : SystemBase(engine, Systems::SystemTypeId<Calibration>(), {}, Phase::exclusive) {}

    // Exit codes, read by run.ps1.
    static const int exitOk = 0;
    static const int exitAssetTimeout = 3;
    static const int exitCaptureFailed = 4;
    static const int exitSceneNotAvailable = 5;

    // From the project, paths absolute (On).
    std::vector<CaptureEntry> captures;
    uint expectedWidth = 0;    // what the project asked the window for; a smaller
    uint expectedHeight = 0;   // client area silently invalidates the comparison
    String logPath;
    String timingsPath;        // per-pass GPU cost of every capture, read by timings.py

    void On() override
    {
        for (const CaptureEntry& c : project.captures)
        {
            CaptureEntry e = c;
            e.scene = project.SceneAbs(c.scene);
            e.output = project.SceneAbs(c.output);
            captures.push_back(e);
        }
        expectedWidth = project.windowWidth;
        expectedHeight = project.windowHeight;
        logPath = project.SceneAbs(String("calibration.log"));
        timingsPath = project.SceneAbs(String("gpuTimings.csv"));
        if (!Active()) return;
        // IOs rebinds stdout to its own console, so a parent process cannot read
        // it. The log file is how run.ps1 reports, and the record of what a
        // capture actually did.
        std::ofstream truncate((std::string)logPath, std::ios::trunc);
        std::ofstream timings((std::string)timingsPath, std::ios::trunc);
        timings << "capture,queue,pass,avgMs,minMs\n";
    }

    bool Active() const { return !captures.empty(); }
    bool Finished() const { return Active() && state == State::Done; }
    int ExitCode() const { return exitCode; }

    void Update(World*) override
    {
        if (!Active() || Finished()) return;

        framesInState++;

        switch (state)
        {
        case State::Start:
            Log("[calibration] {} capture(s) queued", (uint)captures.size());
            Enter(State::Unload);
            break;

        case State::Unload:
            // Clear() defers the entity release, so give it a couple of frames to
            // drain before the next scene arrives.
            if (framesInState == 1)
            {
                world.Clear();
                loadedScene = "";
            }
            else if (framesInState > unloadFrames)
            {
                if (entryIndex >= captures.size())
                    Finish(exitCode);
                else
                    Enter(State::LoadScene);
            }
            break;

        case State::LoadScene:
        {
            auto& entry = captures[entryIndex];
            if (loadedScene == entry.scene)
            {
                PlaceCamera(entry);
                MoveCameras(-entry.cameraSpeed * (entry.warmupFrames + 1)); // the warmup brings it back to the view
                Enter(State::Warmup);
                break;
            }
            Log("[calibration] '{}' loading {}{}", entry.name.c_str(), entry.scene.c_str(),
                entry.directOnly ? " (direct only)" : "");
            bool available = std::filesystem::exists((std::string)entry.scene);
            if (available)
            {
                World::LoadResult loaded = assetLibrary.LoadScene(entry.scene);
                available = !loaded.imported || loaded.root.IsValid(); // an import that read nothing
            }
            if (!available)
            {
                // nothing to render: skip it rather than write a black image; the run reports at the end
                Log("[calibration] '{}' scene not available: {}", entry.name.c_str(), entry.scene.c_str());
                exitCode = exitSceneNotAvailable;
                entryIndex++;
                Enter(State::Unload);
                break;
            }
            loadedScene = entry.scene;
            PlaceCamera(entry);
            MoveCameras(-entry.cameraSpeed * (entry.warmupFrames + 1)); // the warmup brings it back to the view
            renderer.mainView.raytracingContext.rtParameters.directOnly = entry.directOnly;
            idleFrames = 0;
            Enter(State::WaitAssets);
            break;
        }

        case State::WaitAssets:
            // One quiet frame proves nothing -- meshes and textures stream in over
            // several -- so require a run of them.
            if (assetLibrary.IsIdle())
                idleFrames++;
            else
                idleFrames = 0;

            if (idleFrames >= idleFramesRequired)
            {
                Log("[calibration] '{}' assets settled after {} frames",
                    captures[entryIndex].name.c_str(), framesInState);
                Enter(State::Warmup);
            }
            else if (framesInState > assetTimeoutFrames)
            {
                Log("[calibration] '{}' timed out waiting for assets after {} frames",
                    captures[entryIndex].name.c_str(), framesInState);
                Finish(exitAssetTimeout);
            }
            break;

        case State::Warmup:
            MoveCameras(captures[entryIndex].cameraSpeed);
            if (framesInState > captures[entryIndex].warmupFrames)
                Enter(State::Capture);
            break;

        case State::Capture:
        {
            auto& entry = captures[entryIndex];
            if (!CaptureTo(renderer, entry.name, entry.output))
                exitCode = exitCaptureFailed; // keep going; the run reports at the end
            entryIndex++;
            Enter(SameScene() ? State::LoadScene : State::Unload);
            break;
        }

        case State::Done:
            break;
        }
    }

private:
    enum class State { Start, Unload, LoadScene, WaitAssets, Warmup, Capture, Done };

    static const uint idleFramesRequired = 30;
    static const uint assetTimeoutFrames = 3600;
    static const uint unloadFrames = 3;

    State state = State::Start;
    uint entryIndex = 0;
    String loadedScene;
    uint framesInState = 0;
    uint idleFrames = 0;
    int exitCode = exitOk;

    // Mirrors IOs::Log's formatting so call sites read the same, and appends to
    // the capture log.
    template<typename... Args>
    void Log(std::string_view fmt, Args&&... args)
    {
        std::string message = std::vformat(fmt, std::make_format_args(args...));
        IOs::Log(message);
        if (!logPath.empty())
        {
            std::ofstream f((std::string)logPath, std::ios::app);
            if (f.is_open()) f << message << "\n";
        }
    }

    // The next entry only looks at the loaded scene from somewhere else.
    bool SameScene() const
    {
        return entryIndex < captures.size() && captures[entryIndex].hasView && captures[entryIndex].scene == loadedScene
            && captures[entryIndex].directOnly == captures[entryIndex - 1].directOnly;
    }

    void PlaceCamera(const CaptureEntry& entry)
    {
        if (!entry.hasView)
            return;
        World::Entity camera = world.First(Components::Camera::mask);
        if (!camera.IsValid())
            camera.Make(Components::Transform::mask | Components::WorldMatrix::mask | Components::Camera::mask, "Camera");
        const float* v = entry.view;
        float3 position = float3(v[0], v[1], v[2]);
        float3 z = normalize(float3(v[3], v[4], v[5]) - position);
        float3 x = normalize(cross(float3(0, 1, 0), z));
        float3 y = cross(z, x);
        auto& transform = camera.Get<Components::Transform>();
        transform.position = position;
        transform.rotation = MatrixToQuaternion(float3x3((float)x.x, (float)x.y, (float)x.z, (float)y.x, (float)y.y, (float)y.z, (float)z.x, (float)z.y, (float)z.z));
        transform.scale = 1;
        transform.version++;
        auto& lens = camera.Get<Components::Camera>();
        lens.fovY = v[6];
        lens.nearClip = 0.02f;
        lens.farClip = 8000.0f;
    }

    // Slides every camera along world X; the renderer rebuilds the camera matrix from the Transform
    // each frame, so the motion vectors and DLSS-RR history all see the move.
    void MoveCameras(float distance)
    {
        if (distance == 0.0f)
            return;
        World::EntityList cameras = world.Query(Components::Camera::mask | Components::Transform::mask, 0, false);
        for (uint i = 0; i < (uint)cameras.size(); i++)
        {
            auto& t = cameras[i].Get<Components::Transform>();
            t.position = t.position + float3(distance, 0.0f, 0.0f);
            t.version++;
        }
    }

    void Enter(State next)
    {
        state = next;
        framesInState = 0;
    }

    void Finish(int code)
    {
        exitCode = code;
        state = State::Done;
        Log("[calibration] done, exit code {}", code);
        engine.Quit();
    }

    // What the renderer will actually light with, in world space. Worth recording
    // for every capture: a light's direction comes from its transform rather than
    // from anything the importer logs, so an orientation that survived the glTF
    // conversion wrongly is otherwise invisible until the numbers come out odd.
    void LogLights()
    {
        World::EntityList lights = world.Query(Components::Light::mask, 0, true);
        for (uint i = 0; i < (uint)lights.size(); i++)
        {
            auto& light = lights[i].Get<Components::Light>();
            float4x4 m = ComputeWorldMatrix(lights[i]);
            float3 dir = normalize(float3(m[2].xyz));   // UpdateLights uses this same +Z axis
            float3 pos = float3(m[3].xyz);
            Log("[calibration]   light type {} intensity {:.4f} colour {:.3f} {:.3f} {:.3f}"
                " dir {:.4f} {:.4f} {:.4f} pos {:.3f} {:.3f} {:.3f} size {:.5f} range {:.3f}",
                (uint)light.type, (float)light.color.w,
                (float)light.color.x, (float)light.color.y, (float)light.color.z,
                (float)dir.x, (float)dir.y, (float)dir.z,
                (float)pos.x, (float)pos.y, (float)pos.z,
                light.size, light.range);
        }
    }

    // Each pass's GPU cost over the profiler's last FilterSize frames, all inside the warmup.
    // min is the stable figure; avg also catches periodic spikes.
    void WriteTimings(const String& name)
    {
        static const char* queueNames[Profiler::PerQueueData::queueCount] = { "graphic", "compute", "copy" };
        std::ofstream f((std::string)timingsPath, std::ios::app);
        std::lock_guard<std::recursive_mutex> guard(profiler.lock);
        for (uint q = 0; q < Profiler::PerQueueData::queueCount; q++)
        {
            for (Profiler::ProfileData& profile : profiler.queueProfile[q].entries)
            {
                if (profile.name == nullptr || profile.name[0] == '\0')
                    continue;
                double sum = 0.0;
                double lowest = 0.0;
                uint samples = 0;
                for (double t : profile.TimeSamples)
                {
                    if (t <= 0.0)
                        continue;
                    lowest = samples == 0 ? t : std::min(lowest, t);
                    sum += t;
                    samples++;
                }
                if (samples > 0)
                    f << name.c_str() << "," << queueNames[q] << "," << profile.name << ","
                      << std::format("{:.4f},{:.4f}", sum / samples, lowest) << "\n";
            }
        }
    }

    bool CaptureTo(Renderer& renderer, const String& name, const String& outPath)
    {
        MainView& view = renderer.mainView;

        // With DLSS the final HDR image is the upscaled one; PostProcess reads it
        // instead of `lighted`. Both are R16G16B16A16_FLOAT and both sit in UAV
        // state at rest, and DLSS-RR outputs linear HDR, so either way this lands
        // before tonemapping.
        const bool upscaling = (view.upscaling == HLSL::Upscaling::dlss
                                || view.upscaling == HLSL::Upscaling::dlssd);
        const char* resourceName = upscaling ? "upscaled" : "lighted";
        // Upscaling 0=none 1=taa 2=dlss 3=dlssd. A render resolution below the
        // display resolution is the proof DLSS actually engaged. The camera count
        // matters just as much: the renderer draws through the first camera the
        // query returns, so zero cameras means every frame used a zero matrix.
        Log("[calibration] '{}' capturing '{}' (upscaling {}, render {}x{} -> display {}x{}, {} camera(s))",
            name.c_str(), resourceName, (uint)view.upscaling,
            (uint)view.renderResolution.x, (uint)view.renderResolution.y,
            (uint)view.displayResolution.x, (uint)view.displayResolution.y,
            world.CountQuery(Components::Camera::mask, 0));

        LogLights();
        Log("[calibration]   emissive triangles {}", view.raytracingContext.emissiveTriangleCount);
        WriteTimings(name);

        renderer.WaitFrame();

        if (!WriteResource(view, name, resourceName, outPath))
            return false;

        // The tonemapped frame (PostProcess output, what gets copied to the backbuffer).
        std::filesystem::path display((std::string)outPath);
        display.replace_filename(display.stem().string() + "_display" + display.extension().string());
        if (!WriteResource(view, name, "postProcessed", String(display.string().c_str())))
            return false;

        // The path tracer's own output, before DLSS: compare.py reads the sampling noise from it.
        if (upscaling)
        {
            std::filesystem::path raw((std::string)outPath);
            raw.replace_filename(raw.stem().string() + "_lighted" + raw.extension().string());
            WriteResource(view, name, "lighted", String(raw.string().c_str()), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, false);
        }

        // DLSS-RR's inputs, at render resolution, for debugging the denoiser / temporal side
        // (out\<name>_<resource>.exr). They rest in COMMON, not UAV, and are never scored.
        for (const char* guide : { "motion", "albedo", "specularAlbedo", "normal", "specularHitDistance" })
        {
            std::filesystem::path guidePath((std::string)outPath);
            guidePath.replace_filename(guidePath.stem().string() + "_" + guide + guidePath.extension().string());
            WriteResource(view, name, guide, String(guidePath.string().c_str()), D3D12_RESOURCE_STATE_COMMON, false);
        }
        return true;
    }

    // Both resources sit in UNORDERED_ACCESS at rest. Anything that isn't float is converted, so
    // an R8G8B8A8_UNORM target comes out as its encoded 0-1 values.
    bool WriteResource(MainView& view, const String& name, const char* resourceName, const String& outPath,
                       D3D12_RESOURCE_STATES restState = D3D12_RESOURCE_STATE_UNORDERED_ACCESS, bool checkSize = true)
    {
        // GetRegisteredResource default-constructs on a miss, so check the D3D
        // resource rather than trusting the lookup.
        Resource& res = view.GetRegisteredResource(String(resourceName));
        ID3D12Resource* source = res.GetResource();
        if (source == nullptr)
        {
            Log("[calibration] resource '{}' is not registered", resourceName);
            return false;
        }

        DirectX::ScratchImage captured;
        HRESULT hr = DirectX::CaptureTexture(gpu.graphicQueue, source, false, captured,
                                             restState, restState);
        if (FAILED(hr))
        {
            Log("[calibration] CaptureTexture failed (hr 0x{:08x})", (uint)hr);
            return false;
        }

        const DirectX::Image* image = captured.GetImage(0, 0, 0);
        DirectX::ScratchImage converted;
        if (image->format != DXGI_FORMAT_R32G32B32A32_FLOAT)
        {
            hr = DirectX::Convert(*image, DXGI_FORMAT_R32G32B32A32_FLOAT, DirectX::TEX_FILTER_DEFAULT,
                                  DirectX::TEX_THRESHOLD_DEFAULT, converted);
            if (FAILED(hr))
            {
                Log("[calibration] converting the captured image failed (hr 0x{:08x})", (uint)hr);
                return false;
            }
            image = converted.GetImage(0, 0, 0);
        }

        const uint width = (uint)image->width;
        const uint height = (uint)image->height;
        if (checkSize && expectedWidth != 0 && (width != expectedWidth || height != expectedHeight))
        {
            // Worth shouting about: the reference was rendered at the requested
            // size, so a smaller window silently invalidates the comparison.
            Log("[calibration] captured {}x{} but the project asks for {}x{}",
                width, height, expectedWidth, expectedHeight);
            exitCode = exitCaptureFailed;
        }

        // ImageWriter wants tightly packed rows; the captured image has its own pitch.
        std::vector<float> pixels((size_t)width * height * 4);
        for (uint y = 0; y < height; y++)
        {
            memcpy(pixels.data() + (size_t)y * width * 4,
                   image->pixels + (size_t)y * image->rowPitch,
                   (size_t)width * 4 * sizeof(float));
        }

        std::error_code ec;
        std::filesystem::create_directories(
            std::filesystem::path((std::string)outPath).parent_path(), ec);

        if (!ImageWriter::WriteImage(outPath, width, height, pixels.data()))
            return false;

        Log("[calibration] '{}' wrote {} ({}x{})", name.c_str(), outPath.c_str(), width, height);
        return true;
    }
};
