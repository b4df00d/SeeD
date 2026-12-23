#pragma once

// Joysticks and RC radios, read straight from their HID reports.
// Not winmm / DirectInput: dinput.dll keeps every HID device of the PC in a table and overruns it
// when one disappears, which corrupts our heap. Here only the joystick itself is ever opened, and
// unplugging it is just a read that fails.

struct Joystick
{
    static constexpr uint maxAxes = 8;          // X Y Z Rx Ry Rz Slider Dial, in HID usage order
    static constexpr uint maxButtons = 32;

    std::wstring path;                          // what is open, empty = nothing
    std::string name;
    bool hasAxis[maxAxes] = {};
    float axes[maxAxes] = {};                   // -1..1
    bool down[maxButtons] = {};
    uint buttonCount = 0;

    Joystick() = default;
    Joystick(const Joystick&) = delete;
    Joystick& operator=(const Joystick&) = delete;
    ~Joystick() { Close(); }

    // Xbox pads also show up as HID devices, with IG_ in their path: XInput reads those.
    static std::vector<std::wstring> Enumerate()
    {
        UINT count = 0;
        GetRawInputDeviceList(nullptr, &count, sizeof(RAWINPUTDEVICELIST));
        std::vector<RAWINPUTDEVICELIST> list(count);
        count = GetRawInputDeviceList(list.data(), &count, sizeof(RAWINPUTDEVICELIST));
        if (count == (UINT)-1)
            return {};

        std::vector<std::wstring> paths;
        for (UINT i = 0; i < count; i++)
        {
            RID_DEVICE_INFO info{};
            info.cbSize = sizeof(info);
            UINT size = sizeof(info);
            if (list[i].dwType != RIM_TYPEHID || (int)GetRawInputDeviceInfoW(list[i].hDevice, RIDI_DEVICEINFO, &info, &size) <= 0)
                continue;
            bool isJoystick = info.hid.usUsage == HID_USAGE_GENERIC_JOYSTICK || info.hid.usUsage == HID_USAGE_GENERIC_GAMEPAD;
            if (info.hid.usUsagePage != HID_USAGE_PAGE_GENERIC || !isJoystick)
                continue;
            WCHAR devicePath[512];
            size = 512;
            if ((int)GetRawInputDeviceInfoW(list[i].hDevice, RIDI_DEVICENAME, devicePath, &size) <= 0)
                continue;
            if (!wcsstr(devicePath, L"IG_") && !wcsstr(devicePath, L"ig_"))
                paths.push_back(devicePath);
        }
        return paths;
    }

    bool Open(const std::wstring& devicePath)
    {
        Close();
        file = CreateFileW(devicePath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return false;
        path = devicePath;
        if (!HidD_GetPreparsedData(file, &layout) || !ReadLayout())
        {
            Close();
            return false;
        }
        WCHAR product[127] = {};
        char utf8[384] = {};
        if (HidD_GetProductString(file, product, sizeof(product)))
            WideCharToMultiByte(CP_UTF8, 0, product, -1, utf8, sizeof(utf8) - 1, nullptr, nullptr);
        name = utf8[0] ? utf8 : "Joystick";
        return true;
    }

    void Close()
    {
        if (pending)
        {
            // the read still owns `report`: wait until it has let go
            DWORD size;
            CancelIoEx(file, &overlapped);
            GetOverlappedResult(file, &overlapped, &size, TRUE);
            pending = false;
        }
        if (layout)
            HidD_FreePreparsedData(layout);
        layout = nullptr;
        if (file != INVALID_HANDLE_VALUE)
            CloseHandle(file);
        file = INVALID_HANDLE_VALUE;
        path.clear();
        received = false;
        buttonCount = 0;
        memset(hasAxis, 0, sizeof(hasAxis));
        memset(axes, 0, sizeof(axes));
        memset(down, 0, sizeof(down));
        axisCaps.clear();
    }

    // Takes in every report since the last call, without waiting. False when the device is gone
    // (it is closed then), or has not said anything yet: its axes are unknown until it does.
    bool Read()
    {
        static constexpr uint maxReports = 64;
        for (uint i = 0; i < maxReports && file != INVALID_HANDLE_VALUE; i++)
        {
            DWORD size = 0;
            if (!pending)
            {
                overlapped = {};
                pending = ReadFile(file, report.data(), (DWORD)report.size(), nullptr, &overlapped) || GetLastError() == ERROR_IO_PENDING;
            }
            if (pending && GetOverlappedResult(file, &overlapped, &size, FALSE))
            {
                pending = false;
                ParseReport(size);
                received = true;
            }
            else if (pending && GetLastError() == ERROR_IO_INCOMPLETE)
                break;
            else
            {
                pending = false;
                Close();
            }
        }
        return received;
    }

private:
    struct AxisCaps
    {
        uint axis;
        USAGE usage;
        uint bits;
        LONG min;
        LONG max;
    };

    HANDLE file = INVALID_HANDLE_VALUE;
    PHIDP_PREPARSED_DATA layout = nullptr;
    OVERLAPPED overlapped = {};
    std::vector<char> report;
    std::vector<AxisCaps> axisCaps;
    bool pending = false;
    bool received = false;

    bool ReadLayout()
    {
        HIDP_CAPS caps;
        if (HidP_GetCaps(layout, &caps) != HIDP_STATUS_SUCCESS || caps.InputReportByteLength == 0)
            return false;
        report.resize(caps.InputReportByteLength);

        USHORT count = caps.NumberInputValueCaps;
        std::vector<HIDP_VALUE_CAPS> values(count);
        if (count > 0 && HidP_GetValueCaps(HidP_Input, values.data(), &count, layout) == HIDP_STATUS_SUCCESS)
            for (USHORT i = 0; i < count; i++)
                AddAxes(values[i]);

        count = caps.NumberInputButtonCaps;
        std::vector<HIDP_BUTTON_CAPS> buttons(count);
        if (count > 0 && HidP_GetButtonCaps(HidP_Input, buttons.data(), &count, layout) == HIDP_STATUS_SUCCESS)
            for (USHORT i = 0; i < count; i++)
                if (buttons[i].UsagePage == HID_USAGE_PAGE_BUTTON)
                    buttonCount = std::max(buttonCount, (uint)(buttons[i].IsRange ? buttons[i].Range.UsageMax : buttons[i].NotRange.Usage));
        buttonCount = std::min(buttonCount, maxButtons);
        return true;
    }

    void AddAxes(const HIDP_VALUE_CAPS& caps)
    {
        if (caps.UsagePage != HID_USAGE_PAGE_GENERIC)
            return;
        uint first = caps.IsRange ? caps.Range.UsageMin : caps.NotRange.Usage;
        uint last = caps.IsRange ? caps.Range.UsageMax : caps.NotRange.Usage;
        for (uint usage = first; usage <= last; usage++)
        {
            uint axis = usage - HID_USAGE_GENERIC_X;    // wraps far out of range below X
            if (axis >= maxAxes || hasAxis[axis])
                continue;
            AxisCaps a = { axis, (USAGE)usage, caps.BitSize, caps.LogicalMin, caps.LogicalMax };
            if (a.max <= a.min)                         // an unsigned maximum that reads back as negative
            {
                a.min = 0;
                a.max = (LONG)((1ull << std::min(a.bits, 31u)) - 1);
            }
            hasAxis[axis] = true;
            axisCaps.push_back(a);
        }
    }

    // A device can split its controls over several reports: what this one lacks keeps its value.
    void ParseReport(DWORD size)
    {
        for (const AxisCaps& a : axisCaps)
        {
            ULONG raw = 0;
            if (HidP_GetUsageValue(HidP_Input, HID_USAGE_PAGE_GENERIC, 0, a.usage, &raw, layout, report.data(), size) != HIDP_STATUS_SUCCESS)
                continue;
            LONG value = (LONG)raw;
            if (a.min < 0 && a.bits < 32)
                value = (LONG)(raw << (32 - a.bits)) >> (32 - a.bits);      // sign extension
            float x = (float)(((double)value - a.min) / ((double)a.max - a.min) * 2.0 - 1.0);
            axes[a.axis] = std::clamp(x, -1.0f, 1.0f);
        }

        USAGE pressed[128];
        ULONG count = 128;
        if (buttonCount == 0 || HidP_GetUsages(HidP_Input, HID_USAGE_PAGE_BUTTON, 0, pressed, &count, layout, report.data(), size) != HIDP_STATUS_SUCCESS)
            return;
        memset(down, 0, sizeof(down));
        for (ULONG i = 0; i < count; i++)
            if (pressed[i] >= 1 && pressed[i] <= buttonCount)
                down[pressed[i] - 1] = true;
    }
};
