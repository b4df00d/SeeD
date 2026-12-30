#pragma once

// In-game HUD (a GameWindow, UI.h), bottom left: live stats of the car the player drives, read from
// its RC buggy simulation (RCBuggy::Runtime, RCBuggy.h). Several modes, each one adding to the
// one before:
//   1 speed
//   2 + motor RPM and current
//   3 + slipper and the four tires' traction (rear: drive, front: cornering)
// H or a click on the window cycles them (then hidden, then 1 again).
//
// The readouts are written by the physics step (RCBuggy::Runtime::OnStep) and only read here,
// like the property window does: last step's values, no lock.
namespace RCBuggy
{
class CarHud : public GameWindow
{
public:
    enum Mode : int { Hidden = 0, Speed = 1, Motor = 2, Traction = 3, ModeCount = 4 };
    int mode = Traction;

    void Update() override
    {
        if (ios.keys.pressed[VK_H] && !ImGui::GetIO().WantCaptureKeyboard)
            mode = (mode + 1) % ModeCount;
        if (mode == Hidden)
            return;

        World::Entity vehicle = world.GetSystem<RCBuggy::Driver>().FindVehicle(&world);
        RCBuggy::Runtime* rt = vehicle.IsValid() ? world.GetSystem<RCBuggy::Manager>().Find(vehicle) : nullptr;
        if (rt == nullptr || !rt->built)
            return;

        ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + 24.0f, viewport->WorkPos.y + viewport->WorkSize.y - 24.0f),
            ImGuiCond_Always, ImVec2(0.0f, 1.0f));
        ImGui::SetNextWindowSizeConstraints(ImVec2(220.0f, 0.0f), ImVec2(FLT_MAX, FLT_MAX));
        if (!ImGui::Begin("Car##game", nullptr, GameWindow::baseFlags | ImGuiWindowFlags_NoTitleBar
            | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove))
        {
            ImGui::End();
            return;
        }

        const RCBuggy::Params& P = rt->P;

        // ---- 1. speed, big
        {
            bool pushed = GameStyle::PushFont(GameStyle::fontLarge, 2.2f);
            ImGui::Text("%3.0f", fabsf(rt->forwardSpeed) * 3.6f);
            GameStyle::PopFont(pushed);
            ImGui::SameLine();
            bool unitFont = GameStyle::PushFont(GameStyle::fontSmall, 1.25f);
            ImGui::TextColored(GameStyle::dim, "%s", rt->forwardSpeed < -0.3f ? "km/h\nREV" : "km/h");
            GameStyle::PopFont(unitFont);
        }

        bool smallFont = GameStyle::PushFont(GameStyle::fontSmall, 1.25f);
        const float width = std::max(ImGui::GetContentRegionAvail().x, 260.0f);
        char text[32];

        // ---- 2. motor
        if (mode >= Motor)
        {
            ImGui::Separator();
            float maxRPM = (float)(P.kvRad * P.batteryVoltage * 60.0 / (2.0 * RCBuggy::pi));
            float rpm = fabsf(rt->motorRPM);
            snprintf(text, sizeof(text), "%.0f", rpm);
            Bar("RPM", rpm / std::max(maxRPM, 1.0f), Rgba(GameStyle::gold), text, width);

            // drive current to the right in green, braking current in red
            float limit = (float)std::max(P.currentLimit, 1.0);
            float amps = rt->motorCurrent;
            bool braking = amps * (rt->motorRPM >= 0 ? 1.0f : -1.0f) < 0;
            snprintf(text, sizeof(text), "%.0f A", amps);
            Bar("AMP", fabsf(amps) / limit, Rgba(braking ? GameStyle::red : GameStyle::green), text, width);
        }

        // ---- 3. slipper + tires
        if (mode >= Traction)
        {
            ImGui::Separator();
            if (P.slipperTorque <= 0)
            {
                Bar("SLIP", 0.0f, Rgba(GameStyle::dim), "locked", width);
            }
            else
            {
                // how much the motor side runs ahead of (or behind) the drivetrain: 0 = gripping
                double motor = rt->motorOmega, wheels = P.gearTotal * rt->carrierOmega;
                float slip = rt->slipping && fabs(motor) > 1.0 ? (float)std::min(fabs(motor - wheels) / fabs(motor), 1.0) : 0.0f;
                snprintf(text, sizeof(text), "%.0f%%", slip * 100.0f);
                Bar("SLIP", slip, Rgba(rt->slipping ? GameStyle::gold : GameStyle::green), rt->slipping ? text : "grip", width);
            }
            ImGui::Spacing();
            Tires(*rt, width);
        }

        GameStyle::PopFont(smallFont);

        // a click anywhere on the panel cycles the mode
        if (ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            mode = (mode % (ModeCount - 1)) + 1;
        if (ImGui::IsWindowHovered())
            ImGui::SetTooltip("Click or H: speed / + motor / + traction (H again hides)");

        ImGui::End();
    }

private:
    static ImU32 Rgba(const ImVec4& c, float alpha = 1.0f)
    {
        return ImGui::ColorConvertFloat4ToU32(ImVec4(c.x, c.y, c.z, c.w * alpha));
    }

    // label, a horizontal gauge filled to `fill` (0..1), the value on its right
    static void Bar(const char* label, float fill, ImU32 color, const char* value, float width)
    {
        const float labelW = ImGui::CalcTextSize("SLIP ").x + 8.0f;
        const float valueW = ImGui::CalcTextSize("00000 A").x;
        const float h = ImGui::GetTextLineHeight() * 0.7f;
        ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::TextColored(GameStyle::dim, "%s", label);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        float x0 = p.x + labelW, x1 = p.x + width - valueW - 8.0f;
        float y0 = p.y + (ImGui::GetTextLineHeight() - h) * 0.5f;
        fill = std::min(std::max(fill, 0.0f), 1.0f);
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y0 + h), IM_COL32(255, 255, 255, 30), 2.0f);
        if (fill > 0)
            dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + (x1 - x0) * fill, y0 + h), color, 2.0f);
        ImVec2 vs = ImGui::CalcTextSize(value);
        dl->AddText(ImVec2(p.x + width - vs.x, p.y), Rgba(GameStyle::text), value);
    }

    // Top view of the four tires. Each fills with how much of its grip it uses (force over
    // mu * load), coloured by how far past the tire curve's peak it slides: green holds, gold at the
    // peak, red sliding. Rears are labelled with their slip ratio (wheelspin / lock), fronts with
    // their slip angle (cornering).
    static void Tires(const RCBuggy::Runtime& rt, float width)
    {
        const RCBuggy::Params& P = rt.P;
        const float lineH = ImGui::GetTextLineHeight();
        const float tireW = 22.0f, tireH = 44.0f;
        const float rowH = tireH + lineH + 10.0f;
        const ImVec2 size(width, rowH * 2.0f);
        ImVec2 p0 = ImGui::GetCursorScreenPos();
        ImGui::Dummy(size);
        ImDrawList* dl = ImGui::GetWindowDrawList();

        const float cx = p0.x + width * 0.5f;
        const float track = std::min(width * 0.5f, 140.0f) * 0.5f;     // centre to tire centre

        // chassis outline
        dl->AddRect(ImVec2(cx - track * 0.45f, p0.y + tireH * 0.2f), ImVec2(cx + track * 0.45f, p0.y + rowH + tireH * 0.8f),
            IM_COL32(255, 255, 255, 50), 4.0f, 0, 1.5f);
        dl->AddLine(ImVec2(cx - track, p0.y + tireH * 0.5f), ImVec2(cx + track, p0.y + tireH * 0.5f), IM_COL32(255, 255, 255, 50), 1.5f);
        dl->AddLine(ImVec2(cx - track, p0.y + rowH + tireH * 0.5f), ImVec2(cx + track, p0.y + rowH + tireH * 0.5f), IM_COL32(255, 255, 255, 50), 1.5f);

        for (int i = 0; i < 4; i++)
        {
            const RCBuggy::Corner& c = rt.corner[i];
            const bool front = c.end == 0;
            const float x = cx + c.side * track;
            const float y = p0.y + (front ? 0.0f : rowH);
            ImVec2 a(x - tireW * 0.5f, y), b(x + tireW * 0.5f, y + tireH);

            float use = 0.0f, slide = 0.0f;
            if (c.contact && c.load > 0 && c.mu > 0)
            {
                use = sqrtf(c.fx * c.fx + c.fy * c.fy) / (c.mu * c.load);
                double sx = c.slipRatio / P.tirePeakSlipRatio;
                double sy = tan(c.slipAngle) / P.end[c.end].tirePeakTanAlpha;
                slide = (float)sqrt(sx * sx + sy * sy);
            }
            ImVec4 col = !c.contact ? GameStyle::dim : slide < 0.85f ? GameStyle::green : slide < 1.25f ? GameStyle::gold : GameStyle::red;

            dl->AddRectFilled(a, b, IM_COL32(255, 255, 255, 25), 3.0f);
            float fill = std::min(use, 1.0f);
            if (fill > 0)
                dl->AddRectFilled(ImVec2(a.x, b.y - tireH * fill), b, Rgba(col, 0.9f), 3.0f);
            dl->AddRect(a, b, Rgba(col, c.contact ? 1.0f : 0.5f), 3.0f, 0, 1.5f);

            char text[32];
            if (!c.contact)
                snprintf(text, sizeof(text), "air");
            else if (front)
                snprintf(text, sizeof(text), "%+.0f\xC2\xB0", c.slipAngle * 180.0f / (float)RCBuggy::pi);
            else
                snprintf(text, sizeof(text), "%+.0f%%", c.slipRatio * 100.0f);
            ImVec2 ts = ImGui::CalcTextSize(text);
            float tx = c.side < 0 ? a.x - ts.x - 6.0f : b.x + 6.0f;
            dl->AddText(ImVec2(tx, y + (tireH - lineH) * 0.5f), Rgba(c.contact ? GameStyle::text : GameStyle::dim), text);
        }

        // what the two rows mean
        const char* frontLabel = "CORNER";
        const char* rearLabel = "DRIVE";
        dl->AddText(ImVec2(cx - ImGui::CalcTextSize(frontLabel).x * 0.5f, p0.y + tireH + 2.0f), Rgba(GameStyle::dim), frontLabel);
        dl->AddText(ImVec2(cx - ImGui::CalcTextSize(rearLabel).x * 0.5f, p0.y + rowH + tireH + 2.0f), Rgba(GameStyle::dim), rearLabel);
    }
};
CarHud carHud;
}
