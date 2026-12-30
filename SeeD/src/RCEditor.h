#pragma once

// The RC buggy's editor side: the setup file dialog, "Load visual..." and the RCBuggy component's
// property window. Included after Editor.h (file browser, editor state, DefaultPropertyDraw);
// RCBuggy.h declares what is defined here, so the code between the two can call it.

// RC Setup's "Save setup..." / "Load setup..." (declared in RCBuggy.h). Setups
// live in <project>\RCSetups, created on first use.
void RCSetupFile::Dialog(bool save, void (*result)(String))
{
    namespace fs = std::filesystem;
    fs::path dir = fs::path(project.projectDir.c_str()) / "RCSetups";
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (save)
        fileBrowserWindow.OpenSave(dir.string(), "car.rcsetup", { ".rcsetup" }, result);
    else
        fileBrowserWindow.OpenLoad(dir.string(), { ".rcsetup" }, result);
}

// ---- RC buggy "Load visual..." (declared in RCBuggy.h, convention documented there) ----------
namespace RCBuggyVisual
{
    static const char* holderName = "RC Visual";   // chassis child holding the rigid meshes

    // "Front Left Wheel" / "front left wheel.001" / legacy "RC|FL|0" -> corner + part; corner 4 = chassis.
    static bool Classify(const char* rawName, uint& corner, uint& part)
    {
        std::string name = rawName;
        size_t dot = name.find_last_of('.');
        if (dot != std::string::npos && dot + 1 < name.size()
            && std::all_of(name.begin() + dot + 1, name.end(), [](char c) { return c >= '0' && c <= '9'; }))
            name.resize(dot);
        while (!name.empty() && name.back() == ' ')
            name.pop_back();
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return (char)std::tolower(c); });

        if (name.rfind("rc|", 0) == 0 && name.size() >= 6 && name[5] == '|')
        {
            static const char* codes[5] = { "fl", "fr", "rl", "rr", "ch" };
            std::string code = name.substr(3, 2);
            for (uint c = 0; c < 5; c++)
                if (code == codes[c])
                {
                    corner = c;
                    part = 0;
                    if (c == 4)
                        return true;
                    int p = atoi(name.c_str() + 6);
                    if (p < 0 || p >= (int)RCBuggyPartCount)
                        return false;
                    part = (uint)p;
                    return true;
                }
            return false;
        }

        if (name == "chassis")
        {
            corner = 4;
            part = 0;
            return true;
        }
        for (uint c = 0; c < 4; c++)
            for (uint p = 0; p < RCBuggyPartCount; p++)
            {
                std::string expected = RCBuggyPartName(c, p);
                std::transform(expected.begin(), expected.end(), expected.begin(), [](unsigned char ch) { return (char)std::tolower(ch); });
                if (name == expected)
                {
                    corner = c;
                    part = p;
                    return true;
                }
            }
        return false;
    }

    bool Load(World::Entity car, String path, String& report)
    {
        if (!car.IsValid() || !car.Has<Components::RCBuggy>())
        {
            report = "no RC buggy selected";
            return false;
        }

        // the car's part entities + the previous visual
        World::Entity parts[4][RCBuggyPartCount];
        World::Entity holder;
        {
            World::EntityList children = world.Query(Components::Parent::mask, 0, false);
            for (uint i = 0; i < children.size(); i++)
            {
                World::Entity e = children[i].Get<Components::Entity>();
                if (World::Entity(e.Get<Components::Parent>().entity) != car)
                    continue;
                if (e.Has<Components::RCBuggyPart>())
                {
                    auto& info = e.Get<Components::RCBuggyPart>();
                    if (info.corner < 4 && info.part < RCBuggyPartCount)
                        parts[info.corner][info.part] = e;
                }
                else if (e.Has<Components::Name>() && strcmp(e.Get<Components::Name>().name, holderName) == 0)
                {
                    holder = e;
                }
            }
        }

        World::Entity root = assetLibrary.LoadScene(path).root;
        if (!root.IsValid())
        {
            report = std::format("could not import {} -- the log says why", path.c_str());
            return false;
        }

        // previous visual: whatever hangs below the part entities, and the chassis holder
        uint removed = 0;
        for (uint c = 0; c < 4; c++)
            for (uint p = 0; p < RCBuggyPartCount; p++)
                if (parts[c][p].IsValid())
                    for (auto& e : world.CollectHierarchy(parts[c][p]))
                        if (World::Entity(e) != parts[c][p])
                        {
                            World::Entity(e).Release();
                            removed++;
                        }
        if (holder.IsValid())
            for (auto& e : world.CollectHierarchy(holder))
            {
                World::Entity(e).Release();
                removed++;
            }

        // the parts follow the setup's layout: front driveshafts on a 4WD car, rockers on a cantilever one
        for (uint c = 0; c < 4; c++)
            for (uint p = 0; p < RCBuggyPartCount; p++)
            {
                const bool wanted = RCBuggyHasPart(car, c, p);
                if (wanted && !parts[c][p].IsValid())
                    parts[c][p] = MakeRCBuggyPart(car, c, p);
                else if (!wanted && parts[c][p].IsValid())
                {
                    parts[c][p].Release();
                    parts[c][p] = World::Entity();
                }
            }

        holder.Make(Components::Transform::mask | Components::WorldMatrix::mask | Components::Parent::mask, holderName);
        {
            auto& t = holder.Get<Components::Transform>();
            t.position = float3(0, 0, 0);
            t.rotation = quaternion::identity();
            t.scale = float3(1);
            t.version = 0;
            holder.Get<Components::Parent>().entity.Set(car);
        }

        // import tree, parent -> children
        std::unordered_map<uint, std::vector<EntityBase>> childrenOf;
        {
            std::vector<EntityBase> tree = world.CollectHierarchy(root);
            for (auto& e : tree)
            {
                World::Entity ent = e;
                if (ent.Has<Components::Parent>())
                    childrenOf[ent.Get<Components::Parent>().entity.id].push_back(e);
            }
        }

        // Imported, the model faces -Z with +X on the car's left (Blender front -Y, default FBX
        // axes); the model frame is +Z forward, +X right: half a turn about Y.
        const float4x4 importToModel = float4x4(-1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1, 0, 0, 0, 0, 1);

        uint matched = 0, unmatchedMeshes = 0;
        bool found[5][RCBuggyPartCount] = {};
        std::vector<String> notOnCar, unknown;
        // Re-fit (see RCBuggyVisual::Refit): move each part group from the hardpoints the file was
        // authored at to this car's design pose, so it spins and swings about the car's own axles and
        // pins. Authored at: the file's own hardpoints when it carries them -- "HP <key> R" empties,
        // model frame like the meshes (B7.1_build.py writes them; an axis key's empty sits 10 mm along
        // the axis from its base point) -- else the reference (B5M CAD), which the older files
        // (B5WithShocks) were drawn at. A key the file leaves out is taken as the car's (no move).
        const bool refit = car.Has<Components::RCBuggyGeometry>();
        const Components::RCBuggyGeometry carGeometry = refit ? car.Get<Components::RCBuggyGeometry>() : RCBuggyReferenceGeometry();
        Components::RCBuggyGeometry refGeometry = RCBuggyReferenceGeometry();
        int fileHardpoints = 0;
        if (refit)
        {
            std::map<std::string, float3> hp;
            for (auto& e : world.CollectHierarchy(root))
            {
                World::Entity ent = e;
                if (!ent.Has<Components::Name>())
                    continue;
                std::string name = ent.Get<Components::Name>().name;
                size_t dot = name.find_last_of('.');
                if (dot != std::string::npos && dot + 1 < name.size()
                    && std::all_of(name.begin() + dot + 1, name.end(), [](char c) { return c >= '0' && c <= '9'; }))
                    name.resize(dot);
                if (name.size() < 6 || name.rfind("HP ", 0) != 0 || name.compare(name.size() - 2, 2, " R") != 0)
                    continue;
                hp[name.substr(3, name.size() - 5)] = mul(ComputeWorldMatrix(ent), importToModel)[3].xyz;
            }
            if (!hp.empty())
            {
                static const std::pair<const char*, const char*> axisBase[] =
                {
                    { "frontLowerAxis", "frontLowerInner" }, { "rearLowerAxis", "rearLowerInner" },
                    { "frontAxle", "frontWheelCenter" }, { "rearAxle", "rearWheelCenter" },
                    { "frontBellcrankAxis", "frontBellcrankPivot" },
                    { "frontRockerAxis", "frontRockerPivot" }, { "rearRockerAxis", "rearRockerPivot" },
                };
                std::string text = "[RCBuggyGeometry]\n";
                for (auto& [key, p] : hp)
                {
                    float3 v = p;
                    bool ok = true;
                    for (auto& ab : axisBase)
                        if (key == ab.first)
                        {
                            auto base = hp.find(ab.second);
                            float along = base != hp.end() ? (float)length(p - base->second) : 0.0f;
                            ok = along > 1e-5f;
                            if (ok)
                                v = normalize(p - base->second);
                        }
                    if (!ok)
                        continue;
                    float f[3];
                    store(v, f);
                    text += std::format("{} = {} {} {}\n", key, f[0], f[1], f[2]);
                }
                refGeometry = carGeometry;
                std::istringstream in(text);
                std::string skipped;
                fileHardpoints = ComponentTextFile::Read(in, { { "RCBuggyGeometry", (char*)&refGeometry, nullptr, {} } }, false, skipped);
                if (!skipped.empty())
                    IOs::Log("RC visual: hardpoint empties not in RCBuggyGeometry, ignored:{}", skipped.c_str());
            }
        }
        uint refitCount = 0;
        // how far the re-fit moved things: 0 = the file was authored at this car's geometry
        double refitMaxMove = 0.0, refitMaxAngle = 0.0;
        String refitMaxPart;
        auto refitMatrix = [&](uint corner, uint part, float4x4& out) -> bool
        {
            RCKin::Q q; RCKin::V3 t;
            if (!refit || !RCBuggyVisual::Refit(refGeometry, carGeometry, corner, part, q, t))
                return false;
            {
                // measured at the corner's wheel centre (as authored): representative for every part of the corner
                RCKin::V3 w = RCBuggy::ToV3(corner < 2 ? refGeometry.frontWheelCenter : refGeometry.rearWheelCenter);
                if (corner % 2 == 0) w = RCKin::MirrorX(w);
                const double moved = RCKin::Length(q.Rotate(w) + t - w);
                const double angle = 2.0 * std::acos(std::min(1.0, std::fabs(q.w))) * 180.0 / RCBuggy::pi;
                if (moved > refitMaxMove) { refitMaxMove = moved; refitMaxPart = RCBuggyPartName(corner, part); }
                refitMaxAngle = std::max(refitMaxAngle, angle);
            }
            // row-vector convention (p' = p * M): rows are the images of the basis vectors
            RCKin::V3 ex = q.Rotate(RCKin::V3(1, 0, 0)), ey = q.Rotate(RCKin::V3(0, 1, 0)), ez = q.Rotate(RCKin::V3(0, 0, 1));
            out = float4x4((float)ex.x, (float)ex.y, (float)ex.z, 0,
                           (float)ey.x, (float)ey.y, (float)ey.z, 0,
                           (float)ez.x, (float)ez.y, (float)ez.z, 0,
                           (float)t.x, (float)t.y, (float)t.z, 1);
            refitCount++;
            return true;
        };

        auto attach = [&](World::Entity node, World::Entity target, const float4x4* correction = nullptr)
        {
            float4x4 m = mul(ComputeWorldMatrix(node), importToModel);
            if (correction)
                m = mul(m, *correction);
            float3 scale = float3(length(m[0].xyz), length(m[1].xyz), length(m[2].xyz));
            float3x3 basis = float3x3(m);
            basis[0] = basis[0] / scale.x;
            basis[1] = basis[1] / scale.y;
            basis[2] = basis[2] / scale.z;
            if (!node.Has<Components::Parent>())
                node.Add(Components::Parent::mask);     // Add relocates: re-Get everything after
            auto& t = node.Get<Components::Transform>();
            t.position = m[3].xyz;
            t.rotation = normalize(MatrixToQuaternion(basis));
            t.scale = scale;
            t.version++;
            node.Get<Components::Parent>().entity.Set(target);
        };

        // The two versions of a wheel, told apart by their mesh names. A car starts at rest: detailed.
        auto tagWheelMeshes = [&](World::Entity node, World::Entity wheel)
        {
            for (auto& e : world.CollectHierarchy(node))
            {
                World::Entity ent = e;
                if (!ent.Has<Components::Instance>() || !ent.Has<Components::Name>())
                    continue;
                const char* name = ent.Get<Components::Name>().name;
                bool detailed = strstr(name, " Detailed") != nullptr;
                if (!detailed && strstr(name, " Light") == nullptr)
                    continue;
                ent.Add(Components::RCBuggyWheelMesh::mask);
                auto& mesh = ent.Get<Components::RCBuggyWheelMesh>();
                mesh.wheel.Set(wheel);
                mesh.detailed = detailed;
                ent.Get<Components::Instance>().hidden = !detailed;
            }
        };

        std::vector<EntityBase> stack = childrenOf[root.id];
        while (!stack.empty())
        {
            World::Entity node = stack.back();
            stack.pop_back();
            const char* name = node.Has<Components::Name>() ? node.Get<Components::Name>().name : "";
            uint corner, part;
            if (Classify(name, corner, part))
            {
                World::Entity target = corner == 4 ? holder : parts[corner][part];
                if (!target.IsValid())
                {
                    notOnCar.push_back(name);       // e.g. front driveshafts on a 2WD car: ride on the chassis
                    target = holder;
                }
                float4x4 correction;
                bool onPart = corner < 4 && target == parts[corner][part];
                attach(node, target, onPart && refitMatrix(corner, part, correction) ? &correction : nullptr);
                if (onPart && part == 0)
                    tagWheelMeshes(node, target);
                found[corner][part] = true;
                matched++;
                continue;
            }
            if (node.Has<Components::Instance>())
            {
                if (unknown.size() < 8)
                    unknown.push_back(name);
                unmatchedMeshes++;
                attach(node, holder);
                continue;
            }
            for (auto& c : childrenOf[node.id])
                stack.push_back(c);
        }

        // what is left of the import tree: the root and the unrecognised empty nodes
        for (auto& e : world.CollectHierarchy(root))
            World::Entity(e).Release();

        std::vector<String> missing;
        for (uint c = 0; c < 4; c++)
            for (uint p = 0; p < RCBuggyPartCount; p++)
                if (parts[c][p].IsValid() && !found[c][p])
                    missing.push_back(RCBuggyPartName(c, p));
        if (!found[4][0])
            missing.push_back("Chassis");

        auto join = [](const std::vector<String>& v)
        {
            String s;
            for (auto& x : v)
                s += (s.empty() ? "" : ", ") + x;
            return s;
        };
        report = std::format("{}: {} part groups attached ({} old entities replaced).",
            std::filesystem::path(path.c_str()).filename().string(), matched, removed);
        if (refitCount && fileHardpoints > 0)
            report += std::format("\n{} part groups re-fitted from the file's own hardpoints ({} HP empties) to this car's.", refitCount, fileHardpoints);
        else if (refitCount)
            report += std::format("\n{} part groups re-fitted from the reference (B5M CAD) hardpoints to this car's (the file has no HP empties).", refitCount);
        if (refitCount)
            report += std::format("\nLargest re-fit: {:.2f} mm at the wheel centre ({}), {:.2f} deg -- 0 when the file was built on this car's geometry.",
                refitMaxMove * 1000.0, refitMaxPart.c_str(), refitMaxAngle);
        if (!missing.empty())
            report += std::format("\nNo node for: {}", join(missing).c_str());
        if (!notOnCar.empty())
            report += std::format("\nNot on this car, put on the chassis: {}", join(notOnCar).c_str());
        if (unmatchedMeshes)
            report += std::format("\n{} mesh(es) under no part node, put on the chassis: {}{}", unmatchedMeshes, join(unknown).c_str(), unmatchedMeshes > unknown.size() ? ", ..." : "");
        IOs::Log("RC visual: {}", report.c_str());

        SetFile(car, project.Relative(path));

        world.StructureChanged();
        editorState.dirtyHierarchy = true;
        return true;
    }

    static World::Entity pendingCar;

    void Dialog(World::Entity car)
    {
        pendingCar = car;
        namespace fs = std::filesystem;
        fs::path dir = lastPath.empty() ? fs::path(project.SourceDirAbs().c_str()) : fs::path(lastPath.c_str()).parent_path();
        std::error_code ec;
        if (lastPath.empty() && fs::is_directory(dir / "RC", ec))
            dir /= "RC";
        fileBrowserWindow.OpenLoad(dir.string(), { ".fbx", ".gltf", ".glb", ".obj" }, [](String path)
            {
                if (path.empty() || !pendingCar.IsValid())
                    return;
                lastPath = path;
                Load(pendingCar, path, status);
            });
    }
}

// ---------------- RCBuggy property window (found by the metadata generator: ComponentMetaData.h) ----
namespace Components
{
    // RCBuggy: the setup sheet, plus derived numbers and the live state of the selected car.
    static void RCBuggyPropertyDraw(char* p)
    {
        if (ImGui::Button("Load visual..."))
            RCBuggyVisual::Dialog(RCBuggyChassisOf(editorState.selectedObject));
        ImGui::SetItemTooltip("Import a car model (fbx, gltf ...) and hang its meshes on the moving parts, replacing\nthe current ones. Nodes are matched by name: \"Chassis\", \"Front Left Wheel\", \"Rear Right Hub Carrier\" ...\n(the part entities' names). Meshes in place, in the car's model frame.");
        if (!RCBuggyVisual::status.empty())
            ImGui::TextWrapped("%s", RCBuggyVisual::status.c_str());

        DefaultPropertyDraw(RCBuggy::mask, p);

        ImGui::Spacing();
        ImGui::SeparatorText("derived");

        const RCBuggy& s = *(const RCBuggy*)p;
        double pinion = s.pinion > 0 ? (double)s.pinion : 32.0;
        double spur = s.spur > 0 ? (double)s.spur : 69.0;
        double fdr = spur / pinion * (s.transmissionRatio > 0 ? s.transmissionRatio : 2.6);
        double turns = s.motorTurns > 0 ? s.motorTurns : 17.5;
        double kv = 38500.0 / turns * (1.0 + 0.006 * (isfinite(s.motorTiming) ? s.motorTiming : 0));
        ImGui::Text("FDR %.2f, motor ~%.0f kV", fdr, kv);

        World::Entity ent = editorState.selectedObject;
        ::RCBuggy::Runtime* rt = ent.IsValid() ? world.GetSystem<::RCBuggy::Manager>().Find(ent) : nullptr;
        if (rt == nullptr || !rt->built)
        {
            ImGui::TextDisabled("no car built");
            ImGui::SetItemTooltip("Needs Transform, a Dynamic RigidBody, a CollisionShape, RCBuggy and RCBuggyGeometry\non the same entity. The log says what failed.");
            return;
        }
        const ::RCBuggy::Params& P = rt->P;
        double rollout = 2 * ::RCBuggy::pi * P.end[1].radius / P.gearTotal * 1000.0;
        double topSpeed = P.batteryVoltage * P.kvRad / P.gearTotal * P.end[1].radius * 3.6;
        ImGui::Text("rollout %.1f mm/motor rev, no-load top speed %.0f km/h", rollout, topSpeed);
        for (int end = 0; end < 2; end++)
        {
            const ::RCBuggy::EndParams& E = P.end[end];
            double wheelRate = E.springRate * E.motionRatio * E.motionRatio;
            double sprung = E.staticLoad / 9.81 - E.unsprungMass;
            double freq = sprung > 0 ? sqrt(wheelRate / sprung) / (2 * ::RCBuggy::pi) : 0;
            double zeta = sprung > 0 ? E.dampLinear * E.motionRatio * E.motionRatio / (2 * sqrt(wheelRate * sprung)) : 0;
            ImGui::Text("%s: camber link %.1f mm%s, motion ratio %.2f, preload %.1f N, %.1f Hz, damping %.2f",
                end == 0 ? "front" : "rear", E.table.camberLinkLength * 1000.0,
                end == 0 ? std::format(", steering link {:.1f} mm", E.table.tieRodLength * 1000.0).c_str() : "",
                E.motionRatio, E.springForceStatic, freq, zeta);
        }
        ImGui::Text("full lock: inside %.1f deg, outside %.1f deg", P.end[0].table.steerAtFullLock[0] * 180 / ::RCBuggy::pi, -P.end[0].table.steerAtFullLock[1] * 180 / ::RCBuggy::pi);

        ImGui::SeparatorText("live");
        ImGui::Text("%.1f km/h, motor %.0f rpm, %.0f A%s", rt->forwardSpeed * 3.6f, rt->motorRPM, rt->motorCurrent, rt->slipping ? ", slipper slipping" : "");
        const char* names[4] = { "FL", "FR", "RL", "RR" };
        for (int i = 0; i < 4; i++)
        {
            const ::RCBuggy::Corner& c = rt->corner[i];
            ImGui::Text("%s %s %5.1f N  travel %+5.1f mm  camber %+5.1f  slip %+5.2f / %+5.1f deg", names[i], c.contact ? "on " : "air",
                c.load, c.travel, c.camber, c.slipRatio, c.slipAngle * 180.0f / 3.14159265f);
        }
    }
}
