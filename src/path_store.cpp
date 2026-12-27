#include "path_store.h"
#include "config.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace path_store
{

namespace
{
    // Whole numbers, so that the file does not depend on the decimal separator of the system
    constexpr double kPosUnits = 1000.0;    // millimeters
    constexpr double kRotUnits = 1000000.0;

    std::string FileName()
    {
        std::string dir = config::GetDllDirectory();
        return (dir.empty() ? std::string(".") : dir) + "\\VideoMode_Paths.ini";
    }

    std::string Section(unsigned system, int slot)
    {
        char buf[48];
        if (system) std::snprintf(buf, sizeof(buf), "System %08x Path %d", system, slot + 1);
        else        std::snprintf(buf, sizeof(buf), "Ship Path %d", slot + 1);
        return buf;
    }

    bool ParsePoint(const char* text, camera_path::Pose& out)
    {
        double v[7];
        for (double& x : v)
        {
            char* end = nullptr;
            x = static_cast<double>(std::strtoll(text, &end, 10));
            if (end == text) return false;
            text = end;
        }
        double len = 0.0;
        for (int k = 0; k < 4; ++k) len += v[3 + k] * v[3 + k];
        len = std::sqrt(len);
        if (len < kRotUnits * 0.5) return false;
        for (int k = 0; k < 3; ++k) out.Pos[k] = static_cast<float>(v[k] / kPosUnits);
        for (int k = 0; k < 4; ++k) out.Rot[k] = static_cast<float>(v[3 + k] / len);
        return true;
    }
}

Path Load(unsigned system, int slot)
{
    Path path;
    std::string file = FileName(), section = Section(system, slot);
    auto number = [&](const char* key, int fallback)
    {
        return static_cast<int>(GetPrivateProfileIntA(section.c_str(), key, fallback, file.c_str()));
    };
    path.Seconds    = std::clamp(number("Seconds", path.Seconds), 1, 3600);
    path.LookAtShip = number("LookAtShip", path.LookAtShip) != 0;
    path.Soft       = number("SoftStartStop", path.Soft) != 0;
    for (size_t i = 0; i < kMaxPoints; ++i)
    {
        char key[16], text[256];
        std::snprintf(key, sizeof(key), "Point%u", static_cast<unsigned>(i + 1));
        GetPrivateProfileStringA(section.c_str(), key, "", text, sizeof(text), file.c_str());
        camera_path::Pose p;
        if (!ParsePoint(text, p)) break;
        path.Points.push_back(p);
    }
    return path;
}

bool Save(unsigned system, int slot, const Path& path)
{
    std::string file = FileName(), section = Section(system, slot);
    // All lines of a section, each ending with a zero
    std::string text = "Seconds=" + std::to_string(path.Seconds) + '\0';
    text += std::string("LookAtShip=") + (path.LookAtShip ? "1" : "0") + '\0';
    text += std::string("SoftStartStop=") + (path.Soft ? "1" : "0") + '\0';
    for (size_t i = 0; i < path.Points.size(); ++i)
    {
        const camera_path::Pose& p = path.Points[i];
        char line[256];
        int len = std::snprintf(line, sizeof(line), "Point%u=", static_cast<unsigned>(i + 1));
        for (int k = 0; k < 7; ++k)
        {
            double v = k < 3 ? p.Pos[k] * kPosUnits : p.Rot[k - 3] * kRotUnits;
            len += std::snprintf(line + len, sizeof(line) - len, k ? " %lld" : "%lld",
                                 static_cast<long long>(std::llround(v)));
        }
        text.append(line, static_cast<size_t>(len) + 1);
    }
    return WritePrivateProfileSectionA(section.c_str(), text.c_str(), file.c_str()) != 0;
}

void Delete(unsigned system, int slot)
{
    WritePrivateProfileStringA(Section(system, slot).c_str(), nullptr, nullptr, FileName().c_str());
}

} // namespace path_store
