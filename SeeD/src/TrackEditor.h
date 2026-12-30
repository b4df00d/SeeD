#pragma once

// The track and gym editor side that needs the editor: the Save / Load file dialog and the Track
// and Gym property windows. Included after Editor.h (file browser, editor state,
// DefaultPropertyDraw); Track.h declares the dialog, and holds the Track Editor window itself.

// Track / gym "Save ..." / "Load ..." (declared in Track.h): <project>\Tracks and <project>\Gyms.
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

// ---------------- Track / Gym property windows (found by the metadata generator: ComponentMetaData.h) ----
namespace Components
{
    // Track: editor / rebuild buttons, the fields, and the jumps (arrays edited one jump at a time).
    static void TrackPropertyDraw(char* p)
    {
        Track& t = *(Track*)p;
        World::Entity ent = editorState.selectedObject;
        bool isSelected = ent.IsValid() && ent.Has<Track>() && &ent.Get<Track>() == &t;

        if (isSelected)
        {
            if (ImGui::Button("Open track editor"))
                ::RCBuggy::trackEditorWindow.Edit(ent, t.pointCount == 0 ? TrackCanvas::Mode::draw : TrackCanvas::Mode::edit);
            ImGui::SameLine();
            if (ImGui::Button("Rebuild"))
                world.GetSystem<::RCBuggy::TrackBuilder>().RequestRebuild(ent);
            ImGui::SameLine();
            if (ImGui::Button("Club materials"))
                MakeTrackMaterials(ent);
            ImGui::SetItemTooltip("Give this track the look of a new one: black carpet, grey felt jumps, grey tape. Replaces the settings of all its materials.");
            ::RCBuggy::LearningButton();
            if (auto* rec = world.GetSystem<::RCBuggy::TrackBuilder>().Find(ent); rec && rec->build)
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
            World::Entity track = ::RCBuggy::trackEditorWindow.canvas.target;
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
                world.GetSystem<::RCBuggy::TrackBuilder>().RequestRebuild(ent, true);
            if (auto* rec = world.GetSystem<::RCBuggy::TrackBuilder>().Find(ent, true); rec && rec->build)
                ImGui::TextDisabled("%s", rec->build->message.c_str());
            TrackFile::DrawButtons(ent, true);
        }

        const uint style = g.style;
        DefaultPropertyDraw(Gym::mask, p);
        if (isSelected && g.style != style)
            SetGymStyle(ent, g.style);
    }
}
