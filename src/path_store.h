#pragma once

// Camera paths on disk: VideoMode_Paths.ini next to the DLL.

#include "camera_path.h"

#include <vector>

namespace path_store
{

constexpr int    kSlots     = 9;
constexpr size_t kMaxPoints = 100;

struct Path
{
    std::vector<camera_path::Pose> Points;
    int  Seconds    = 10;
    bool LookAtShip = false;
    bool Soft       = true; // soft start and stop
};

// system: id of the star system, 0 = the path is relative to the own ship
Path Load(unsigned system, int slot);
bool Save(unsigned system, int slot, const Path& path);
void Delete(unsigned system, int slot);

} // namespace path_store
