#pragma once

// In-game HUD (a GameWindow, UI.h), top left: a row of icon buttons.
//   Exit        quits the game (to be replaced by a main menu)
//   Cars        opens / closes the car picker (CarPicker.h)
//   Car setup   shows the editor with the RC Setup window (RCBuggy.h) open
//   Track setup same with the Track Editor (Track.h), on the selected track or else the first one
//   Camera      cycles the chase camera (FollowCamera on the player's camera): follow -> targetOnly
//               (the driver's view; Systems::Player puts the camera back on the driver's spot)
//               -> onboard (on the car's camera mount) -> follow
// Only one of the two setup windows is open at a time: each button closes the other.
// The icons are drawn with ImDrawList (no icon font), so they scale with the button size.
class GameMenu : public GameWindow
{
public:
    void Update() override
    {
        ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + 24.0f, viewport->WorkPos.y + 24.0f), ImGuiCond_Always);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 10.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 4.0f));
        bool open = ImGui::Begin("Game Menu##game", nullptr, GameWindow::baseFlags | ImGuiWindowFlags_NoTitleBar
            | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove);
        ImGui::PopStyleVar(2);
        if (!open)
        {
            ImGui::End();
            return;
        }

        if (IconButton("exit", Icon::Exit, "Exit"))
            engineState.quitRequested = true;
        ImGui::SameLine();
        if (IconButton("cars", Icon::Cars, "Cars"))
            carPicker.Toggle();
        ImGui::SameLine();
        // the two setup windows share the middle of the screen: opening one closes the other
        if (IconButton("car", Icon::CarSetup, "Car setup"))
        {
            trackEditorWindow.Close();
            editorState.show = true;
            rcSetupWindow.Open();
        }
        ImGui::SameLine();
        if (IconButton("track", Icon::TrackSetup, "Track setup"))
        {
            if (!trackEditorWindow.target.IsValid() || !trackEditorWindow.target.Has<Components::Track>())
            {
                World::EntityList tracks = world.Query(Components::Track::mask);
                if (!tracks.empty())
                {
                    trackEditorWindow.target = tracks[0];
                    trackEditorWindow.frameRequested = true;
                }
            }
            rcSetupWindow.Close();
            editorState.show = true;
            trackEditorWindow.Open();
        }

        ImGui::SameLine();
        CameraButton();

        ImGui::End();
    }

private:
    // follow -> targetOnly -> onboard -> follow. cameraOnly is left out of the game's cycle (from
    // it, the button goes to follow). No FollowCamera on the camera (deleted in the editor): the
    // button adds one.
    void CameraButton()
    {
        using Mode = Components::FollowCamera::Mode;
        World::Entity cam = world.HasSystem<Systems::Player>() ? world.GetSystem<Systems::Player>().camera : World::Entity();
        if (!cam.IsValid())
            return;
        bool has = cam.Has<Components::FollowCamera>();
        Mode mode = has ? cam.Get<Components::FollowCamera>().mode : Mode::count;
        Icon icon = mode == Mode::targetOnly ? Icon::DriverView : mode == Mode::onboard ? Icon::OnboardView : Icon::ChaseView;
        const char* tooltip = mode == Mode::targetOnly ? "Camera: driver view (click: on board)"
                            : mode == Mode::onboard ? "Camera: on board, WASD and left drag move it on the car (click: chase)"
                            : "Camera: chase (click: driver view)";
        if (IconButton("camera", icon, tooltip))
        {
            if (!has)
                cam.Add(Components::FollowCamera::mask);
            cam.Get<Components::FollowCamera>().mode = mode == Mode::follow ? Mode::targetOnly
                                                     : mode == Mode::targetOnly ? Mode::onboard : Mode::follow;
        }
    }

    enum class Icon { Exit, Cars, CarSetup, TrackSetup, ChaseView, DriverView, OnboardView };
    static constexpr float pi = 3.14159265f;

    static bool IconButton(const char* id, Icon icon, const char* tooltip)
    {
        const float size = 46.0f;
        ImVec2 p = ImGui::GetCursorScreenPos();
        bool clicked = ImGui::InvisibleButton(id, ImVec2(size, size));
        bool hovered = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
        ImGui::SetItemTooltip("%s", tooltip);

        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImU32 bg = held ? IM_COL32(255, 199, 56, 180) : hovered ? IM_COL32(255, 199, 56, 115) : IM_COL32(255, 255, 255, 30);
        dl->AddRectFilled(p, ImVec2(p.x + size, p.y + size), bg, 6.0f);

        ImU32 col = ImGui::ColorConvertFloat4ToU32(GameStyle::text);
        ImVec2 c(p.x + size * 0.5f, p.y + size * 0.5f);
        float r = size * 0.3f;
        float t = 3.0f;     // stroke
        switch (icon)
        {
        case Icon::Exit:
        {
            // power symbol: a ring open at the top, and a bar through the gap
            const float gap = 0.75f;    // rad either side of straight up
            const float up = -pi * 0.5f;
            dl->PathArcTo(c, r, up + gap, up + 2.0f * pi - gap, 24);
            dl->PathStroke(col, ImDrawFlags_None, t);
            dl->AddLine(ImVec2(c.x, c.y - r * 1.25f), ImVec2(c.x, c.y - r * 0.15f), col, t);
            break;
        }
        case Icon::Cars:
        {
            // side view: body, cabin, two wheels
            const float bodyTop = c.y - r * 0.2f, bodyBottom = c.y + r * 0.45f;
            dl->AddRectFilled(ImVec2(c.x - r * 1.2f, bodyTop), ImVec2(c.x + r * 1.2f, bodyBottom), col, 3.0f);
            dl->AddQuadFilled(ImVec2(c.x - r * 0.55f, bodyTop), ImVec2(c.x - r * 0.3f, c.y - r * 0.75f),
                ImVec2(c.x + r * 0.45f, c.y - r * 0.75f), ImVec2(c.x + r * 0.75f, bodyTop), col);
            ImU32 bgOpaque = IM_COL32(40, 40, 40, 255);
            for (float side : { -0.65f, 0.65f })
            {
                ImVec2 w(c.x + side * r, bodyBottom);
                dl->AddCircleFilled(w, r * 0.38f, bgOpaque, 16);
                dl->AddCircle(w, r * 0.38f, col, 16, t);
            }
            break;
        }
        case Icon::CarSetup:
        {
            // cog: eight teeth around a ring
            for (int i = 0; i < 8; i++)
            {
                float a = i * pi / 4.0f;
                ImVec2 d(cosf(a), sinf(a));
                dl->AddLine(ImVec2(c.x + d.x * r * 0.7f, c.y + d.y * r * 0.7f), ImVec2(c.x + d.x * r * 1.2f, c.y + d.y * r * 1.2f), col, 5.0f);
            }
            dl->AddCircle(c, r * 0.8f, col, 24, t + 1.0f);
            dl->AddCircleFilled(c, r * 0.28f, col, 16);
            break;
        }
        case Icon::TrackSetup:
        {
            // chequered flag on a pole
            const float poleX = c.x - r * 0.95f, top = c.y - r * 1.15f, bottom = c.y + r * 1.25f;
            dl->AddLine(ImVec2(poleX, top), ImVec2(poleX, bottom), col, t);
            const int cols = 4, rows = 3;
            const float w = r * 1.9f, h = r * 1.35f;
            const float cw = w / cols, ch = h / rows;
            const float x0 = poleX + t * 0.5f;
            dl->AddRect(ImVec2(x0, top), ImVec2(x0 + w, top + h), col, 0.0f, 0, 1.5f);
            for (int y = 0; y < rows; y++)
                for (int x = 0; x < cols; x++)
                    if ((x + y) % 2 == 0)
                        dl->AddRectFilled(ImVec2(x0 + x * cw, top + y * ch), ImVec2(x0 + (x + 1) * cw, top + (y + 1) * ch), col);
            break;
        }
        case Icon::ChaseView:
        {
            // a movie camera: body, lens cone on the right, two reels on top
            const float bw = r * 1.3f, bh = r * 0.95f;
            ImVec2 b0(c.x - r * 1.05f, c.y - bh * 0.25f);
            dl->AddRectFilled(b0, ImVec2(b0.x + bw, b0.y + bh), col, 3.0f);
            float lx = b0.x + bw + 1.0f, ly = b0.y + bh * 0.5f;
            dl->AddTriangleFilled(ImVec2(lx, ly), ImVec2(lx + r * 0.75f, ly - bh * 0.45f), ImVec2(lx + r * 0.75f, ly + bh * 0.45f), col);
            dl->AddCircle(ImVec2(b0.x + bw * 0.27f, b0.y - r * 0.38f), r * 0.33f, col, 16, t * 0.8f);
            dl->AddCircle(ImVec2(b0.x + bw * 0.73f, b0.y - r * 0.38f), r * 0.33f, col, 16, t * 0.8f);
            break;
        }
        case Icon::DriverView:
        {
            // an eye: two arcs meeting at the corners, and the iris
            const float w = r * 1.25f, h = r * 0.75f;
            // circle through the two corners (+-w, 0) and the lid's peak (0, -+h)
            const float R = (w * w + h * h) / (2.0f * h), half = asinf(w / R);
            dl->PathArcTo(ImVec2(c.x, c.y + (R - h)), R, -pi * 0.5f - half, -pi * 0.5f + half, 24);
            dl->PathStroke(col, ImDrawFlags_None, t);
            dl->PathArcTo(ImVec2(c.x, c.y - (R - h)), R, pi * 0.5f - half, pi * 0.5f + half, 24);
            dl->PathStroke(col, ImDrawFlags_None, t);
            dl->AddCircleFilled(c, h * 0.62f, col, 20);
            break;
        }
        case Icon::OnboardView:
        {
            // a steering wheel: the rim, the hub and three spokes
            dl->AddCircle(c, r * 1.1f, col, 32, t + 1.0f);
            dl->AddCircleFilled(c, r * 0.3f, col, 16);
            for (float a : { pi, 0.0f, pi * 0.5f })
                dl->AddLine(c, ImVec2(c.x + cosf(a) * r * 1.1f, c.y + sinf(a) * r * 1.1f), col, t);
            break;
        }
        }
        return clicked;
    }
};
GameMenu gameMenu;
