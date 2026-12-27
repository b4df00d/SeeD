#pragma once

// In-game track editor (a GameWindow, UI.h), opened by the game menu's Track setup button: the Track
// Editor's 2D canvas (TrackCanvas, Track.h) with icon tools, the settings a player changes most, and
// a Save / Load view of <project>\Tracks where every track is drawn as the canvas draws it.
// The gym's style is a setting of the world: it is saved in the .seed, not in the .track.
// Edits the selected track, else the first one in the world. Esc ends a drawing, then closes the
// Save / Load view, then the window.
namespace RCBuggy
{
class GameTrackEditor : public GameWindow
{
public:
    bool isOpen = false;

    void Open()
    {
        isOpen = true;
        files = Files::none;
        canvas.frameRequested = true;
    }
    void Close() { isOpen = false; }

    // Esc is read from ImGui in Update (the engine does not see keys while ImGui has the keyboard);
    // here it is only kept from quitting the game.
    bool KeyEvent() override
    {
        bool used = escapeUsed || (isOpen && ios.keys.pressed[VK_ESCAPE]);
        escapeUsed = false;
        return used;
    }

    void Update() override
    {
        if (!isOpen)
            return;
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
            Escape();
        Components::Track* t = Target();
        ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImVec2 size(viewport->WorkSize.x * 0.8f, viewport->WorkSize.y * 0.8f);
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f, viewport->WorkPos.y + viewport->WorkSize.y * 0.55f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(size, ImGuiCond_Always);
        if (!ImGui::Begin("Track editor##game", &isOpen, GameWindow::baseFlags | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar))
        {
            ImGui::End();
            return;
        }
        bool font = GameStyle::PushFont(GameStyle::fontSmall, 1.25f);
        if (t == nullptr)
            ImGui::TextColored(GameStyle::dim, "No track in this scene.");
        else if (files != Files::none)
            DrawFiles(*t);
        else
        {
            DrawTools(*t);
            ImGui::SameLine();
            float panelWidth = 300.0f;
            ImVec2 avail = ImGui::GetContentRegionAvail();
            ImGui::BeginChild("canvas", ImVec2(avail.x - panelWidth - ImGui::GetStyle().ItemSpacing.x, avail.y));
            ImGui::BeginChild("view", ImVec2(0.0f, -ImGui::GetTextLineHeightWithSpacing()));
            canvas.Draw(*t);
            ImGui::EndChild();
            ImGui::TextColored(GameStyle::dim, "%s  Wheel zooms, right or middle drag pans.", Hint(*t));
            ImGui::EndChild();
            ImGui::SameLine();
            ImGui::BeginChild("settings", ImVec2(panelWidth, avail.y));
            DrawSettings(*t);
            ImGui::EndChild();
        }
        GameStyle::PopFont(font);
        ImGui::End();
    }

private:
    TrackCanvas canvas;
    bool escapeUsed = false;

    void Escape()
    {
        escapeUsed = true;
        if (prompt != Prompt::none)
            prompt = Prompt::none;
        else if (files != Files::none)
            files = Files::none;
        else if (canvas.mode == TrackCanvas::Mode::draw || canvas.pickFirstPoint)
            canvas.escapeRequested = true;
        else
            isOpen = false;
    }
    enum class Files { none, save, load };
    Files files = Files::none;
    String status;

    // ---- the track: the selected one, else the one being edited, else the first in the world
    Components::Track* Target()
    {
        World::Entity sel = editorState.selectedObject;
        if (sel.IsValid() && sel.Has<Components::Track>())
            canvas.SetTarget(sel);
        if (canvas.TargetTrack() == nullptr)
            canvas.SetTarget(world.First(Components::Track::mask | Components::Transform::mask));
        return canvas.TargetTrack();
    }

    const char* Hint(const Components::Track& t) const
    {
        using Mode = TrackCanvas::Mode;
        switch (canvas.mode)
        {
        case Mode::draw: return "Click to add points; click the first one, Enter or right-click to close the loop. Backspace removes the last.";
        case Mode::jumps: return "Click the road to add a jump, drag it along the road, right-click deletes it.";
        case Mode::walls: return t.wallMode == TrackGen::wallCells ? "Click a wall to remove it, click a dim one to bring it back."
                                                                    : "Only shared cell walls can be removed.";
        case Mode::ruler: return "Drag to measure; the ends snap to points. Right-click clears.";
        default: return "Drag a point to move it, drag the line to add one, right-click deletes. Shift+wheel on a point: road width.";
        }
    }

    // ---- icons, drawn like the game menu's (GameMenu.h)
    enum class Icon
    {
        Edit, Draw, Jumps, Walls, Ruler, NewDrawing, Centre, Undo, Save, Load,
        Batten, Rope, None, Stripes, Discs,
        Carpet, AstroTurf, Clay, Dirt, Dusty,
        Tabletop, Kicker, Double, Bump, Whoops, Steps, Delete,
        SchoolHall, TimberHall, Arena, ClubHall
    };
    static constexpr float pi = 3.14159265f;

    static bool Button(const char* id, Icon icon, const char* tooltip, bool selected = false, float size = 46.0f)
    {
        GameStyle::Icon b = GameStyle::IconButton(id, tooltip, selected, size);
        DrawIcon(icon, b);
        return b.clicked;
    }

    static ImU32 Colour(int r, int g, int b) { return ImGui::GetColorU32(IM_COL32(r, g, b, 255)); }

    // A side view of a jump, from its heights at evenly spaced points.
    static void Profile(const GameStyle::Icon& b, std::initializer_list<float> heights)
    {
        float w = b.r * 2.4f, h = b.r * 1.4f, base = b.c.y + b.r * 0.7f, x0 = b.c.x - w * 0.5f;
        std::vector<ImVec2> top;
        int n = (int)heights.size(), i = 0;
        for (float y : heights)
            top.push_back(ImVec2(x0 + w * i++ / (n - 1), base - y * h));
        ImDrawListFlags flags = b.dl->Flags;
        b.dl->Flags &= ~ImDrawListFlags_AntiAliasedFill;     // no seams between the quads
        for (int k = 0; k + 1 < n; k++)     // one quad per span: the profile is not convex
            b.dl->AddQuadFilled(ImVec2(top[k].x, base), top[k], top[k + 1], ImVec2(top[k + 1].x, base), b.col);
        b.dl->Flags = flags;
        b.dl->AddLine(ImVec2(x0 - b.r * 0.2f, base), ImVec2(x0 + w + b.r * 0.2f, base), b.col, 2.0f);
    }

    static void DrawIcon(Icon icon, const GameStyle::Icon& b)
    {
        ImDrawList* dl = b.dl;
        ImVec2 c = b.c;
        float r = b.r;
        ImU32 col = b.col;
        const float t = 3.0f;
        auto P = [&](float x, float y) { return ImVec2(c.x + x * r, c.y + y * r); };
        switch (icon)
        {
        case Icon::Edit:
            // a point with four arrows: move
            for (int i = 0; i < 4; i++)
            {
                float a = i * pi * 0.5f;
                ImVec2 d(cosf(a), sinf(a)), n(-d.y, d.x);
                dl->AddLine(P(d.x * 0.35f, d.y * 0.35f), P(d.x * 1.1f, d.y * 1.1f), col, t * 0.7f);
                dl->AddTriangleFilled(P(d.x * 1.3f, d.y * 1.3f), P(d.x * 0.85f + n.x * 0.35f, d.y * 0.85f + n.y * 0.35f),
                                      P(d.x * 0.85f - n.x * 0.35f, d.y * 0.85f - n.y * 0.35f), col);
            }
            dl->AddCircleFilled(c, r * 0.28f, col, 12);
            break;
        case Icon::Draw:
            // a pencil, tip bottom left
            dl->AddQuadFilled(P(-0.35f, 0.75f), P(0.75f, -0.35f), P(1.05f, -0.05f), P(-0.05f, 1.05f), col);
            dl->AddTriangleFilled(P(-0.35f, 0.75f), P(-0.05f, 1.05f), P(-0.75f, 1.15f), col);
            dl->AddLine(P(0.55f, -0.55f), P(1.25f, 0.15f), col, t);
            dl->AddLine(P(-1.2f, -0.2f), P(-0.5f, -0.9f), col, t * 0.6f);
            break;
        case Icon::Jumps:
            Profile(b, { 0.0f, 0.8f, 0.8f, 0.0f });
            break;
        case Icon::Walls:
            // bricks, staggered rows
            for (int row = 0; row < 3; row++)
            {
                float y0 = -0.9f + row * 0.62f, off = row % 2 ? 0.42f : 0.0f;
                for (float x = -1.2f - off; x < 1.2f; x += 0.84f)
                    dl->AddRectFilled(P(std::max(x, -1.2f), y0), P(std::min(x + 0.72f, 1.2f), y0 + 0.5f), col, 1.0f);
            }
            break;
        case Icon::Ruler:
        {
            // a slanted ruler with ticks
            ImVec2 a = P(-1.2f, 0.5f), e = P(1.2f, -0.5f);
            ImVec2 d((e.x - a.x), (e.y - a.y));
            float L = sqrtf(d.x * d.x + d.y * d.y);
            ImVec2 u(d.x / L, d.y / L), n(u.y, -u.x);
            float hw = r * 0.38f;
            dl->AddQuad(ImVec2(a.x + n.x * hw, a.y + n.y * hw), ImVec2(e.x + n.x * hw, e.y + n.y * hw),
                        ImVec2(e.x - n.x * hw, e.y - n.y * hw), ImVec2(a.x - n.x * hw, a.y - n.y * hw), col, 2.0f);
            for (int i = 1; i < 8; i++)
            {
                ImVec2 p(a.x + u.x * L * i / 8, a.y + u.y * L * i / 8);
                float len = i % 2 ? hw * 0.8f : hw * 1.4f;
                dl->AddLine(ImVec2(p.x + n.x * hw, p.y + n.y * hw), ImVec2(p.x + n.x * (hw - len), p.y + n.y * (hw - len)), col, 1.5f);
            }
            break;
        }
        case Icon::NewDrawing:
            // a sheet with a folded corner and a plus
            dl->PathLineTo(P(-0.8f, -1.1f)); dl->PathLineTo(P(0.4f, -1.1f)); dl->PathLineTo(P(0.8f, -0.7f));
            dl->PathLineTo(P(0.8f, 1.1f)); dl->PathLineTo(P(-0.8f, 1.1f));
            dl->PathStroke(col, ImDrawFlags_Closed, 2.0f);
            dl->AddLine(P(0.4f, -1.1f), P(0.4f, -0.7f), col, 2.0f);
            dl->AddLine(P(0.4f, -0.7f), P(0.8f, -0.7f), col, 2.0f);
            dl->AddLine(P(-0.45f, 0.2f), P(0.45f, 0.2f), col, t);
            dl->AddLine(P(0.0f, -0.25f), P(0.0f, 0.65f), col, t);
            break;
        case Icon::Centre:
            // a target: ring, four ticks, centre dot
            dl->AddCircle(c, r * 0.8f, col, 24, 2.0f);
            for (int i = 0; i < 4; i++)
            {
                float a = i * pi * 0.5f;
                dl->AddLine(P(cosf(a) * 0.5f, sinf(a) * 0.5f), P(cosf(a) * 1.25f, sinf(a) * 1.25f), col, 2.0f);
            }
            dl->AddCircleFilled(c, r * 0.22f, col, 12);
            break;
        case Icon::Undo:
            // an arc turning back, arrow head on its left end
            dl->PathArcTo(P(0.1f, 0.2f), r * 0.85f, pi * 1.05f, pi * 2.25f, 20);
            dl->PathStroke(col, ImDrawFlags_None, t);
            dl->AddTriangleFilled(P(-1.15f, -0.25f), P(-0.35f, 0.15f), P(-1.05f, 0.75f), col);
            break;
        case Icon::Save:
            // a floppy disk: body, shutter, label
            dl->AddRectFilled(P(-1.0f, -1.0f), P(1.0f, 1.0f), col, 3.0f);
            dl->AddRectFilled(P(-0.55f, -1.0f), P(0.45f, -0.4f), ImGui::GetColorU32(IM_COL32(40, 40, 40, 255)));
            dl->AddRectFilled(P(0.15f, -0.9f), P(0.35f, -0.5f), col);
            dl->AddRectFilled(P(-0.65f, 0.15f), P(0.65f, 0.85f), ImGui::GetColorU32(IM_COL32(40, 40, 40, 255)), 2.0f);
            break;
        case Icon::Load:
            // a folder
            dl->AddRectFilled(P(-1.15f, -0.85f), P(-0.2f, -0.45f), col, 2.0f);
            dl->AddRectFilled(P(-1.15f, -0.6f), P(1.15f, 0.95f), col, 3.0f);
            dl->AddLine(P(-1.0f, -0.25f), P(1.0f, -0.25f), ImGui::GetColorU32(IM_COL32(40, 40, 40, 255)), 2.0f);
            break;
        case Icon::Batten:
            // a low bar along the road, seen in perspective
            dl->AddQuadFilled(P(-1.25f, 0.1f), P(1.25f, 0.1f), P(1.25f, 0.55f), P(-1.25f, 0.55f), col);
            dl->AddQuadFilled(P(-1.05f, -0.2f), P(1.25f, -0.2f), P(1.25f, 0.1f), P(-1.25f, 0.1f), ImGui::GetColorU32(IM_COL32(200, 200, 200, 255)));
            break;
        case Icon::Rope:
            // a twisted rope: two strands crossing
            for (int s = 0; s < 2; s++)
            {
                for (int i = 0; i <= 24; i++)
                {
                    float x = -1.25f + 2.5f * i / 24.0f;
                    dl->PathLineTo(P(x, 0.3f * sinf(x * 5.0f + s * pi)));
                }
                dl->PathStroke(col, ImDrawFlags_None, 2.5f);
            }
            break;
        case Icon::None:
            dl->AddCircle(c, r * 0.9f, col, 24, t);
            dl->AddLine(P(-0.64f, 0.64f), P(0.64f, -0.64f), col, t);
            break;
        case Icon::Stripes:
            // a red and white curb
            for (int i = 0; i < 5; i++)
            {
                float x = -1.25f + i * 0.5f;
                ImU32 k = i % 2 ? Colour(240, 240, 240) : Colour(220, 40, 30);
                dl->AddQuadFilled(P(x + 0.2f, -0.45f), P(x + 0.7f, -0.45f), P(x + 0.5f, 0.45f), P(x, 0.45f), k);
            }
            break;
        case Icon::Discs:
            // marker discs along the road edge
            for (int i = 0; i < 4; i++)
                dl->AddCircleFilled(P(-0.95f + i * 0.63f, 0.0f), r * 0.3f, Colour(255, 110, 10), 16);
            break;
        case Icon::Carpet:
        case Icon::AstroTurf:
        case Icon::Clay:
        case Icon::Dirt:
        case Icon::Dusty:
        {
            // a swatch of the surface, with its texture
            static const ImU32 tint[5] = { IM_COL32(70, 82, 110, 255), IM_COL32(60, 140, 60, 255), IM_COL32(150, 75, 50, 255),
                                           IM_COL32(110, 80, 50, 255), IM_COL32(190, 165, 120, 255) };
            int k = (int)icon - (int)Icon::Carpet;
            dl->AddRectFilled(P(-1.1f, -1.1f), P(1.1f, 1.1f), ImGui::GetColorU32(tint[k]), 3.0f);
            ImU32 mark = ImGui::GetColorU32(IM_COL32(255, 255, 255, 70));
            if (icon == Icon::Carpet)
                for (float y = -0.8f; y < 1.0f; y += 0.4f)
                    dl->AddLine(P(-1.0f, y), P(1.0f, y), mark, 1.0f);
            else if (icon == Icon::AstroTurf)
                for (float x = -0.85f; x < 1.0f; x += 0.34f)
                    dl->AddLine(P(x, 0.7f), P(x + 0.12f, -0.1f), ImGui::GetColorU32(IM_COL32(150, 230, 120, 255)), 1.5f);
            else if (icon == Icon::Clay)
                dl->AddLine(P(-0.9f, 0.2f), P(0.9f, -0.1f), mark, 2.0f);
            else
            {
                static const float dots[6][2] = { { -0.6f, -0.5f }, { 0.4f, -0.7f }, { 0.7f, 0.2f }, { -0.2f, 0.1f }, { -0.7f, 0.6f }, { 0.3f, 0.7f } };
                for (auto& d : dots)
                    dl->AddCircleFilled(P(d[0], d[1]), r * (icon == Icon::Dirt ? 0.16f : 0.08f), icon == Icon::Dirt ? ImGui::GetColorU32(IM_COL32(60, 45, 30, 255)) : mark, 8);
            }
            break;
        }
        case Icon::Tabletop: Profile(b, { 0.0f, 0.7f, 0.7f, 0.0f }); break;
        case Icon::Kicker: Profile(b, { 0.0f, 0.2f, 0.45f, 0.75f, 0.0f }); break;
        case Icon::Double: Profile(b, { 0.0f, 0.75f, 0.0f, 0.0f, 0.75f, 0.0f }); break;
        case Icon::Bump: Profile(b, { 0.0f, 0.15f, 0.5f, 0.7f, 0.5f, 0.15f, 0.0f }); break;
        case Icon::Whoops: Profile(b, { 0.0f, 0.5f, 0.0f, 0.5f, 0.0f, 0.5f, 0.0f, 0.5f, 0.0f }); break;
        case Icon::Steps: Profile(b, { 0.0f, 0.8f, 0.8f, 0.6f, 0.6f, 0.4f, 0.4f, 0.2f, 0.2f }); break;
        case Icon::Delete:
            // a bin
            dl->AddLine(P(-1.0f, -0.75f), P(1.0f, -0.75f), col, t);
            dl->AddRectFilled(P(-0.35f, -1.05f), P(0.35f, -0.75f), col);
            dl->AddQuadFilled(P(-0.75f, -0.55f), P(0.75f, -0.55f), P(0.6f, 1.05f), P(-0.6f, 1.05f), col);
            break;
        case Icon::SchoolHall:
            // a flat roof over a row of high windows
            dl->AddRect(P(-1.2f, -0.8f), P(1.2f, 0.9f), col, 0.0f, 0, 2.0f);
            for (int i = 0; i < 3; i++)
                dl->AddRectFilled(P(-0.9f + i * 0.65f, -0.5f), P(-0.4f + i * 0.65f, -0.1f), col);
            break;
        case Icon::TimberHall:
            // two nested arches on posts
            for (float s : { 1.0f, 0.62f })
            {
                dl->PathLineTo(P(-1.2f * s, 0.9f));
                for (int i = 0; i <= 16; i++)
                    dl->PathLineTo(P(-1.2f * s * cosf(pi * i / 16), 0.9f - s * (0.9f + 0.9f * sinf(pi * i / 16))));
                dl->PathLineTo(P(1.2f * s, 0.9f));
                dl->PathStroke(col, ImDrawFlags_None, 2.0f);
            }
            break;
        case Icon::Arena:
            // a flat roof over a stand
            dl->AddRect(P(-1.2f, -0.8f), P(1.2f, 0.9f), col, 0.0f, 0, 2.0f);
            for (int i = 0; i < 3; i++)
                dl->AddRectFilled(P(-0.1f + i * 0.43f, 0.55f - i * 0.35f), P(0.33f + i * 0.43f, 0.9f), col);
            break;
        case Icon::ClubHall:
        {
            // a low gable over climbing holds
            const ImVec2 outline[] = { P(-1.2f, 0.9f), P(-1.2f, -0.5f), P(0.0f, -0.95f), P(1.2f, -0.5f), P(1.2f, 0.9f) };
            dl->AddPolyline(outline, 5, col, ImDrawFlags_Closed, 2.0f);
            static const float holds[6][2] = { { -0.7f, 0.5f }, { -0.3f, 0.05f }, { -0.65f, -0.3f }, { 0.25f, 0.55f }, { 0.35f, -0.25f }, { 0.8f, 0.15f } };
            for (auto& h : holds)
                dl->AddCircleFilled(P(h[0], h[1]), r * 0.16f, col, 8);
            break;
        }
        }
    }

    // ---- left: the modes, then the actions
    void DrawTools(Components::Track& t)
    {
        using Mode = TrackCanvas::Mode;
        ImGui::BeginGroup();
        auto mode = [&](const char* id, Icon icon, Mode m, const char* tooltip)
        {
            if (Button(id, icon, tooltip, canvas.mode == m))
                canvas.SetMode(t, m);
        };
        mode("edit", Icon::Edit, Mode::edit, "Edit: move, add and delete points");
        mode("draw", Icon::Draw, Mode::draw, "Draw: click the track point by point");
        mode("jumps", Icon::Jumps, Mode::jumps, "Jumps: add, move and shape them");
        mode("walls", Icon::Walls, Mode::walls, "Walls: remove or bring back the walls between the parts of the track");
        mode("ruler", Icon::Ruler, Mode::ruler, "Ruler: measure a distance");
        ImGui::Dummy(ImVec2(0.0f, 10.0f));
        if (Button("new", Icon::NewDrawing, "New drawing: clear the points and draw again (Undo brings them back)"))
            canvas.NewDrawing(t);
        ImGui::BeginDisabled(t.pointCount == 0);
        if (Button("centre", Icon::Centre, "Centre the track on the carpet"))
            canvas.CentreOnCarpet(t);
        ImGui::EndDisabled();
        ImGui::BeginDisabled(canvas.undo.empty());
        if (Button("undo", Icon::Undo, "Undo (Ctrl+Z)"))
            canvas.PopUndo(t);
        ImGui::EndDisabled();
        ImGui::Dummy(ImVec2(0.0f, 10.0f));
        if (Button("save", Icon::Save, "Save the track"))
            OpenFiles(Files::save);
        if (Button("load", Icon::Load, "Load a track"))
            OpenFiles(Files::load);
        ImGui::EndGroup();
    }

    // ---- right: the settings
    static bool Slider(const char* label, float* value, float min, float max, const char* format, const char* tooltip)
    {
        ImGui::TextColored(GameStyle::dim, "%s", label);
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::PushID(label);
        bool changed = ImGui::SliderFloat("##value", value, min, max, format);
        ImGui::PopID();
        ImGui::SetItemTooltip("%s", tooltip);
        return changed;
    }

    // One icon per value; returns the value picked.
    static uint Choice(const char* label, uint value, const Icon* icons, const char* const* tooltips, uint count)
    {
        ImGui::TextColored(GameStyle::dim, "%s", label);
        ImGui::PushID(label);
        for (uint i = 0; i < count; i++)
        {
            if (i > 0)
                ImGui::SameLine();
            ImGui::PushID((int)i);
            if (Button("choice", icons[i], tooltips[i], value == i, 44.0f))
                value = i;
            ImGui::PopID();
        }
        ImGui::PopID();
        return value;
    }

    void DrawSettings(Components::Track& t)
    {
        if (canvas.target.Has<Components::Name>())
            ImGui::TextUnformatted((const char*)canvas.target.Get<Components::Name>().name);
        if (const TrackGen::Build* b = canvas.preview.get(); b && b->ok)
        {
            ImGui::TextColored(GameStyle::dim, "%.1f m, tightest turn %.2f m", b->total, b->minRadius);
            if (!b->cyclic)
                ImGui::TextColored(GameStyle::gold, "Open track: close the loop");
            if (!b->issues.empty())
                ImGui::TextColored(GameStyle::red, "%zu issue%s (red circles)", b->issues.size(), b->issues.size() > 1 ? "s" : "");
        }
        if (!status.empty())
            ImGui::TextColored(GameStyle::dim, "%s", status.c_str());
        ImGui::Separator();

        if (canvas.mode == TrackCanvas::Mode::jumps)
        {
            DrawJump(t);
            return;
        }

        Slider("Road width", &t.trackWidth, 0.5f, 5.0f, "%.2f m", "Width of the road. Shift+wheel on a point narrows or widens it there.");

        static const char* borders[] = { "Battens along the road edges", "Ropes along the road edges", "No border" };
        static const Icon borderIcons[] = { Icon::Batten, Icon::Rope, Icon::None };
        uint border = Choice("Borders", std::min(t.borderType, 2u), borderIcons, borders, 3);
        t.borderType = border;

        if (t.wallMode == TrackGen::wallCells)
            Slider("Wall distance", &t.wallDistance, 0.0f, 3.0f, "%.2f m", "Most free space between the road edge and a wall.");

        static const char* curbs[] = { "Red and white curbs in the tight corners", "Marker discs in the tight corners", "No curbs" };
        static const Icon curbIcons[] = { Icon::Stripes, Icon::Discs, Icon::None };
        uint curb = Choice("Curbs", t.curbs ? std::min(t.curbStyle, 1u) : 2u, curbIcons, curbs, 3);
        t.curbs = curb < 2;
        if (t.curbs)
            t.curbStyle = curb;
        if (t.curbs && t.curbStyle == TrackGen::curbDiscs)
            Slider("Disc offset", &t.discOffset, -0.3f, 0.3f, "%.3f m", "Where the discs sit: 0 flush with the road edge, positive sticks out, negative on the road.");
        if (t.curbs && t.curbStyle == TrackGen::curbStripes)
            Slider("Curb offset", &t.curbOffset, -0.3f, 0.3f, "%.3f m", "Where the curbs sit: 0 flush with the road edge, positive sticks out, negative on the road.");

        static const char* surfaces[] = { "Carpet: ripples, ramps wear unevenly", "Astro turf", "High-grip clay: potholes, bumps and eroded jumps",
                                          "Loose dirt: potholes, bumps and eroded jumps", "Dusty: potholes, bumps and eroded jumps" };
        ImGui::TextColored(GameStyle::dim, "Surface");
        ImGui::PushID("surface");
        for (uint i = 0; i < 5; i++)
        {
            if (i > 0)
                ImGui::SameLine(0.0f, 6.0f);
            ImGui::PushID((int)i);
            if (Button("choice", (Icon)((int)Icon::Carpet + i), surfaces[i], t.surface == i, 44.0f))
                t.surface = i;
            ImGui::PopID();
        }
        ImGui::PopID();

        World::Entity gym = world.First(Components::Gym::mask | Components::Transform::mask);
        if (!gym.IsValid())
            return;
        static const char* halls[] = { "School hall: painted blocks, sports floor", "Timber hall: brick walls under wooden arches",
                                       "Modern arena: wood slats, blue floor and a stand",
                                       "Club hall: blue steel frames, tall windows and a climbing wall" };
        static const Icon hallIcons[] = { Icon::SchoolHall, Icon::TimberHall, Icon::Arena, Icon::ClubHall };
        const uint style = gym.Get<Components::Gym>().style;
        const uint picked = Choice("Gym", style, hallIcons, halls, TrackGen::gymStyleCount);
        if (picked != style)
            SetGymStyle(gym, picked);
    }

    static void SliderCount(const char* label, uint* value, int min, int max, const char* tooltip)
    {
        ImGui::TextColored(GameStyle::dim, "%s", label);
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::PushID(label);
        int v = (int)*value;
        if (ImGui::SliderInt("##value", &v, min, max))
            *value = (uint)v;
        ImGui::PopID();
        ImGui::SetItemTooltip("%s", tooltip);
    }

    // Jumps mode: the selected jump's type, placement and shape (the lengths its type uses, as in
    // the editor's TrackDrawJumpParams).
    void DrawJump(Components::Track& t)
    {
        int j = canvas.selectedJump;
        if (j < 0 || j >= (int)t.jumpCount)
        {
            ImGui::TextColored(GameStyle::dim, "%u jump%s. Click one to shape it.", t.jumpCount, t.jumpCount == 1 ? "" : "s");
            return;
        }
        ImGui::Text("Jump %d", j + 1);
        static const char* types[] = { "Tabletop", "Kicker", "Double", "Bump", "Whoops", "Steps" };
        uint before = std::min(t.jumpType[j], (uint)TrackGen::jumpTypeCount - 1);
        ImGui::TextColored(GameStyle::dim, "Type");
        ImGui::PushID("jumpType");
        uint type = before;
        for (uint i = 0; i < TrackGen::jumpTypeCount; i++)
        {
            if (i % 3 != 0)
                ImGui::SameLine();
            ImGui::PushID((int)i);
            if (Button("choice", (Icon)((int)Icon::Tabletop + i), types[i], before == i, 44.0f))
                type = i;
            ImGui::PopID();
        }
        ImGui::PopID();
        if (type != before)
        {
            t.jumpType[j] = type;
            t.ApplyJumpTypeDefaults(j);
        }
        type = t.jumpType[j];
        Slider("Offset", &t.jumpOffset[j], -2.0f, 2.0f, "%.2f m", "Sideways, to the left of the road's centre.");
        Slider("Width", &t.jumpWidth[j], 0.0f, 5.0f, t.jumpWidth[j] > 0.0f ? "%.2f m" : "road width", "Across the road. 0 follows the road width.");
        Slider("Height", &t.jumpHeight[j], 0.02f, 0.6f, "%.3f m", "Height of the jump.");
        if (type == TrackGen::jumpBump || type == TrackGen::jumpWhoops)
        {
            Slider("Bump length", &t.jumpBumpLength[j], 0.05f, 5.0f, "%.2f m", "Length of one bump.");
            if (type == TrackGen::jumpWhoops)
                SliderCount("Bumps", &t.jumpBumpCount[j], 1, 6, "Number of bumps in a row.");
        }
        else
        {
            Slider("Take-off length", &t.jumpUpLength[j], 0.05f, 5.0f, "%.2f m", "Length of the ramp up.");
            if (type != TrackGen::jumpKicker)
            {
                Slider("Top length", &t.jumpTopLength[j], 0.0f, 5.0f, "%.2f m", type == TrackGen::jumpDouble ? "Length of the flat top of each ramp." : "Length of the flat top.");
                Slider(type == TrackGen::jumpSteps ? "Stairs length" : "Landing length", &t.jumpDownLength[j], 0.05f, 5.0f, "%.2f m",
                       type == TrackGen::jumpSteps ? "Length of the stairs down." : "Length of the ramp down.");
            }
            if (type == TrackGen::jumpSteps)
                SliderCount("Steps", &t.jumpBumpCount[j], 1, 20, "Number of risers down to the floor.");
            if (type == TrackGen::jumpDouble)
                Slider("Gap", &t.jumpGap[j], 0.0f, 5.0f, "%.2f m", "Gap between the two ramps.");
        }
        bool reverse = t.jumpReverse[j];
        if (ImGui::Checkbox("Reverse", &reverse))
            t.jumpReverse[j] = reverse;
        ImGui::SetItemTooltip("Driven the other way.");
        if (Button("delete", Icon::Delete, "Delete the jump"))
        {
            canvas.PushUndo(t);
            TrackDeleteJump(t, (uint)j);
            canvas.selectedJump = -1;
        }
    }

    // ---- Save / Load: a card per .track file in <project>\Tracks, by name, drawn like the canvas
    struct Entry
    {
        std::string name;
        std::filesystem::path path;
        std::filesystem::file_time_type time;
        Components::Track track;
        std::shared_ptr<TrackGen::Build> build;     // generated one card per frame, after the scan
    };
    std::vector<Entry> entries;
    std::string selected;           // the card picked on the Save page (the current file at first)
    enum class Prompt { none, name, overwrite };
    Prompt prompt = Prompt::none;
    char saveName[96] = {};

    static std::filesystem::path Folder() { return std::filesystem::path(project.projectDir.c_str()) / "Tracks"; }

    void OpenFiles(Files f)
    {
        files = f;
        status.clear();
        prompt = Prompt::none;
        selected = canvas.file;
        Scan();
    }

    // Keeps the cards whose file did not change.
    void Scan()
    {
        namespace fs = std::filesystem;
        std::vector<Entry> found;
        std::error_code ec;
        for (const fs::directory_entry& de : fs::directory_iterator(Folder(), ec))
        {
            if (!de.is_regular_file() || de.path().extension() != TrackFile::Extension(false))
                continue;
            fs::file_time_type time = de.last_write_time(ec);
            auto same = std::find_if(entries.begin(), entries.end(), [&](const Entry& e) { return e.path == de.path() && e.time == time; });
            if (same != entries.end())
            {
                found.push_back(std::move(*same));
                continue;
            }
            Entry e;
            e.name = de.path().stem().string();
            e.path = de.path();
            e.time = time;
            std::ifstream f(de.path(), std::ios::binary);
            std::string skipped;
            int applied = 0;
            if (!TrackFile::LoadInto(e.track, TrackFile::TrackSection, f, skipped, applied))
                continue;
            found.push_back(std::move(e));
        }
        std::sort(found.begin(), found.end(), [](const Entry& a, const Entry& b) { return _stricmp(a.name.c_str(), b.name.c_str()) < 0; });
        entries = std::move(found);
    }

    void GenerateOne()
    {
        for (Entry& e : entries)
            if (!e.build)
            {
                TrackGen::Options opt;
                opt.meshes = false;
                opt.preview = true;
                e.build = TrackGen::Generate(e.track, opt);
                return;
            }
    }

    static ImVec2 CardSize() { float f = ImGui::GetFontSize(); return ImVec2(f * 24.0f, f * 18.0f); }

    // A card: the track's layout over its carpet, its name and length. Returns whether it was clicked.
    bool Card(const Entry& e, bool selected)
    {
        const ImVec2 size = CardSize();
        const float thumbHeight = size.y - ImGui::GetTextLineHeightWithSpacing() - 12.0f;
        ImVec2 p = ImGui::GetCursorScreenPos();
        bool clicked = ImGui::InvisibleButton(e.name.c_str(), size);
        bool hovered = ImGui::IsItemHovered();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(p, ImVec2(p.x + size.x, p.y + size.y), IM_COL32(28, 30, 34, 255), 6.0f);
        TrackView v;
        v.pos = ImVec2(p.x + 6.0f, p.y + 6.0f);
        v.size = ImVec2(size.x - 12.0f, thumbHeight - 6.0f);
        TrackGen::V2 mn, mx;
        TrackLayoutBounds(e.track, e.build.get(), mn, mx);
        v.Frame(mn, mx, 4.0f);
        dl->PushClipRect(v.pos, ImVec2(v.pos.x + v.size.x, v.pos.y + v.size.y), true);
        TrackDrawLayout(dl, v, e.track, e.build.get());
        if (!e.build)
            dl->AddText(ImVec2(v.pos.x + 8.0f, v.pos.y + 8.0f), ImGui::GetColorU32(GameStyle::dim), "...");
        dl->PopClipRect();
        dl->AddText(ImVec2(p.x + 10.0f, p.y + thumbHeight + 6.0f), ImGui::GetColorU32(GameStyle::text), e.name.c_str());
        if (e.build && e.build->ok)
        {
            std::string length = std::format("{:.0f} m", e.build->total);
            ImVec2 ts = ImGui::CalcTextSize(length.c_str());
            dl->AddText(ImVec2(p.x + size.x - ts.x - 10.0f, p.y + thumbHeight + 6.0f), ImGui::GetColorU32(GameStyle::dim), length.c_str());
        }
        if (hovered || selected)
            dl->AddRect(p, ImVec2(p.x + size.x, p.y + size.y), ImGui::GetColorU32(GameStyle::gold), 6.0f, 0, selected ? 3.0f : 2.0f);
        return clicked;
    }

    // The "+" card of the Save page: a new file.
    static bool NewCard()
    {
        const ImVec2 size = CardSize();
        ImVec2 p = ImGui::GetCursorScreenPos();
        bool clicked = ImGui::InvisibleButton("new", size);
        bool hovered = ImGui::IsItemHovered();
        ImGui::SetItemTooltip("Save as a new track");
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(p, ImVec2(p.x + size.x, p.y + size.y), IM_COL32(28, 30, 34, 255), 6.0f);
        ImU32 col = ImGui::GetColorU32(hovered ? GameStyle::gold : GameStyle::dim);
        ImVec2 c(p.x + size.x * 0.5f, p.y + size.y * 0.5f);
        float r = size.y * 0.22f;
        dl->AddCircle(c, r, col, 48, 4.0f);
        dl->AddLine(ImVec2(c.x - r * 0.5f, c.y), ImVec2(c.x + r * 0.5f, c.y), col, 4.0f);
        dl->AddLine(ImVec2(c.x, c.y - r * 0.5f), ImVec2(c.x, c.y + r * 0.5f), col, 4.0f);
        if (hovered)
            dl->AddRect(p, ImVec2(p.x + size.x, p.y + size.y), col, 6.0f, 0, 2.0f);
        return clicked;
    }

    bool Exists(const std::string& name) const
    {
        return std::any_of(entries.begin(), entries.end(), [&](const Entry& e) { return _stricmp(e.name.c_str(), name.c_str()) == 0; });
    }

    // A name no file has yet: the track's own name, then with 1, 2, ... after it.
    std::string FreeName()
    {
        std::string base = canvas.target.Has<Components::Name>() ? FileName((const char*)canvas.target.Get<Components::Name>().name) : std::string();
        if (base.empty())
            base = "Track";
        std::string name = base;
        for (int i = 1; Exists(name); i++)
            name = base + std::to_string(i);
        return name;
    }

    void DrawFiles(Components::Track& t)
    {
        GenerateOne();
        bool save = files == Files::save;
        if (Button("back", Icon::Undo, "Back to the track (Esc)"))
        {
            files = Files::none;
            return;
        }
        ImGui::SameLine();
        ImGui::BeginGroup();
        if (GameStyle::fontLarge)
            ImGui::PushFont(GameStyle::fontLarge);
        ImGui::TextUnformatted(save ? "Save track" : "Load a track");
        if (GameStyle::fontLarge)
            ImGui::PopFont();
        if (save)
            ImGui::TextColored(GameStyle::dim, "+ saves a new track. Double-click a track to replace it.");
        else if (!status.empty())
            ImGui::TextColored(GameStyle::dim, "%s", status.c_str());
        ImGui::EndGroup();
        ImGui::Separator();

        if (entries.empty() && !save)
        {
            ImGui::TextColored(GameStyle::dim, "No track saved yet.");
            return;
        }
        ImGui::BeginChild("cards");
        float spacing = ImGui::GetStyle().ItemSpacing.x;
        int columns = std::max(1, (int)((ImGui::GetContentRegionAvail().x + spacing) / (CardSize().x + spacing)));
        const std::string& current = save ? selected : canvas.file;
        for (int i = 0; i < (int)entries.size(); i++)
        {
            if (i % columns != 0)
                ImGui::SameLine();
            bool clicked = Card(entries[i], entries[i].name == current);
            bool doubleClicked = ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
            if (save)
            {
                if (clicked)
                    selected = entries[i].name;
                if (doubleClicked)
                {
                    snprintf(saveName, sizeof(saveName), "%s", entries[i].name.c_str());
                    prompt = Prompt::overwrite;
                }
            }
            else if (clicked)
            {
                String report;
                canvas.Load(String(entries[i].path.string().c_str()), report);
                status = report;
                files = Files::none;
                break;
            }
        }
        if (save)
        {
            if (entries.size() % columns != 0)
                ImGui::SameLine();
            if (NewCard())
            {
                snprintf(saveName, sizeof(saveName), "%s", FreeName().c_str());
                prompt = Prompt::name;
            }
        }
        ImGui::EndChild();
        DrawPrompt();
    }

    // The Save page's questions: the new file's name, or whether to replace a file.
    void DrawPrompt()
    {
        const char* id = "Save track##prompt";
        if (prompt != Prompt::none && !ImGui::IsPopupOpen(id))
            ImGui::OpenPopup(id);
        if (!ImGui::BeginPopupModal(id, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings))
            return;
        if (prompt == Prompt::none)
        {
            ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
            return;
        }
        bool confirm = false;
        std::string name = FileName(saveName);
        if (prompt == Prompt::name)
        {
            ImGui::TextUnformatted("Name of the new track");
            if (ImGui::IsWindowAppearing())
                ImGui::SetKeyboardFocusHere();
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 20.0f);
            confirm = ImGui::InputText("##name", saveName, sizeof(saveName), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
            name = FileName(saveName);
            if (Exists(name))
                ImGui::TextColored(GameStyle::gold, "A track has this name: saving replaces it.");
            ImGui::BeginDisabled(name.empty());
            confirm |= ImGui::Button(Exists(name) ? "Replace" : "Save");
            ImGui::EndDisabled();
        }
        else
        {
            ImGui::Text("Replace %s with this track?", name.c_str());
            confirm = ImGui::Button("Replace") || ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter);
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
            prompt = Prompt::none;
        if (confirm && !name.empty())
        {
            Save(name);
            prompt = Prompt::none;
        }
        if (prompt == Prompt::none)
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    // What the player typed, without the characters a file name cannot hold.
    static std::string FileName(const char* typed)
    {
        std::string name;
        for (const char* c = typed; *c; c++)
            if (!strchr("<>:\"/\\|?*", *c) && (unsigned char)*c >= 32)
                name += *c;
        while (!name.empty() && (name.back() == ' ' || name.back() == '.'))
            name.pop_back();
        return name;
    }

    void Save(const std::string& name)
    {
        std::error_code ec;
        std::filesystem::create_directories(Folder(), ec);
        std::filesystem::path path = Folder() / (name + TrackFile::Extension(false));
        String error;
        if (TrackFile::Save(canvas.target, false, String(path.string().c_str()), error))
        {
            canvas.file = name;
            status = String(std::format("saved {}", name).c_str());
            files = Files::none;
        }
        else
            status = error;
    }
};
GameTrackEditor gameTrackEditor;
}
