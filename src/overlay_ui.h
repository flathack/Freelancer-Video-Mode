#pragma once

#include "d3d8_mini.h"

namespace overlay_ui
{

void Init();
void Shutdown();
void OnLostDevice();
void OnResetDevice(flvm_d3d8::IDirect3DDevice8* dev);

float Scale(); // screen pixels per logical unit

void Render(flvm_d3d8::IDirect3DDevice8* dev);
bool HandleMouseButton(int buttonIndex, bool isDown);
bool HandleMouseWheel(int notches);

} // namespace overlay_ui
