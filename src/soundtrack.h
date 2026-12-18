#pragma once

#include <string>
#include <vector>

namespace soundtrack
{

struct Track
{
    unsigned     Id = 0;
    std::string  Nickname;
    std::wstring Label;
};

void LoadIfNeeded();
const std::vector<Track>& Tracks();

} // namespace soundtrack
