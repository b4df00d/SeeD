#pragma once

// Component reflection metadata (PropertyTypes / MemberInfo / ComponentInfo /
// knownComponents) and the metadata generator (GenerateComponentMetaData) now live in
// ComponentMetaTypes.h, included from World.h. Only the call sites remain in this file.

// The editor's own state. Only editor code reads it: what the rest of the engine reacts to (the
// selection) is pushed to it by SelectionSync (Editor.h).
struct EditorState
{
#ifdef SEED_DEPLOY
    bool show = false;              // a deployed game starts with the editor hidden (F1 still toggles it)
#else
    bool show = true;
#endif
    World::Entity selectedObject = entityInvalid;
    bool dirtyHierarchy = true;     // hierarchy-only edits (filter, rename); entity add/remove is World::structureVersion

    String currentWorldPath;
};
EditorState editorState ;

// The pixel a world position shows at in the main view; false when it is behind the camera.
static bool WorldToScreen(float3 p, ImVec2& out)
{
    float4 clip = mul(float4(p, 1.0f), mainViewCamera.viewProj);
    float w = (float)clip.w;
    if (w <= 1e-4f)
        return false;
    ImVec2 display = ImGui::GetIO().DisplaySize;
    out = ImVec2(((float)clip.x / w * 0.5f + 0.5f) * display.x, (0.5f - (float)clip.y / w * 0.5f) * display.y);
    return true;
}

// A world-space line over the scene and under every window; skipped when an end is behind the camera.
static void DrawWorldLine(float3 a, float3 b, ImU32 col, float thickness = 1.5f)
{
    ImVec2 sa, sb;
    if (WorldToScreen(a, sa) && WorldToScreen(b, sb))
        ImGui::GetBackgroundDrawList()->AddLine(sa, sb, col, thickness);
}

class EditorWindow
{
public:
    EditorWindow(String _name)
    {
        name = _name;
        guiWindows.push_back(this);
    };
    bool isOpen = false;
    String name;
    Engine* engine = nullptr;   // set by Engine::On

    void Open()
    {
        isOpen = true;
    }
    virtual void Close()
    {
        isOpen = false;
    }
    virtual void Update() = 0;
    virtual void Background() {}    // every frame, open or not, editor shown or not
    virtual bool KeyEvent() { return false; } // return true if the event is consumed, false if it should be passed to the next window

    // static load save status

    static std::vector<EditorWindow*> guiWindows;
    // -openAllWindows: the editor starts shown with every window open (audit_engine skill).
    static void OpenAll()
    {
        editorState.show = true;
        for (EditorWindow* window : guiWindows)
            window->Open();
    }

    static void UpdateWindows()
    {
        static bool openAllAsked = commandLine.Has("openAllWindows");
        if (openAllAsked)
        {
            OpenAll();
            openAllAsked = false;
        }
        if (ios.keys.pressed[VK_F1])
            editorState.show = !editorState.show;

        for (uint i = 0; i < guiWindows.size(); i++)
            guiWindows[i]->Background();

        if (editorState.show)
        {
            for (uint i = 0; i < guiWindows.size(); i++)
            {
                if (guiWindows[i]->isOpen)
                    guiWindows[i]->Update();
            }
        }
    }
};
std::vector<EditorWindow*> EditorWindow::guiWindows;

// The look of the in-game HUD, deliberately unlike the editor's (Moonlight, Renderer.h): translucent
// floating panels, no frame, big bold text. Fonts are loaded in UI::On (Renderer.h); null when the
// font file is missing, and the default font is scaled up instead.
namespace GameStyle
{
    static ImFont* fontLarge = nullptr;
    static ImFont* fontSmall = nullptr;

    static const ImVec4 text = ImVec4(0.96f, 0.96f, 0.96f, 1.0f);
    static const ImVec4 dim = ImVec4(0.62f, 0.64f, 0.68f, 1.0f);
    static const ImVec4 gold = ImVec4(1.0f, 0.78f, 0.22f, 1.0f);
    static const ImVec4 green = ImVec4(0.35f, 0.9f, 0.45f, 1.0f);
    static const ImVec4 red = ImVec4(1.0f, 0.35f, 0.3f, 1.0f);

    static void Push()
    {
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.02f, 0.02f, 0.03f, 0.6f));
        ImGui::PushStyleColor(ImGuiCol_Text, text);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.0f, 1.0f, 1.0f, 0.12f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1.0f, 0.78f, 0.22f, 0.45f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(1.0f, 0.78f, 0.22f, 0.7f));
        ImGui::PushStyleColor(ImGuiCol_Separator, ImVec4(1.0f, 1.0f, 1.0f, 0.18f));
        ImGui::PushStyleColor(ImGuiCol_TableRowBg, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_TableRowBgAlt, ImVec4(1.0f, 1.0f, 1.0f, 0.04f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 6.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18.0f, 14.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(14.0f, 5.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10.0f, 4.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(10.0f, 2.0f));
    }

    static void Pop()
    {
        ImGui::PopStyleVar(7);
        ImGui::PopStyleColor(8);
    }

    // Call right after Begin: font for the rest of the window. Returns whether a font was pushed.
    static bool PushFont(ImFont* font, float fallbackScale)
    {
        if (font != nullptr)
        {
            ImGui::PushFont(font);
            return true;
        }
        ImGui::SetWindowFontScale(fallbackScale);
        return false;
    }
    static void PopFont(bool pushed)
    {
        if (pushed)
            ImGui::PopFont();
        else
            ImGui::SetWindowFontScale(1.0f);
    }

    // A square button; the caller draws its icon with ImDrawList around c, about r in radius, in col.
    // Icons drawn that way (no icon font) scale with the button. Dimmed inside ImGui::BeginDisabled.
    // labelWidth widens the button to the right of the icon's square, for a text the caller draws.
    struct Icon { bool clicked; ImDrawList* dl; ImVec2 c; float r; ImU32 col; };
    static Icon IconButton(const char* id, const char* tooltip, bool selected = false, float size = 46.0f, float labelWidth = 0.0f)
    {
        ImVec2 p = ImGui::GetCursorScreenPos();
        bool clicked = ImGui::InvisibleButton(id, ImVec2(size + labelWidth, size));
        bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled), held = ImGui::IsItemActive();
        ImGui::SetItemTooltip("%s", tooltip);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec4 bg = held ? ImVec4(1.0f, 0.78f, 0.22f, 0.7f) : selected ? ImVec4(1.0f, 0.78f, 0.22f, 0.55f)
                  : hovered ? ImVec4(1.0f, 0.78f, 0.22f, 0.45f) : ImVec4(1.0f, 1.0f, 1.0f, 0.12f);
        dl->AddRectFilled(p, ImVec2(p.x + size + labelWidth, p.y + size), ImGui::GetColorU32(bg), 6.0f);
        return { clicked, dl, ImVec2(p.x + size * 0.5f, p.y + size * 0.5f), size * 0.3f, ImGui::GetColorU32(text) };
    }
}

// In-game UI (HUD), as opposed to EditorWindow tools: own list, own update loop, own style. Not in
// the View menu, not in the project's UI layout, not hidden by F1, only drawn while playing.
// Engine schedules GameWindow::UpdateWindows BEFORE EditorWindow::UpdateWindows -- game frame and
// HUD first, editor on top -- and the windows never take the front, so the editor stays above.
// Owned by whatever drives them (a system registers its window in On and removes it in Off).
class GameWindow
{
public:
    virtual ~GameWindow() = default;
    virtual void Update() = 0;
    Engine* engine = nullptr;   // set by Engine::On: register before it
    // Like EditorWindow::KeyEvent: true when the window used the key (Esc then does not quit).
    virtual bool KeyEvent() { return false; }

    // ImGui flags every game window should carry: no docking into the editor dockspace, no
    // imgui.ini entry, never brought in front of the editor windows.
    static constexpr ImGuiWindowFlags baseFlags = ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings
        | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoCollapse;

    static std::vector<GameWindow*> gameWindows;

    static void Register(GameWindow* window)
    {
        if (std::find(gameWindows.begin(), gameWindows.end(), window) == gameWindows.end())
            gameWindows.push_back(window);
    }
    static void Unregister(GameWindow* window)
    {
        auto item = std::find(gameWindows.begin(), gameWindows.end(), window);
        if (item != gameWindows.end())
            gameWindows.erase(item);
    }

    // While playing only (Engine::BuildSchedule).
    static void UpdateWindows()
    {
        ZoneScoped;
        GameStyle::Push();
        for (GameWindow* window : gameWindows)
            window->Update();
        GameStyle::Pop();
    }
};
std::vector<GameWindow*> GameWindow::gameWindows;
