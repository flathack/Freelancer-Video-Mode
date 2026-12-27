#include "config.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace config
{

Settings g_cfg;

namespace
{
    std::string g_dllDir;
    std::string g_iniPath;
    HMODULE     g_module = nullptr;

    std::string ReadText(const char* key, const char* fallback)
    {
        char buf[512] = {};
        GetPrivateProfileStringA("VideoMode", key, fallback, buf, sizeof(buf), g_iniPath.c_str());
        return buf;
    }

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

        if (std::isdigit(static_cast<unsigned char>(s[0])))
        {
            char* end = nullptr;
            int base = (s.size() > 2 && s[0] == '0' && s[1] == 'x') ? 16 : 10;
            unsigned long num = std::strtoul(s.c_str(), &end, base);
            if (end && *end == '\0' && num > 0 && num <= 0xFF)
                return static_cast<unsigned>(num);
        }
        return fallback;
    }
}

std::string GetDllDirectory()
{
    return g_dllDir;
}

void Init(HMODULE selfModule)
{
    g_module = selfModule;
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
        g_iniPath = ".\\VideoMode.ini";

    char langBuf[32] = {};
    GetPrivateProfileStringA("VideoMode", "Language", "en", langBuf, sizeof(langBuf), g_iniPath.c_str());
    std::string lang = ToLower(langBuf);
    if (lang == "de" || lang == "german" || lang == "deutsch")
        g_cfg.Language = i18n::Lang::German;
    else if (lang == "auto")
        g_cfg.Language = DetectSystemLang();
    else
        g_cfg.Language = i18n::Lang::English;

    g_cfg.PosX = GetPrivateProfileIntA("VideoMode", "PosX", 16, g_iniPath.c_str());
    g_cfg.PosY = GetPrivateProfileIntA("VideoMode", "PosY", 84, g_iniPath.c_str());
    g_cfg.ShowButton = GetPrivateProfileIntA("VideoMode", "ShowButton", 1, g_iniPath.c_str()) != 0;

    char keyBuf[32] = {};
    GetPrivateProfileStringA("VideoMode", "ToggleButtonKey", "F10", keyBuf, sizeof(keyBuf), g_iniPath.c_str());
    g_cfg.ToggleKey = ParseVkName(keyBuf, VK_F10);

    GetPrivateProfileStringA("VideoMode", "QuickStartKey", "F9", keyBuf, sizeof(keyBuf), g_iniPath.c_str());
    g_cfg.QuickStartKey = ParseVkName(keyBuf, VK_F9);
    g_cfg.ScreenshotKey = ParseVkName(ReadText("ScreenshotKey", "F11").c_str(), VK_F11);

    g_cfg.UiScale = static_cast<float>(std::atof(ReadText("UiScale", "0").c_str()));
    if (g_cfg.UiScale > 0.f)
        g_cfg.UiScale = std::clamp(g_cfg.UiScale, 0.5f, 4.f);
    g_cfg.ScreenshotDir = ReadText("ScreenshotDir", "");
    g_cfg.ObsEnabled = GetPrivateProfileIntA("VideoMode", "ObsRecording", 0, g_iniPath.c_str()) != 0;
    ReloadObs();
}

void ReloadObs()
{
    g_cfg.ObsHost = ReadText("ObsHost", "127.0.0.1");
    g_cfg.ObsPort = GetPrivateProfileIntA("VideoMode", "ObsPort", 4455, g_iniPath.c_str());
    g_cfg.ObsPassword = ReadText("ObsPassword", "");
}

void SaveObsEnabled(bool enabled)
{
    g_cfg.ObsEnabled = enabled;
    WritePrivateProfileStringA("VideoMode", "ObsRecording", enabled ? "1" : "0", g_iniPath.c_str());
}

void PinModule()
{
    HMODULE self = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                       reinterpret_cast<LPCSTR>(g_module), &self);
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
