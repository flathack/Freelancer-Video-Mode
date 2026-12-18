#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include "config.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

namespace config
{

Settings g_cfg;

namespace
{
    std::string g_dllDir;
    std::string g_iniPath;

    std::string ToLower(std::string s)
    {
        for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    i18n::Lang DetectSystemLang()
    {
        LANGID id = GetUserDefaultUILanguage();
        return (PRIMARYLANGID(id) == LANG_GERMAN) ? i18n::Lang::German : i18n::Lang::English;
    }

    unsigned ParseVkName(const char* name, unsigned fallback)
    {
        if (!name || !*name) return fallback;
        std::string s = ToLower(name);
        if (s == "none" || s == "0" || s == "off") return 0;

        // Function keys F1..F12 (strictly digits after 'f')
        if (s.size() >= 2 && s.size() <= 3 && s[0] == 'f' &&
            std::all_of(s.begin() + 1, s.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }))
        {
            int n = std::atoi(s.c_str() + 1);
            if (n >= 1 && n <= 12) return static_cast<unsigned>(VK_F1 + (n - 1));
        }

        if (s == "insert" || s == "ins") return VK_INSERT;
        if (s == "home") return VK_HOME;
        if (s == "pause") return VK_PAUSE;
        if (s == "scroll" || s == "scrolllock") return VK_SCROLL;

        char* end = nullptr;
        int base = (s.size() > 2 && s[0] == '0' && s[1] == 'x') ? 16 : 10;
        unsigned long num = std::strtoul(s.c_str(), &end, base);
        if (end && *end == '\0' && num > 0 && num <= 0xFF)
            return static_cast<unsigned>(num);
        return fallback;
    }
}

std::string GetDllDirectory()
{
    return g_dllDir;
}

void Init(HMODULE selfModule)
{
    char path[MAX_PATH] = {};
    if (GetModuleFileNameA(selfModule, path, MAX_PATH) > 0)
    {
        char* slash = std::strrchr(path, '\\');
        if (!slash) slash = std::strrchr(path, '/');
        if (slash)
        {
            g_dllDir.assign(path, slash - path);
            g_iniPath = g_dllDir + "\\VideoMode.ini";
        }
    }

    if (g_iniPath.empty())
        g_iniPath = "VideoMode.ini";

    char langBuf[32] = {};
    GetPrivateProfileStringA("VideoMode", "Language", "en", langBuf, sizeof(langBuf), g_iniPath.c_str());
    std::string lang = ToLower(langBuf);
    if (lang == "de" || lang == "german" || lang == "deutsch")
    {
        g_cfg.Language = i18n::Lang::German;
        g_cfg.LanguageAuto = false;
    }
    else if (lang == "auto")
    {
        g_cfg.Language = DetectSystemLang();
        g_cfg.LanguageAuto = true;
    }
    else
    {
        g_cfg.Language = i18n::Lang::English;
        g_cfg.LanguageAuto = false;
    }

    g_cfg.PosX = GetPrivateProfileIntA("VideoMode", "PosX", 16, g_iniPath.c_str());
    g_cfg.PosY = GetPrivateProfileIntA("VideoMode", "PosY", 84, g_iniPath.c_str());
    g_cfg.ShowButton = GetPrivateProfileIntA("VideoMode", "ShowButton", 1, g_iniPath.c_str()) != 0;

    char keyBuf[32] = {};
    GetPrivateProfileStringA("VideoMode", "ToggleButtonKey", "F10", keyBuf, sizeof(keyBuf), g_iniPath.c_str());
    g_cfg.ToggleKey = ParseVkName(keyBuf, VK_F10);

    GetPrivateProfileStringA("VideoMode", "QuickStartKey", "F9", keyBuf, sizeof(keyBuf), g_iniPath.c_str());
    g_cfg.QuickStartKey = ParseVkName(keyBuf, VK_F9);
}

void SavePosition(int x, int y)
{
    g_cfg.PosX = x;
    g_cfg.PosY = y;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%d", x);
    WritePrivateProfileStringA("VideoMode", "PosX", buf, g_iniPath.c_str());
    std::snprintf(buf, sizeof(buf), "%d", y);
    WritePrivateProfileStringA("VideoMode", "PosY", buf, g_iniPath.c_str());
}

} // namespace config
