#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "config.h"
#include "fl_hooks.h"
#include "overlay_ui.h"
#include "video_mode.h"

namespace
{
    bool g_installed = false;
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID)
{
    if (fdwReason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(hinstDLL);
        config::Init(hinstDLL);
        overlay_ui::Init();
        if (fl_hooks::InstallAll())
        {
            video_mode::Init();
            g_installed = true;
        }
    }
    else if (fdwReason == DLL_PROCESS_DETACH)
    {
        if (g_installed)
        {
            video_mode::Shutdown();
            fl_hooks::UninstallAll();
            g_installed = false;
        }
    }
    return TRUE;
}
