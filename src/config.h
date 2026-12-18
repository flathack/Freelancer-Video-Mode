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
};

extern Settings g_cfg;

void Init(HMODULE selfModule);
void SavePosition(int x, int y);
std::string GetDllDirectory();

} // namespace config
