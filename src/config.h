#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "i18n.h"
#include <string>

namespace config
{

struct Settings
{
    i18n::Lang Language       = i18n::Lang::English;
    int        PosX           = 16;
    int        PosY           = 84;
    bool       ShowButton     = true;
    unsigned   ToggleKey      = 0x79; // VK_F10: show/hide VIDEO button
    unsigned   QuickStartKey  = 0x78; // VK_F9:  toggle Video Mode directly (0 = disabled)
    unsigned   ScreenshotKey  = 0x7A; // VK_F11: screenshot (0 = disabled)
    float      UiScale        = 0.f;  // 0 = automatic from the screen height

    std::string ScreenshotDir;        // empty = <Freelancer>\SCREENSHOTS

    bool        ObsEnabled    = false; // start and stop an OBS recording together with Video Mode
    std::string ObsHost       = "127.0.0.1";
    int         ObsPort       = 4455;
    std::string ObsPassword;
};

extern Settings g_cfg;

void Init(HMODULE selfModule);
void SavePosition(int x, int y);
void SaveObsEnabled(bool enabled);
void ReloadObs();  // read host, port and password again
void PinModule();  // keep the DLL loaded for good, called before starting a thread
std::string GetDllDirectory();

} // namespace config
