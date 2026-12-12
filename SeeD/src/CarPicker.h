#pragma once

// In-game window (a GameWindow, UI.h), opened from the game menu: the cars the player can drive.
// A car is any .rcsetup in <project>\RCSetups whose header comments name its visual, relative to
// the project:
//   # visual: Source\Lego\LandRover42110_RC.fbx
// Picking one does RC Setup's "Load setup..." then "Load visual..." (RCBuggy.h) on the driven car.
// While it is open the camera orbits the car (Systems::Player::orbit): left drag turns, wheel zooms.
class CarPicker : public GameWindow
{
public:
    bool isOpen = false;

    void Toggle()
    {
        isOpen = !isOpen;
        if (isOpen)
            Scan();
    }

    void Update() override
    {
        if (world.HasSystem<Systems::Player>())
            world.GetSystem<Systems::Player>().orbit = isOpen;
        if (!isOpen)
            return;
        ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + 24.0f, viewport->WorkPos.y + 100.0f), ImGuiCond_Appearing);
        if (!ImGui::Begin("Cars##game", &isOpen, GameWindow::baseFlags | ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::End();
            return;
        }

        bool font = GameStyle::PushFont(GameStyle::fontSmall, 1.25f);
        World::Entity car = world.GetSystem<Systems::Driver>().FindVehicle(&world);
        if (!car.IsValid())
            ImGui::TextDisabled("No car to drive in this scene.");
        else if (cars.empty())
            ImGui::TextDisabled("No setup in RCSetups names its visual (# visual: <path>).");
        else
        {
            auto current = RCBuggyVisual::carVisual.find(car.id);
            for (const Car& c : cars)
            {
                bool selected = current != RCBuggyVisual::carVisual.end() && current->second == c.visual;
                if (ImGui::Selectable(c.name.c_str(), selected, 0, ImVec2(360.0f, 0.0f)))
                    Pick(car, c);
            }
        }
        if (!status.empty())
            ImGui::TextColored(GameStyle::dim, "%s", status.c_str());
        GameStyle::PopFont(font);
        ImGui::End();
    }

private:
    struct Car { String name, setup, visual; };     // setup and visual: project-relative
    std::vector<Car> cars;
    String status;

    void Scan()
    {
        namespace fs = std::filesystem;
        cars.clear();
        std::error_code ec;
        for (const fs::directory_entry& entry : fs::directory_iterator(fs::path(project.SceneAbs("RCSetups").c_str()), ec))
        {
            if (entry.path().extension() != ".rcsetup")
                continue;
            String visual = RCSetupFile::VisualOf(String(entry.path().string().c_str()));
            if (!visual.empty())
                cars.push_back({ String(entry.path().stem().string().c_str()), String(("RCSetups\\" + entry.path().filename().string()).c_str()), visual });
        }
        std::sort(cars.begin(), cars.end(), [](const Car& a, const Car& b) { return a.name < b.name; });
    }

    void Pick(World::Entity car, const Car& c)
    {
        String report;
        if (!RCSetupFile::Load(car, project.SceneAbs(c.setup), report) || !RCBuggyVisual::Load(car, project.SceneAbs(c.visual), report))
        {
            status = report;
            IOs::Log("Car picker: {}", report.c_str());
            return;
        }
        status = "";
    }
};
CarPicker carPicker;
