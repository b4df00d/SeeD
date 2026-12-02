#pragma once

// Component <-> INI-like text, shared by the RC setup files (.rcsetup, RCBuggy.h) and the track /
// gym files (.track / .gym, Track.h). Written from the generated component reflection
// (knownComponents), so a field added to a component is saved without touching this:
//   [ComponentName]
//   key = value             scalars: one number; floatN: N numbers; bool: 0 / 1
//   key = v0 v1 v2 ...      arrays (when allowed): the elements in order, trailing elements equal
//                           to the section's defaults are left out
// '#' starts a comment. Handles, matrices and raw members are never written.

namespace ComponentTextFile
{
    struct Section
    {
        const char* name;                   // the component's name in knownComponents
        char* data;                         // the component to write / read into (nullptr: absent)
        const char* defaults = nullptr;     // a default-constructed one: trims array tails
        std::vector<const char*> skip;      // members never written nor read
    };

    static const ComponentInfo* Info(const char* name)
    {
        InitKnownComponents();
        for (const ComponentInfo& c : knownComponents)
            if (c.name == name)
                return &c;
        return nullptr;
    }

    static int Floats(PropertyTypes t)
    {
        switch (t)
        {
        case PropertyTypes::_float: return 1;
        case PropertyTypes::_float2: return 2;
        case PropertyTypes::_float3: return 3;
        case PropertyTypes::_float4: return 4;
        default: return 0;
        }
    }
    static bool Saveable(const MemberInfo& m, bool arrays)
    {
        if (m.dataCount < 1 || (m.dataCount > 1 && !arrays)) return false;
        return Floats(m.dataType) > 0 || m.dataType == PropertyTypes::_int || m.dataType == PropertyTypes::_uint || m.dataType == PropertyTypes::_bool;
    }
    static bool Skipped(const Section& s, const char* name)
    {
        for (const char* k : s.skip)
            if (strcmp(name, k) == 0) return true;
        return false;
    }
    static int Stride(const MemberInfo& m) { return m.size / std::max(m.dataCount, 1); }

    static std::string FormatElement(const MemberInfo& m, const char* p)
    {
        std::string value;
        if (int n = Floats(m.dataType))
        {
            float v[4];
            memcpy(v, p, sizeof(float) * n);
            for (int i = 0; i < n; i++)
            {
                // fewest digits that still read back as exactly this float (0.019, not 0.019000001)
                std::string text;
                for (int digits = 6; digits <= 9; digits++)
                {
                    text = std::format("{:.{}g}", v[i], digits);
                    if (strtof(text.c_str(), nullptr) == v[i]) break;
                }
                value += (i ? " " : "") + text;
            }
        }
        else if (m.dataType == PropertyTypes::_int) { int v; memcpy(&v, p, 4); value = std::format("{}", v); }
        else if (m.dataType == PropertyTypes::_uint) { uint v; memcpy(&v, p, 4); value = std::format("{}", v); }
        else { bool v; memcpy(&v, p, 1); value = v ? "1" : "0"; }
        return value;
    }

    // Parses one element at `text` (advanced past it). False on a bad value; nothing written then.
    static bool ParseElement(const MemberInfo& m, char* p, const char*& text)
    {
        char* end = nullptr;
        if (int n = Floats(m.dataType))
        {
            float v[4];
            for (int i = 0; i < n; i++)
            {
                v[i] = strtof(text, &end);
                if (end == text || !isfinite(v[i])) return false;
                text = end;
            }
            memcpy(p, v, sizeof(float) * n);
            return true;
        }
        if (m.dataType == PropertyTypes::_bool)
        {
            long v = strtol(text, &end, 10);
            if (end == text) return false;
            text = end;
            bool b = v != 0;
            memcpy(p, &b, 1);
            return true;
        }
        long long v = strtoll(text, &end, 10);
        if (end == text || (m.dataType == PropertyTypes::_uint && v < 0)) return false;
        text = end;
        int32_t i = (int32_t)v;
        memcpy(p, &i, 4);
        return true;
    }

    // Copies every member Write would write from the section's defaults (handles, skipped and
    // unsaveable members keep their values): makes a following Read a full load, not a partial one.
    static void ResetSaveable(const Section& s, bool arrays)
    {
        const ComponentInfo* info = Info(s.name);
        if (info == nullptr || s.data == nullptr || s.defaults == nullptr)
            return;
        for (const MemberInfo& m : info->members)
            if (Saveable(m, arrays) && !Skipped(s, m.name.c_str()))
                memcpy(s.data + m.offset, s.defaults + m.offset, m.size);
    }

    // Appends "[name]\nkey = value\n..." for every present section.
    static void Write(std::string& out, const std::vector<Section>& sections, bool arrays)
    {
        for (const Section& s : sections)
        {
            const ComponentInfo* info = Info(s.name);
            if (info == nullptr || s.data == nullptr)
                continue;
            out += std::format("\n[{}]\n", s.name);
            for (const MemberInfo& m : info->members)
            {
                if (!Saveable(m, arrays) || Skipped(s, m.name.c_str()))
                    continue;
                const char* p = s.data + m.offset;
                int stride = Stride(m);
                int count = m.dataCount;
                if (m.dataCount > 1 && s.defaults != nullptr)
                    while (count > 0 && memcmp(p + (count - 1) * stride, s.defaults + m.offset + (count - 1) * stride, stride) == 0)
                        count--;
                if (m.dataCount > 1 && count == 0)
                    continue;
                std::string value;
                for (int e = 0; e < count; e++)
                    value += (e ? " " : "") + FormatElement(m, p + e * stride);
                out += std::format("{} = {}\n", m.name.c_str(), value);
            }
        }
    }

    // Reads sections back. Unknown sections / keys and unparsable values are skipped and listed in
    // `skipped`; a key that is not in the text keeps its current value (array elements past the
    // listed ones too). Returns the number of keys applied.
    static int Read(std::istream& f, const std::vector<Section>& sections, bool arrays, std::string& skipped)
    {
        const Section* section = nullptr;
        const ComponentInfo* info = nullptr;
        int applied = 0;
        std::string line;
        int lineNumber = 0;
        auto trim = [](std::string s)
        {
            size_t a = s.find_first_not_of(" \t\r\n");
            size_t b = s.find_last_not_of(" \t\r\n");
            return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
        };
        while (std::getline(f, line))
        {
            lineNumber++;
            size_t hash = line.find('#');
            if (hash != std::string::npos) line = line.substr(0, hash);
            line = trim(line);
            if (line.empty() || line[0] == ';')
                continue;
            if (line.front() == '[' && line.back() == ']')
            {
                std::string name = trim(line.substr(1, line.size() - 2));
                section = nullptr; info = nullptr;
                for (const Section& s : sections)
                    if (name == s.name) section = &s;
                if (section != nullptr)
                    info = Info(section->name);
                if (section == nullptr || info == nullptr || section->data == nullptr)
                {
                    skipped += std::format(" [{}]", name);
                    section = nullptr;
                }
                continue;
            }
            size_t eq = line.find('=');
            if (eq == std::string::npos || section == nullptr)
            {
                if (section != nullptr) skipped += std::format(" line{}", lineNumber);
                continue;
            }
            std::string key = trim(line.substr(0, eq));
            std::string value = trim(line.substr(eq + 1));
            const MemberInfo* member = nullptr;
            for (const MemberInfo& m : info->members)
                if (m.name == key.c_str()) member = &m;
            if (member == nullptr || !Saveable(*member, arrays) || Skipped(*section, key.c_str()))
            {
                skipped += std::format(" {}", key);
                continue;
            }
            // parse into a scratch copy so a bad value leaves the member untouched
            char* p = section->data + member->offset;
            std::vector<char> scratch(p, p + member->size);
            int stride = Stride(*member);
            const char* text = value.c_str();
            bool ok = true;
            int e = 0;
            for (; e < member->dataCount && ok; e++)
            {
                while (*text == ' ' || *text == '\t') text++;
                if (*text == 0) break;
                ok = ParseElement(*member, scratch.data() + e * stride, text);
            }
            ok = ok && e > 0;
            if (ok)
            {
                memcpy(p, scratch.data(), member->size);
                applied++;
            }
            else skipped += std::format(" {}(bad value)", key);
        }
        return applied;
    }
}
