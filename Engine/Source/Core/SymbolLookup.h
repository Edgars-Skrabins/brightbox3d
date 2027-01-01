#pragma once

#include <string>
#include <vector>

namespace DeimosForge::Core
{
    struct SourceLocation
    {
        std::string function;
        std::string file;
        int line = 0;
    };

    std::vector<SourceLocation> FindSourceLocations(const std::vector<void*>& frames);
}
