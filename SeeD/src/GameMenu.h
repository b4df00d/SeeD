#pragma once

namespace RCBuggy
{
// The game's icons, drawn with ImDrawList (no icon font) in a GameStyle::Icon: they scale with its r.
enum class GameIcon { MainMenu, Exit, Cars, Options, Street, Learning, CarSetup, TrackSetup, ChaseView, DriverView, OnboardView };

static void DrawGameIcon(GameIcon icon, const GameStyle::Icon& b)
{
    const float pi = 3.14159265f;
    ImDrawList* dl = b.dl;
    ImU32 col = b.col;
    ImVec2 c = b.c;
    float r = b.r;
    float t = r * 0.22f;     // stroke
    switch (icon)
    {
    case GameIcon::MainMenu:
    {
        // three bars
        for (int i = -1; i <= 1; i++)
            dl->AddLine(ImVec2(c.x - r * 1.1f, c.y + i * r * 0.75f), ImVec2(c.x + r * 1.1f, c.y + i * r * 0.75f), col, t + 1.0f);
        break;
    }
    case GameIcon::Exit:
    {
        // power symbol: a ring open at the top, and a bar through the gap
        const float gap = 0.75f;    // rad either side of straight up
        const float up = -pi * 0.5f;
        dl->PathArcTo(c, r, up + gap, up + 2.0f * pi - gap, 24);
        dl->PathStroke(col, ImDrawFlags_None, t);
        dl->AddLine(ImVec2(c.x, c.y - r * 1.25f), ImVec2(c.x, c.y - r * 0.15f), col, t);
        break;
    }
    case GameIcon::Cars:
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
    case GameIcon::CarSetup:
    {
        // three sliders: a line each, with its knob at a different place
        const float knobs[3] = { 0.35f, -0.45f, 0.1f };
        for (int i = 0; i < 3; i++)
        {
            float y = c.y + (i - 1) * r * 0.8f;
            dl->AddLine(ImVec2(c.x - r * 1.1f, y), ImVec2(c.x + r * 1.1f, y), col, t * 0.7f);
            dl->AddCircleFilled(ImVec2(c.x + knobs[i] * r * 1.1f, y), r * 0.26f, col, 12);
        }
        break;
    }
    case GameIcon::Street:
    {
        // a small house, and the track around it: a road with its dashed centre line
        const ImU32 dark = IM_COL32(40, 40, 40, 255);
        const float h = r * 0.62f, road = r * 1.25f;
        dl->AddTriangleFilled(ImVec2(c.x, c.y - h * 1.1f), ImVec2(c.x + h * 1.2f, c.y), ImVec2(c.x - h * 1.2f, c.y), col);
        dl->AddRectFilled(ImVec2(c.x - h * 0.8f, c.y), ImVec2(c.x + h * 0.8f, c.y + h * 0.9f), col);
        dl->AddRectFilled(ImVec2(c.x - h * 0.25f, c.y + h * 0.3f), ImVec2(c.x + h * 0.25f, c.y + h * 0.9f), dark);
        dl->AddCircle(c, road, col, 40, 6.0f);
        const int dashes = 10;
        for (int i = 0; i < dashes; i++)
        {
            float a = i * 2.0f * pi / dashes;
            dl->PathArcTo(c, road, a, a + pi / dashes, 6);
            dl->PathStroke(dark, ImDrawFlags_None, 1.5f);
        }
        break;
    }
    case GameIcon::Learning:
    {
        // a graduate's cap: the board, the cap under it and the tassel
        const float w = r * 1.3f, h = r * 0.6f, y = c.y - r * 0.25f;
        dl->AddQuadFilled(ImVec2(c.x - w * 0.55f, y + h * 0.5f), ImVec2(c.x + w * 0.55f, y + h * 0.5f), ImVec2(c.x + w * 0.55f, y + r * 0.95f), ImVec2(c.x - w * 0.55f, y + r * 0.95f), col);
        dl->AddQuadFilled(ImVec2(c.x - w, y), ImVec2(c.x, y - h), ImVec2(c.x + w, y), ImVec2(c.x, y + h), col);
        dl->AddQuad(ImVec2(c.x - w, y), ImVec2(c.x, y - h), ImVec2(c.x + w, y), ImVec2(c.x, y + h), IM_COL32(40, 40, 40, 255), 1.5f);
        dl->AddLine(ImVec2(c.x + w * 0.85f, y), ImVec2(c.x + w * 0.85f, y + r * 0.95f), col, t * 0.7f);
        break;
    }
    case GameIcon::Options:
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
    case GameIcon::TrackSetup:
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
    case GameIcon::ChaseView:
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
    case GameIcon::DriverView:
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
    case GameIcon::OnboardView:
    {
        // a steering wheel: the rim, the hub and three spokes
        dl->AddCircle(c, r * 1.1f, col, 32, t + 1.0f);
        dl->AddCircleFilled(c, r * 0.3f, col, 16);
        for (float a : { pi, 0.0f, pi * 0.5f })
            dl->AddLine(c, ImVec2(c.x + cosf(a) * r * 1.1f, c.y + sinf(a) * r * 1.1f), col, t);
        break;
    }
    }
}
}

// In-game window (a GameWindow, UI.h), opened from the game menu: the player's options (GameOptions.h),
// saved as soon as one is changed. Open or not, it applies them every frame.
namespace RCBuggy
{
class GameOptionsWindow : public GameWindow
{
public:
    bool isOpen = false;

    void Update() override
    {
        gameOptions.Apply();
        if (!isOpen)
            return;
        ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + 24.0f, viewport->WorkPos.y + 100.0f), ImGuiCond_Appearing);
        if (!ImGui::Begin("Options##game", &isOpen, GameWindow::baseFlags | ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::End();
            return;
        }
        bool font = GameStyle::PushFont(GameStyle::fontSmall, 1.25f);

        ImGui::TextColored(GameStyle::dim, "Chase camera");
        GameOptions::ChaseSet& n = gameOptions.chaseNear;
        GameOptions::ChaseSet& f = gameOptions.chaseFar;
        Distances(&n.distance, &f.distance);
        Slider("Power", &gameOptions.chaseDistancePower, 0.25f, 4.0f, "%.2f", "How the near values turn into the far ones between the two distances: 1 is linear, higher brings the far values earlier, lower later.", fullWidth, ImGuiSliderFlags_Logarithmic);
        NearFar("Field of view", &n.fov, &f.fov, 5.0f, 120.0f, "%.0f deg", "Lower zooms in.", ImGuiSliderFlags_Logarithmic);
        NearFar("Lead", &n.leadTime, &f.leadTime, 0.0f, 1.0f, "%.2f s", "Driver view: how far ahead of the car the camera aims, in seconds of its speed. 0 aims at the car.");
        NearFar("Lead zoom", &n.leadZoom, &f.leadZoom, 0.0f, 0.5f, "%.2f", "Driver view: how much the view widens with the lead: 0 not at all, 1 keeps the car as far from the edge of the screen as without it.");
        NearFar("Lead smoothing", &n.leadSmooth, &f.leadSmooth, 0.0f, 1.0f, "%.2f s", "Driver view: how long the car's speed is averaged before it moves the lead and the zoom: higher is calmer, lower reacts faster.");

        ImGui::TextColored(GameStyle::dim, "Keyboard");
        if (ImGui::Checkbox("Drive with the arrow keys", &gameOptions.keyboardDrive))
            gameOptions.Save();
        ImGui::SetItemTooltip("Off: only the controller drives the car. R still resets it.");
        if (gameOptions.keyboardDrive)
        {
            Slider("Throttle ramp", &gameOptions.keyThrottleRamp, 0.0f, 1.0f, "%.2f s", "Time for the arrow keys to reach full throttle, and to let it go. 0 is instant.");
            Slider("Steering ramp", &gameOptions.keySteeringRamp, 0.0f, 1.0f, "%.2f s", "Time for the arrow keys to reach full lock, and to come back to centre. 0 is instant.");
        }

        ImGui::TextColored(GameStyle::dim, "Opponents");
        Slider("AI cars", &gameOptions.opponents, 0.0f, (float)Opponents::maxCount, "%.0f", "Cars driven by the AI to race against, on a track with a start line.");
        Level();

        ImGui::TextColored(GameStyle::dim, "Track");
        Slider("Next checkpoint line", &gameOptions.nextCheckpointOpacity, 0.0f, 1.0f, "%.2f", "Opacity of the green line across the next checkpoint to go through, then across the start line. 0 is off.");

        GameStyle::PopFont(font);
        ImGui::End();
    }

private:
    static constexpr float columnWidth = 230.0f;    // the near column, then the far one
    static constexpr float columnGap = 14.0f;
    static constexpr float fullWidth = columnWidth * 2.0f + columnGap;
    static constexpr float iconWidth = 104.0f;

    // The power on the opponents' speeds (AIDriver.h), by name.
    static void Level()
    {
        static constexpr struct { const char* name; float level; } levels[] = { { "Easy", 1.6f }, { "Medium", 1.35f }, { "Hard", 1.15f }, { "Expert", 1.0f } };
        ImGui::SetNextItemWidth(fullWidth);
        int current = 0;
        for (int i = 1; i < IM_ARRAYSIZE(levels); i++)
            if (fabsf(levels[i].level - gameOptions.opponentLevel) < fabsf(levels[current].level - gameOptions.opponentLevel))
                current = i;
        if (!ImGui::BeginCombo("Difficulty", levels[current].name))
            return;
        for (int i = 0; i < IM_ARRAYSIZE(levels); i++)
            if (ImGui::Selectable(levels[i].name, i == current))
            {
                gameOptions.opponentLevel = levels[i].level;
                gameOptions.Save();
            }
        ImGui::EndCombo();
    }

    static constexpr float iconHeight = 40.0f;

    static void Slider(const char* label, float* value, float min, float max, const char* format, const char* tooltip, float width = fullWidth, ImGuiSliderFlags flags = 0)
    {
        ImGui::SetNextItemWidth(width);
        ImGui::SliderFloat(label, value, min, max, format, flags);
        ImGui::SetItemTooltip("%s", tooltip);
        if (ImGui::IsItemDeactivatedAfterEdit())
            gameOptions.Save();
    }

    // One line: the value when the car is near, the one when it is far, then the label.
    static void NearFar(const char* label, float* nearValue, float* farValue, float min, float max, const char* format, const char* tooltip, ImGuiSliderFlags flags = 0)
    {
        ImGui::PushID(label);
        Slider("##near", nearValue, min, max, format, tooltip, columnWidth, flags);
        ImGui::SameLine(0.0f, columnGap);
        Slider("##far", farValue, min, max, format, tooltip, columnWidth, flags);
        ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
        ImGui::TextUnformatted(label);
        ImGui::PopID();
    }

    // The head of the two columns: an icon of the car near or far from the camera, and that distance.
    static void Distances(float* nearDistance, float* farDistance)
    {
        Distance("##distance near", nearDistance, 46.0f, 14.0f, "The left column applies when the car is at this distance from the camera, or closer. Between the two distances the columns blend.");
        ImGui::SameLine(0.0f, columnGap);
        Distance("##distance far", farDistance, 92.0f, 7.0f, "The right column applies when the car is at this distance from the camera, or further. Between the two distances the columns blend.");
        ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
        CentreOnIcon();
        ImGui::TextUnformatted("Distance");
    }

    static void Distance(const char* id, float* distance, float carX, float carRadius, const char* tooltip)
    {
        const float cameraX = 12.0f, cameraRadius = 10.0f;
        ImVec2 p = ImGui::GetCursorScreenPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImU32 col = ImGui::GetColorU32(GameStyle::text);
        float y = p.y + iconHeight * 0.5f;
        DrawGameIcon(GameIcon::ChaseView, { false, dl, ImVec2(p.x + cameraX, y), cameraRadius, col });
        DrawGameIcon(GameIcon::Cars, { false, dl, ImVec2(p.x + carX, y), carRadius, col });
        for (float x = cameraX + cameraRadius * 1.6f; x < carX - carRadius * 1.5f; x += 8.0f)
            dl->AddCircleFilled(ImVec2(p.x + x, y), 1.5f, ImGui::GetColorU32(GameStyle::dim), 8);

        ImGui::Dummy(ImVec2(iconWidth, iconHeight));
        ImGui::SameLine(0.0f, 0.0f);
        CentreOnIcon();
        Slider(id, distance, 0.0f, 50.0f, "%.1f m", tooltip, columnWidth - iconWidth);
    }

    static void CentreOnIcon() { ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (iconHeight - ImGui::GetFrameHeight()) * 0.5f); }
};
GameOptionsWindow gameOptionsWindow;

void OpenCricketHollow();       // CricketHollow.h

// In-game HUD (a GameWindow, UI.h), top left: a row of icon buttons.
//   Main menu   drops a list of labelled entries:
//     Options       opens / closes the game options (GameOptionsWindow above)
//     Street level  loads the RC neighbourhood in place of the world (CricketHollow.h)
//     AI learning   starts or stops an AI learning session on this track (AIDriver.h)
//     Car setup     shows the editor with the RC Setup window (RCBuggy.h) open
//     Exit          quits the game
//   Cars        opens / closes the car picker (CarPicker.h)
//   Track editor opens / closes the game's track editor (GameTrackEditor.h)
//   Camera      cycles the chase camera (FollowCamera on the player's camera): follow -> targetOnly
//               (the driver's view; RCBuggy::Player puts the camera back on the driver's spot)
//               -> onboard (on the car's camera mount) -> follow
// Only one of the car setup and track editor windows is open at a time: each button closes the other. Cars and Options
// share their spot under the menu the same way.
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

        MainMenuButton();
        ImGui::SameLine();
        if (IconButton("cars", GameIcon::Cars, "Cars"))
        {
            gameOptionsWindow.isOpen = false;
            carPicker.Toggle();
        }
        ImGui::SameLine();
        if (IconButton("track", GameIcon::TrackSetup, "Track editor"))
        {
            if (gameTrackEditor.isOpen)
                gameTrackEditor.Close();
            else
            {
                rcSetupWindow.Close();
                gameTrackEditor.Open();
            }
        }

        ImGui::SameLine();
        CameraButton();

        ImGui::End();
    }

private:
    bool mainMenuOpen = false;
    bool mainMenuPressedOpen = false;   // the press that closes the popup must not open it again on release

    void MainMenuButton()
    {
        bool clicked = IconButton("mainMenu", GameIcon::MainMenu, "Main menu");
        if (ImGui::IsItemActivated())
            mainMenuPressedOpen = mainMenuOpen;
        if (clicked && !mainMenuPressedOpen)
            ImGui::OpenPopup("main menu");

        ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + 24.0f, viewport->WorkPos.y + 100.0f), ImGuiCond_Always);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 10.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 6.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0.0f);
        mainMenuOpen = ImGui::BeginPopup("main menu", ImGuiWindowFlags_NoMove);
        ImGui::PopStyleVar(3);
        if (!mainMenuOpen)
            return;
        bool font = GameStyle::PushFont(GameStyle::fontSmall, 1.25f);
        MainMenuEntries();
        GameStyle::PopFont(font);
        ImGui::EndPopup();
    }

    void MainMenuEntries()
    {
        if (MenuEntry(GameIcon::Options, "Options", "Chase camera and keyboard"))
        {
            if (carPicker.isOpen)
                carPicker.Toggle();
            gameOptionsWindow.isOpen = !gameOptionsWindow.isOpen;
        }
        if (MenuEntry(GameIcon::Street, "Street level", "Cricket Hollow: race in the neighbourhood"))
            OpenCricketHollow();
        AIDriver& ai = world.GetSystem<AIDriver>();
        const char* missing = ai.MissingToLearn();
        if (MenuEntry(GameIcon::Learning, ai.session.on ? "Stop learning" : "AI learning", missing ? missing : ai.session.on ? "The cars go back to racing" : AIDriver::learningTooltip))
            ai.session.on ? ai.StopLearning() : ai.StartLearning();
        // the two setup windows share the middle of the screen: opening one closes the other
        if (MenuEntry(GameIcon::CarSetup, "Car setup", "Open the editor on the car's setup"))
        {
            gameTrackEditor.Close();
            editorState.show = true;
            rcSetupWindow.Open();
        }
        if (MenuEntry(GameIcon::Exit, "Exit", "Quit the game"))
            engine->Quit();
    }

    // follow -> targetOnly -> onboard -> follow. cameraOnly is left out of the game's cycle (from
    // it, the button goes to follow). No FollowCamera on the camera (deleted in the editor): the
    // button adds one.
    void CameraButton()
    {
        using Mode = Components::FollowCamera::Mode;
        World::Entity cam = world.HasSystem<Systems::FlyCamera>() ? world.GetSystem<Systems::FlyCamera>().camera : World::Entity();
        if (!cam.IsValid())
            return;
        bool has = cam.Has<Components::FollowCamera>();
        Mode mode = has ? cam.Get<Components::FollowCamera>().mode : Mode::count;
        GameIcon icon = mode == Mode::targetOnly ? GameIcon::DriverView : mode == Mode::onboard ? GameIcon::OnboardView : GameIcon::ChaseView;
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

    static bool IconButton(const char* id, GameIcon icon, const char* tooltip)
    {
        GameStyle::Icon b = GameStyle::IconButton(id, tooltip);
        DrawGameIcon(icon, b);
        return b.clicked;
    }

    // An icon with its label on the right, one per line. Closes the popup it is in when clicked.
    static bool MenuEntry(GameIcon icon, const char* label, const char* tooltip)
    {
        const float size = 46.0f, labelWidth = 150.0f;
        GameStyle::Icon b = GameStyle::IconButton(label, tooltip, false, size, labelWidth);
        DrawGameIcon(icon, b);
        b.dl->AddText(ImVec2(b.c.x + size * 0.5f + 8.0f, b.c.y - ImGui::GetTextLineHeight() * 0.5f), b.col, label);
        if (b.clicked)
            ImGui::CloseCurrentPopup();
        return b.clicked;
    }
};
GameMenu gameMenu;
}
