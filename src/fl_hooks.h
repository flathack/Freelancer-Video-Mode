#pragma once

#include "d3d8_mini.h"

namespace fl_hooks
{

bool InstallAll();
void UninstallAll();

flvm_d3d8::IDirect3DDevice8* GetD3DDevice();
void EnsureWndProcHooked();

} // namespace fl_hooks
