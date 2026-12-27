#pragma once

#include "d3d8_mini.h"

#include <string>

// Saves the frame Freelancer has drawn so far as PNG. Reading the picture back happens on the
// render thread, compressing and writing it on a background thread.
namespace screenshot
{

struct Result
{
    bool         Ok = false;
    std::wstring FileName; // without folder
};

// Capture the current render target. Returns false if nothing could be read or the writer is busy.
bool Capture(flvm_d3d8::IDirect3DDevice8* dev);

// Fetch the next finished file. Returns false if there is none.
bool PopResult(Result& out);

} // namespace screenshot
