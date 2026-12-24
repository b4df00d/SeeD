#pragma once
// Measures the GPU culling against ground truth: -cullingBench[=scene,scene...] (Tools\Culling\run.ps1).
//
// Each scene of the project's Source folder plays a few camera motions twice, with the same frames and
// the same jitter: once without occlusion culling (the reference), once with it. Per frame:
//   frustum   clusters and instances the reference drew (frustum, distance and cone culling only)
//   drawn     what is left with occlusion culling on
//   visible   those owning at least one pixel of the reference's visibility buffer
//   missing   pixels that lost the reference's cluster to the culling: holes in the image, must stay 0.
//             Not those where it was drawn but another won: two surfaces at the same depth, in another order.
// drawn - visible is the waste. Results go to culling.csv next to the project, then the engine quits.
//
// An exclusive system, like Calibration: it reads the previous frame back once the GPU is done with it.
class CullingBench : public Systems::SystemBase
{
public:
    CullingBench(Engine& engine) : SystemBase(engine, Systems::SystemTypeId<CullingBench>(), {}, Phase::exclusive) {}

    void On() override
    {
        const char* list = commandLine.Get("cullingBench");
        if (list == nullptr)
            return;
        std::stringstream names(*list ? list : "city,rooms,far,forest,dense,open");
        for (std::string name; std::getline(names, name, ',');)
            scenes.push_back(name);
        csv.open((std::string)project.SceneAbs("culling.csv"), std::ios::trunc);
        csv << "scene,motion,instances,instancesFrustum,instancesDrawn,instancesVisible,"
               "clustersFrustum,clustersTested,clustersDrawn,clustersVisible,missingPixels,missingPixelsMax,"
               "hzbMs,cullingMs,gBuffersMs\n";
        options.cullingReadBack = true;
    }

    void Update(World*) override
    {
        if (scenes.empty())
            return;
        frame++;
        switch (state)
        {
        case State::Load:
            if (frame == 1)
                world.Clear();
            else if (frame > unloadFrames)
            {
                String path = project.SceneAbs(project.sourceDir + "\\" + scenes[scene] + "\\" + scenes[scene] + ".gltf");
                assetLibrary.LoadScene(path);
                Enter(State::Settle);
            }
            break;

        case State::Settle:
            settledFrames = assetLibrary.IsIdle() ? settledFrames + 1 : 0;
            if (settledFrames > settleFrames)
            {
                World::EntityList cameras = world.Query(Components::Camera::mask | Components::Transform::mask, 0, false);
                seedAssert(cameras.size() == 1);
                camera = cameras[0];
                start = camera.Get<Components::Transform>();
                settledFrames = 0;
                motion = 0;
                Enter(State::Reference);
            }
            break;

        case State::Reference:
        case State::Test:
            Play();
            break;

        case State::Timing: // a still camera, nothing read back: the passes' own cost
            if (frame > timingFrames)
            {
                WriteRows();
                options.cullingReadBack = true;
                Enter(State::Load);
                if (++scene == scenes.size())
                {
                    scenes.clear();
                    engine.Quit();
                }
            }
            break;
        }
    }

private:
    enum class State { Load, Settle, Reference, Test, Timing };

    // Per frame, in the camera's own axes. The speeds are those of a game at 60 fps: 12 m/s, 90 deg/s.
    struct Motion
    {
        const char* name;
        float right, forward, yaw;
    };
    static constexpr Motion motions[] = {
        { "still", 0.0f, 0.0f, 0.0f },
        { "strafe", 0.2f, 0.0f, 0.0f },
        { "forward", 0.0f, 0.2f, 0.0f },
        { "turn", 0.0f, 0.0f, 0.026f },
    };

    static constexpr uint unloadFrames = 3;
    static constexpr uint settleFrames = 30;
    static constexpr uint warmupFrames = 8;    // camera still, for the previous depth to be the scene's
    static constexpr uint motionFrames = 32;
    static constexpr uint timingFrames = 90;   // more than Profiler::ProfileData::FilterSize

    struct Sample
    {
        std::vector<uint64_t> clusters;         // drawn, sorted: instance << 32 | meshlet
        std::vector<uint64_t> pixels;           // the visibility buffer: same keys, 0 is the background
        uint instances = 0;                     // drawn
        uint tested = 0;                        // clusters of the instances that passed
    };
    struct Totals
    {
        uint64_t instances = 0, instancesFrustum = 0, instancesDrawn = 0, instancesVisible = 0;
        uint64_t clustersFrustum = 0, clustersTested = 0, clustersDrawn = 0, clustersVisible = 0;
        uint64_t missing = 0, missingMax = 0;
    };

    std::vector<std::string> scenes;            // empty: no bench
    std::ofstream csv;
    State state = State::Load;
    uint scene = 0;
    uint motion = 0;
    uint frame = 0;                             // in the state, from 1
    uint settledFrames = 0;
    World::Entity camera;
    Components::Transform start;
    std::vector<Sample> reference;
    Totals totals;
    std::vector<std::string> rows;              // of the scene, without the timings

    void Enter(State next)
    {
        state = next;
        frame = 0;
    }

    void Play()
    {
        if (frame == 1)
        {
            options.occlusionCulling = state == State::Test;
            renderer.mainView.frame = 0;        // same jitter sequence in both runs
        }
        uint moved = frame > warmupFrames ? frame - warmupFrames : 0;
        // the frame just rendered is the one placed by the previous Update
        if (moved > 1)
        {
            Sample sample = Read();
            if (state == State::Reference)
                reference.push_back(std::move(sample));
            else
                Score(reference[moved - 2], sample);
        }
        if (moved <= motionFrames)
        {
            Place(moved);
            return;
        }
        Place(0);
        if (state == State::Reference)
            Enter(State::Test);
        else
        {
            EndMotion();
            options.cullingReadBack = motion < std::size(motions);
            Enter(options.cullingReadBack ? State::Reference : State::Timing);
        }
    }

    void Place(uint step)
    {
        const Motion& m = motions[motion];
        Components::Transform& t = camera.Get<Components::Transform>();
        float4x4 axes = float4x4(start.rotation);
        float side = (float)step;
        t.position = start.position + float3(axes[0].xyz) * (m.right * side) + float3(axes[2].xyz) * (m.forward * side);
        t.rotation = mul(start.rotation, quaternion::rotation_axis(float3(0.0f, 1.0f, 0.0f), m.yaw * side));
        t.version++;
    }

    Sample Read()
    {
        renderer.WaitFrame();
        Sample sample;
        MainView& view = renderer.mainView;

        uint instanceCount = view.viewWorld.commonResourcesIndices.instanceCount;
        for (Culling* phase : { &view.culling, &view.cullingLate })
        {
            HLSL::MeshletDraw* draws = Culling::Map<HLSL::MeshletDraw>(phase->meshletsCulledArgsReadBack);
            HLSL::MeshDispatchArgs* args = Culling::Map<HLSL::MeshDispatchArgs>(phase->meshDispatchArgsReadBack);
            HLSL::InstanceMeshletRange* ranges = Culling::Map<HLSL::InstanceMeshletRange>(phase->instanceMeshletRangesReadBack);
            uint* counters = Culling::Map<uint>(phase->instancesCounterReadBack);
            for (uint b = 0; b < view.viewWorld.shaderBuckets.size(); b++)
                for (uint i = 0; i < args[b].meshletCount; i++)
                {
                    const HLSL::MeshletDraw& draw = draws[view.viewWorld.shaderBuckets[b].baseOffset + i];
                    sample.clusters.push_back((uint64_t)draw.instanceIndex << 32 | draw.meshletIndex);
                }
            // exclusive prefixes: an instance that passed is one the next prefix moved for
            for (uint i = 0; i < instanceCount; i++)
                sample.instances += (i + 1 < instanceCount ? ranges[i + 1].meshletPrefix : counters[0]) != ranges[i].meshletPrefix;
            sample.tested += counters[0];
            Culling::Unmap(phase->instancesCounterReadBack);
            Culling::Unmap(phase->instanceMeshletRangesReadBack);
            Culling::Unmap(phase->meshDispatchArgsReadBack);
            Culling::Unmap(phase->meshletsCulledArgsReadBack);
        }

        std::sort(sample.clusters.begin(), sample.clusters.end());

        DirectX::ScratchImage image;
        HRESULT hr = DirectX::CaptureTexture(gpu.graphicQueue, view.GetRegisteredResource("visibility").GetResource(), false, image,
                                             D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COMMON);
        seedAssert(SUCCEEDED(hr));
        const DirectX::Image* pixels = image.GetImage(0, 0, 0);
        sample.pixels.reserve(pixels->width * pixels->height);
        for (size_t y = 0; y < pixels->height; y++)
        {
            const uint32_t* row = (const uint32_t*)(pixels->pixels + y * pixels->rowPitch);
            for (size_t x = 0; x < pixels->width; x++)
                sample.pixels.push_back((uint64_t)row[x * 2] << 32 | row[x * 2 + 1] >> 7); // common.hlsl PackVisibility
        }
        return sample;
    }

    void Score(const Sample& expected, const Sample& sample)
    {
        uint64_t missing = 0;
        for (size_t i = 0; i < expected.pixels.size(); i++)
            missing += expected.pixels[i] != sample.pixels[i]
                && !std::binary_search(sample.clusters.begin(), sample.clusters.end(), expected.pixels[i]);

        std::vector<uint64_t> visible = expected.pixels;
        visible.erase(std::unique(visible.begin(), visible.end()), visible.end()); // neighbours mostly share their cluster
        std::sort(visible.begin(), visible.end());
        visible.erase(std::unique(visible.begin(), visible.end()), visible.end());
        if (!visible.empty() && visible.front() == 0)
            visible.erase(visible.begin());
        uint64_t instancesVisible = 0;
        for (size_t i = 0; i < visible.size(); i++)
            instancesVisible += i == 0 || (visible[i] >> 32) != (visible[i - 1] >> 32);

        totals.instances += renderer.mainView.viewWorld.commonResourcesIndices.instanceCount;
        totals.instancesFrustum += expected.instances;
        totals.instancesDrawn += sample.instances;
        totals.instancesVisible += instancesVisible;
        totals.clustersFrustum += expected.clusters.size();
        totals.clustersTested += sample.tested;
        totals.clustersDrawn += sample.clusters.size();
        totals.clustersVisible += visible.size();
        totals.missing += missing;
        totals.missingMax = std::max(totals.missingMax, missing);
    }

    // The fastest of the profiler's last frames: the figure that clocks and heat move the least.
    static double PassMs(std::string_view name)
    {
        std::lock_guard<std::recursive_mutex> guard(profiler.lock);
        double lowest = 0.0;
        for (Profiler::PerQueueData& queue : profiler.queueProfile)
            for (Profiler::ProfileData& profile : queue.entries)
                if (profile.name != nullptr && name == profile.name)
                    for (double t : profile.TimeSamples)
                        if (t > 0.0 && (lowest == 0.0 || t < lowest))
                            lowest = t;
        return lowest;
    }

    void EndMotion()
    {
        auto mean = [](uint64_t total) { return (total + motionFrames / 2) / motionFrames; };
        rows.push_back(std::format("{},{},{},{},{},{},{},{},{},{},{},{}",
            scenes[scene], motions[motion].name,
            mean(totals.instances), mean(totals.instancesFrustum), mean(totals.instancesDrawn), mean(totals.instancesVisible),
            mean(totals.clustersFrustum), mean(totals.clustersTested), mean(totals.clustersDrawn), mean(totals.clustersVisible),
            mean(totals.missing), totals.missingMax));
        totals = {};
        reference.clear();
        motion++;
    }

    void WriteRows()
    {
        std::string timings = std::format("{:.4f},{:.4f},{:.4f}", PassMs("hzb") + PassMs("hzbLate"),
            PassMs("culling") + PassMs("cullingLate"), PassMs("gBuffers") + PassMs("gBuffersLate"));
        for (const std::string& row : rows)
        {
            IOs::Log("[cullingBench] {},{}", row, timings);
            csv << row << "," << timings << std::endl;
        }
        rows.clear();
    }
};
