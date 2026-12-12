
class ProfilerWindow : public EditorWindow
{
    enum Stat { Stat_Cur = 0, Stat_Avg, Stat_Min, Stat_Max };
    int statMode = Stat_Avg;

    struct Bar
    {
        const char* name;
        double start, length;
        double cur, mn, avg, mx;
    };

    double GatherBars(std::vector<Bar>* lanes)
    {
        double span = 0.0;
        for (uint q = 0; q < ARRAYSIZE(profiler.queueProfile); q++)
        {
            for (Profiler::ProfileData& profile : profiler.queueProfile[q].entries)
            {
                if (profile.name == nullptr || profile.name[0] == '\0')
                    continue;

                // CurrSample is where the NEXT frame will write, so the last one is just behind it
                UINT64 last = (profile.CurrSample + Profiler::ProfileData::FilterSize - 1) % Profiler::ProfileData::FilterSize;

                Bar bar = { profile.name, 0.0, 0.0, profile.TimeSamples[last], 0.0, 0.0, 0.0 };
                double startSum = 0.0;
                uint samples = 0;
                for (uint s = 0; s < Profiler::ProfileData::FilterSize; s++)
                {
                    double t = profile.TimeSamples[s];
                    if (t <= 0.0)
                        continue;
                    if (samples == 0) { bar.mn = t; bar.mx = t; }
                    else { bar.mn = min(bar.mn, t); bar.mx = max(bar.mx, t); }
                    bar.avg += t;
                    startSum += profile.StartSamples[s];
                    samples++;
                }
                if (samples == 0)
                    continue;

                bar.avg /= samples;
                if (statMode == Stat_Cur)
                {
                    if (bar.cur <= 0.0) // did not run last frame : no zone to show
                        continue;
                    bar.start = profile.StartSamples[last];
                    bar.length = bar.cur;
                }
                else
                {
                    bar.start = startSum / samples;
                    bar.length = statMode == Stat_Min ? bar.mn : (statMode == Stat_Max ? bar.mx : bar.avg);
                }

                span = max(span, bar.start + bar.length);
                lanes[q].push_back(bar);
            }
        }
        return span;
    }

    void DrawLanes(std::vector<Bar>* lanes, double span)
    {
        if (span <= 0.0)
        {
            ImGui::TextDisabled("No GPU timings yet.");
            return;
        }

        const char* queueNames[Profiler::PerQueueData::queueCount] = { "Graphic", "Compute", "Copy" };
        const float labelWidth = 62.0f;
        const float laneHeight = 20.0f;
        const float lanePadding = 3.0f;
        ImDrawList* dl = ImGui::GetWindowDrawList();

        for (uint q = 0; q < Profiler::PerQueueData::queueCount; q++)
        {
            double queueTotal = 0.0;
            for (const Bar& bar : lanes[q])
                queueTotal += bar.length;

            ImVec2 origin = ImGui::GetCursorScreenPos();
            float width = max(ImGui::GetContentRegionAvail().x - labelWidth, 1.0f);
            ImVec2 trackMin = ImVec2(origin.x + labelWidth, origin.y);
            ImVec2 trackMax = ImVec2(trackMin.x + width, origin.y + laneHeight);

            dl->AddText(ImVec2(origin.x, origin.y + 3.0f), IM_COL32(180, 180, 180, 255), queueNames[q]);
            dl->AddRectFilled(trackMin, trackMax, IM_COL32(32, 32, 32, 255));

            for (const Bar& bar : lanes[q])
            {
                float x0 = trackMin.x + width * (float)(bar.start / span);
                float x1 = trackMin.x + width * (float)((bar.start + bar.length) / span);
                x1 = max(x1, x0 + 1.0f); // a zone shorter than a pixel still has to be visible
                ImVec2 barMin = ImVec2(x0, trackMin.y + 1.0f);
                ImVec2 barMax = ImVec2(x1, trackMax.y - 1.0f);

                float hue = (float)((uintptr_t)bar.name * 2654435761u % 1000) / 1000.0f;
                dl->AddRectFilled(barMin, barMax, (ImU32)ImColor::HSV(hue, 0.55f, 0.8f));

                char label[128];
                snprintf(label, sizeof(label), "%s  %.3f", bar.name, bar.length);
                float textRoom = x1 - x0 - 6.0f;
                const char* text = nullptr;
                if (ImGui::CalcTextSize(label).x <= textRoom)
                    text = label;
                else if (ImGui::CalcTextSize(bar.name).x <= textRoom)
                    text = bar.name;
                if (text != nullptr)
                {
                    dl->PushClipRect(barMin, barMax, true);
                    dl->AddText(ImVec2(x0 + 3.0f, trackMin.y + 3.0f), IM_COL32(16, 16, 16, 255), text);
                    dl->PopClipRect();
                }

                if (ImGui::IsMouseHoveringRect(barMin, barMax))
                {
                    ImGui::SetTooltip("%s (%s)\ncur %.3f ms | avg %.3f ms | min %.3f ms | max %.3f ms\nstart %.3f ms | end %.3f ms",
                        bar.name, queueNames[q], bar.cur, bar.avg, bar.mn, bar.mx, bar.start, bar.start + bar.length);
                    dl->AddRect(barMin, barMax, IM_COL32(255, 255, 255, 255));
                }
            }

            dl->AddRect(trackMin, trackMax, IM_COL32(90, 90, 90, 255));

            char total[32];
            snprintf(total, sizeof(total), "%.2f ms", queueTotal);
            ImVec2 totalSize = ImGui::CalcTextSize(total);
            dl->AddText(ImVec2(trackMax.x - totalSize.x - 4.0f, trackMin.y + 3.0f), IM_COL32(210, 210, 210, 255), total);

            ImGui::Dummy(ImVec2(labelWidth + width, laneHeight + lanePadding));
        }
    }

    void OpenTracy()
    {
#ifdef SEED_DEPLOY
        return; // no profiler in a deployed game (TRACY_ENABLE is off, ThirdParty.h)
#endif
        // additional information
        STARTUPINFO si;
        PROCESS_INFORMATION pi;

        // set the size of the structures
        ZeroMemory(&si, sizeof(si));
        si.cb = sizeof(si);
        ZeroMemory(&pi, sizeof(pi));

        WCHAR tracycmd[] = L" -a 127.0.0.1";

        CreateProcess(L"..\\Third\\tracy-master\\profiler\\build\\Release\\tracy-profiler.exe",   // the path
            tracycmd,        // Command line
            nullptr,           // Process handle not inheritable
            nullptr,           // Thread handle not inheritable
            false,          // Set handle inheritance to FALSE
            0,              // No creation flags
            nullptr,           // Use parent's environment block
            nullptr,           // Use parent's starting directory
            &si,            // Pointer to STARTUPINFO structure
            &pi             // Pointer to PROCESS_INFORMATION structure (removed extra parentheses)
        );
        /*
        // Close process and thread handles.
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        */
    }

public:
    ProfilerWindow() : EditorWindow("Profiler") {}
    void Update() override final
    {
        ZoneScoped;
        if (!ImGui::Begin("Profiler", &isOpen, ImGuiWindowFlags_None))
        {
            ImGui::End();
            return;
        }

        // gathered before the header : the header shows the span the lanes below are scaled to
        std::vector<Bar> lanes[Profiler::PerQueueData::queueCount];
        double span = GatherBars(lanes);

        if (ImGui::Button("Open Tracy"))
            OpenTracy();
        ImGui::SameLine();
        ImGui::RadioButton("cur", &statMode, Stat_Cur); ImGui::SameLine();
        ImGui::RadioButton("avg", &statMode, Stat_Avg); ImGui::SameLine();
        ImGui::RadioButton("min", &statMode, Stat_Min); ImGui::SameLine();
        ImGui::RadioButton("max", &statMode, Stat_Max); ImGui::SameLine();
        ImGui::Text("| cpu %.2f ms (%.0f fps)", 1000.0f / ImGui::GetIO().Framerate, ImGui::GetIO().Framerate); ImGui::SameLine();
        ImGui::Text("| gpu %.2f ms", span); ImGui::SameLine();
        ImGui::Text("| instances %u | meshlets %u", profiler.frameData.instancesCount, profiler.frameData.meshletsCount);

        ImGui::Separator();

        DrawLanes(lanes, span);

        ImGui::End();
    }
};
ProfilerWindow profilerWindow;

class TerrainWindow : public EditorWindow
{
    struct ChurnStat
    {
        static const uint FilterSize = 64;
        uint samples[FilterSize] = {};
        uint pushed = 0;
        void Push(uint v) { samples[pushed % FilterSize] = v; pushed++; }
        void Stats(uint& mn, uint& mx, float& avg) const
        {
            uint n = pushed < FilterSize ? pushed : FilterSize;
            mn = ~0u; mx = 0; uint sum = 0;
            for (uint i = 0; i < n; i++)
            {
                mn = samples[i] < mn ? samples[i] : mn;
                mx = samples[i] > mx ? samples[i] : mx;
                sum += samples[i];
            }
            avg = n > 0 ? (float)sum / n : 0.0f;
            if (n == 0) mn = 0;
        }
    };
    ChurnStat churnStats[4];

public:
    TerrainWindow() : EditorWindow("Terrain") {}
    void Update() override final
    {
        ZoneScoped;
        if (!ImGui::Begin("Terrain", &isOpen, ImGuiWindowFlags_None))
        {
            ImGui::End();
            return;
        }

        ImGui::SeparatorText("Quadtree node churn");
        const char* churnNames[4] = { "unchanged", "rewritten", "created  ", "released " };
        uint churnValues[4] = {
            profiler.frameData.terrainReusedUnchanged,
            profiler.frameData.terrainReusedRewritten,
            profiler.frameData.terrainCreated,
            profiler.frameData.terrainReleased };
        for (uint i = 0; i < 4; i++)
        {
            churnStats[i].Push(churnValues[i]);
            uint mn, mx; float avg;
            churnStats[i].Stats(mn, mx, avg);
            ImGui::Text("%s : %4u | min %4u | max %4u | avg %7.1f", churnNames[i], churnValues[i], mn, mx, avg);
        }

        ImGui::End();
    }
};
TerrainWindow terrainWindow;

class AssetLibraryWindow : public EditorWindow
{
    bool showOnlyLoaded;
public:
    AssetLibraryWindow() : EditorWindow("AssetLibrary") { showOnlyLoaded = true; }
    void Update() override final
    {
        ZoneScoped;
        if (!ImGui::Begin("AssetLibrary", &isOpen, ImGuiWindowFlags_None))
        {
            ImGui::End();
            return;
        }

        if (ImGui::Checkbox("Show Only Loaded", &showOnlyLoaded))
        {
        }

        char path[256];
        strcpy(path, assetLibrary.importPath.c_str());
        if (ImGui::InputText("Import path", path, 256))
        {
            assetLibrary.importPath = path;
        }
        ImGui::Separator();

        assetLibrary.ForEachAsset([this](assetID id, AssetCatalog::Asset& asset)
        {
            bool loaded = asset.Resident();
            if (!showOnlyLoaded || loaded)
            {
                ImGui::RadioButton("##radio", loaded);
                ImGui::SameLine();
                ImGui::Text("%ul %s", id, asset.path.c_str());
            }
        });

        ImGui::End();
    }
};
AssetLibraryWindow assetLibraryWindowWindow;


class HierarchyWindow : public EditorWindow
{
    struct TreeNode
    {
        World::Entity               entity;
        String                      name;
        TreeNode* parent;
        std::vector<TreeNode*>      childs;
        uint                        indexInParent;  // Maintaining this allows us to implement linear traversal more easily
    };

    TreeNode root;
    std::vector<TreeNode> nodes;

    int componentFilterIndex = 0;
    ImGuiSelectionBasicStorage selection;

    char filterName[256] = "";
    bool showUnname = false;

    void TreeNodeSetOpen(TreeNode* node, bool open)
    {
        ImGui::GetStateStorage()->SetBool((ImGuiID)node->entity.id, open);
    }

    bool TreeNodeGetOpen(TreeNode* node)
    {
        return ImGui::GetStateStorage()->GetBool((ImGuiID)node->entity.id);
    }

    int TreeCloseAndUnselectChildNodes(TreeNode* node, ImGuiSelectionBasicStorage* selection, int depth = 0)
    {
        // Recursive close (the test for depth == 0 is because we call this on a node that was just closed!)
        int unselected_count = selection->Contains(node->entity.ToUInt()) ? 1 : 0;
        if (depth == 0 || TreeNodeGetOpen(node))
        {
            for (TreeNode* child : node->childs)
                unselected_count += TreeCloseAndUnselectChildNodes(child, selection, depth + 1);
            TreeNodeSetOpen(node, false);
        }

        // Select root node if any of its child was selected, otherwise unselect
        selection->SetItemSelected(node->entity.ToUInt(), (depth == 0 && unselected_count > 0));
        return unselected_count;
    }

    void DrawNode(TreeNode* node, ImGuiSelectionBasicStorage* selection)
    {
        ImGuiTreeNodeFlags tree_node_flags = ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick;
        tree_node_flags |= ImGuiTreeNodeFlags_NavLeftJumpsBackHere; // Enable pressing left to jump to parent
        if (node->childs.size() == 0)
            tree_node_flags |= ImGuiTreeNodeFlags_Leaf;
        if (selection->Contains(node->entity.ToUInt()))
            tree_node_flags |= ImGuiTreeNodeFlags_Selected;
        if (node == &root)
            tree_node_flags |= ImGuiTreeNodeFlags_DefaultOpen;

        bool usingFilter = strlen(filterName) > 0;
        bool filtered = true;
        if (usingFilter)
        {
            filtered = node->name.ToLower().find(filterName) != std::string::npos;
        }
        //else
        {
            // Using SetNextItemStorageID() to specify storage id, so we can easily peek into
            // the storage holding open/close stage, using our TreeNodeGetOpen/TreeNodeSetOpen() functions.
            ImGui::SetNextItemSelectionUserData((ImGuiSelectionUserData)(intptr_t)node);
            ImGui::SetNextItemStorageID(node->entity.ToUInt());
            bool isOpen = false;
            if (filtered)
                isOpen = ImGui::TreeNodeEx((void*)(intptr_t)node->entity.ToUInt(), tree_node_flags, "%s", node->name.c_str());
            if (isOpen || (usingFilter && node->childs.size() > 0))
            {
                ImGui::Indent(10);
                for (TreeNode* child : node->childs)
                    DrawNode(child, selection);
                if (isOpen && filtered)
                    ImGui::TreePop();
                ImGui::Unindent(10);
            }
            else if (ImGui::IsItemToggledOpen())
            {
                TreeCloseAndUnselectChildNodes(node, selection);
            }
        }
    }

    void TreeSetAllInOpenNodes(TreeNode* node, ImGuiSelectionBasicStorage* selection, bool selected)
    {
        if (node->parent != NULL) // Root node isn't visible nor selectable in our scheme
            selection->SetItemSelected(node->entity.ToUInt(), selected);
        if (node->parent == NULL || TreeNodeGetOpen(node))
            for (TreeNode* child : node->childs)
                TreeSetAllInOpenNodes(child, selection, selected);
    }

    TreeNode* TreeGetNextNodeInVisibleOrder(TreeNode* curr_node, TreeNode* last_node)
    {
        // Reached last node
        if (curr_node == last_node)
            return NULL;

        // Recurse into childs. Query storage to tell if the node is open.
        if (curr_node->childs.size() > 0 && TreeNodeGetOpen(curr_node))
            return curr_node->childs[0];

        // Next sibling, then into our own parent
        while (curr_node->parent != NULL)
        {
            if (curr_node->indexInParent + 1 < curr_node->parent->childs.size())
                return curr_node->parent->childs[curr_node->indexInParent + 1];
            curr_node = curr_node->parent;
        }
        return NULL;
    }

    // Apply multi-selection requests
    void ApplySelectionRequests(ImGuiMultiSelectIO* ms_io, TreeNode* tree, ImGuiSelectionBasicStorage* selection)
    {
        for (ImGuiSelectionRequest& req : ms_io->Requests)
        {
            if (req.Type == ImGuiSelectionRequestType_SetAll)
            {
                if (req.Selected)
                    TreeSetAllInOpenNodes(tree, selection, req.Selected);
                else
                    selection->Clear();
            }
            else if (req.Type == ImGuiSelectionRequestType_SetRange)
            {
                TreeNode* first_node = (TreeNode*)(intptr_t)req.RangeFirstItem;
                TreeNode* last_node = (TreeNode*)(intptr_t)req.RangeLastItem;
                for (TreeNode* node = first_node; node != NULL; node = TreeGetNextNodeInVisibleOrder(node, last_node))
                    selection->SetItemSelected(node->entity.ToUInt(), req.Selected);
            }
        }
    }

public:
    uint seenStructureVersion = ~0u;

    HierarchyWindow() : EditorWindow("Hierarchy") {}
    void Update() override final
    {
        ZoneScoped;

        if (editorState.dirtyHierarchy || world.structureVersion != seenStructureVersion)
        {
            nodes.clear();

            root.entity = entityInvalid;
            root.name = "world";
            root.parent = NULL;
            root.childs.clear();
            root.indexInParent = 0;

            Components::Mask mask = Components::Entity::mask;
            if (knownComponents.size() > 0)
                mask = knownComponents[componentFilterIndex].mask;
            // Transient entities are listed only when they have a name: the editor camera does (its
            // FollowCamera is edited from here), the terrain quadtree nodes -- thousands of them,
            // rebuilt by the streaming every frame -- do not.
            World::EntityList result = world.Query(mask, 0, true);

            for (uint i = 0; i < result.size(); i++)
            {
                if ((result[i].Get<Components::State>().flags & Components::State::Flags::transient)
                    && !result[i].Has<Components::Name>())
                    continue;
                TreeNode newNode;
                newNode.entity = { result[i].Get<Components::Entity>() };
                bool hasName = result[i].Has<Components::Name>();
                // Display name only: the ImGui ID comes from the entity (DrawNode), so duplicate names don't clash.
                newNode.name = hasName ? result[i].Get<Components::Name>().name : "un-name";
                newNode.parent = &root;
                if (showUnname || hasName)
                    nodes.push_back(newNode);
            }

            for (uint i = 0; i < nodes.size(); i++)
            {
                TreeNode& node = nodes[i];

                // Use the node's OWN entity, not result[i]: nodes is filtered (unnamed entities
                // are skipped when !showUnname), so result[i] can be a different entity than node.
                World::Entity nodeEnt = node.entity;
                bool hasParent = nodeEnt.Has<Components::Parent>();
                if (!hasParent)
                {
                    node.parent = &root;
                }
                else
                {
                    auto& pent = nodeEnt.Get<Components::Parent>().entity;
                    if (!pent.IsValid())// || !World::Entity(pent.Get().index).Has<Components::Instance>())
                    {
                        node.parent = &root;
                    }
                    else
                    {
                        World::Entity parent = { pent.Get() };
                        for (uint j = 0; j < nodes.size(); j++)
                        {
                            TreeNode& nodeParent = nodes[j];
                            if (nodeParent.entity == parent)
                            {
                                node.parent = &nodeParent;
                            }
                        }
                    }
                }

                node.indexInParent = (uint)node.parent->childs.size();
                node.parent->childs.push_back(&node);
            }
            editorState.dirtyHierarchy = false;
            seenStructureVersion = world.structureVersion;
        }

        if (!ImGui::Begin("HierarchyWindow", &isOpen, ImGuiWindowFlags_None))
        {
            ImGui::End();
            return;
        }
        editorState.dirtyHierarchy |= ImGui::Combo("##Filter", &componentFilterIndex, [](void* data, int n) { return (*(std::vector<ComponentInfo>*)data)[n].name.c_str(); }, (void*)&knownComponents, (int)knownComponents.size());
        ImGui::SameLine();
        if (ImGui::Button("new Entity"))
        {
            World::Entity ent;
            ent.Make(knownComponents[componentFilterIndex].mask);
            editorState.dirtyHierarchy |= true;
        }

        ImGui::InputText("filter", filterName, 256);
        ImGui::Checkbox("show un-names", &showUnname);

        {
            //ImGuiSelectionBasicStorage previousSelection = selection;
            if (editorState.selectedObject == entityInvalid)
                selection.Clear();

            void* it = NULL;
            ImGuiID id = 0;
            selection.GetNextSelectedItem(&it, &id);
            if (id != editorState.selectedObject.ToUInt())
            {
                selection.Clear();
            }

            // The tree's left gutter is pure style: the theme sets FramePadding.x to 20 (Moonlight,
            // SetupImGuiStyle in Renderer.h), and a tree node reserves FontSize + 2*FramePadding.x
            // before its label for the collapsing arrow (TreeNodeBehavior) -- ~54px of empty space
            // on EVERY row, on top of the 20px the FrameStyle child uses as its own padding. Both
            // read from FramePadding.x, so one push shrinks them together, down to the arrow itself.
            // Kept local to the tree: the 20px is what gives the filter/combo widgets above their
            // pill shape, and those are drawn outside this scope.
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(2.0f, ImGui::GetStyle().FramePadding.y));
            if (root.childs.size() > 0 && ImGui::BeginChild("##Tree", ImVec2(-FLT_MIN, -FLT_MIN), ImGuiChildFlags_FrameStyle))
            {
                ImGuiMultiSelectFlags ms_flags = ImGuiMultiSelectFlags_ClearOnEscape | ImGuiMultiSelectFlags_BoxSelect2d;
                ImGuiMultiSelectIO* ms_io = ImGui::BeginMultiSelect(ms_flags, selection.Size, -1);
                ApplySelectionRequests(ms_io, &root, &selection);
                DrawNode(&root, &selection);
                ms_io = ImGui::EndMultiSelect();
                ApplySelectionRequests(ms_io, &root, &selection);

                void* it = NULL;
                ImGuiID id = 0;
                selection.GetNextSelectedItem(&it, &id);
                if (id != 0)
                {
                    editorState.selectedObject.FromUInt(id);
                }

                ImGui::EndChild();
            }
            ImGui::PopStyleVar();
        }

        //always add selected object to selection storage
        if (editorState.selectedObject != entityInvalid)
            selection.SetItemSelected(editorState.selectedObject.ToUInt(), true);

        if ((ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Delete)) || ios.keys.pressed[VK_DELETE])
        {
            void* it = NULL;
            ImGuiID id = 0;
            selection.GetNextSelectedItem(&it, &id);
            while (id != 0)
            {
                editorState.selectedObject.FromUInt(id);
                editorState.selectedObject.Release();
                editorState.selectedObject = entityInvalid;
                if (!selection.GetNextSelectedItem(&it, &id))
                    break;
            }
            editorState.dirtyHierarchy = true;
        }

        ImGui::End();
    }
};
HierarchyWindow hierarchyWindow;

class GPUResourcesWindow : public EditorWindow
{
    //bool openDemo;
public:
    GPUResourcesWindow() : EditorWindow("GPUResources") {}
private:
    // Preview resource used to hold a single Z slice of a 3D texture for ImGui display
    Resource slicePreviewResource;
    uint slicePreviewWidth = 0;
    uint slicePreviewHeight = 0;
    DXGI_FORMAT slicePreviewFormat = DXGI_FORMAT_UNKNOWN;

    // Ensure preview texture exists and matches dimensions/format
    void EnsureSlicePreview(uint width, uint height, DXGI_FORMAT format)
    {
        if (slicePreviewResource.GetResource() == nullptr ||
            slicePreviewWidth != width ||
            slicePreviewHeight != height ||
            slicePreviewFormat != format)
        {
            slicePreviewResource.Release(false);
            slicePreviewWidth = width;
            slicePreviewHeight = height;
            slicePreviewFormat = format;
            // create single-mip 2D texture sized to target mip level
            slicePreviewResource.CreateTexture(uint3(width, height, 1), format, false, "SlicePreview");
        }
    }

    // Copy a single Z slice (at given mip) from a 3D texture into the slicePreviewResource (which is a 2D texture).
    // Synchronous helper using the copy queue; waits for completion before returning.
    void Copy3DSliceToPreview(ID3D12Resource* srcResource, const D3D12_RESOURCE_DESC& srcDesc, int mip, int slice)
    {
        if (srcResource == nullptr)
            return;

        // compute mip dimensions
        uint mipW = max(1u, (uint)(srcDesc.Width >> mip));
        uint mipH = max(1u, srcDesc.Height >> mip);

        // ensure preview resource matches
        EnsureSlicePreview(mipW, mipH, srcDesc.Format);
        ID3D12Resource* dstResource = slicePreviewResource.GetResource();
        if (dstResource == nullptr)
            return;

        HRESULT hr = S_OK;

        // Create temporary command allocator + list on COPY queue
        ID3D12CommandAllocator* alloc = nullptr;
        ID3D12GraphicsCommandList* cmd = nullptr;
        hr = gpu.device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_COPY, IID_PPV_ARGS(&alloc));
        if (FAILED(hr)) { GPU::PrintDeviceRemovedReason(hr); return; }
        hr = gpu.device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_COPY, alloc, nullptr, IID_PPV_ARGS(&cmd));
        if (FAILED(hr)) { GPU::PrintDeviceRemovedReason(hr); alloc->Release(); return; }

        // Transition src -> COPY_SOURCE and dst -> COPY_DEST
        {
            D3D12_RESOURCE_BARRIER barriers[2] = {};
            barriers[0].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            barriers[0].Transition.pResource = srcResource;
            barriers[0].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            barriers[0].Transition.StateBefore = D3D12_RESOURCE_STATE_COMMON;
            barriers[0].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;

            barriers[1].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            barriers[1].Transition.pResource = dstResource;
            barriers[1].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            barriers[1].Transition.StateBefore = D3D12_RESOURCE_STATE_COMMON;
            barriers[1].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;

            //cmd->ResourceBarrier(2, barriers);
        }

        // Setup copy locations
        D3D12_TEXTURE_COPY_LOCATION srcLoc = {};
        srcLoc.pResource = srcResource;
        // For 3D textures the subresource index for a given mip is just the mip index
        srcLoc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        srcLoc.SubresourceIndex = mip; // arraySlice = 0, planeSlice = 0

        D3D12_TEXTURE_COPY_LOCATION dstLoc = {};
        dstLoc.pResource = dstResource;
        dstLoc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        dstLoc.SubresourceIndex = 0; // first (and only) subresource in preview texture

        // Define source box to select single Z slice: front = slice, back = slice+1
        D3D12_BOX srcBox = {};
        srcBox.left = 0;
        srcBox.top = 0;
        srcBox.right = mipW;
        srcBox.bottom = mipH;
        srcBox.front = slice;
        srcBox.back = slice + 1;

        // Perform copy
        cmd->CopyTextureRegion(&dstLoc, 0, 0, 0, &srcLoc, &srcBox);

        // Transition resources back to COMMON
        {
            D3D12_RESOURCE_BARRIER barriers[2] = {};
            barriers[0].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            barriers[0].Transition.pResource = srcResource;
            barriers[0].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            barriers[0].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
            barriers[0].Transition.StateAfter = D3D12_RESOURCE_STATE_COMMON;

            barriers[1].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            barriers[1].Transition.pResource = dstResource;
            barriers[1].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            barriers[1].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
            barriers[1].Transition.StateAfter = D3D12_RESOURCE_STATE_COMMON;

            cmd->ResourceBarrier(2, barriers);
        }

        hr = cmd->Close();
        if (FAILED(hr))
        {
            GPU::PrintDeviceRemovedReason(hr);
            cmd->Release();
            alloc->Release();
            return;
        }

        gpu.ExecuteImmediate(cmd, gpu.copyQueue);

        // cleanup
        cmd->Release();
        alloc->Release();
    }

public:
    void Update() override final
    {
        ZoneScoped;

        if (!ImGui::Begin("GPUResources", &isOpen, ImGuiWindowFlags_None))
        {
            ImGui::End();
            return;
        }

        if (ImGui::BeginTabBar("##GPUResourcesTabs"))
        {
            if (ImGui::BeginTabItem("Resources"))
            {
                DrawResourcesTab();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Upload Pool"))
            {
                DrawUploadPoolStats();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }

        ImGui::End();
    }

    void DrawResourcesTab()
    {
        const char* names[] = { "Resources", "Content" };
        static ResourceInfo selectedResource = {};
        static int mip = 0;
        static int slice = 0;
        bool selected;

        ImGuiStyle& style = ImGui::GetStyle();
        ImGui::BeginGroup();
        const ImGuiWindowFlags child_flags = ImGuiWindowFlags_MenuBar;
        ImGuiID child_id = ImGui::GetID((void*)(intptr_t)0);
        const bool child_is_visible = ImGui::BeginChild(child_id, ImVec2(300, ImGui::GetContentRegionAvail().y), ImGuiChildFlags_Borders, child_flags);
        {
            const std::lock_guard<std::mutex> lock(Resource::lock);

            auto resBytes = [](const ResourceInfo& r) -> UINT64
                {
                    return r.allocation ? r.allocation->GetSize() : 0;
                };

            // Tally VRAM per category for the headers and the grand total.
            UINT64 catTotal[(int)ResourceCategory::Count] = {};
            UINT64 grandTotal = 0;
            for (int i = 0; i < Resource::allResources.size(); i++)
            {
                UINT64 b = resBytes(Resource::allResources[i]);
                catTotal[(int)Resource::allResources[i].category] += b;
                grandTotal += b;
            }

            const double toMB = 1.0 / (1024.0 * 1024.0);
            ImGui::Text("Tracked VRAM: %.1f MB", grandTotal * toMB);
            ImGui::Separator();

            for (int c = 0; c < (int)ResourceCategory::Count; c++)
            {
                if (catTotal[c] == 0)
                {
                    // still skip if there genuinely are no resources in this category
                    bool any = false;
                    for (int i = 0; i < Resource::allResources.size(); i++)
                        if ((int)Resource::allResources[i].category == c) { any = true; break; }
                    if (!any)
                        continue;
                }

                char header[160];
                snprintf(header, sizeof(header), "%s  -  %.1f MB###cat%d",
                    ResourceCategoryName((ResourceCategory)c), catTotal[c] * toMB, c);

                if (ImGui::TreeNode(header))
                {
                    for (int i = 0; i < Resource::allResources.size(); i++)
                    {
                        if ((int)Resource::allResources[i].category != c)
                            continue;

                        ImGui::PushID(i);
                        const char* dispName = Resource::allResources[i].name.empty() ? "(unnamed)" : Resource::allResources[i].name.c_str();
                        selected = selectedResource.allocation != nullptr && selectedResource.allocation == Resource::allResources[i].allocation;
                        if (selected)
                        {
                            ImGui::TextColored(ImVec4(1, 1, 0, 1), "%s", dispName);
                        }
                        else
                        {
                            ImGui::Selectable(dispName, &selected);
                            if (selected)
                                selectedResource = Resource::allResources[i];
                        }
                        ImGui::SameLine();
                        ImGui::TextDisabled("%.2f MB", resBytes(Resource::allResources[i]) * toMB);
                        ImGui::PopID();
                    }
                    ImGui::TreePop();
                }
            }

            // the selection is a registry entry, drop it once that allocation has been released
            bool alive = false;
            for (auto& info : Resource::allResources)
                alive |= info.allocation == selectedResource.allocation;
            if (!alive)
                selectedResource = {};
        }
        ID3D12Resource* selectedRes = selectedResource.allocation ? selectedResource.allocation->GetResource() : nullptr;
        ImGui::EndChild();
        ImGui::EndGroup();

        ImGui::SameLine();

        ImGui::BeginGroup();
        child_id = ImGui::GetID((void*)(intptr_t)1);
        ImGui::BeginChild(child_id, ImGui::GetContentRegionAvail(), ImGuiChildFlags_Borders, child_flags);
        if (selectedRes != nullptr)
        {
            ImGuiIO& io = ImGui::GetIO();
            auto desc = selectedRes->GetDesc();

            if (desc.Dimension == D3D12_RESOURCE_DIMENSION_BUFFER)
            {
                // Buffers have no image preview; show allocation info instead of
                // trying to build a (mip-based) texture view, which used to crash.
                UINT64 sizeBytes = selectedResource.allocation ? selectedResource.allocation->GetSize() : (UINT64)desc.Width;
                ImGui::Text("Buffer");
                ImGui::Text("Category: %s", ResourceCategoryName(selectedResource.category));
                ImGui::Text("Size: %.3f MB  (%llu bytes)", sizeBytes / (1024.0 * 1024.0), (unsigned long long)sizeBytes);
                uint stride = selectedResource.stride;
                if (stride > 0)
                {
                    ImGui::Text("Stride: %u bytes", stride);
                    ImGui::Text("Elements: %llu", (unsigned long long)(desc.Width / stride));
                }
            }
            else
            {
                float textureW = (float)desc.Width;
                float textureH = (float)desc.Height;
                float ratio = textureH > 0 ? textureW / textureH : 1.0f;
                ImVec2 img_sz = ImGui::GetContentRegionAvail();
                img_sz.y = img_sz.x / ratio;

                // mip/slice persist across selections, clamp to the current resource.
                if (mip < 0) mip = 0;
                if (mip > (int)desc.MipLevels - 1) mip = (int)desc.MipLevels - 1;
                if (slice < 0) slice = 0;
                if (slice > (int)desc.DepthOrArraySize - 1) slice = (int)desc.DepthOrArraySize - 1;

                ImGui::Text("%.0fx%.0f", textureW, textureH);
                if (desc.MipLevels > 1)
                {
                    ImGui::SameLine();
                    ImGui::SliderInt("mip", &mip, 0, desc.MipLevels - 1);
                }
                if (desc.DepthOrArraySize > 1)
                {
                    ImGui::SameLine();
                    ImGui::SliderInt("slice", &slice, 0, desc.DepthOrArraySize - 1);
                }

                // Simple display controls: isolate colour channels via the image tint.
                static bool showR = true, showG = true, showB = true;
                ImGui::TextUnformatted("Channels:");
                ImGui::SameLine(); ImGui::Checkbox("R", &showR);
                ImGui::SameLine(); ImGui::Checkbox("G", &showG);
                ImGui::SameLine(); ImGui::Checkbox("B", &showB);

                // Create texture view
                D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc;
                ZeroMemory(&srvDesc, sizeof(srvDesc));

                srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
                srvDesc.Format = desc.Format;

                if (desc.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE3D)
                {
                    // Copy requested slice into a 2D preview texture and create a 2D SRV from it for ImGui
                    // perform copy (synchronous)
                    Copy3DSliceToPreview(selectedRes, desc, mip, slice);

                    // Create SRV for preview 2D resource
                    ID3D12Resource* viewRes = slicePreviewResource.GetResource();
                    if (viewRes)
                    {
                        D3D12_RESOURCE_DESC vdesc = viewRes->GetDesc();
                        srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
                        srvDesc.Texture2D.MostDetailedMip = 0;
                        srvDesc.Texture2D.MipLevels = 1;
                        srvDesc.Texture2D.PlaneSlice = 0;
                        srvDesc.Texture2D.ResourceMinLODClamp = 0.0f;

                        gpu.device->CreateShaderResourceView(viewRes, &srvDesc, ui.imgCPUHandle);
                    }
                }
                else // TEXTURE2D / TEXTURE1D
                {
                    if (srvDesc.Format == DXGI_FORMAT_D32_FLOAT) srvDesc.Format = DXGI_FORMAT_R32_FLOAT;
                    srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
                    srvDesc.Texture2D.MostDetailedMip = mip;
                    srvDesc.Texture2D.MipLevels = -1;
                    srvDesc.Texture2D.PlaneSlice = 0;
                    srvDesc.Texture2D.ResourceMinLODClamp = 0;
                    gpu.device->CreateShaderResourceView(selectedRes, &srvDesc, ui.imgCPUHandle);
                }

                ImTextureID my_tex_id = ui.imgGPUHandle.ptr;

                ImVec2 pos = ImGui::GetCursorScreenPos();
                ImVec2 uv_min = ImVec2(0.0f, 0.0f);                 // Top-left
                ImVec2 uv_max = ImVec2(1.0f, 1.0f);                 // Lower-right
                ImVec4 tint_col = ImVec4(showR ? 1.0f : 0.0f, showG ? 1.0f : 0.0f, showB ? 1.0f : 0.0f, 1.0f);
                ImVec4 border_col = ImGui::GetStyleColorVec4(ImGuiCol_Border);
                child_id = ImGui::GetID((void*)(intptr_t)2);
                ImGui::Image(my_tex_id, img_sz, uv_min, uv_max, tint_col, border_col);
                if (ImGui::BeginItemTooltip())
                {
                    ImVec2 imgPos = ImVec2(pos.x, pos.y);

                    float region_sz = 16.0f;
                    float region_x = io.MousePos.x - pos.x - region_sz * 0.5f;
                    float region_y = io.MousePos.y - pos.y - region_sz * 0.5f;
                    float zoom = 16.0f;
                    if (region_x < 0.0f) { region_x = 0.0f; }
                    else if (region_x > img_sz.x - region_sz) { region_x = img_sz.x - region_sz; }
                    if (region_y < 0.0f) { region_y = 0.0f; }
                    else if (region_y > img_sz.y - region_sz) { region_y = img_sz.y - region_sz; }
                    ImGui::Text("Min: (%.2f, %.2f)", region_x, region_y);
                    ImGui::Text("Max: (%.2f, %.2f)", region_x + region_sz, region_y + region_sz);
                    ImVec2 uv0 = ImVec2((region_x) / img_sz.x, (region_y) / img_sz.y);
                    ImVec2 uv1 = ImVec2((region_x + region_sz) / img_sz.x, (region_y + region_sz) / img_sz.y);
                    ImGui::Image(my_tex_id, ImVec2(region_sz * zoom, region_sz * zoom), uv0, uv1, tint_col, border_col);
                    ImGui::EndTooltip();
                }
            }
        }
        ImGui::EndChild();
        ImGui::EndGroup();
    }

    // Stats for the reusable upload-buffer pool (see UploadBufferPool in GPU.h): per power-of-two
    // bucket, how many buffers are sitting free vs. in-flight (recorded but not yet recycled), and
    // the VRAM the pool is holding onto.
    void DrawUploadPoolStats()
    {
        UploadBufferPool* pool = &gpu.uploadBufferPool;

        const double toMB = 1.0 / (1024.0 * 1024.0);

        // Snapshot counts under the pool lock so we don't read the vectors while a loading thread
        // mutates them.
        uint freeCount[UploadBufferPool::NUM_BUCKETS] = {};
        uint pendingCount[UploadBufferPool::NUM_BUCKETS] = {};
        uint pendingTotal = 0;
        {
            const std::lock_guard<std::mutex> lock(pool->poolLock);
            for (uint b = 0; b < UploadBufferPool::NUM_BUCKETS; b++)
                freeCount[b] = (uint)pool->freeLists[b].size();
            for (auto& p : pool->pending)
            {
                if (p.buf.bucket >= 0)
                    pendingCount[p.buf.bucket]++;
                pendingTotal++;
            }
        }

        UINT64 totalBytes = 0;
        uint totalBuffers = 0;
        for (uint b = 0; b < UploadBufferPool::NUM_BUCKETS; b++)
        {
            UINT64 cap = 1ull << (UploadBufferPool::MIN_SHIFT + b);
            totalBytes += cap * (freeCount[b] + pendingCount[b]);
            totalBuffers += freeCount[b] + pendingCount[b];
        }

        ImGui::Text("Pooled VRAM: %.2f MB    Buffers: %u    In-flight: %u",
            totalBytes * toMB, totalBuffers, pendingTotal);
        ImGui::Separator();

        if (ImGui::BeginTable("uploadPoolTable", 5,
            ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_HighlightHoveredColumn))
        {
            ImGui::TableSetupColumn("Bucket");
            ImGui::TableSetupColumn("Free");
            ImGui::TableSetupColumn("In-flight");
            ImGui::TableSetupColumn("Total");
            ImGui::TableSetupColumn("VRAM");
            ImGui::TableHeadersRow();

            for (uint b = 0; b < UploadBufferPool::NUM_BUCKETS; b++)
            {
                UINT64 cap = 1ull << (UploadBufferPool::MIN_SHIFT + b);
                uint total = freeCount[b] + pendingCount[b];

                ImGui::TableNextRow();
                uint col = 0;
                ImGui::TableSetColumnIndex(col++);
                if (cap < (1u << 20))
                    ImGui::Text("%llu KB", (unsigned long long)(cap >> 10));
                else
                    ImGui::Text("%llu MB", (unsigned long long)(cap >> 20));
                ImGui::TableSetColumnIndex(col++);
                ImGui::Text("%u", freeCount[b]);
                ImGui::TableSetColumnIndex(col++);
                ImGui::Text("%u", pendingCount[b]);
                ImGui::TableSetColumnIndex(col++);
                ImGui::Text("%u", total);
                ImGui::TableSetColumnIndex(col++);
                ImGui::Text("%.2f MB", cap * total * toMB);
            }
            ImGui::EndTable();
        }
    }
};
GPUResourcesWindow gpuResourcesWindow;



#include "Shaders/structs.hlsl"
// Single window combining frame/debug options with post-process tuning.
// Rarely-touched parameters live under "Advanced" tree nodes so the common
// controls stay front and center.
class RenderingWindow : public EditorWindow
{
public:
    RenderingWindow() : EditorWindow("Rendering") { isOpen = true; }
    void Update() override final
    {
        ZoneScoped;
        if (!ImGui::Begin("Rendering", &isOpen, ImGuiWindowFlags_None))
        {
            ImGui::End();
            return;
        }

        RenderSettings& rt = renderSettings;

        if (ImGui::CollapsingHeader("Debug View"))
        {
            int debugModeIndex = (int)options.debugMode;
            const char* items[] = { "none", "ray", "boundingSphere" };
            ImGui::Combo("debugMode", &debugModeIndex, items, IM_ARRAYSIZE(items));
            ImGui::SetItemTooltip("Overlay debug geometry (rays / bounding spheres).");
            options.debugMode = (Options::DebugMode)debugModeIndex;

            int debugDrawIndex = (int)options.debugDraw;
            const char* itemsDraw[] = { "none", "albedo", "normals", "clusters", "triangles", "lighting", "GIprobes", "GIBounces", "GIAlbedo", "GINormals", "overdraw", "hazeMap", "motionVectors", "responsivityMask" };
            ImGui::Combo("debugDraw", &debugDrawIndex, itemsDraw, IM_ARRAYSIZE(itemsDraw));
            ImGui::SetItemTooltip("Replace the final image with a debug buffer visualization.");
            options.debugDraw = (Options::DebugDraw)debugDrawIndex;
            if (options.debugDraw == Options::DebugDraw::hazeMap)
            {
                ImGui::SliderInt("haze layer", &options.debugHazeLayer, 1, HLSL::HazeLayerCount - 1);
                ImGui::SetItemTooltip("Haze layer whose map is shown. Magenta: that layer has no maps (no HazeLayer component with this index).");
            }

            ImGui::Checkbox("stopFrustumUpdate", &options.stopFrustumUpdate);
            ImGui::SetItemTooltip("Freeze the culling frustum to inspect culling from a fixed viewpoint.");
            ImGui::Checkbox("stopBufferUpload", &options.stopBufferUpload);
            ImGui::SetItemTooltip("Stop uploading buffers to the GPU (freeze scene data).");
            ImGui::Checkbox("stepMotion", &options.stepMotion);
            ImGui::SetItemTooltip("Advance motion one frame at a time.");
            ImGui::Checkbox("shaderHotReload", &options.shaderReload);
            ImGui::SetItemTooltip("Reload shaders from disk when they change.");
            ImGui::Checkbox("enableStructuredCommandBuffersReadback", &options.enableStructuredCommandBuffersReadback);
            ImGui::SetItemTooltip("Read back structured command buffers from the GPU for inspection.");
            ImGui::Checkbox("drawPhysicsShapes", &options.drawPhysicsShapes);
            ImGui::SetItemTooltip("Wireframe every physics collider, coloured by motion type (static / kinematic / dynamic).\nThe SELECTED entity's collider is drawn even when this is off -- except an RC car's,\nwhich shows its suspension geometry instead (the RC Setup views' lines).");
            ImGui::Checkbox("drawPhysicsConstraints", &options.drawPhysicsConstraints);
            ImGui::SetItemTooltip("Draw every physics constraint: anchors, axes, limits, and a yellow line joining the two bodies.\nWorld-anchored constraints show a yellow marker at the pinned point instead.\nConstraints touching the SELECTED entity are drawn even when this is off, whether it owns the Constraint or is its target.");
            ImGui::TextDisabled("Chase camera: the FollowCamera component on \"Camera\" in the hierarchy.");
        }

        if (ImGui::CollapsingHeader("Geometry", ImGuiTreeNodeFlags_DefaultOpen))
        {
            ImGui::Checkbox("frontToBackSort", &options.frontToBackSort);
            ImGui::SetItemTooltip("Sort instances front-to-back to reduce overdraw.");
            ImGui::BeginDisabled(!options.frontToBackSort);
            ImGui::SliderFloat("sortMaxDistance", &options.sortMaxDistance, 1.0f, 100000.0f, "%.1f", ImGuiSliderFlags_Logarithmic);
            ImGui::SetItemTooltip("Max distance considered when sorting instances.");
            ImGui::EndDisabled();
            ImGui::SliderFloat("lodDistanceMultiplier", &options.lodDistanceMultiplier, 0.001f, 1.0f, "%.3f", ImGuiSliderFlags_Logarithmic);
            ImGui::SetItemTooltip("Scales how fast meshes drop to coarser LODs with distance (higher = coarser sooner).");
            ImGui::SliderFloat("distanceCullingValue", &options.distanceCullingValue, 1.0f, 16.0f, "%.1f");
            ImGui::SetItemTooltip("Cull instances whose distance-based LOD exceeds this value (lower = cull closer to the camera).");
            ImGui::SliderFloat("distanceCullingValueRT", &options.distanceCullingValueRT, 1.0f, 16.0f, "%.1f");
            ImGui::SetItemTooltip("Same threshold for the raytracing scene: culled instances stay in the TLAS but point at a null BLAS.");
        }

        if (ImGui::CollapsingHeader("Ray Tracing", ImGuiTreeNodeFlags_DefaultOpen))
        {
            ImGui::SliderInt("frameFilter", (int*)&rt.maxFrameFilteringCount, 1, 512, "%d", ImGuiSliderFlags_Logarithmic);
            ImGui::SliderFloat("spacialRadius", &rt.spacialRadius, 0, 128);
            ImGui::SliderInt("spacialSamples", (int*)&rt.spacialSampleCount, 0, 64);
            ImGui::SliderFloat("specularHitTRayRoughness", &rt.specularHitTRayRoughnessMax, 0, 1);
            ImGui::SetItemTooltip("DLSS-RR specular hitT guide: trace an extra specular ray on primary surfaces rougher than 0 and below this roughness when the path picked the diffuse lobe. 0 = never (cheapest, blurrier reflections under motion).");
            {
                bool opaque = rt.specularHitTRayOpaque != 0;
                if (ImGui::Checkbox("specularHitTRayOpaque", &opaque))
                    rt.specularHitTRayOpaque = opaque ? 1u : 0u;
                ImGui::SetItemTooltip("Force that guide ray opaque: skips the alpha-test any-hit, cutouts count as solid.");
            }
            ImGui::Checkbox("responsivityMask", &rt.responsivityMask);
            ImGui::SetItemTooltip("DLSS-RR responsivity mask on pixels shadowed by a moving object (stops moving shadows fading and trailing).\nOnly RR Preset F reads it.");
            ImGui::BeginDisabled(!rt.responsivityMask);
            ImGui::Checkbox("responsivityFull", &rt.responsivityFull);
            ImGui::SetItemTooltip("Debug: the mask covers every pixel (DLSS-RR more responsive everywhere).");
            ImGui::SliderFloat("responsivityStrength", &rt.responsivityStrength, -2.0f, 8.0f, "%.2f");
            ImGui::SetItemTooltip("Value written in the mask (R16F: no hard cap). [-1,1] is NVIDIA's nominal range: > 0 more responsive (less ghosting, more noise), < 0 more stable. Beyond 1 is stronger but may corrupt the image. Ctrl+click to type any value.");
            ImGui::SliderFloat("responsivityDecay", &rt.responsivityDecay, 0.0f, 0.99f);
            ImGui::SetItemTooltip("Share of last frame's mask kept each frame (reprojected): keeps the mask on the trail the moving shadow leaves. 0 = this frame's shadow only.");
            ImGui::SliderInt("responsivityRadius", (int*)&rt.responsivityRadius, 0, 8);
            ImGui::SetItemTooltip("Soft dilation of the shadow mask, in render pixels.");
            ImGui::EndDisabled();

            if (ImGui::TreeNode("Advanced##rt"))
            {
                ImGui::SliderFloat("randBias", &rt.reservoirRandBias, -1, 1);
                ImGui::SliderFloat("spacialRandBias", &rt.reservoirSpacialRandBias, 0, 1);
                ImGui::SliderFloat("SHARCSceneScale", &rt.SHARCSceneScale, 1, 64, "%f", ImGuiSliderFlags_Logarithmic);
                ImGui::SliderFloat("SHARCRadianceScale", &rt.SHARCRadianceScale, 1, 100000, "%.0f", ImGuiSliderFlags_Logarithmic);
                ImGui::SliderFloat("SHARCRoughnessThreshold", &rt.SHARCRoughnessThreshold, 0, 1);
                ImGui::SliderInt("SHARCSamplesPerPixel", (int*)&rt.SHARCSamplesPerPixel, 1, 8);
                ImGui::SliderInt("SHARCAccumulationFrameNum", (int*)&rt.SHARCAccumulationFrameNum, 1, 512, "%d", ImGuiSliderFlags_Logarithmic);
                ImGui::TreePop();
            }
        }

        if (ImGui::CollapsingHeader("Upscaling", ImGuiTreeNodeFlags_DefaultOpen))
        {
            RenderSettings& settings = renderSettings;

            // Axis 1: technique. dlss = Super Resolution, dlssd = Ray Reconstruction (separate NGX
            // features, not models of one another). Switching here recreates the feature in Render().
            const char* modes[] = { "none", "taa", "dlss", "dlssd" };
            ImGui::Combo("technique", (int*)&settings.upscaling, modes, 4);

            const bool dlssActive = (settings.upscaling == HLSL::Upscaling::dlss || settings.upscaling == HLSL::Upscaling::dlssd);
            if (dlssActive)
            {
                // Axis 2: quality. Shared by SR and RR; drives the internal render resolution, so a
                // change triggers a deferred view rebuild (Renderer::ApplyPendingQualityChange).
                static const char* qualityNames[] = { "Ultra Performance", "Performance", "Balanced", "Quality", "Ultra Quality", "DLAA" };
                static const NVSDK_NGX_PerfQuality_Value qualityValues[] = {
                    NVSDK_NGX_PerfQuality_Value_UltraPerformance,
                    NVSDK_NGX_PerfQuality_Value_MaxPerf,
                    NVSDK_NGX_PerfQuality_Value_Balanced,
                    NVSDK_NGX_PerfQuality_Value_MaxQuality,
                    NVSDK_NGX_PerfQuality_Value_UltraQuality,
                    NVSDK_NGX_PerfQuality_Value_DLAA,
                };
                int qualityIdx = 2; // Balanced
                for (int i = 0; i < IM_ARRAYSIZE(qualityValues); i++)
                    if (qualityValues[i] == settings.dlssQuality) { qualityIdx = i; break; }
                if (ImGui::Combo("quality", &qualityIdx, qualityNames, IM_ARRAYSIZE(qualityNames)))
                {
                    settings.dlssQuality = qualityValues[qualityIdx];
                    // Only rebuild if the render resolution actually changes vs the active mode.
                }

                // Axis 3: model / preset. SR and RR have distinct preset enums, so the list is
                // context-sensitive to the active technique. A change just recreates the feature.
                if (settings.upscaling == HLSL::Upscaling::dlss)
                {
                    static const char* srNames[] = { "Default", "Transformer (K)", "Transformer (J)", "Ultra-Perf (L)", "Performance (M)" };
                    static const NVSDK_NGX_DLSS_Hint_Render_Preset srValues[] = {
                        NVSDK_NGX_DLSS_Hint_Render_Preset_Default,
                        NVSDK_NGX_DLSS_Hint_Render_Preset_K,
                        NVSDK_NGX_DLSS_Hint_Render_Preset_J,
                        NVSDK_NGX_DLSS_Hint_Render_Preset_L,
                        NVSDK_NGX_DLSS_Hint_Render_Preset_M,
                    };
                    int modelIdx = 0;
                    for (int i = 0; i < IM_ARRAYSIZE(srValues); i++)
                        if (srValues[i] == settings.dlssPreset) { modelIdx = i; break; }
                    if (ImGui::Combo("model", &modelIdx, srNames, IM_ARRAYSIZE(srNames)))
                    {
                        settings.dlssPreset = srValues[modelIdx];
                    }
                }
                else // dlssd: Ray Reconstruction
                {
                    static const char* rrNames[] = { "Default", "Transformer (D)", "Transformer + DoF (E)", "RR 4.5 (F)" };
                    static const NVSDK_NGX_RayReconstruction_Hint_Render_Preset rrValues[] = {
                        NVSDK_NGX_RayReconstruction_Hint_Render_Preset_Default,
                        NVSDK_NGX_RayReconstruction_Hint_Render_Preset_D,
                        NVSDK_NGX_RayReconstruction_Hint_Render_Preset_E,
                        NVSDK_NGX_RayReconstruction_Hint_Render_Preset_F,
                    };
                    int modelIdx = 0;
                    for (int i = 0; i < IM_ARRAYSIZE(rrValues); i++)
                        if (rrValues[i] == settings.dlssdPreset) { modelIdx = i; break; }
                    if (ImGui::Combo("model", &modelIdx, rrNames, IM_ARRAYSIZE(rrNames)))
                    {
                        settings.dlssdPreset = rrValues[modelIdx];
                    }
                }
            }
        }

        ImGui::End();
    }
};
RenderingWindow renderingWindow;

class MeshStorageWindow : public EditorWindow
{
    struct Row
    {
        char name[96];
        const char* kind;
        uint primitives;
        uint scratchBytes;
        uint scratchEnd;
        uint resultBytes;
        uint builds;
        uint lastFrame;
        uint meshIndex;
        bool isOverride;
    };
    // kept across frames so the per-frame refill reuses their storage instead of reallocating
    std::vector<Row> rows;
    std::unordered_map<uint, std::string> namesByStorageIndex;
    size_t namesAssetCount = ~0ull;
    size_t namesMeshCount = ~0ull;
    uint namesFrame = 0;

    // storageIndex -> asset file name, rebuilt only when the library or the storage changed size
    // (plus a slow periodic refresh to catch assets loaded into an already counted slot)
    void RefreshNames()
    {
        uint frame = gpu.frameNumber;
        size_t assetCount = 0;
        assetLibrary.ForEachAsset([&assetCount](assetID, AssetCatalog::Asset&) { assetCount++; });
        size_t meshCount = assetLibrary.meshLoader.storage.allMeshes.size();
        if (assetCount == namesAssetCount && meshCount == namesMeshCount && frame - namesFrame < 120)
            return;
        namesAssetCount = assetCount;
        namesMeshCount = meshCount;
        namesFrame = frame;

        namesByStorageIndex.clear();
        assetLibrary.ForEachAsset([this](assetID, AssetCatalog::Asset& asset)
        {
            if (asset.type != AssetCatalog::AssetType::mesh || asset.storageIndex == ~0u)
                return;
            const String& path = asset.originalFilePath.size() > 0 ? asset.originalFilePath : asset.path;
            std::string_view name = path.c_str();
            size_t slash = name.find_last_of("/\\");
            namesByStorageIndex[asset.storageIndex] = slash == std::string_view::npos ? name : name.substr(slash + 1);
        });
    }

    void DrawASTable(double toMB)
    {
        RefreshNames();

        rows.clear();
        {
            std::lock_guard<std::mutex> lk(assetLibrary.meshLoader.storage.asBuildsLock);
            for (auto& kv : assetLibrary.meshLoader.storage.asBuilds)
            {
                auto& b = kv.second;
                Row& r = rows.emplace_back();
                r.kind = MeshStorage::ASKindName(b.kind);
                r.primitives = b.primitives;
                r.scratchBytes = b.scratchBytes;
                r.scratchEnd = b.scratchEnd;
                r.resultBytes = b.resultBytes;
                r.builds = b.builds;
                r.lastFrame = b.lastFrame;
                r.meshIndex = b.index;
                r.isOverride = false;
                if (b.kind == MeshStorage::AS_TLAS)
                {
                    snprintf(r.name, sizeof(r.name), "view %u", b.index);
                    continue;
                }
                // a terrain node's BLAS belongs to an override mesh : follow it back to the
                // source asset, which is the name that means something to the reader
                auto src = assetLibrary.meshLoader.storage.overrideSourceByIndex.find(b.index);
                if (src != assetLibrary.meshLoader.storage.overrideSourceByIndex.end())
                {
                    r.meshIndex = src->second;
                    r.isOverride = true;
                }
                const char* suffix = r.isOverride ? " (terrain node)" : "";
                auto it = namesByStorageIndex.find(r.meshIndex);
                if (it != namesByStorageIndex.end())
                    snprintf(r.name, sizeof(r.name), "%s%s", it->second.c_str(), suffix);
                else
                    snprintf(r.name, sizeof(r.name), "mesh %u%s", b.index, suffix);
            }
        }

        const ImGuiTableFlags flags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY
            | ImGuiTableFlags_Sortable | ImGuiTableFlags_Resizable | ImGuiTableFlags_HighlightHoveredColumn;
        if (ImGui::BeginTable("##ASBuilds", 7, flags, ImVec2(0, 220)))
        {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn("asset", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("kind", ImGuiTableColumnFlags_WidthFixed, 70);
            ImGui::TableSetupColumn("primitives", ImGuiTableColumnFlags_WidthFixed, 80);
            ImGui::TableSetupColumn("scratch MB", ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_DefaultSort | ImGuiTableColumnFlags_PreferSortDescending, 85);
            ImGui::TableSetupColumn("batch end MB", ImGuiTableColumnFlags_WidthFixed, 95);
            ImGui::TableSetupColumn("size MB", ImGuiTableColumnFlags_WidthFixed, 75);
            ImGui::TableSetupColumn("builds", ImGuiTableColumnFlags_WidthFixed, 55);
            ImGui::TableHeadersRow();

            if (ImGuiTableSortSpecs* sort = ImGui::TableGetSortSpecs())
            {
                if (sort->SpecsCount > 0)
                {
                    const ImGuiTableColumnSortSpecs& spec = sort->Specs[0];
                    bool asc = spec.SortDirection == ImGuiSortDirection_Ascending;
                    std::sort(rows.begin(), rows.end(), [&](const Row& a, const Row& b)
                        {
                            int cmp = 0;
                            switch (spec.ColumnIndex)
                            {
                            case 0: cmp = strcmp(a.name, b.name); break;
                            case 1: cmp = strcmp(a.kind, b.kind); break;
                            case 2: cmp = a.primitives < b.primitives ? -1 : (a.primitives > b.primitives ? 1 : 0); break;
                            case 3: cmp = a.scratchBytes < b.scratchBytes ? -1 : (a.scratchBytes > b.scratchBytes ? 1 : 0); break;
                            case 4: cmp = a.scratchEnd < b.scratchEnd ? -1 : (a.scratchEnd > b.scratchEnd ? 1 : 0); break;
                            case 5: cmp = a.resultBytes < b.resultBytes ? -1 : (a.resultBytes > b.resultBytes ? 1 : 0); break;
                            default: cmp = a.builds < b.builds ? -1 : (a.builds > b.builds ? 1 : 0); break;
                            }
                            return asc ? cmp < 0 : cmp > 0;
                        });
                }
            }

            uint frameNumber = gpu.frameNumber;
            for (auto& r : rows)
            {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                // built this frame -> highlighted, so a mesh rebuilding every frame stands out
                bool rebuiltNow = frameNumber > 0 && r.lastFrame + 2 >= frameNumber;
                if (rebuiltNow)
                    ImGui::TextColored(ImVec4(0.55f, 0.85f, 1.0f, 1.0f), "%s", r.name);
                else
                    ImGui::TextUnformatted(r.name);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("last built on frame %u (%u builds)", r.lastFrame, r.builds);
                ImGui::TableNextColumn(); ImGui::TextUnformatted(r.kind);
                ImGui::TableNextColumn(); ImGui::Text("%u", r.primitives);
                ImGui::TableNextColumn(); ImGui::Text("%.3f", r.scratchBytes * toMB);
                ImGui::TableNextColumn(); ImGui::Text("%.3f", r.scratchEnd * toMB);
                ImGui::TableNextColumn(); ImGui::Text("%.3f", r.resultBytes * toMB);
                ImGui::TableNextColumn(); ImGui::Text("%u", r.builds);
            }
            ImGui::EndTable();
        }
    }

public:
    MeshStorageWindow() : EditorWindow("MeshStorage") {}
    void Update() override final
    {
        ZoneScoped;
        if (!ImGui::Begin("MeshStorageWindow", &isOpen, ImGuiWindowFlags_None))
        {
            ImGui::End();
            return;
        }

        const std::lock_guard<std::recursive_mutex> lock(assetLibrary.meshLoader.storage.lock);

        const double toMB = 1.0 / (1024.0 * 1024.0);
        auto bytes = [](uint count, size_t stride) { return (double)count * (double)stride; };

        // Per-buffer occupancy (used / capacity).
        auto bar = [&](const char* label, uint used, uint capacity, size_t stride)
            {
                float frac = capacity > 0 ? (float)((double)used / (double)capacity) : 0.0f;
                char overlay[96];
                snprintf(overlay, sizeof(overlay), "%.2f / %.2f MB  (%u / %u)",
                    bytes(used, stride) * toMB, bytes(capacity, stride) * toMB, used, capacity);
                ImGui::Text("%s", label);
                ImGui::ProgressBar(frac, ImVec2(-FLT_MIN, 0), overlay);
            };

        ImGui::SeparatorText("Buffers");
        bar("meshes", assetLibrary.meshLoader.storage.nextMeshOffset, assetLibrary.meshLoader.storage.meshesAllocatedCount, sizeof(HLSL::Mesh));
        bar("meshlets", assetLibrary.meshLoader.storage.nextMeshletOffset, assetLibrary.meshLoader.storage.meshletsAllocatedCount, sizeof(HLSL::Meshlet));
        bar("meshlet vertices", assetLibrary.meshLoader.storage.nextMeshletVertexOffset, assetLibrary.meshLoader.storage.meshletVerticesAllocatedCount, sizeof(unsigned int));
        bar("meshlet triangles", assetLibrary.meshLoader.storage.nextMeshletTriangleOffset, assetLibrary.meshLoader.storage.meshletTrianglesAllocatedCount, sizeof(unsigned char));
        bar("vertices", assetLibrary.meshLoader.storage.nextVertexOffset, assetLibrary.meshLoader.storage.verticesAllocatedCount, sizeof(VertexPacked));
        bar("indices", assetLibrary.meshLoader.storage.nextIndexOffset, assetLibrary.meshLoader.storage.indicesAllocatedCount, sizeof(unsigned int));

        double totalUsed =
            bytes(assetLibrary.meshLoader.storage.nextMeshOffset, sizeof(HLSL::Mesh)) +
            bytes(assetLibrary.meshLoader.storage.nextMeshletOffset, sizeof(HLSL::Meshlet)) +
            bytes(assetLibrary.meshLoader.storage.nextMeshletVertexOffset, sizeof(unsigned int)) +
            bytes(assetLibrary.meshLoader.storage.nextMeshletTriangleOffset, sizeof(unsigned char)) +
            bytes(assetLibrary.meshLoader.storage.nextVertexOffset, sizeof(VertexPacked)) +
            bytes(assetLibrary.meshLoader.storage.nextIndexOffset, sizeof(unsigned int));
        double totalCap =
            bytes(assetLibrary.meshLoader.storage.meshesAllocatedCount, sizeof(HLSL::Mesh)) +
            bytes(assetLibrary.meshLoader.storage.meshletsAllocatedCount, sizeof(HLSL::Meshlet)) +
            bytes(assetLibrary.meshLoader.storage.meshletVerticesAllocatedCount, sizeof(unsigned int)) +
            bytes(assetLibrary.meshLoader.storage.meshletTrianglesAllocatedCount, sizeof(unsigned char)) +
            bytes(assetLibrary.meshLoader.storage.verticesAllocatedCount, sizeof(VertexPacked)) +
            bytes(assetLibrary.meshLoader.storage.indicesAllocatedCount, sizeof(unsigned int));

        ImGui::Separator();
        ImGui::Text("Total %.2f / %.2f MB across %zu meshes",
            totalUsed * toMB, totalCap * toMB, assetLibrary.meshLoader.storage.allMeshes.size());
        ImGui::Text("Descriptors free %zu / %u",
            gpu.descriptorHeap.globalDescriptorHeapSlots.freeslots.size(), DescriptorHeap::maxDescriptorCount);

        ImGui::SeparatorText("BLAS scratch");
        uint scratchPeakFrame = assetLibrary.meshLoader.storage.scratchPeakLastFrame.load(std::memory_order_relaxed);
        uint scratchPeakEver = assetLibrary.meshLoader.storage.scratchPeakEver.load(std::memory_order_relaxed);
        bar("last frame", scratchPeakFrame, assetLibrary.meshLoader.storage.maxScratchSizeInBytes, 1);
        ImGui::Text("session peak %.2f MB (%.1f%% of the %.0f MB reserved)",
            scratchPeakEver * toMB,
            assetLibrary.meshLoader.storage.maxScratchSizeInBytes > 0 ? 100.0 * scratchPeakEver / assetLibrary.meshLoader.storage.maxScratchSizeInBytes : 0.0,
            assetLibrary.meshLoader.storage.maxScratchSizeInBytes * toMB);
        ImGui::Text("extra batches last frame %u", assetLibrary.meshLoader.storage.scratchBatchesLastFrame.load(std::memory_order_relaxed));

        // broad AS totals: a plain walk of the builds, no copies
        ImGui::SeparatorText("Acceleration structures");
        size_t asCount = 0;
        uint resultTotal = 0, batchEndMax = 0;
        {
            std::lock_guard<std::mutex> lk(assetLibrary.meshLoader.storage.asBuildsLock);
            asCount = assetLibrary.meshLoader.storage.asBuilds.size();
            for (auto& kv : assetLibrary.meshLoader.storage.asBuilds)
            {
                resultTotal += kv.second.resultBytes;
                batchEndMax = max(batchEndMax, kv.second.scratchEnd);
            }
        }
        if (asCount == 0)
            ImGui::TextDisabled("No acceleration structure built yet.");
        else
        {
            ImGui::Text("%zu structures | %.2f MB live", asCount, resultTotal * toMB);
            ImGui::Text("largest batch end %.2f MB -> what the %.0f MB reservation must cover",
                batchEndMax * toMB, assetLibrary.meshLoader.storage.maxScratchSizeInBytes * toMB);
        }

        // per-structure table and per-mesh layout: only paid for when expanded
        if (asCount > 0 && ImGui::CollapsingHeader("Acceleration structure details"))
            DrawASTable(toMB);

        if (!ImGui::CollapsingHeader("Vertex buffer layout"))
        {
            ImGui::End();
            return;
        }

        // Visual layout of the vertices buffer: each mesh occupies [vertexOffset, +vertexCount].
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 p0 = ImGui::GetCursorScreenPos();
        float width = ImGui::GetContentRegionAvail().x;
        float height = 24.0f;
        ImVec2 p1 = ImVec2(p0.x + width, p0.y + height);
        dl->AddRectFilled(p0, p1, IM_COL32(40, 40, 40, 255));

        uint cap = assetLibrary.meshLoader.storage.verticesAllocatedCount;
        if (cap > 0)
        {
            // allMeshes is a sparse unordered_map (holds both regular and override meshes,
            // recycled slots leave holes) -- iterate it directly rather than by numeric index.
            uint i = 0;
            for (auto& kv : assetLibrary.meshLoader.storage.allMeshes)
            {
                auto& m = kv.second;
                float x0 = p0.x + width * ((float)m.vertexOffset / cap);
                float x1 = p0.x + width * ((float)(m.vertexOffset + m.vertexCount) / cap);
                ImU32 col = (ImU32)ImColor::HSV((float)((i * 0.137f) - (int)(i * 0.137f)), 0.6f, 0.85f);
                dl->AddRectFilled(ImVec2(x0, p0.y), ImVec2(max(x1, x0 + 1.0f), p1.y), col);
                i++;
            }
        }
        dl->AddRect(p0, p1, IM_COL32(120, 120, 120, 255));
        ImGui::Dummy(ImVec2(width, height));

        ImGui::End();
    }
};
MeshStorageWindow meshStorageWindow;


class HandlePickingWindow : public EditorWindow
{
    struct HandleEntry
    {
        EntityBase handle;
        String name;
    };
    std::vector<HandleEntry> entries;

    EntityBase* handle;
    World::Entity selectedEntity = entityInvalid;
public:
    HandlePickingWindow() : EditorWindow("HandlePicking") { isOpen = false; }
    void Update() override final
    {
        ZoneScoped;

        if (handle == nullptr)
            return;

        if (!ImGui::Begin("Handle Picking", &isOpen, ImGuiWindowFlags_NoCollapse))
        {
            ImGui::End();
            return;
        }

        ImGuiStyle& style = ImGui::GetStyle();
        ImGui::BeginGroup();
        const ImGuiWindowFlags child_flags = ImGuiWindowFlags_MenuBar;
        ImGuiID child_id = ImGui::GetID((void*)(intptr_t)0);
        const bool child_is_visible = ImGui::BeginChild(child_id, ImVec2(ImGui::GetContentRegionAvail().x, ImGui::GetContentRegionAvail().y - 23), ImGuiChildFlags_Borders, child_flags);
        for (int i = 0; i < entries.size(); i++)
        {
            ImGui::PushID(i);
            bool selected;
            selected = selectedEntity == entries[i].handle;
            if (selected)
            {
                ImGui::TextColored(ImVec4(1, 1, 0, 1), entries[i].name.c_str());
            }
            else
            {
                ImGui::Selectable(entries[i].name.c_str(), &selected);
                if (selected)
                    selectedEntity = entries[i].handle;
            }
            ImGui::PopID();
        }
        ImGui::EndChild();
        ImGui::EndGroup();

        if (ImGui::Button("Select"))
        {
            *handle = selectedEntity;
            Close();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
        {
            Close();
        }

        ImGui::End();
    }

    void Open(Components::Mask mask, EntityBase* _handle)
    {
        uint resCount = world.CountQuery(mask, 0);
        World::EntityList result = world.Query(mask, 0, false);

        entries.clear();
        for (uint i = 0; i < result.size(); i++)
        {
            HandleEntry entry;
            World::Entity entity = { result[i].Get<Components::Entity>() };
            if (entity.Has<Components::Name>())
            {
                entry.name = entity.Get<Components::Name>().name;
            }
            else
            {
                entry.name = "--";
            }
            entry.handle = entity;
            entries.push_back(entry);
        }
        handle = _handle;
        selectedEntity = *handle;
        isOpen = true;
    }

    void Close()
    {
        handle = nullptr;
        isOpen = false;
    }

    bool KeyEvent() override
    {
        if (ios.keys.pressed[VK_ESCAPE])
        {
            Close();
            return true;
        }
        return false;
    }
};
HandlePickingWindow handlePickingWindow;

class FileBrowserWindow : public EditorWindow
{
    String OriginalPath;
    String NavigationGuess;
    String EditedPath;
    String Selected;
    String RenameResult;
    std::set<String> Ext;

    enum class FileBrowserOption
    {
        DIRECTORY,
        FILE
    };
    FileBrowserOption Option = FileBrowserOption::FILE;

    const float Width = 500.0f;
    const float Height = 400.0f;

    std::vector<String> Directories;
    std::vector<String> Files;

    const float doubleClickTime = 200; // ms
    float doubleClickTimer; // ms
    bool selectedByDoubleClick = false;

    // Save-As mode: instead of only picking an existing file, the user edits a destination
    // filename (pre-filled with a proposal). Select returns <currentDir>\<saveName>.
    bool saveMode = false;
    char saveName[256] = {};

    typedef void (*callback)(String);
    callback resultCB;

public:
    FileBrowserWindow() : EditorWindow("FileBrowser") { isOpen = false; OriginalPath = ""; }

    bool Open(callback result)
    {
        resultCB = result;
        return Open(FileBrowserOption::FILE, {});
    }

    bool Open(FileBrowserOption InOption, const std::set<String>& InExt)
    {
        if (OriginalPath.empty())
            OriginalPath = std::filesystem::current_path().string();

        // Setup
        isOpen = true;
        Option = InOption;
        Ext = InExt;
        saveMode = false;
        selectedByDoubleClick = false;
        TryApplyPath(OriginalPath);

        return true;
    }

    // "Save As" flavor: opens at initialDir with proposedFile pre-filled in an editable name
    // field, filtered by InExt. On Select, result() receives "<currentDir>\<name>" (or "" if the
    // name is blank). Pure ImGui -> safe to drive from the editor (worker) thread.
    bool OpenSave(const String& initialDir, const String& proposedFile, const std::set<String>& InExt, callback result)
    {
        resultCB = result;
        isOpen = true;
        Option = FileBrowserOption::FILE;
        saveMode = true;
        Ext = InExt;
        selectedByDoubleClick = false;
        OriginalPath = initialDir.empty() ? String(std::filesystem::current_path().string()) : initialDir;
        TryApplyPath(OriginalPath);
        strncpy_s(saveName, proposedFile.c_str(), _TRUNCATE); // pre-fill the destination name
        return true;
    }

    // "Open" flavor: pick one existing file at/under initialDir, filtered by InExt. On Select (or
    // double-click), result() receives "<currentDir>\<file>" (or "" if nothing picked). Pure ImGui.
    bool OpenLoad(const String& initialDir, const std::set<String>& InExt, callback result)
    {
        resultCB = result;
        isOpen = true;
        Option = FileBrowserOption::FILE;
        saveMode = false;
        Ext = InExt;
        selectedByDoubleClick = false;
        OriginalPath = initialDir.empty() ? String(std::filesystem::current_path().string()) : initialDir;
        TryApplyPath(OriginalPath);
        return true;
    }

    bool FetchInternal()
    {
        if (!isOpen)
            return false;

        doubleClickTimer += engineTime.deltaSeconds * 1000;

        String OutSelectedPath;

        bool result = false;
        ImGuiIO& io = ImGui::GetIO();
        ImGui::SetNextWindowSize({ Width, Height });
        ImVec2 pos = ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);
        ImGui::SetNextWindowPos(pos, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowFocus();
        if (ImGui::Begin(GetLabel().c_str(), nullptr, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
        {
            EditNavigation();
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();
            EditContent();
            ImGui::Spacing();

            // Editable destination filename (Save-As only)
            if (saveMode)
            {
                ImGui::Text("Name:");
                ImGui::SameLine();
                ImGui::SetNextItemWidth(-1);
                ImGui::InputText("##SaveName", saveName, sizeof(saveName));
            }

            // Extension text in the bottom right
            String ext;
            switch (Option)
            {
            case FileBrowserOption::DIRECTORY:
                ext = "Directory";
                break;
            case FileBrowserOption::FILE:
                for (auto e : Ext)
                {
                    if (!ext.empty())
                        ext += ", ";
                    ext += e;
                }
                break;
            }
            if (!ext.empty())
            {
                ImGui::Text((" Ext: " + ext).c_str());
                ImGui::SameLine();
            }

            // Select / Cancel buttons
            const ImGuiStyle style = ImGui::GetStyle();
            constexpr ImVec2 buttonSize(100.f, 0.f);
            const float widthNeeded = buttonSize.x + style.ItemSpacing.x + buttonSize.x;
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - widthNeeded);
            if (ImGui::Button("Cancel", buttonSize))
            {
                OutSelectedPath = "";
                result = true;
            }
            ImGui::SameLine();
            if (ImGui::Button("Select", buttonSize) || selectedByDoubleClick)
            {
                switch (Option)
                {
                case FileBrowserOption::DIRECTORY:
                    OutSelectedPath = EditedPath;
                    break;
                case FileBrowserOption::FILE:
                    if (saveMode)
                        OutSelectedPath = (saveName[0] == 0) ? "" : EditedPath + "\\" + saveName;
                    else
                        OutSelectedPath = Selected.empty() ? "" : EditedPath + "\\" + Selected;
                    break;
                }
                result = true;
                OriginalPath = EditedPath; // keep the last directory ?
                resultCB(OutSelectedPath);
            }

            ImGui::End();
        }

        return result;
    }

    String GetLabel() const
    {
        return "File Browser##" + OriginalPath;
    }

    void Refresh()
    {
        // 1. Find current directory
        const std::filesystem::path path(EditedPath.c_str());
        if (!std::filesystem::exists(path))
        {
            TryPopPath();
            return;
        }

        // 2. Store directory content
        Directories.clear();
        Files.clear();
        for (auto& entry : std::filesystem::directory_iterator(path))
        {
            if (entry.is_directory())
            {
                Directories.push_back(entry.path().filename().string());
            }
            else if (Option != FileBrowserOption::DIRECTORY)
            {
                // Filter extensions
                if (!Ext.empty())
                {
                    if (!entry.path().has_extension())
                        continue;
                    const String ext = entry.path().extension().string();
                    if (!Ext.contains(ext))
                        continue;
                }
                Files.push_back(entry.path().filename().string());
            }
        }

        Selected = "";
        RenameResult = "";
        NavigationGuess = "";
    }

    bool TryPopPath()
    {
        // Pop until exists or at root
        std::filesystem::path path(EditedPath.c_str());
        while (!std::filesystem::exists(path) && path.has_parent_path())
            path = path.parent_path();
        return TryApplyPath(path.parent_path().string());
    }

    bool TryApplyPath(const String& InString)
    {
        EditedPath = InString;
        Refresh();
        return true;
    }

    void EditNavigation()
    {
        constexpr ImGuiInputTextFlags flags =
            ImGuiInputTextFlags_CharsNoBlank |
            ImGuiInputTextFlags_AutoSelectAll |
            ImGuiInputTextFlags_EnterReturnsTrue;
        //|ImGuiInputTextFlags_CallbackCompletion |
        //ImGuiInputTextFlags_CallbackHistory;
        if (ImGui::InputText("##Path", EditedPath.data(), EditedPath.capacity() + 1, flags))
        {
            EditedPath == ".." ?
                TryPopPath() :
                TryApplyPath(EditedPath);
        }

        ImGui::SameLine();
        if (ImGui::Button("^"))
            TryPopPath();
        ImGui::SameLine();
        if (ImGui::Button("Refresh"))
            Refresh();
    }
    void EditContent()
    {
        constexpr ImVec2 buttonSize(100.f, 0.f);

        const ImGuiStyle style = ImGui::GetStyle();
        const ImVec2 size = {
            Width - style.WindowPadding.x * 2.0f,
            Height - style.WindowPadding.y * 2.0f - (saveMode ? 143.0f : 115.0f) // extra row for the name field
        };
        if (ImGui::BeginListBox("##FileBrowserContent", size))
        {
            ImGui::Spacing();
            ImGui::Spacing();

            if (!EditedPath.empty())
                if (ImGui::Selectable("  ..##FileListBack"))
                    TryPopPath();

            String newDir;
            for (auto& dir : Directories)
            {
                if (ContentEntry(dir, true))
                {
                    if (dir == Selected && (doubleClickTimer < doubleClickTime))
                    {
                        newDir = dir;
                    }
                    else
                    {
                        Selected = dir;
                    }
                    doubleClickTimer = 0;
                }
            }

            for (auto& file : Files)
            {
                if (ContentEntry(file, false))
                {
                    const bool isDoubleClick = (file == Selected) && (doubleClickTimer < doubleClickTime);
                    Selected = file;
                    if (saveMode)
                        strncpy_s(saveName, file.c_str(), _TRUNCATE); // clicking a file fills the name to overwrite it
                    if (isDoubleClick)
                        selectedByDoubleClick = true; // validate: load it, or overwrite it in save mode
                    doubleClickTimer = 0;
                }
            }

            if (!newDir.empty())
                TryApplyPath(EditedPath + "\\" + newDir);

            ImGui::Spacing();
            ImGui::Spacing();

            ImGui::EndListBox();
        }
    }

    bool ContentEntry(const String& InEntry, bool InIsDir)
    {
        const bool selected = Selected == InEntry;
        return ImGui::Selectable(((InIsDir ? "- " : "  ") + InEntry + "##ListEntry").c_str(), selected);
    }

    void Update() override final
    {
        ZoneScoped;
        if (FetchInternal())
            Close();
    }

    bool KeyEvent() override
    {
        if (ios.keys.pressed[VK_ESCAPE])
        {
            Close();
            return true;
        }
        return false;
    }
};
FileBrowserWindow fileBrowserWindow;

// RC Setup's "Save setup..." / "Load setup..." (RCBuggy.h is included before this file). Setups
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
// Track / gym "Save ..." / "Load ..." (Track.h): <project>\Tracks and <project>\Gyms.
void TrackFile::Dialog(bool gym, bool save, const String& proposedFile, void (*result)(String))
{
    namespace fs = std::filesystem;
    fs::path dir = fs::path(project.projectDir.c_str()) / (gym ? "Gyms" : "Tracks");
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (save)
        fileBrowserWindow.OpenSave(dir.string(), proposedFile, { Extension(gym) }, result);
    else
        fileBrowserWindow.OpenLoad(dir.string(), { Extension(gym) }, result);
}
// Set right before opening fileBrowserWindow for a texture import (DrawHandle below); the
// FileBrowserWindow result callback is a plain function pointer (no captures), so the target
// handle to write into rides on this global instead. Cleared once consumed.
static World::Entity* pendingTextureImportTarget = nullptr;

// Adds `mask` to the entity if it doesn't already have it (default-constructed). Returns true only
// when it actually added something.
bool AddComponentIfMissing(World::Entity ent, Components::Mask mask)
{
    if (!ent.IsValid() || (ent.GetMask() & mask) != 0)
        return false;
    ent.Add(mask);
    return true;
}

// The two collider presets on the property window's button row. "Static" is a static body with a
// concave Mesh collider, "Dynamic" is a dynamic body with a ConvexHull -- the only two combinations
// Jolt accepts without falling back, since it cannot simulate a concave mesh as a moving body.
// Existing components keep whatever the user tuned; only what the preset is about is overwritten.
void SetPhysicsPreset(World::Entity ent, uint motionType, uint shapeType)
{
    if (!ent.IsValid())
        return;
    if (!ent.Has<Components::Transform>())
    {
        IOs::Log("Physics preset: the selected entity has no Transform -- a rigid body needs one, nothing changed");
        return;
    }

    // Each Add invalidates every component reference on this entity (Entity::Add -> Copy), so the
    // defaults are written inside their own scope and everything is re-Get after both Adds.
    if (AddComponentIfMissing(ent, Components::RigidBody::mask))
    {
        auto& rigidBody = ent.Get<Components::RigidBody>();
        rigidBody.objectLayer = 0;
        rigidBody.mass = 1.0f;
        rigidBody.friction = 0.2f;
        rigidBody.restitution = 0.0f;
        rigidBody.linearDamping = 0.05f;
        rigidBody.angularDamping = 0.05f;
        rigidBody.gravityFactor = 1.0f;
        rigidBody.allowSleeping = 1;
        rigidBody.isSensor = 0;
    }
    if (AddComponentIfMissing(ent, Components::CollisionShape::mask))
    {
        auto& collisionShape = ent.Get<Components::CollisionShape>();
        collisionShape.halfExtent = float3(0.5f, 0.5f, 0.5f);
        collisionShape.offset = float3(0.0f, 0.0f, 0.0f);
        collisionShape.convexRadius = 0.05f;
        collisionShape.overrideCenterOfMass = 0;
        collisionShape.centerOfMass = float3(0.0f, 0.0f, 0.0f);
    }

    ent.Get<Components::RigidBody>().motionType = motionType;

    auto& collisionShape = ent.Get<Components::CollisionShape>();
    collisionShape.shapeType = shapeType;
    // Both presets are mesh-derived, so the collider comes from whatever the entity renders.
    if (ent.Has<Components::Instance>())
        collisionShape.mesh = ent.Get<Components::Instance>().mesh;

    // Sync recreates the body on a motionType change and SetShapes it on a shapeType change.
    auto& state = ent.Get<Components::State>();
    state.flags |= Components::State::Flags::physicsDirty;
    state.flags |= Components::State::Flags::instanceDirty;
}

// Root plus every descendant at any depth (root first). There is no children list, so the hierarchy is
// rebuilt from one Parent query. Returns handles, not slots: callers that Add/Remove components move
// entities between pools, which would invalidate the query's slots.
std::vector<EntityBase> CollectHierarchy(World::Entity root)
{
    std::vector<EntityBase> order;
    if (!root.IsValid())
        return order;

    World::EntityList result = world.Query(Components::Parent::mask, 0, false);
    std::vector<std::pair<uint, EntityBase>> parentToChild; // (parent id, child)
    parentToChild.reserve(result.size());
    for (uint i = 0; i < result.size(); i++)
    {
        uint parentId = result[i].Get<Components::Parent>().entity.id;
        if (parentId != entityInvalid.id)
            parentToChild.push_back({ parentId, result[i].Get<Components::Entity>() });
    }

    std::unordered_set<uint> visited;
    std::vector<EntityBase> stack;
    stack.push_back(root.Get<Components::Entity>());
    while (!stack.empty())
    {
        EntityBase e = stack.back(); stack.pop_back();
        if (!visited.insert(e.id).second)
            continue;
        order.push_back(e);
        for (auto& pc : parentToChild)
            if (pc.first == e.id)
                stack.push_back(pc.second);
    }
    return order;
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
                    if (p < 0 || p > 9)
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
            for (uint p = 0; p < 10; p++)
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
        World::Entity parts[4][10];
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
                    if (info.corner < 4 && info.part < 10)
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
            for (uint p = 0; p < 10; p++)
                if (parts[c][p].IsValid())
                    for (auto& e : CollectHierarchy(parts[c][p]))
                        if (World::Entity(e) != parts[c][p])
                        {
                            World::Entity(e).Release();
                            removed++;
                        }
        if (holder.IsValid())
            for (auto& e : CollectHierarchy(holder))
            {
                World::Entity(e).Release();
                removed++;
            }

        // the parts follow the setup's layout, as MakeRCBuggyParts: front driveshafts on a 4WD car only
        bool fourWD = car.Get<Components::RCBuggy>().fourWheelDrive != 0;
        for (uint c = 0; c < 2; c++)
        {
            World::Entity& shaft = parts[c][7];
            if (fourWD && !shaft.IsValid())
                shaft = MakeRCBuggyPart(car, c, 7);
            else if (!fourWD && shaft.IsValid())
            {
                shaft.Release();
                shaft = World::Entity();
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
            std::vector<EntityBase> tree = CollectHierarchy(root);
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
        bool found[5][10] = {};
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
            for (auto& e : CollectHierarchy(root))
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
                RCKin::V3 w = RCBuggySim::ToV3(corner < 2 ? refGeometry.frontWheelCenter : refGeometry.rearWheelCenter);
                if (corner % 2 == 0) w = RCKin::MirrorX(w);
                const double moved = RCKin::Length(q.Rotate(w) + t - w);
                const double angle = 2.0 * std::acos(std::min(1.0, std::fabs(q.w))) * 180.0 / RCBuggySim::pi;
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
        for (auto& e : CollectHierarchy(root))
            World::Entity(e).Release();

        std::vector<String> missing;
        for (uint c = 0; c < 4; c++)
            for (uint p = 0; p < 10; p++)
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

        String relative = project.Relative(path);
        if (relative.empty())
            carVisual.erase(car.id);
        else
            carVisual[car.id] = relative;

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

// Same preset on root and every descendant that renders a mesh (has an Instance).
void SetPhysicsPresetRecursive(World::Entity root, uint motionType, uint shapeType)
{
    std::vector<EntityBase> targets;
    for (auto& e : CollectHierarchy(root))
        if (World::Entity(e).Has<Components::Instance>())
            targets.push_back(e);

    for (auto& e : targets)
        SetPhysicsPreset(World::Entity(e), motionType, shapeType);
    IOs::Log(std::format("Physics preset: applied to {} mesh entit{} in the hierarchy", targets.size(), targets.size() == 1 ? "y" : "ies"));
}

// ONE dynamic body on root, whose collider is a compound of a ConvexHull per mesh in the hierarchy
// (see Physics::BuildBodyShape: a CollisionShape without a RigidBody joins the nearest ancestor body).
// Root keeps its own hull when it renders a mesh, else its shape is None (children only). Any
// RigidBody below root is removed -- a descendant body would be a separate object and would also cut
// the compound off below it.
void SetPhysicsPresetDynamicCompound(World::Entity root)
{
    if (!root.IsValid())
        return;
    std::vector<EntityBase> hierarchy = CollectHierarchy(root); // before any Add/Remove moves slots

    SetPhysicsPreset(root, 2 /*Dynamic*/, root.Has<Components::Instance>() ? 4 /*ConvexHull*/ : 6 /*None*/);
    if (!root.Has<Components::Transform>())
        return;

    uint parts = 0, removedBodies = 0;
    for (uint i = 1; i < (uint)hierarchy.size(); i++)
    {
        World::Entity e(hierarchy[i]);
        if (!e.IsValid())
            continue;
        if (e.Has<Components::RigidBody>())
        {
            e.Remove(Components::RigidBody::mask);
            removedBodies++;
        }
        if (!e.Has<Components::Instance>())
            continue;

        if (AddComponentIfMissing(e, Components::CollisionShape::mask))
        {
            auto& collisionShape = e.Get<Components::CollisionShape>();
            collisionShape.halfExtent = float3(0.5f, 0.5f, 0.5f);
            collisionShape.offset = float3(0.0f, 0.0f, 0.0f);
            collisionShape.convexRadius = 0.05f;
            collisionShape.overrideCenterOfMass = 0;
            collisionShape.centerOfMass = float3(0.0f, 0.0f, 0.0f);
        }
        auto& collisionShape = e.Get<Components::CollisionShape>();
        collisionShape.shapeType = 4; // ConvexHull
        collisionShape.mesh = e.Get<Components::Instance>().mesh;
        parts++;
    }
    // The root rebuilds its compound (or recreates its body on a motion type change) from this.
    root.Get<Components::State>().flags |= Components::State::Flags::physicsDirty;
    IOs::Log(std::format("Physics preset: one dynamic body, {} child convex hull{}{}", parts, parts == 1 ? "" : "s",
        removedBodies > 0 ? std::format(" ({} child RigidBody removed)", removedBodies) : std::string()));
}

// ---------------- metadata-driven property drawing (tags: MemberUI, ComponentMetaTypes.h) ----------------

// bool / int / uint / enum members by their byte size, for @enum, @values and conditions.
static int ReadMemberInt(const char* element, int size)
{
    switch (size)
    {
    case 1: return *(const uint8_t*)element;
    case 2: return *(const int16_t*)element;
    default: return *(const int32_t*)element;
    }
}
static void WriteMemberInt(char* element, int size, int value)
{
    switch (size)
    {
    case 1: *(uint8_t*)element = (uint8_t)value; break;
    case 2: *(int16_t*)element = (int16_t)value; break;
    default: *(int32_t*)element = value; break;
    }
}

// "member", "!member", "member==N", "member!=N" against another member of the same component.
// Empty = true. An unknown member name is logged once and counts as true.
static bool EvalMemberCondition(const ComponentInfo& cmp, const char* cmpData, const String& cond)
{
    if (cond.empty())
        return true;
    String c = cond;
    bool negate = false;
    if (c[0] == '!' && (c.size() < 2 || c[1] != '='))
    {
        negate = true;
        c = String(c.substr(1));
    }
    String name = c, op;
    int value = 0;
    size_t opPos = c.find_first_of("=!<>");
    if (opPos != String::npos)
    {
        size_t opLen = opPos + 1 < c.size() && c[opPos + 1] == '=' ? 2 : 1;
        name = String(c.substr(0, opPos));
        op = String(c.substr(opPos, opLen));
        value = atoi(c.c_str() + opPos + opLen);
    }
    name = String(name.substr(0, name.find_last_not_of(' ') + 1));
    for (auto& m : cmp.members)
    {
        if (m.name != name)
            continue;
        int v = ReadMemberInt(cmpData + m.offset, m.dataCount > 0 ? m.size / m.dataCount : m.size);
        bool result = op.empty() ? v != 0
                    : op[0] == '=' ? v == value
                    : op == "!=" ? v != value
                    : op == ">=" ? v >= value
                    : op == "<=" ? v <= value
                    : op == ">" ? v > value
                    : v < value;
        return negate ? !result : result;
    }
    static std::unordered_set<std::string> reported;
    if (reported.insert(cmp.name + "." + cond).second)
        IOs::Log("{}: condition '{}' names no member", cmp.name.c_str(), cond.c_str());
    return true;
}

// One element of a member (the member itself, or one entry of an array member).
static void DrawMemberElement(const MemberInfo& m, char* element, int elementStride, const char* label)
{
    const MemberUI& ui = m.ui;
    const char* format = ui.format.empty() ? "%.3f" : ui.format.c_str();
    ImGuiSliderFlags flags = ui.log ? ImGuiSliderFlags_Logarithmic : 0;
    bool isInteger = m.dataType == PropertyTypes::_int || m.dataType == PropertyTypes::_uint || m.dataType == PropertyTypes::_raw;

    if (isInteger && !ui.enumNames.empty())
    {
        int v = ReadMemberInt(element, elementStride);
        const char* preview = (v >= 0 && v < (int)ui.enumNames.size()) ? ui.enumNames[v].c_str() : "?";
        if (ImGui::BeginCombo(label, preview))
        {
            for (int i = 0; i < (int)ui.enumNames.size(); i++)
                if (ImGui::Selectable(ui.enumNames[i].c_str(), i == v))
                    WriteMemberInt(element, elementStride, i);
            ImGui::EndCombo();
        }
        return;
    }
    if (isInteger && !ui.values.empty())
    {
        int v = ReadMemberInt(element, elementStride);
        std::string preview = std::to_string(v);
        if (ImGui::BeginCombo(label, preview.c_str()))
        {
            for (int value : ui.values)
                if (ImGui::Selectable(std::to_string(value).c_str(), value == v))
                    WriteMemberInt(element, elementStride, value);
            ImGui::EndCombo();
        }
        return;
    }

    switch (m.dataType)
    {
    case PropertyTypes::_int:
    case PropertyTypes::_uint:
        if (ui.hasDrag)
            ImGui::DragInt(label, (int*)element, ui.speed, (int)ui.lo, (int)ui.hi, "%d", flags);
        else if (ui.hasRange)
            ImGui::SliderInt(label, (int*)element, (int)ui.lo, (int)ui.hi, "%d", flags);
        else
            ImGui::InputInt(label, (int*)element);
        break;
    case PropertyTypes::_float:
        if (ui.hasDrag)
            ImGui::DragFloat(label, (float*)element, ui.speed, ui.lo, ui.hi, format, flags);
        else if (ui.hasRange)
            ImGui::SliderFloat(label, (float*)element, ui.lo, ui.hi, format, flags);
        else
            ImGui::DragFloat(label, (float*)element);
        break;
    case PropertyTypes::_float2:
    case PropertyTypes::_float3:
    case PropertyTypes::_float4:
    {
        int n = m.dataType == PropertyTypes::_float2 ? 2 : (m.dataType == PropertyTypes::_float3 ? 3 : 4);
        float* f = (float*)element;
        if (ui.color && n >= 3)
        {
            ImGuiColorEditFlags colorFlags = ui.hdr ? (ImGuiColorEditFlags_HDR | ImGuiColorEditFlags_Float) : 0;
            if (n == 3)
                ImGui::ColorEdit3(label, f, colorFlags);
            else
                ImGui::ColorEdit4(label, f, colorFlags);
        }
        else if (ui.hasDrag)
            ImGui::DragScalarN(label, ImGuiDataType_Float, f, n, ui.speed, ui.hasRange ? &ui.lo : nullptr, ui.hasRange ? &ui.hi : nullptr, format, flags);
        else if (ui.hasRange)
            ImGui::SliderScalarN(label, ImGuiDataType_Float, f, n, &ui.lo, &ui.hi, format, flags);
        else
            ImGui::DragScalarN(label, ImGuiDataType_Float, f, n, 1.0f);
        break;
    }
    case PropertyTypes::_quaternion:
        ImGui::DragFloat4(label, (float*)element);
        break;
    case PropertyTypes::_float4x4:
    {
        float4x4& mat = *(float4x4*)element;
        ImGui::Text("%s", label);
        ImGui::DragFloat4("x", (float*)&mat[0]);
        ImGui::DragFloat4("y", (float*)&mat[1]);
        ImGui::DragFloat4("z", (float*)&mat[2]);
        ImGui::DragFloat4("pos", (float*)&mat[3]);
        break;
    }
    case PropertyTypes::_assetID:
    {
        ImGui::Text("%s", label);
        assetID id = *(assetID*)element;
        if (AssetCatalog::Asset* asset = assetLibrary.Find(id))
        {
            ImGui::SameLine();
            ImGui::TextDisabled("%s", asset->originalFilePath.c_str());
        }
        break;
    }
    case PropertyTypes::_Handle:
        ImGui::Text("%s", label);
        ImGui::SameLine();
        UIHelpers::DrawHandle(*(EntityBase*)element, m.dataTemplateType);
        break;
    case PropertyTypes::_bool:
        ImGui::Checkbox(label, (bool*)element);
        break;
    case PropertyTypes::_raw:
        if (ui.text)
            ImGui::InputText(label, element, (size_t)m.size);
        else
            ImGui::TextDisabled("%s", label);
        break;
    default:
        break;
    }
}

// A group of fields inside a component (@group, or a custom drawer's own section). Not a
// CollapsingHeader: those are the components themselves in the property window. A group is an
// unframed tree node in the header colour, with its fields indented under it. Call
// EndPropertyGroup only when this returned true.
static bool BeginPropertyGroup(const char* name, bool defaultOpen)
{
    ImGui::Spacing();
    // the component header's own colour, made opaque (theme header colours carry alpha, so as text
    // they can vanish into the window background)
    ImVec4 color = ImGui::GetStyleColorVec4(ImGuiCol_Header);
    color.w = 1.0f;
    ImGui::PushStyleColor(ImGuiCol_Text, color);
    // hover / press highlight: the input-field shades, not the header yellow the text is drawn in
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImGui::GetStyleColorVec4(ImGuiCol_FrameBgHovered));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImGui::GetStyleColorVec4(ImGuiCol_FrameBgActive));
    bool open = ImGui::TreeNodeEx(name, ImGuiTreeNodeFlags_SpanAvailWidth | (defaultOpen ? ImGuiTreeNodeFlags_DefaultOpen : 0));
    ImGui::PopStyleColor(3);
    return open;
}
static void EndPropertyGroup()
{
    ImGui::TreePop();
}

// Every reflected member of a component, as its tags ask (MemberUI, ComponentMetaTypes.h). The
// property window's drawer when a component has no custom one; custom drawers call it for the
// fields and add their own buttons and read-outs around it.
void DefaultPropertyDraw(Components::Mask mask, char* cmpData)
{
    ComponentInfo* metaData = nullptr;
    for (uint i = 0; i < knownComponents.size(); i++)
    {
        if (knownComponents[i].mask == mask)
        {
            metaData = &knownComponents[i];
            break;
        }
    }
    if (metaData == nullptr)
        return;
    ParseComponentUI(*metaData);
    auto& members = metaData->members;

    int overridesIndex = -1;
    for (uint i = 0; i < members.size(); i++)
        if (members[i].ui.overrides)
        {
            overridesIndex = (int)i;
            break;
        }

    // Groups in order of first appearance, ungrouped members first.
    std::vector<const MemberInfo*> groupHeads;
    for (auto& m : members)
    {
        bool known = m.ui.group.empty();
        for (auto* g : groupHeads)
            known |= g->ui.group == m.ui.group;
        if (!known)
            groupHeads.push_back(&m);
    }

    for (int g = -1; g < (int)groupHeads.size(); g++)
    {
        String group = g < 0 ? String("") : groupHeads[g]->ui.group;
        if (g >= 0 && !BeginPropertyGroup(group.c_str(), !groupHeads[g]->ui.groupClosed))
            continue;

        for (uint memberIndex = 0; memberIndex < members.size(); memberIndex++)
        {
            auto& m = members[memberIndex];
            if (m.ui.group != group || m.ui.hidden || (int)memberIndex == overridesIndex)
                continue;
            if (!EvalMemberCondition(*metaData, cmpData, m.ui.showIf))
                continue;

            ImGui::PushID((int)memberIndex);
            bool enabled = EvalMemberCondition(*metaData, cmpData, m.ui.enableIf);
            if (overridesIndex >= 0 && (int)memberIndex > overridesIndex)
            {
                // bit i = i-th member after `overrides` (RenderSettingsOverrideBit, World.h)
                uint& bits = *(uint*)(cmpData + members[overridesIndex].offset);
                uint bit = 1u << (memberIndex - overridesIndex - 1);
                bool on = (bits & bit) != 0;
                if (ImGui::Checkbox("##override", &on))
                    bits = on ? (bits | bit) : (bits & ~bit);
                ImGui::SetItemTooltip("override");
                ImGui::SameLine();
                enabled &= on;
            }
            ImGui::BeginDisabled(!enabled);

            char* data = cmpData + m.offset;
            // Element stride from the metadata rather than the C++ element type: hlslpp's float3 and
            // float4x4 are wider than the floats they expose, so indexing them as a float array walks
            // off the element boundary.
            int count = (m.ui.text || m.dataType == PropertyTypes::_raw) ? 1 : m.dataCount; // raw arrays: just the name
            int elementStride = (m.dataCount > 0) ? (m.size / m.dataCount) : m.size;
            if (count == 1)
            {
                DrawMemberElement(m, data, elementStride, m.name.c_str());
                if (!m.ui.tooltip.empty())
                    ImGui::SetItemTooltip("%s", m.ui.tooltip.c_str());
            }
            else
            {
                bool open = ImGui::TreeNode(m.name.c_str());
                if (!m.ui.tooltip.empty())
                    ImGui::SetItemTooltip("%s", m.ui.tooltip.c_str());
                if (open)
                {
                    for (int dc = 0; dc < count; dc++)
                    {
                        ImGui::PushID(dc);
                        DrawMemberElement(m, data + dc * elementStride, elementStride, std::format("[{}]", dc).c_str());
                        ImGui::PopID();
                    }
                    ImGui::TreePop();
                }
            }

            ImGui::EndDisabled();
            ImGui::PopID();
        }
        if (g >= 0)
            EndPropertyGroup();
    }
}

namespace Components
{
    // Shader picker. A shader asset path is "<file.hlsl>|<PublicName>", and
    // PublicName is declared by a "#pragma <stage> <PublicName> <entry...>" line in that file --
    // so instead of typing the string, pick the file in one combo and one of the variations it
    // declares in the other. ShaderLoader::ListVariations reads those pragmas with the very
    // parser the compiler uses, so a listed variation always compiles.
    // Only `path` is written: the renderer re-Adds it to the AssetLibrary under the component's
    // EXISTING assetID every frame (see the material pass in Renderer.h), which is what actually
    // recompiles it. Minting a new id here would orphan the old asset entry and its shader bucket.
    static void ShaderPropertyDraw(char* p)
    {
        Shader* shader = (Shader*)p;

        struct ShaderFile
        {
            String path;
            std::vector<ShaderLoader::Variation> variations;
        };
        // Scanned once (~25 file reads). Files declaring no variation (common.hlsl, structs.hlsl,
        // ...) are dropped: picking one could only ever build an uncompilable path. Shaders
        // hot-reload, so a #pragma can appear while the editor runs -- hence the rescan button
        // rather than a cache that can only go stale.
        static std::vector<ShaderFile> shaderFiles;
        static bool scanned = false;
        if (!scanned)
        {
            scanned = true;
            std::error_code ec;
            for (auto& entry : std::filesystem::directory_iterator((std::string)ShaderLoader::shaderRoot, ec))
            {
                if (entry.is_directory() || entry.path().extension() != ".hlsl")
                    continue;
                ShaderFile shaderFile;
                shaderFile.path = String(ShaderLoader::shadersPath + entry.path().filename().string());
                assetLibrary.shaderLoader.ListVariations(shaderFile.path, shaderFile.variations);
                if (!shaderFile.variations.empty())
                    shaderFiles.push_back(shaderFile);
            }
        }

        // split the current path so both combos open on whatever is already set
        String current(shader->path);
        size_t separator = current.find("|");
        String file = separator == String::npos ? current : String(current.substr(0, separator));
        String variation = separator == String::npos ? String() : String(current.substr(separator + 1));

        ShaderFile* pickedFile = nullptr;
        for (auto& shaderFile : shaderFiles)
            if (shaderFile.path.ToLower() == file.ToLower()) // hardcoded paths don't all match the file's case
                pickedFile = &shaderFile;

        if (ImGui::BeginCombo("file", file.size() > 0 ? file.c_str() : "<none>"))
        {
            for (uint i = 0; i < (uint)shaderFiles.size(); i++)
            {
                ImGui::PushID(i);
                if (ImGui::Selectable(shaderFiles[i].path.c_str(), &shaderFiles[i] == pickedFile))
                {
                    // every listed file has at least one variation (see the scan above), so take
                    // the first: "<file>|" on its own is not a loadable path
                    String path = shaderFiles[i].path + "|" + shaderFiles[i].variations[0].name;
                    strcpy_s(shader->path, ECS_SHADER_PATH, path.c_str());
                }
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }

        bool variationFound = false;
        if (ImGui::BeginCombo("variation", variation.size() > 0 ? variation.c_str() : "<none>"))
        {
            if (pickedFile != nullptr)
            {
                for (uint i = 0; i < (uint)pickedFile->variations.size(); i++)
                {
                    auto& v = pickedFile->variations[i];
                    // a variation declared in an #include compiles through the includer too, but
                    // say where it came from so it doesn't look like a stray entry
                    String label = v.file == pickedFile->path
                        ? String(std::format("{} ({})", v.name.c_str(), v.stage.c_str()))
                        : String(std::format("{} ({}, from {})", v.name.c_str(), v.stage.c_str(), v.file.c_str()));
                    ImGui::PushID(i);
                    if (ImGui::Selectable(label.c_str(), v.name == variation))
                    {
                        String path = pickedFile->path + "|" + v.name;
                        strcpy_s(shader->path, ECS_SHADER_PATH, path.c_str());
                    }
                    ImGui::PopID();
                }
            }
            ImGui::EndCombo();
        }
        if (pickedFile != nullptr)
            for (auto& v : pickedFile->variations)
                variationFound |= v.name == variation;

        // the combos can't express every path (a shader outside src\Shaders, a file the scan
        // predates), so the raw string stays editable -- and says so when it doesn't resolve
        ImGui::InputText("path", shader->path, ECS_SHADER_PATH);
        if (!variationFound && current.size() > 0)
            ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), pickedFile == nullptr ? "unknown shader file" : "no such variation in that file");
        if (ImGui::SmallButton("rescan"))
        {
            shaderFiles.clear();
            scanned = false;
        }
    }
}

// ---------------- custom property drawers ----------------
// The components whose window needs more than DefaultPropertyDraw (buttons, read-outs, a bit-flag
// editor). Here, after every system, so they reach any of them without forward declarations.
namespace Components
{
    // `flags` is a BitFlags<Flags>, which the metadata can only describe as _raw -- so
    // DefaultPropertyDraw shows nothing at all for this component. One checkbox per bit instead.
    //
    // Two things this window cannot change, both by design:
    //  - State is a transient COMPONENT (State::transient, World.h), so nothing edited here is written
    //    to the .seed -- these bits are runtime scratch, they always come back at their default.
    //  - a dirty bit unchecked here is ORed straight back on: the property window sets
    //    instanceDirty|physicsDirty|constraintDirty whenever a drawer changed its component's bytes
    //    (PropertyWindow, right after the PropertyDraw call), and unchecking one IS such a change. So the
    //    dirty checkboxes are for RAISING a bit (forcing a re-sync); clearing is the consumer's job
    //    and happens on its own next frame.
    static void StatePropertyDraw(char* p)
    {
        State* state = (State*)p;

        struct FlagRow { State::Flags bit; const char* name; const char* tooltip; };
        const FlagRow rows[] =
        {
            { State::Flags::loaded,          "loaded",          "Set by MainView::UpdateInstances (Renderer.h) the first frame the instance is fully uploaded (mesh, material and shader all resolved)." },
            { State::Flags::instanceDirty,   "instanceDirty",   "Re-upload the instance. Cleared by MainView::UpdateInstances (Renderer.h), its only reader." },
            { State::Flags::BLAS,            "BLAS",            "Declared but unused -- nothing in the engine reads it today." },
            { State::Flags::transient,       "transient",       "Regenerated every frame by a system (terrain quadtree instances, editor camera): SaveEntities skips the entity entirely, so it is never written to a .seed." },
            { State::Flags::physicsDirty,    "physicsDirty",    "Re-apply the body properties, recreating the body when motionType changed. Cleared by Physics::Sync (Physic.h)." },
            { State::Flags::constraintDirty, "constraintDirty", "Rebuild the constraint. Cleared by Physics::SyncConstraints, which runs AFTER Sync -- which is why it cannot share physicsDirty." },
        };

        for (uint i = 0; i < ARRAYSIZE(rows); i++)
        {
            bool on = state->flags.IsSet(rows[i].bit);
            if (ImGui::Checkbox(rows[i].name, &on))
            {
                if (on) state->flags.Set(rows[i].bit);
                else    state->flags.Unset(rows[i].bit);
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", rows[i].tooltip);
        }

        ImGui::Spacing();
        // The same three bits the property window raises on any edit -- here without having to
        // actually change something, to re-push an entity through the instance and physics syncs.
        if (ImGui::Button("Force re-sync"))
        {
            state->flags.Set(State::Flags::instanceDirty);
            state->flags.Set(State::Flags::physicsDirty);
            state->flags.Set(State::Flags::constraintDirty);
        }
        ImGui::SameLine();
        ImGui::TextDisabled("raw 0x%02X", state->flags.ToRaw());
    }

    // Terrain: the fields, plus a "Build Grid Mesh" button (MeshLoader, Loading.h).
    static void TerrainPropertyDraw(char* p)
    {
        DefaultPropertyDraw(Terrain::mask, p);

        Terrain* t = (Terrain*)p;
        if (ImGui::Button("Build Grid Mesh"))
            t->gridMesh = assetLibrary.meshLoader.BuildTerrainGridMesh(t->gridSpacing, t->gridSize);
    }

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
        RCBuggySim::Runtime* rt = ent.IsValid() ? world.GetSystem<RCBuggySim::Manager>().Find(ent) : nullptr;
        if (rt == nullptr || !rt->built)
        {
            ImGui::TextDisabled("no car built");
            ImGui::SetItemTooltip("Needs Transform, a Dynamic RigidBody, a CollisionShape, RCBuggy and RCBuggyGeometry\non the same entity. The log says what failed.");
            return;
        }
        const RCBuggySim::Params& P = rt->P;
        double rollout = 2 * RCBuggySim::pi * P.end[1].radius / P.gearTotal * 1000.0;
        double topSpeed = P.batteryVoltage * P.kvRad / P.gearTotal * P.end[1].radius * 3.6;
        ImGui::Text("rollout %.1f mm/motor rev, no-load top speed %.0f km/h", rollout, topSpeed);
        for (int end = 0; end < 2; end++)
        {
            const RCBuggySim::EndParams& E = P.end[end];
            double wheelRate = E.springRate * E.motionRatio * E.motionRatio;
            double sprung = E.staticLoad / 9.81 - E.unsprungMass;
            double freq = sprung > 0 ? sqrt(wheelRate / sprung) / (2 * RCBuggySim::pi) : 0;
            double zeta = sprung > 0 ? E.dampLinear * E.motionRatio * E.motionRatio / (2 * sqrt(wheelRate * sprung)) : 0;
            ImGui::Text("%s: camber link %.1f mm%s, motion ratio %.2f, preload %.1f N, %.1f Hz, damping %.2f",
                end == 0 ? "front" : "rear", E.table.camberLinkLength * 1000.0,
                end == 0 ? std::format(", steering link {:.1f} mm", E.table.tieRodLength * 1000.0).c_str() : "",
                E.motionRatio, E.springForceStatic, freq, zeta);
        }
        ImGui::Text("full lock: inside %.1f deg, outside %.1f deg", P.end[0].table.steerAtFullLock[0] * 180 / RCBuggySim::pi, -P.end[0].table.steerAtFullLock[1] * 180 / RCBuggySim::pi);

        ImGui::SeparatorText("live");
        ImGui::Text("%.1f km/h, motor %.0f rpm, %.0f A%s", rt->forwardSpeed * 3.6f, rt->motorRPM, rt->motorCurrent, rt->slipping ? ", slipper slipping" : "");
        const char* names[4] = { "FL", "FR", "RL", "RR" };
        for (int i = 0; i < 4; i++)
        {
            const RCBuggySim::Corner& c = rt->corner[i];
            ImGui::Text("%s %s %5.1f N  travel %+5.1f mm  camber %+5.1f  slip %+5.2f / %+5.1f deg", names[i], c.contact ? "on " : "air",
                c.load, c.travel, c.camber, c.slipRatio, c.slipAngle * 180.0f / 3.14159265f);
        }
    }

    // Track: editor / rebuild buttons, the fields, and the jumps (arrays edited one jump at a time).
    static void TrackPropertyDraw(char* p)
    {
        Track& t = *(Track*)p;
        World::Entity ent = editorState.selectedObject;
        bool isSelected = ent.IsValid() && ent.Has<Track>() && &ent.Get<Track>() == &t;

        if (isSelected)
        {
            if (ImGui::Button("Open track editor"))
                trackEditorWindow.Edit(ent, t.pointCount == 0 ? TrackEditorWindow::Mode::draw : TrackEditorWindow::Mode::edit);
            ImGui::SameLine();
            if (ImGui::Button("Rebuild"))
                world.GetSystem<Systems::TrackBuilder>().RequestRebuild(ent);
            if (auto* rec = world.GetSystem<Systems::TrackBuilder>().Find(ent); rec && rec->build)
                ImGui::TextDisabled("%s", rec->build->message.c_str());
            TrackFile::DrawButtons(ent, false);
        }
        ImGui::Text("%u points, %u jumps", t.pointCount, t.jumpCount);

        DefaultPropertyDraw(Track::mask, p);

        if (BeginPropertyGroup("Jumps", false))
        {
            for (uint j = 0; j < t.jumpCount; j++)
            {
                char label[64];
                snprintf(label, sizeof(label), "Jump %u", j);
                if (ImGui::TreeNode(label))
                {
                    TrackDrawJumpParams(t, j);
                    if (ImGui::Button("delete"))
                    {
                        TrackDeleteJump(t, j);
                        ImGui::TreePop();
                        break;
                    }
                    ImGui::TreePop();
                }
            }
            if (t.jumpCount < TRACK_MAX_JUMPS && ImGui::Button("add jump"))
            {
                uint j = t.jumpCount++;
                t.ResetJump(j);
            }
            EndPropertyGroup();
        }
    }

    // Gym: fit / rebuild buttons, then the fields.
    static void GymPropertyDraw(char* p)
    {
        Gym& g = *(Gym*)p;
        World::Entity ent = editorState.selectedObject;
        bool isSelected = ent.IsValid() && ent.Has<Gym>() && &ent.Get<Gym>() == &g;

        if (isSelected)
        {
            static float margin = 1.5f;
            World::Entity track = trackEditorWindow.target;
            if (!track.IsValid() || !track.Has<Track>())
            {
                track = world.First(Track::mask | Transform::mask);
            }
            ImGui::BeginDisabled(!track.IsValid());
            if (ImGui::Button("Fit around track"))
                FitGymAroundTrack(ent, track, margin);
            ImGui::EndDisabled();
            ImGui::SetItemTooltip("Centre the gym on the track (the one in the Track Editor, else the first one) and size it to its bounds plus the margin.");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(80.0f);
            ImGui::DragFloat("margin", &margin, 0.05f, 0.0f, 20.0f, "%.2f m");
            ImGui::SameLine();
            if (ImGui::Button("Rebuild"))
                world.GetSystem<Systems::TrackBuilder>().RequestRebuild(ent, true);
            if (auto* rec = world.GetSystem<Systems::TrackBuilder>().Find(ent, true); rec && rec->build)
                ImGui::TextDisabled("%s", rec->build->message.c_str());
            TrackFile::DrawButtons(ent, true);
        }

        DefaultPropertyDraw(Gym::mask, p);
    }
}

// InitKnownComponents() is declared in ComponentMetaData.h, included from World.h.
class PropertyWindow : public EditorWindow
{
    int componentAddIndex = 0;
    unsigned int getFirstSetBitPos(int n)
    {
        return (uint)log2(n & -n) + 1;
    }
public:
    PropertyWindow() : EditorWindow("Property") {}

    void Update() override final
    {
        ZoneScoped;
        if (!ImGui::Begin("PropertyWindow", &isOpen, ImGuiWindowFlags_None))
        {
            ImGui::End();
            return;
        }

        InitKnownComponents();

        if (!editorState.selectedObject.IsValid())
        {
            ImGui::End();
            return;
        }

        if (editorState.selectedObject != entityInvalid)
        {
            if (editorState.selectedObject.Has<Components::Name>())
            {
                ImGui::InputText("##Name", editorState.selectedObject.Get<Components::Name>().name, ECS_NAME_LENGTH);
            }

            if (ImGui::Button("Clone"))
            {
                World::Entity clone = editorState.selectedObject.Clone("dup", false);
                editorState.selectedObject = clone;
                editorState.dirtyHierarchy = true;
            }
            /*
            ImGui::SameLine();
            if (ImGui::Button("Clone lot"))
            {
                for (uint i = 0; i < 100000; i++)
                {
                    World::Entity clone = editorState.selectedObject.Clone("dup", false);
                    auto& trans = clone.Get<Components::Transform>();
                    trans.position.x = Rand01() * 100.0f - 50.0f;
                    trans.position.y = Rand01() * 100.0f - 50.0f;
                    trans.position.z = Rand01() * 100.0f - 50.0f;
                    editorState.selectedObject = clone;
                }
                editorState.dirtyHierarchy = true;
            }
            */
            ImGui::SameLine();
            // Split buttons (DropDownButton): the chevron picks the mode, the main part runs it.
            // "+C" in a button label = the mode that also applies to the children.
            static int deleteMode = 1;
            static const char* deleteItems[] = { "This entity only", "This entity + all children" };
            static const char* deleteLabels[] = { "Delete", "Delete+C" };
            static const char* deleteTips[] = {
                "Delete this entity only. Its children stay (they show up at the hierarchy root).",
                "Delete this entity and all its descendants." };
            int deleteChoice = DropDownButton("delete", deleteMode, deleteItems, deleteLabels, 2, deleteTips);
            if (deleteChoice >= 0)
            {
                if (deleteChoice == 1)
                {
                    // Collected before releasing; Release is deferred, so the handles stay valid meanwhile.
                    for (auto& e : CollectHierarchy(editorState.selectedObject))
                        World::Entity(e).Release();
                }
                else
                {
                    editorState.selectedObject.Release();
                }
                editorState.selectedObject = entityInvalid;
                editorState.dirtyHierarchy = true;

                ImGui::End();
                return;
            }
            ImGui::SameLine();
            static int staticMode = 1;
            static const char* staticItems[] = { "This entity only", "This entity + all children with a mesh" };
            static const char* staticLabels[] = { "Static", "Static+C" };
            static const char* staticTips[] = {
                "Make this a STATIC rigid body with a concave Mesh collider, taken from its rendered mesh.\nAdds RigidBody / CollisionShape with sane defaults if missing; keeps values you already tuned.",
                "Make this entity and every descendant with a mesh STATIC rigid bodies with concave Mesh colliders, taken from their rendered meshes.\nAdds RigidBody / CollisionShape with sane defaults if missing; keeps values you already tuned." };
            int staticChoice = DropDownButton("static", staticMode, staticItems, staticLabels, 2, staticTips);
            if (staticChoice >= 0)
            {
                if (staticChoice == 1)
                    SetPhysicsPresetRecursive(editorState.selectedObject, 0 /*Static*/, 5 /*Mesh*/);
                else
                    SetPhysicsPreset(editorState.selectedObject, 0 /*Static*/, 5 /*Mesh*/);
                editorState.dirtyHierarchy = true;
            }
            ImGui::SameLine();
            static int dynamicMode = 1;
            static const char* dynamicItems[] = { "This entity only", "One body + convex hull per child mesh" };
            static const char* dynamicLabels[] = { "Dynamic", "Dynamic+C" };
            static const char* dynamicTips[] = {
                "Make this a DYNAMIC rigid body with a ConvexHull collider, taken from its rendered mesh.\nAdds RigidBody / CollisionShape with sane defaults if missing; keeps values you already tuned.",
                "Make this ONE dynamic rigid body whose collider is a compound of a ConvexHull per mesh in its hierarchy.\nChildren get a CollisionShape only (no RigidBody), which joins this body; any child RigidBody is removed." };
            int dynamicChoice = DropDownButton("dynamic", dynamicMode, dynamicItems, dynamicLabels, 2, dynamicTips);
            if (dynamicChoice >= 0)
            {
                if (dynamicChoice == 1)
                    SetPhysicsPresetDynamicCompound(editorState.selectedObject);
                else
                    SetPhysicsPreset(editorState.selectedObject, 2 /*Dynamic*/, 4 /*ConvexHull*/);
                editorState.dirtyHierarchy = true;
            }

            uint pushID = 0;
            for (uint i = 0; i < knownComponents.size(); i++)
            {
                Components::Mask mask = knownComponents[i].mask;
                mask &= ~Components::Name::mask; // exclude name component from properties window
                mask &= ~Components::Entity::mask; // exclude entity component from properties window

                if ((editorState.selectedObject.GetMask() & mask) != 0)
                {
                    ImGui::PushID(pushID++);

                    auto& metaData = knownComponents[i];
                    char* cmpData = editorState.selectedObject.Get(Components::MaskToBucket(metaData.mask));
                    bool isopen = ImGui::CollapsingHeader(metaData.name.c_str(), ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_AllowItemOverlap);
                    ImGui::SameLine();
                    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize("Delete").x - 25);
                    if (ImGui::Button("Delete"))
                    {
                        editorState.selectedObject.Remove(knownComponents[i].mask);
                        ImGui::PopID();
                        editorState.dirtyHierarchy = true;
                        break;
                    }
                    if (isopen)
                    {
                        uint editStride = Components::strides[Components::MaskToBucket(metaData.mask)];
                        static std::vector<char> editSnapshot;
                        editSnapshot.assign(cmpData, cmpData + editStride);

                        if (metaData.PropertyDraw != nullptr)
                        {
                            metaData.PropertyDraw(cmpData);
                        }
                        else
                        {
                            DefaultPropertyDraw(metaData.mask, cmpData);
                        }

                        if (memcmp(editSnapshot.data(), cmpData, editStride) != 0)
                        {
                            // All of them, because this code has no idea which component it just drew.
                            // Each consumer clears its own bit.
                            auto& state = editorState.selectedObject.Get<Components::State>();
                            state.flags |= Components::State::Flags::instanceDirty;
                            state.flags |= Components::State::Flags::physicsDirty;
                            state.flags |= Components::State::Flags::constraintDirty;
                            state.flags |= Components::State::Flags::vehicleDirty;

                            // Mesh data (noRayTracing) is baked into each referencing instance's
                            // rtFlags by UpdateInstances, which only revisits dirty instances
                            if (metaData.mask == Components::Mesh::mask)
                            {
                                World::EntityList result = world.Query(Components::Instance::mask, 0, false);
                                for (uint r = 0; r < result.size(); r++)
                                {
                                    if (World::Entity(result[r].Get<Components::Instance>().mesh) == editorState.selectedObject)
                                        result[r].Get<Components::State>().flags |= Components::State::Flags::instanceDirty;
                                }
                            }
                        }
                    }
                    // outside "if (isopen)": a collapsed component pushed its id too
                    ImGui::PopID();
                }
            }

            ImGui::Separator();
            editorState.dirtyHierarchy |= ImGui::Combo("##AddComp", &componentAddIndex, [](void* data, int n) { return (*(std::vector<ComponentInfo>*)data)[n].name.c_str(); }, (void*)&knownComponents, (uint)knownComponents.size());
            ImGui::SameLine();
            if (ImGui::Button("add"))
            {
                AddComponentIfMissing(editorState.selectedObject, knownComponents[componentAddIndex].mask);
                editorState.dirtyHierarchy = true;
            }
        }

        ImGui::End();
    }
};
PropertyWindow propertyWindow;

class Guizmo : public EditorWindow
{
public:
    Guizmo() : EditorWindow("Guizmo")
    {
        isOpen = true;
    }

    void SetWorldPositionRotationScale(World::Entity ent, float3 position, quaternion rotation, float3 scale)
    {
        Components::Transform& t = ent.Get<Components::Transform>();
        Components::Parent* par = 0;
        if (ent.Has<Components::Parent>())
        {
            par = &ent.Get<Components::Parent>();
        }
        if (par != NULL && par->entity.IsValid())
        {
            World::Entity parentEnt = par->entity.Get();
            float4x4 parentMatrix = ComputeWorldMatrix(parentEnt);
            float4x4 invParentMat = inverse(parentMatrix);

            float4x4 rotationMat;
            float4x4 translationMat;
            float4x4 scaleMat;

            translationMat = float4x4(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, position.x, position.y, position.z, 1);
            rotationMat = float4x4(normalize(rotation));
            scaleMat = float4x4(scale.x, 0, 0, 0, 0, scale.y, 0, 0, 0, 0, scale.z, 0, 0, 0, 0, 1);

            float4x4 matrix = mul(scaleMat, mul(rotationMat, translationMat));

            float3x3 rotNormalized = mul(float3x3(matrix), inverse(float3x3(parentMatrix)));
            rotNormalized[0] = normalize(rotNormalized[0]);
            rotNormalized[1] = normalize(rotNormalized[1]);
            rotNormalized[2] = normalize(rotNormalized[2]);
            rotation = normalize(MatrixToQuaternion(rotNormalized));

            matrix = mul(matrix, invParentMat);

            scale = float3(length(matrix[0].xyz), length(matrix[1].xyz), length(matrix[2].xyz));
            position = matrix[3].xyz;
        }
        t.position = position;
        t.rotation = normalize(rotation);
        t.scale = scale;
        t.version++;

        auto& state = ent.Get<Components::State>();
        state.flags |= Components::State::Flags::instanceDirty;
    }

    void EditTransform(const float4x4& cameraView, const float4x4& cameraProj, World::Entity selectedObject)
    {
        static ImGuizmo::OPERATION mCurrentGizmoOperation(ImGuizmo::TRANSLATE);
        static ImGuizmo::MODE mCurrentGizmoMode(ImGuizmo::WORLD);
        if (ImGui::IsKeyPressed(ImGuiKey_Z))
            mCurrentGizmoOperation = ImGuizmo::TRANSLATE;
        if (ImGui::IsKeyPressed(ImGuiKey_X))
            mCurrentGizmoOperation = ImGuizmo::ROTATE;
        if (ImGui::IsKeyPressed(ImGuiKey_C))
            mCurrentGizmoOperation = ImGuizmo::SCALE;
        if (ImGui::IsKeyPressed(ImGuiKey_V))
            mCurrentGizmoMode = mCurrentGizmoMode == ImGuizmo::LOCAL ? ImGuizmo::WORLD : ImGuizmo::LOCAL;
        /*
        if (ImGui::RadioButton("Translate", mCurrentGizmoOperation == ImGuizmo::TRANSLATE))
            mCurrentGizmoOperation = ImGuizmo::TRANSLATE;
        ImGui::SameLine();
        if (ImGui::RadioButton("Rotate", mCurrentGizmoOperation == ImGuizmo::ROTATE))
            mCurrentGizmoOperation = ImGuizmo::ROTATE;
        ImGui::SameLine();
        if (ImGui::RadioButton("Scale", mCurrentGizmoOperation == ImGuizmo::SCALE))
            mCurrentGizmoOperation = ImGuizmo::SCALE;
        float matrixTranslation[3], matrixRotation[3], matrixScale[3];
        ImGuizmo::DecomposeMatrixToComponents(matrix.m16, matrixTranslation, matrixRotation, matrixScale);
        ImGui::InputFloat3("Tr", matrixTranslation, 3);
        ImGui::InputFloat3("Rt", matrixRotation, 3);
        ImGui::InputFloat3("Sc", matrixScale, 3);
        ImGuizmo::RecomposeMatrixFromComponents(matrixTranslation, matrixRotation, matrixScale, matrix.m16);

        if (mCurrentGizmoOperation != ImGuizmo::SCALE)
        {
            if (ImGui::RadioButton("Local", mCurrentGizmoMode == ImGuizmo::LOCAL))
                mCurrentGizmoMode = ImGuizmo::LOCAL;
            ImGui::SameLine();
            if (ImGui::RadioButton("World", mCurrentGizmoMode == ImGuizmo::WORLD))
                mCurrentGizmoMode = ImGuizmo::WORLD;
        }
        static bool useSnap(false);
        if (ImGui::IsKeyPressed(83))
            useSnap = !useSnap;
        ImGui::Checkbox("", &useSnap);
        ImGui::SameLine();
        vec_t snap;
        switch (mCurrentGizmoOperation)
        {
        case ImGuizmo::TRANSLATE:
            snap = config.mSnapTranslation;
            ImGui::InputFloat3("Snap", &snap.x);
            break;
        case ImGuizmo::ROTATE:
            snap = config.mSnapRotation;
            ImGui::InputFloat("Angle Snap", &snap.x);
            break;
        case ImGuizmo::SCALE:
            snap = config.mSnapScale;
            ImGui::InputFloat("Scale Snap", &snap.x);
            break;
        }
        */

        ImGuizmo::BeginFrame();
        ImGuiIO& io = ImGui::GetIO();
        ImGuizmo::SetRect(0, 0, io.DisplaySize.x, io.DisplaySize.y);

        float4x4 worldMatrix = ComputeWorldMatrix(selectedObject);

        float view[16];
        store(inverse(cameraView), view);
        float proj[16];
        store(cameraProj, proj);
        float world[16];
        store(worldMatrix, world);

        bool manipulated = ImGuizmo::Manipulate(view, proj, mCurrentGizmoOperation, mCurrentGizmoMode, world, NULL, NULL);// useSnap ? &snap.x : NULL);

        if (manipulated)
        {
            float matrixTranslation[3], matrixRotation[3], matrixScale[3];
            ImGuizmo::DecomposeMatrixToComponents(world, matrixTranslation, matrixRotation, matrixScale);
            float4x4 worldMat;
            load(worldMat, world);
            worldMat[0] = normalize(worldMat[0]);
            worldMat[1] = normalize(worldMat[1]);
            worldMat[2] = normalize(worldMat[2]);
            // Only the channel the gizmo edits is taken from the decomposed matrix: reading the others back
            // every drag frame feeds the matrix rounding error into them (scale drifting while moving/rotating)
            Components::Transform before = selectedObject.Get<Components::Transform>();
            SetWorldPositionRotationScale(selectedObject, float3(matrixTranslation[0], matrixTranslation[1], matrixTranslation[2]), MatrixToQuaternion(float3x3(worldMat)), float3(matrixScale[0], matrixScale[1], matrixScale[2]));
            Components::Transform& t = selectedObject.Get<Components::Transform>();
            if (mCurrentGizmoOperation != ImGuizmo::TRANSLATE)
                t.position = before.position;
            if (mCurrentGizmoOperation != ImGuizmo::ROTATE)
                t.rotation = before.rotation;
            if (mCurrentGizmoOperation != ImGuizmo::SCALE)
                t.scale = before.scale;
        }

    }

    // World-space line drawn always-on-top (ImGui background list), projected with the editor camera;
    // skipped when an end is behind the camera
    void DrawWorldLine(float3 a, float3 b, ImU32 col)
    {
        float4x4 viewProj = mainViewCamera.viewProj;
        ImVec2 disp = ImGui::GetIO().DisplaySize;
        auto W2S = [&](float3 p, ImVec2& out) -> bool
            {
                float4 cp = mul(float4(p, 1), viewProj); // row-vector convention (engine uses mul(vec, mat))
                float w = (float)cp.w;
                if (w <= 1e-4f) return false;
                float nx = (float)cp.x / w;
                float ny = (float)cp.y / w;
                out = ImVec2((nx * 0.5f + 0.5f) * disp.x, (1.0f - (ny * 0.5f + 0.5f)) * disp.y);
                return true;
            };
        ImVec2 sa, sb;
        if (W2S(a, sa) && W2S(b, sb))
            ImGui::GetBackgroundDrawList()->AddLine(sa, sb, col, 1.5f);
    }

    // Three axis-aligned great circles
    void DrawWireSphere(float3 center, float r, ImU32 col)
    {
        const float twoPi = 6.28318530718f;
        const int seg = 32;
        float3 axes[3][2] = { { float3(1, 0, 0), float3(0, 1, 0) }, { float3(0, 1, 0), float3(0, 0, 1) }, { float3(0, 0, 1), float3(1, 0, 0) } };
        for (auto& ab : axes)
        {
            float3 prev = center + ab[0] * r;
            for (int i = 1; i <= seg; i++)
            {
                float t = twoPi * (float)i / (float)seg;
                float3 cur = center + (ab[0] * cosf(t) + ab[1] * sinf(t)) * r;
                DrawWorldLine(prev, cur, col);
                prev = cur;
            }
        }
    }

    // Selected FogVolume: its sphere, with the same radius scaling as MainView::UpdateFogVolumes
    void DrawFogVolumeGizmo(World::Entity sel)
    {
        auto& v = sel.Get<Components::FogVolume>();
        float4x4 world = ComputeWorldMatrix(sel);
        float scale = std::max(std::max((float)length(world[0].xyz), (float)length(world[1].xyz)), (float)length(world[2].xyz));
        DrawWireSphere(world[3].xyz, v.radius * scale, IM_COL32(120, 200, 255, 255));
    }

    // Wireframe overlay of the selected RenderSettingsVolume's bounds + blend-falloff boundary.
    // Reads the same fields the blend uses (Renderer's UpdateRenderSettings) so the gizmo matches
    // the actual influence region.
    void DrawVolumeGizmo(World::Entity sel)
    {
        auto& v = sel.Get<Components::RenderSettingsVolume>();
        if (v.shape == 2) // Global / unbound: nothing to draw
            return;

        float4x4 world = ComputeWorldMatrix(sel);
        auto Line = [&](float3 a, float3 b, ImU32 col) { DrawWorldLine(a, b, col); };

        const ImU32 boundsCol = IM_COL32(255, 220, 40, 255);
        const ImU32 blendCol = IM_COL32(255, 220, 40, 90);

        float3 center = world[3].xyz;

        if (v.shape == 1) // Sphere: center + radius, ignores rotation/scale (matches the blend)
        {
            DrawWireSphere(center, v.radius, boundsCol);
            if (v.blendDistance > 0.0f)
                DrawWireSphere(center, v.radius + v.blendDistance, blendCol);
        }
        else // Box (shape==0): OBB from the Transform (half along axis i = length(world[i])*0.5)
        {
            float3 ax = world[0].xyz, ay = world[1].xyz, az = world[2].xyz;
            auto box = [&](float3 hx, float3 hy, float3 hz, ImU32 col)
                {
                    float3 corner[8];
                    for (int i = 0; i < 8; i++)
                    {
                        float sx = (i & 1) ? 1.0f : -1.0f;
                        float sy = (i & 2) ? 1.0f : -1.0f;
                        float sz = (i & 4) ? 1.0f : -1.0f;
                        corner[i] = center + hx * sx + hy * sy + hz * sz;
                    }
                    for (int i = 0; i < 8; i++)
                        for (int j = i + 1; j < 8; j++)
                        {
                            int d = i ^ j;
                            if (d == 1 || d == 2 || d == 4) Line(corner[i], corner[j], col); // 12 edges
                        }
                };
            box(ax * 0.5f, ay * 0.5f, az * 0.5f, boundsCol);
            if (v.blendDistance > 0.0f)
            {
                float bd = v.blendDistance;
                box(ax * 0.5f + normalize(ax) * bd, ay * 0.5f + normalize(ay) * bd, az * 0.5f + normalize(az) * bd, blendCol);
            }
        }
    }

    void Update() override final
    {
        ZoneScoped;
        if (editorState.selectedObject.IsValid() && editorState.selectedObject.Has<Components::Transform>())
            EditTransform(mainViewCamera.view_inv, mainViewCamera.proj, editorState.selectedObject);
        if (editorState.selectedObject.IsValid() && editorState.selectedObject.Has<Components::RenderSettingsVolume>())
            DrawVolumeGizmo(editorState.selectedObject);
        if (editorState.selectedObject.IsValid() && editorState.selectedObject.Has<Components::FogVolume>())
            DrawFogVolumeGizmo(editorState.selectedObject);
        if (editorState.selectedObject.IsValid() && (editorState.selectedObject.Has<Components::StartLine>() || editorState.selectedObject.Has<Components::Checkpoint>()))
            StartLineGizmo(editorState.selectedObject, [&](float3 a, float3 b, ImU32 col) { DrawWorldLine(a, b, col); });
        // the selected track's points, editable in the viewport (Track.h)
        if (editorState.selectedObject.IsValid() && editorState.selectedObject.Has<Components::Track>())
            trackGizmo3D.Update(editorState.selectedObject, ImGuizmo::IsOver());
        else
            world.GetSystem<Systems::TrackBuilder>().interacting3D = false;
    }
};
Guizmo guizmo;

class ECSWindow : public EditorWindow
{
public:
    ECSWindow() : EditorWindow("ECS") {}

    void Update() override final
    {
        ZoneScoped;
        if (!ImGui::Begin("ECS", &isOpen, ImGuiWindowFlags_None))
        {
            ImGui::End();
            return;
        }

        if (ImGui::BeginTable("split", 2, ImGuiTableFlags_Resizable))
        {
            ImGui::TableNextColumn();

            auto& slots = world.entitySlots;
            ImGui::Text(StringFormat("used slots {}", slots.size()).c_str());
            for (uint i = 0; i < slots.size(); i++)
            {
                ImGui::Text(StringFormat("    {} {} {} {}", (size_t)slots[i].permanent, (size_t)slots[i].rev, (size_t)slots[i].pool, (size_t)slots[i].index).c_str());
            }

            auto& freeslots = world.entityFreeSlots;
            ImGui::Text(StringFormat("free slots {}", freeslots.size()).c_str());
            for (uint i = 0; i < freeslots.size(); i++)
            {
                ImGui::Text(StringFormat("    {}", (size_t)freeslots[i]).c_str());
            }

            ImGui::TableNextColumn();

            auto& components = world.components;
            ImGui::Text(StringFormat("components {}", components.size()).c_str());
            for (uint i = 0; i < components.size(); i++)
            {
                String cmps;
                for (uint bitIdx = 1; bitIdx < Components::componentMaxCount; bitIdx++)
                {
                    if (components[i].mask.test(bitIdx))
                    {
                        cmps += Components::names[bitIdx] + " ";
                    }
                }
                ImGui::Text(StringFormat("    {} {}", (size_t)components[i].count, cmps.c_str()).c_str());
            }

            ImGui::EndTable();
        }

        ImGui::End();
    }
};
ECSWindow ecsWindow;

class LightsWindow : public EditorWindow
{
public:
    LightsWindow() : EditorWindow("Lights") {}
    void Update() override final
    {
        ZoneScoped;
        if (!ImGui::Begin("Lights", &isOpen, ImGuiWindowFlags_None))
        {
            ImGui::End();
            return;
        }

        // Intensity is in Blender's units, so there is nothing to convert and no
        // unit picker: a sun is irradiance in W/m^2, a point or spot light is
        // radiant power in watts.
        ImGui::TextDisabled("intensity: sun = W/m^2, point/spot = W");

        ImGui::Separator();

        World::EntityList result = world.Query(Components::Light::mask, 0, true);

        if (result.empty())
        {
            ImGui::TextDisabled("No lights in scene.");
            ImGui::End();
            return;
        }

        if (ImGui::BeginTable("lightsTable", 8,
            ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
            ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_ScrollY))
        {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 1.0f);
            ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed, 110.0f);
            ImGui::TableSetupColumn("Color", ImGuiTableColumnFlags_WidthFixed, 200.0f);
            ImGui::TableSetupColumn("Intensity", ImGuiTableColumnFlags_WidthFixed, 90.0f);
            ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, 80.0f);
            ImGui::TableSetupColumn("Range", ImGuiTableColumnFlags_WidthFixed, 80.0f);
            ImGui::TableSetupColumn("Angle", ImGuiTableColumnFlags_WidthFixed, 80.0f);
            ImGui::TableSetupColumn("Shadow", ImGuiTableColumnFlags_WidthFixed, 55.0f);
            ImGui::TableHeadersRow();

            for (uint i = 0; i < (uint)result.size(); i++)
            {
                ImGui::PushID((int)i);
                ImGui::TableNextRow();

                auto& light = result[i].Get<Components::Light>();

                // Name (click to select the entity)
                ImGui::TableSetColumnIndex(0);
                char nameLabel[ECS_NAME_LENGTH + 8];
                if (result[i].Has<Components::Name>())
                    strcpy(nameLabel, result[i].Get<Components::Name>().name);
                else
                    sprintf(nameLabel, "Light %u", i);
                if (ImGui::Selectable(nameLabel, editorState.selectedObject == result[i]))
                    editorState.selectedObject = result[i];

                // Type
                ImGui::TableSetColumnIndex(1);
                ImGui::SetNextItemWidth(-1);
                int typeIdx = (int)light.type;
                const char* typeNames[] = { "Directional", "Spot", "Point" };
                if (ImGui::Combo("##type", &typeIdx, typeNames, 3))
                    light.type = (HLSL::LightType)typeIdx;

                // Color (HDR float RGB)
                ImGui::TableSetColumnIndex(2);
                ImGui::SetNextItemWidth(-1);
                float col[3] = { light.color.x, light.color.y, light.color.z };
                if (ImGui::ColorEdit3("##color", col,
                    ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR))
                {
                    light.color.x = col[0];
                    light.color.y = col[1];
                    light.color.z = col[2];
                }

                // Intensity (color.w)
                ImGui::TableSetColumnIndex(3);
                ImGui::SetNextItemWidth(-1);
                ImGui::DragFloat("##intensity", &light.color.w,
                    0.05f, 0.0f, 1000000.0f, "%.3f", ImGuiSliderFlags_Logarithmic);

                // Size
                ImGui::TableSetColumnIndex(4);
                ImGui::SetNextItemWidth(-1);
                ImGui::DragFloat("##size", &light.size, 0.01f, 0.0f, 1000000.0f);

                // Range
                ImGui::TableSetColumnIndex(5);
                ImGui::SetNextItemWidth(-1);
                ImGui::DragFloat("##range", &light.range, 0.05f, 0.0f, 1000000.0f);

                // Angle (spot outer cone). Stored in radians, like every angle that
                // reaches the shader; edited in degrees, which is what anyone reading
                // the row expects.
                ImGui::TableSetColumnIndex(6);
                ImGui::SetNextItemWidth(-1);
                float angleDegrees = light.angle * (180.0f / 3.14159265358979f);
                if (ImGui::DragFloat("##angle", &angleDegrees, 0.1f, 0.0f, 180.0f, "%.1f deg"))
                    light.angle = angleDegrees * (3.14159265358979f / 180.0f);

                // Cast shadow
                ImGui::TableSetColumnIndex(7);
                ImGui::Checkbox("##castShadow", &light.castShadow);

                ImGui::PopID();
            }
            ImGui::EndTable();
        }

        ImGui::End();
    }
};
LightsWindow lightsWindow;

class MainMenu : public EditorWindow
{
public:
    MainMenu() : EditorWindow("MainMenu") { isOpen = true; }

    // Opens the Save World browser, pointed at the loaded world's folder/name; else the project folder + Save.seed.
    static void OpenSaveWorldBrowser()
    {
        namespace fs = std::filesystem;
        fs::path base = editorState.currentWorldPath.empty()
            ? fs::path(project.projectDir.c_str()) / "Save.seed"
            : fs::path(editorState.currentWorldPath.c_str());
        fileBrowserWindow.OpenSave(base.parent_path().string(), base.filename().string(),
            { ".seed" }, [](String path) // non-capturing -> converts to the callback fn ptr
            {
                if (path.empty()) return; // cancelled / blank name
                world.Save(path);
                editorState.currentWorldPath = path; // remember for the next Save World
            });
    }

    void Update() override final
    {
        ZoneScoped;

        // Ctrl+S: save straight to the loaded world's file; ask for a name if there is none yet.
        if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S) && !fileBrowserWindow.isOpen)
        {
            if (editorState.currentWorldPath.empty())
                OpenSaveWorldBrowser();
            else
                world.Save(editorState.currentWorldPath);
        }

        if (ImGui::BeginMenuBar())
        {

            if (ImGui::BeginMenu("File"))
            {
                if (ImGui::MenuItem("Save Project"))
                {
                    project.Save();       // write the single project file
                }
                if (ImGui::MenuItem("Save World", "Ctrl+S"))
                {
                    OpenSaveWorldBrowser();
                }
                if (ImGui::MenuItem("Load World"))
                {
                    // Start in the loaded world's folder; else the project folder.
                    namespace fs = std::filesystem;
                    fs::path base = editorState.currentWorldPath.empty()
                        ? fs::path(project.projectDir.c_str()) / "Save.seed"
                        : fs::path(editorState.currentWorldPath.c_str());
                    fileBrowserWindow.OpenLoad(base.parent_path().string(), { ".seed" }, [](String path)
                        {
                            if (path.empty()) return; // cancelled
                            editorState.selectedObject = {};
                            //world.ClearImmediate();
                            editorState.currentWorldPath = path; // remember for Save/Load World
                            assetLibrary.LoadScene(path);
                            editorState.dirtyHierarchy = true;
                        });
                }
                if (ImGui::MenuItem("Add Prefab"))
                {
                    // additive: compose the current world with another .seed
                    world.Load("Save.seed");
                }
                if (ImGui::MenuItem("Save Selected As Prefab"))
                {
                    World::Entity sel = editorState.selectedObject;
                    if (sel.IsValid())
                    {
                        // Default to <project>/prefab/<entity name>.seed; the browser callback is a
                        // capture-less fn ptr, so the entity rides on a static (selection may change meanwhile).
                        namespace fs = std::filesystem;
                        fs::path dir = fs::path(project.projectDir.c_str()) / "prefab";
                        std::error_code ec;
                        fs::create_directories(dir, ec);
                        String defaultName = sel.Has<Components::Name>()
                            ? String(std::format("{}.seed", sel.Get<Components::Name>().name))
                            : String("Prefab.seed");
                        static World::Entity pendingPrefabRoot;
                        pendingPrefabRoot = sel;
                        fileBrowserWindow.OpenSave(dir.string(), defaultName, { ".seed" }, [](String path)
                            {
                                if (path.empty() || !pendingPrefabRoot.IsValid()) return; // cancelled / entity gone
                                world.SavePrefab(pendingPrefabRoot, path);
                            });
                    }
                }
                if (ImGui::MenuItem("Clear World"))
                {
                    world.Clear();
                }
                if (ImGui::MenuItem("Clean World (unused materials/textures)"))
                {
                    editorState.selectedObject = {}; // may be one of the released entities
                    world.CleanUnusedMaterialsAndTextures();
                    editorState.dirtyHierarchy = true;
                }
                ImGui::SetItemTooltip("Releases every Material and Texture entity that no other entity references\n(repeated until stable, so textures only used by removed materials go too).\nPermanent entities are kept. Save the world afterwards to make it stick.");
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Edit"))
            {
                if (ImGui::BeginMenu("New Entity"))
                {
                    if (ImGui::MenuItem("Empty"))
                    {
                        World::Entity ent;
                        editorState.selectedObject = ent.Make(Components::Entity::mask, "empty");
                        editorState.dirtyHierarchy = true;
                    }
                    if (ImGui::MenuItem("Light Directional"))
                    {
                        World::Entity ent;
                        editorState.selectedObject = ent.Make(Components::Light::mask | Components::Transform::mask, "Directional Light");
                        auto& trans = ent.Get<Components::Transform>();
                        trans.position = float3(0);
                        trans.rotation = quaternion(0.5, 0, 0, 0.866);
                        trans.scale = float3(1);
                        auto& light = ent.Get<Components::Light>();
                        light.color = float4(2, 1.75, 1.5, 1);
                        light.type = HLSL::LightType::Directional;
                        light.size = 0.025f;
                        light.castShadow = true;
                        editorState.dirtyHierarchy = true;
                    }
                    if (ImGui::MenuItem("Fog Volume"))
                    {
                        World::Entity ent;
                        editorState.selectedObject = ent.Make(Components::FogVolume::mask | Components::Transform::mask, "Fog Volume");
                        auto& trans = ent.Get<Components::Transform>();
                        trans.position = float3(0);
                        trans.rotation = quaternion::identity();
                        trans.scale = float3(1);
                        auto& volume = ent.Get<Components::FogVolume>();
                        volume.color = float3(1, 1, 1);
                        volume.density = 0.05f;
                        volume.radius = 5.0f;
                        editorState.dirtyHierarchy = true;
                    }
                    if (ImGui::MenuItem("Haze Layer"))
                    {
                        World::Entity ent;
                        editorState.selectedObject = ent.Make(Components::HazeLayer::mask | Components::Transform::mask, "Haze Layer");
                        auto& trans = ent.Get<Components::Transform>();
                        trans.position = float3(0);
                        trans.rotation = quaternion::identity();
                        trans.scale = float3(1);
                        ent.Get<Components::HazeLayer>() = Components::HazeLayer();
                        editorState.dirtyHierarchy = true;
                    }
                    if (ImGui::MenuItem("Prefab"))
                    {
                        World::Entity ent;
                        editorState.selectedObject = ent.Make(Components::Prefab::mask | Components::Transform::mask, "Prefab");
                        auto& trans = ent.Get<Components::Transform>();
                        trans.position = float3(0);
                        trans.rotation = quaternion::identity();
                        trans.scale = float3(1);
                        auto& pf = ent.Get<Components::Prefab>();
                        pf.file[0] = 0;
                        pf.loadDistance = 50.0f;
                        editorState.dirtyHierarchy = true;
                    }
                    if (ImGui::MenuItem("Start Line"))
                    {
                        World::Entity ent;
                        editorState.selectedObject = ent.Make(Components::StartLine::mask | Components::Transform::mask, "Start Line");
                        auto& trans = ent.Get<Components::Transform>();
                        trans.position = float3(0);
                        trans.rotation = quaternion::identity();
                        trans.scale = float3(1);
                        ent.Get<Components::StartLine>() = Components::StartLine();
                        editorState.dirtyHierarchy = true;
                    }
                    ImGui::SetItemTooltip("Lap start/finish gate: drive through it along its local +Z (the arrow) while playing.\nThe lap timer HUD shows up in play mode.");
                    if (ImGui::MenuItem("Track"))
                    {
                        World::Entity track = MakeTrack();
                        editorState.selectedObject = track;
                        editorState.dirtyHierarchy = true;
                        trackEditorWindow.Edit(track, TrackEditorWindow::Mode::draw);
                    }
                    ImGui::SetItemTooltip("RC track generator: draw the centerline in the Track Editor, the road, walls, curbs,\nfloor, jumps, colliders and lap timer gate are generated around it (Track.h).");
                    if (ImGui::MenuItem("Gym"))
                    {
                        World::Entity gym = MakeGym();
                        editorState.selectedObject = gym;
                        editorState.dirtyHierarchy = true;
                    }
                    ImGui::SetItemTooltip("A school sports hall (walls, windows, court lines, hoops, goals, benches, ceiling and lights)\nto put around a track: its property window has \"Fit around track\" (Track.h).");
                    if (ImGui::MenuItem("Terrain"))
                    {
                        World::Entity ent;
                        editorState.selectedObject = ent.Make(Components::Terrain::mask | Components::Transform::mask, "Terrain");
                        auto& trans = ent.Get<Components::Transform>();
                        trans.position = float3(0);
                        trans.rotation = quaternion::identity();
                        trans.scale = float3(1);
                        World::Entity matEnt;
                        matEnt.Make(Components::Material::mask | Components::Name::mask, "Terrain Material");
                        auto& mat = matEnt.Get<Components::Material>();
                        // Routes this material's meshlets to the terrain shading bucket (generic
                        // multi-shader GBuffer draw buckets by Material::shader / shaderIndex, not a
                        // parameter flag). The Shader entity carries its own path, so UpdateMaterials
                        // (Renderer.h) can self-register it in AssetLibrary from saved data alone --
                        // no hardcoded registration needed anywhere for this shader.
                        Components::Handle<Components::Shader> terrainShader;
                        auto& terrainShaderCmp = terrainShader.GetPermanent();
                        terrainShaderCmp.id = assetLibrary.Add("src\\Shaders\\terrainmesh.hlsl|DefaultGTerrain", "src\\Shaders\\terrainmesh.hlsl|DefaultGTerrain");
                        strcpy_s(terrainShaderCmp.path, ECS_SHADER_PATH, "src\\Shaders\\terrainmesh.hlsl|DefaultGTerrain");
                        mat.shader = terrainShader;

                        auto& terrain = ent.Get<Components::Terrain>();
                        terrain.heightmap = Components::Handle<Components::Texture>{ entityInvalid };
                        terrain.material = Components::Handle<Components::Material>{ matEnt };
                        terrain.useProceduralHeightmap = 1;
                        terrain.noiseScale = 1.0f;
                        terrain.noiseOctaves = 2;
                        terrain.noiseLacunarity = 2.412f;
                        terrain.noiseGain = 1.0f;
                        terrain.noiseSeed = 1;
                        terrain.heightScale = 1000.0f;
                        terrain.heightOffset = 0.0f;
                        terrain.heightmapBlurRadius = 0;
                        terrain.worldExtent = 8192.0f;
                        terrain.quadtreeDepth = 10;
                        terrain.targetScreenSize = 0.15f;
                        terrain.gridSpacing = 0.66f;
                        terrain.gridSize = 16.0f;
                        terrain.erosionEnabled = 2;
                        terrain.erosionOctaves = 3;
                        terrain.erosionScale = 0.16f;
                        terrain.erosionStrength = 0.1f;
                        terrain.erosionGullyWeight = 3.3f;
                        terrain.erosionDetail = 1.0f;
                        terrain.erosionLacunarity = 2.476f;
                        terrain.erosionGain = 0.67f;
                        terrain.erosionCellScale = 0.64f;
                        terrain.erosionNormalization = 0.83f;
                        terrain.erosionRidgeRounding = 0.13f;
                        terrain.erosionCreaseRounding = 0.81f;
                        terrain.BVHMaxDepth = 5;
                        terrain.BVHMinRadius = 512.0f;
                        terrain.BVHMaxRadius = 4096.0f;
                        terrain.gridMesh = assetLibrary.meshLoader.BuildTerrainGridMesh(terrain.gridSpacing, terrain.gridSize);
                        editorState.dirtyHierarchy = true;
                    }
                    if (ImGui::MenuItem("RC Buggy 1/10 2WD (RC10B7.1)"))
                        MakeRCBuggy(false);
                    ImGui::SetItemTooltip("Team Associated RC10B7.1-style 2WD buggy with the real suspension linkage, shocks,\nbrushless motor, gearing and gear diff, from a race setup sheet. Its moving parts are\nchild entities -- hang the in-place meshes on them. Drive with the arrow keys while playing.");
                    if (ImGui::MenuItem("RC Buggy 1/10 4WD (RC10B84.1)"))
                        MakeRCBuggy(true);
                    ImGui::SetItemTooltip("The same, 4WD: front and rear gear diffs on one layshaft, slipper clutch, B84.1-ish setup.");
                    ImGui::EndMenu();
                }
                if (ImGui::MenuItem("Generate components Metadata"))
                {
                    // Rewrites ComponentMetaData.h from every header of the engine source folder.
                    // Takes effect on the next build; watch the log for skipped fields.
                    GenerateComponentMetaData();
                }

                if (ImGui::MenuItem("Recompute Bounding Boxes"))
                {
                }

                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("View"))
            {
                for (uint i = 0; i < guiWindows.size(); i++)
                {
                    if (ImGui::MenuItem(guiWindows[i]->name.c_str()))
                    {
                        guiWindows[i]->Open();
                    }
                }
                ImGui::EndMenu();
            }

            ImGuiStyle& style = ImGui::GetStyle();
            float width = 0.0f;
            width += ImGui::CalcTextSize("Stop").x;
            width += style.ItemSpacing.x;
            width += ImGui::CalcTextSize("average %.3f ms/frame (%.1f FPS)").x;
            AlignForWidth(width);

            if (ImGui::MenuItem(engineState.playing ? "Stop" : "Play") || ios.keys.pressed[VK_F2])
            {
                engineState.playing = !engineState.playing;
            }
            ImGui::Separator();

            //duplicate of profiler framerate info
            ImGui::Text("average %.3f ms/frame (%.1f FPS)", 1000.0f / ImGui::GetIO().Framerate, ImGui::GetIO().Framerate);

            ImGui::Separator();


            ImGui::EndMainMenuBar();
        }
    }
};
MainMenu mainMenu;

void UIHelpers::DrawHandle(EntityBase& target, Components::Mask dataTemplateType)
{
    World::Entity& handleTarget = *(World::Entity*)&target;
    String handleName = "--";
    if (handleTarget != entityInvalid)
    {
        if (handleTarget.Has<Components::Name>())
            handleName = handleTarget.Get<Components::Name>().name;

        if (ImGui::SmallButton("->"))
        {
            editorState.selectedObject = handleTarget;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("x"))
        {
            handleTarget = entityInvalid;
        }
        ImGui::SameLine();
    }
    if (ImGui::SmallButton("o"))
    {
        handlePickingWindow.Open(dataTemplateType, &handleTarget);
    }
    ImGui::SameLine();
    // Texture handles can additionally import a source file (e.g. a heightmap PNG) straight
    // from the project directory, instead of only picking among already-imported textures.
    if (dataTemplateType == Components::Texture::mask)
    {
        if (ImGui::SmallButton("Import..."))
        {
            pendingTextureImportTarget = &handleTarget;
            fileBrowserWindow.OpenLoad(assetLibrary.importPath,
                { ".png", ".jpg", ".jpeg", ".tga", ".dds", ".tif" },
                [](String path)
                {
                    if (path.empty() || pendingTextureImportTarget == nullptr)
                        return;
                    std::filesystem::path p(path.c_str());
                    Components::Handle<Components::Texture> tex = assetLibrary.textureLoader.ImportByName(String(p.filename().string()));
                    *pendingTextureImportTarget = World::Entity(tex);
                    pendingTextureImportTarget = nullptr;
                });
        }
        ImGui::SameLine();
    }
    ImGui::Text(handleName.c_str());
}

/*
ImGui::ShowDemoWindow(&openDemo);
class AboutWindow : public EditorWindow
{
public:
    AboutWindow() : EditorWindow("About") {}
    void Update() override final
    {
        ZoneScoped;
        if (!ImGui::Begin("About Dear ImGui", &isOpen, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::End();
            return;
        }
        //IMGUI_DEMO_MARKER("Tools/About Dear ImGui");
        ImGui::Text("Dear ImGui %s (%d)", IMGUI_VERSION, IMGUI_VERSION_NUM);

        ImGui::TextLinkOpenURL("Homepage", "https://github.com/ocornut/imgui");
        ImGui::SameLine();
        ImGui::TextLinkOpenURL("FAQ", "https://github.com/ocornut/imgui/blob/master/docs/FAQ.md");
        ImGui::SameLine();
        ImGui::TextLinkOpenURL("Wiki", "https://github.com/ocornut/imgui/wiki");
        ImGui::SameLine();
        ImGui::TextLinkOpenURL("Releases", "https://github.com/ocornut/imgui/releases");
        ImGui::SameLine();
        ImGui::TextLinkOpenURL("Funding", "https://github.com/ocornut/imgui/wiki/Funding");

        ImGui::Separator();
        ImGui::Text("By Omar Cornut and all Dear ImGui contributors.");
        ImGui::Text("Dear ImGui is licensed under the MIT License, see LICENSE for more information.");
        ImGui::Text("If your company uses this, please consider funding the project.");

        static bool show_config_info = false;
        ImGui::Checkbox("Config/Build Information", &show_config_info);
        if (show_config_info)
        {
            ImGuiIO& io = ImGui::GetIO();
            ImGuiStyle& style = ImGui::GetStyle();

            bool copy_to_clipboard = ImGui::Button("Copy to clipboard");
            ImVec2 child_size = ImVec2(0, ImGui::GetTextLineHeightWithSpacing() * 18);
            ImGui::BeginChild(ImGui::GetID("cfg_infos"), child_size, ImGuiChildFlags_FrameStyle);
            if (copy_to_clipboard)
            {
                ImGui::LogToClipboard();
                ImGui::LogText("```\n"); // Back quotes will make text appears without formatting when pasting on GitHub
            }

            ImGui::Text("Dear ImGui %s (%d)", IMGUI_VERSION, IMGUI_VERSION_NUM);
            ImGui::Separator();
            ImGui::Text("sizeof(size_t): %d, sizeof(ImDrawIdx): %d, sizeof(ImDrawVert): %d", (int)sizeof(size_t), (int)sizeof(ImDrawIdx), (int)sizeof(ImDrawVert));
            ImGui::Text("define: __cplusplus=%d", (int)__cplusplus);
#ifdef IMGUI_DISABLE_OBSOLETE_FUNCTIONS
            ImGui::Text("define: IMGUI_DISABLE_OBSOLETE_FUNCTIONS");
#endif
#ifdef IMGUI_DISABLE_WIN32_DEFAULT_CLIPBOARD_FUNCTIONS
            ImGui::Text("define: IMGUI_DISABLE_WIN32_DEFAULT_CLIPBOARD_FUNCTIONS");
#endif
#ifdef IMGUI_DISABLE_WIN32_DEFAULT_IME_FUNCTIONS
            ImGui::Text("define: IMGUI_DISABLE_WIN32_DEFAULT_IME_FUNCTIONS");
#endif
#ifdef IMGUI_DISABLE_WIN32_FUNCTIONS
            ImGui::Text("define: IMGUI_DISABLE_WIN32_FUNCTIONS");
#endif
#ifdef IMGUI_DISABLE_DEFAULT_FORMAT_FUNCTIONS
            ImGui::Text("define: IMGUI_DISABLE_DEFAULT_FORMAT_FUNCTIONS");
#endif
#ifdef IMGUI_DISABLE_DEFAULT_MATH_FUNCTIONS
            ImGui::Text("define: IMGUI_DISABLE_DEFAULT_MATH_FUNCTIONS");
#endif
#ifdef IMGUI_DISABLE_DEFAULT_FILE_FUNCTIONS
            ImGui::Text("define: IMGUI_DISABLE_DEFAULT_FILE_FUNCTIONS");
#endif
#ifdef IMGUI_DISABLE_FILE_FUNCTIONS
            ImGui::Text("define: IMGUI_DISABLE_FILE_FUNCTIONS");
#endif
#ifdef IMGUI_DISABLE_DEFAULT_ALLOCATORS
            ImGui::Text("define: IMGUI_DISABLE_DEFAULT_ALLOCATORS");
#endif
#ifdef IMGUI_USE_BGRA_PACKED_COLOR
            ImGui::Text("define: IMGUI_USE_BGRA_PACKED_COLOR");
#endif
#ifdef _WIN32
            ImGui::Text("define: _WIN32");
#endif
#ifdef _WIN64
            ImGui::Text("define: _WIN64");
#endif
#ifdef __linux__
            ImGui::Text("define: __linux__");
#endif
#ifdef __APPLE__
            ImGui::Text("define: __APPLE__");
#endif
#ifdef _MSC_VER
            ImGui::Text("define: _MSC_VER=%d", _MSC_VER);
#endif
#ifdef _MSVC_LANG
            ImGui::Text("define: _MSVC_LANG=%d", (int)_MSVC_LANG);
#endif
#ifdef __MINGW32__
            ImGui::Text("define: __MINGW32__");
#endif
#ifdef __MINGW64__
            ImGui::Text("define: __MINGW64__");
#endif
#ifdef __GNUC__
            ImGui::Text("define: __GNUC__=%d", (int)__GNUC__);
#endif
#ifdef __clang_version__
            ImGui::Text("define: __clang_version__=%s", __clang_version__);
#endif
#ifdef __EMSCRIPTEN__
            ImGui::Text("define: __EMSCRIPTEN__");
            ImGui::Text("Emscripten: %d.%d.%d", __EMSCRIPTEN_major__, __EMSCRIPTEN_minor__, __EMSCRIPTEN_tiny__);
#endif
#ifdef IMGUI_HAS_VIEWPORT
            ImGui::Text("define: IMGUI_HAS_VIEWPORT");
#endif
#ifdef IMGUI_HAS_DOCK
            ImGui::Text("define: IMGUI_HAS_DOCK");
#endif
            ImGui::Separator();
            ImGui::Text("io.BackendPlatformName: %s", io.BackendPlatformName ? io.BackendPlatformName : "NULL");
            ImGui::Text("io.BackendRendererName: %s", io.BackendRendererName ? io.BackendRendererName : "NULL");
            ImGui::Text("io.ConfigFlags: 0x%08X", io.ConfigFlags);
            if (io.ConfigFlags & ImGuiConfigFlags_NavEnableKeyboard)        ImGui::Text(" NavEnableKeyboard");
            if (io.ConfigFlags & ImGuiConfigFlags_NavEnableGamepad)         ImGui::Text(" NavEnableGamepad");
            if (io.ConfigFlags & ImGuiConfigFlags_NoMouse)                  ImGui::Text(" NoMouse");
            if (io.ConfigFlags & ImGuiConfigFlags_NoMouseCursorChange)      ImGui::Text(" NoMouseCursorChange");
            if (io.ConfigFlags & ImGuiConfigFlags_NoKeyboard)               ImGui::Text(" NoKeyboard");
            if (io.ConfigFlags & ImGuiConfigFlags_DockingEnable)            ImGui::Text(" DockingEnable");
            if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)          ImGui::Text(" ViewportsEnable");
            if (io.ConfigFlags & ImGuiConfigFlags_DpiEnableScaleViewports)  ImGui::Text(" DpiEnableScaleViewports");
            if (io.ConfigFlags & ImGuiConfigFlags_DpiEnableScaleFonts)      ImGui::Text(" DpiEnableScaleFonts");
            if (io.MouseDrawCursor)                                         ImGui::Text("io.MouseDrawCursor");
            if (io.ConfigViewportsNoAutoMerge)                              ImGui::Text("io.ConfigViewportsNoAutoMerge");
            if (io.ConfigViewportsNoTaskBarIcon)                            ImGui::Text("io.ConfigViewportsNoTaskBarIcon");
            if (io.ConfigViewportsNoDecoration)                             ImGui::Text("io.ConfigViewportsNoDecoration");
            if (io.ConfigViewportsNoDefaultParent)                          ImGui::Text("io.ConfigViewportsNoDefaultParent");
            if (io.ConfigDockingNoSplit)                                    ImGui::Text("io.ConfigDockingNoSplit");
            if (io.ConfigDockingWithShift)                                  ImGui::Text("io.ConfigDockingWithShift");
            if (io.ConfigDockingAlwaysTabBar)                               ImGui::Text("io.ConfigDockingAlwaysTabBar");
            if (io.ConfigDockingTransparentPayload)                         ImGui::Text("io.ConfigDockingTransparentPayload");
            if (io.ConfigMacOSXBehaviors)                                   ImGui::Text("io.ConfigMacOSXBehaviors");
            if (io.ConfigNavMoveSetMousePos)                                ImGui::Text("io.ConfigNavMoveSetMousePos");
            if (io.ConfigNavCaptureKeyboard)                                ImGui::Text("io.ConfigNavCaptureKeyboard");
            if (io.ConfigInputTextCursorBlink)                              ImGui::Text("io.ConfigInputTextCursorBlink");
            if (io.ConfigWindowsResizeFromEdges)                            ImGui::Text("io.ConfigWindowsResizeFromEdges");
            if (io.ConfigWindowsMoveFromTitleBarOnly)                       ImGui::Text("io.ConfigWindowsMoveFromTitleBarOnly");
            if (io.ConfigMemoryCompactTimer >= 0.0f)                        ImGui::Text("io.ConfigMemoryCompactTimer = %.1f", io.ConfigMemoryCompactTimer);
            ImGui::Text("io.BackendFlags: 0x%08X", io.BackendFlags);
            if (io.BackendFlags & ImGuiBackendFlags_HasGamepad)             ImGui::Text(" HasGamepad");
            if (io.BackendFlags & ImGuiBackendFlags_HasMouseCursors)        ImGui::Text(" HasMouseCursors");
            if (io.BackendFlags & ImGuiBackendFlags_HasSetMousePos)         ImGui::Text(" HasSetMousePos");
            if (io.BackendFlags & ImGuiBackendFlags_PlatformHasViewports)   ImGui::Text(" PlatformHasViewports");
            if (io.BackendFlags & ImGuiBackendFlags_HasMouseHoveredViewport)ImGui::Text(" HasMouseHoveredViewport");
            if (io.BackendFlags & ImGuiBackendFlags_RendererHasVtxOffset)   ImGui::Text(" RendererHasVtxOffset");
            if (io.BackendFlags & ImGuiBackendFlags_RendererHasViewports)   ImGui::Text(" RendererHasViewports");
            ImGui::Separator();
            ImGui::Text("io.Fonts: %d fonts, Flags: 0x%08X, TexSize: %d,%d", io.Fonts->Fonts.Size, io.Fonts->Flags, io.Fonts->TexWidth, io.Fonts->TexHeight);
            ImGui::Text("io.DisplaySize: %.2f,%.2f", io.DisplaySize.x, io.DisplaySize.y);
            ImGui::Text("io.DisplayFramebufferScale: %.2f,%.2f", io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
            ImGui::Separator();
            ImGui::Text("style.WindowPadding: %.2f,%.2f", style.WindowPadding.x, style.WindowPadding.y);
            ImGui::Text("style.WindowBorderSize: %.2f", style.WindowBorderSize);
            ImGui::Text("style.FramePadding: %.2f,%.2f", style.FramePadding.x, style.FramePadding.y);
            ImGui::Text("style.FrameRounding: %.2f", style.FrameRounding);
            ImGui::Text("style.FrameBorderSize: %.2f", style.FrameBorderSize);
            ImGui::Text("style.ItemSpacing: %.2f,%.2f", style.ItemSpacing.x, style.ItemSpacing.y);
            ImGui::Text("style.ItemInnerSpacing: %.2f,%.2f", style.ItemInnerSpacing.x, style.ItemInnerSpacing.y);

            if (copy_to_clipboard)
            {
                ImGui::LogText("\n```\n");
                ImGui::LogFinish();
            }
            ImGui::EndChild();
        }
        ImGui::End();
    }
};
AboutWindow aboutWindow;
*/

// "Controller" window: pick the game controller / RC radio that drives the car (Systems::Driver), see
// its raw axes, and map + calibrate steering and throttle. Saved in the project file.
class ControllerWindow : public EditorWindow
{
public:
    ControllerWindow() : EditorWindow("Controller") {}

    // Detect: the next axis moved well away from where it was, or the next button pressed, is assigned.
    enum class Detect { None, Steering, Throttle, Reset };
    Detect detect = Detect::None;
    float detectSnapshot[IOs::Controller::maxAxes] = {};

    // Calibrate: track the extremes of every axis while the user sweeps them, rest position on Done.
    bool calibrating = false;
    float calMin[IOs::Controller::maxAxes] = {};
    float calMax[IOs::Controller::maxAxes] = {};

    static void AxisBar(const char* label, float value, float lo = -1.0f, float hi = 1.0f)
    {
        char overlay[64];
        snprintf(overlay, sizeof(overlay), "%s  %+.3f", label, value);
        ImGui::ProgressBar((value - lo) / (hi - lo), ImVec2(-FLT_MIN, 0.0f), overlay);
    }

    void AxisMapUI(const char* label, IOs::ControllerAxisMap& map, Detect which, const IOs::Controller& c)
    {
        ImGui::PushID(label);
        ImGui::SeparatorText(label);

        const char* preview = map.axis < 0 ? "None" : (map.axis < (int)c.axisCount && c.axisNames[map.axis] ? c.axisNames[map.axis] : "?");
        ImGui::SetNextItemWidth(160.0f);
        if (ImGui::BeginCombo("axis", preview))
        {
            if (ImGui::Selectable("None", map.axis < 0)) map.axis = -1;
            for (uint a = 0; a < c.axisCount; a++)
                if (ImGui::Selectable(c.axisNames[a], map.axis == (int)a))
                {
                    map.axis = (int)a;
                    map.ResetCalibration();
                }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (detect == which)
        {
            if (ImGui::Button("Move it...")) detect = Detect::None;
        }
        else if (ImGui::Button("Detect"))
        {
            detect = which;
            memcpy(detectSnapshot, c.axes, sizeof(detectSnapshot));
        }
        ImGui::SameLine();
        ImGui::Checkbox("invert", &map.invert);

        ImGui::SetNextItemWidth(160.0f);
        ImGui::SliderFloat("deadzone", &map.deadzone, 0.0f, 0.5f, "%.2f");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(160.0f);
        ImGui::SliderFloat("expo", &map.expo, 0.0f, 1.0f, "%.2f");
        ImGui::Text("calibration  min %+.3f  center %+.3f  max %+.3f", map.min, map.center, map.max);
        ImGui::SameLine();
        if (ImGui::SmallButton("reset")) map.ResetCalibration();

        AxisBar("output", map.Apply(c.axes, c.axisCount));
        ImGui::PopID();
    }

    void Update() override
    {
        ZoneScoped;
        if (!ImGui::Begin("Controller", &isOpen, ImGuiWindowFlags_None))
        {
            ImGui::End();
            return;
        }

        IOs::ControllerSettings& settings = ios.controllerSettings;
        const IOs::Controller& c = ios.controller;

        ImGui::Checkbox("Drive with a controller", &settings.enabled);
        ImGui::SetItemTooltip("Arrow keys still override it while held. Select the car (or have only one) and press Play.");

        const IOs::ControllerDevice* selected = ios.FindControllerDevice(settings.device);
        const char* preview = settings.device == IOs::controllerAuto ? "Auto (first found)" : (selected ? selected->name : "(not connected)");
        ImGui::SetNextItemWidth(320.0f);
        if (ImGui::BeginCombo("device", preview))
        {
            if (ImGui::Selectable("Auto (first found)", settings.device == IOs::controllerAuto))
                settings.device = IOs::controllerAuto;
            for (const IOs::ControllerDevice& d : ios.controllerDevices)
                if (ImGui::Selectable(d.name, settings.device == d.device))
                    settings.device = d.device;
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (ImGui::Button("Rescan"))
            ios.controllerRescan = true;

        if (!c.connected)
        {
            ImGui::TextDisabled(ios.controllerDevices.empty() ? "No controller found. Plug one in (an RC radio must be in USB joystick mode)." : "Not reading any controller.");
            detect = Detect::None;
            calibrating = false;
            ImGui::End();
            return;
        }
        ImGui::Text("Reading: %s", c.name);

        // ---- raw input
        if (ImGui::CollapsingHeader("Raw input", ImGuiTreeNodeFlags_DefaultOpen))
        {
            for (uint a = 0; a < c.axisCount; a++)
            {
                if (!c.axisPresent[a]) continue;
                AxisBar(c.axisNames[a], c.axes[a]);
            }
            ImGui::Text("buttons:");
            for (uint b = 0; b < c.buttonCount; b++)
            {
                ImGui::SameLine();
                if (c.down[b]) ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.3f, 1.0f), "%u", b);
                else ImGui::TextDisabled("%u", b);
            }
            if (c.IsXInput())
                ImGui::TextDisabled("0 A  1 B  2 X  3 Y  4 LB  5 RB  6 Back  7 Start  8 LS  9 RS  10-13 D-pad");
        }

        IOs::ControllerMapping& map = ios.ActiveMapping();

        // ---- detect
        if (detect == Detect::Reset)
        {
            for (uint b = 0; b < c.buttonCount; b++)
                if (c.pressed[b]) { map.resetButton = (int)b; detect = Detect::None; break; }
        }
        else if (detect != Detect::None)
        {
            int best = -1;
            float bestDelta = 0.5f;     // a quarter of the travel: ignores noise and a resting trim
            for (uint a = 0; a < c.axisCount; a++)
            {
                float delta = fabsf(c.axes[a] - detectSnapshot[a]);
                if (c.axisPresent[a] && delta > bestDelta) { best = (int)a; bestDelta = delta; }
            }
            if (best >= 0)
            {
                IOs::ControllerAxisMap& target = detect == Detect::Steering ? map.steering : map.throttle;
                target.axis = best;
                target.ResetCalibration();
                // Pushed one way to detect it: make that way + (right for steering, forward for throttle).
                target.invert = c.axes[best] < detectSnapshot[best];
                detect = Detect::None;
            }
        }

        ImGui::Text("Mapping for %s", c.IsXInput() ? "Xbox controllers" : "joysticks / RC radios");
        ImGui::TextDisabled("Detect: push the control RIGHT (steering) or FORWARD / full throttle (throttle).");
        AxisMapUI("Steering (+ right)", map.steering, Detect::Steering, c);
        AxisMapUI("Throttle (+ forward, - brake / reverse)", map.throttle, Detect::Throttle, c);

        ImGui::SeparatorText("Reset car");
        if (map.resetButton >= 0) ImGui::Text("button %d", map.resetButton);
        else ImGui::TextDisabled("none");
        ImGui::SameLine();
        if (detect == Detect::Reset)
        {
            if (ImGui::Button("Press a button...")) detect = Detect::None;
        }
        else if (ImGui::Button("Detect##reset"))
            detect = Detect::Reset;
        ImGui::SameLine();
        if (ImGui::Button("None##reset"))
            map.resetButton = -1;

        // ---- calibration
        ImGui::SeparatorText("Calibration");
        if (!calibrating)
        {
            ImGui::TextDisabled("For RC radios and anything whose ends or neutral are not exactly -1 / 0 / +1.");
            if (ImGui::Button("Calibrate"))
            {
                calibrating = true;
                for (uint a = 0; a < IOs::Controller::maxAxes; a++) { calMin[a] = c.axes[a]; calMax[a] = c.axes[a]; }
            }
            ImGui::SameLine();
            if (ImGui::Button("Defaults"))
            {
                IOs::ControllerSettings defaults;
                map = c.IsXInput() ? defaults.xinput : defaults.joystick;
            }
        }
        else
        {
            for (uint a = 0; a < c.axisCount; a++)
            {
                calMin[a] = std::min(calMin[a], c.axes[a]);
                calMax[a] = std::max(calMax[a], c.axes[a]);
            }
            ImGui::TextWrapped("Move the steering and the throttle to both ends a few times, then let go "
                "so they rest at neutral, and click Done.");
            auto range = [&](const IOs::ControllerAxisMap& m)
            {
                if (m.axis >= 0 && m.axis < (int)c.axisCount)
                    ImGui::Text("  %s: %+.3f .. %+.3f", c.axisNames[m.axis], calMin[m.axis], calMax[m.axis]);
            };
            range(map.steering);
            range(map.throttle);
            if (ImGui::Button("Done"))
            {
                auto apply = [&](IOs::ControllerAxisMap& m)
                {
                    if (m.axis < 0 || m.axis >= (int)c.axisCount || calMax[m.axis] - calMin[m.axis] < 0.2f)
                        return;                 // not moved: keep what it had
                    m.min = calMin[m.axis];
                    m.max = calMax[m.axis];
                    // A trigger rests at one end: its neutral is that end, not the middle.
                    m.center = std::clamp(c.axes[m.axis], m.min, m.max);
                };
                apply(map.steering);
                apply(map.throttle);
                calibrating = false;
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel"))
                calibrating = false;
        }

        ImGui::SeparatorText("Driving");
        AxisBar("steering", c.steering);
        AxisBar("throttle", c.throttle);

        ImGui::End();
    }
};
ControllerWindow controllerWindow;

// The editor's selection, pushed to the parts of the engine that react to it -- none of them reads
// the editor: a GPU pick (mousePick) becomes the selection, the physics debug draw highlights it, and
// a selected car becomes the one the driver drives. Escape clears it before it can quit the app.
// Always open, draws nothing.
class SelectionSync : public EditorWindow
{
    uint seenPick = 0;
public:
    SelectionSync() : EditorWindow("SelectionSync") { isOpen = true; }

    void Update() override
    {
        if (mousePick.count != seenPick)
        {
            seenPick = mousePick.count;
            editorState.selectedObject = mousePick.entity;
        }
        World::Entity selected = editorState.selectedObject;
        // A selected car (or any of its parts / meshes) gets its suspension geometry over the meshes
        // INSTEAD of its body's collider wireframes, which bury it (tires, skids, tub: the Rendering
        // window's physics shapes toggle still draws those).
        const bool carGeometry = RCBuggyDrawGeometry3D(selected);
        world.GetSystem<Physics>().debugHighlight = carGeometry ? World::Entity() : selected;
        if (selected.IsValid())
        {
            World::Entity car = RCBuggyChassisOf(selected);
            if (car.IsValid())
                world.GetSystem<Systems::Driver>().vehicle = car;
        }
    }

    bool KeyEvent() override
    {
        if (!ios.keys.pressed[VK_ESCAPE] || !editorState.selectedObject.IsValid())
            return false;
        editorState.selectedObject = entityInvalid;
        return true;
    }
};
SelectionSync selectionSync;
