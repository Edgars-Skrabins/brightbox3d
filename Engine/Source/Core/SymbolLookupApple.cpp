#include "Core/SymbolLookup.h"

#include <dlfcn.h>

namespace BrightBox3D::Core
{
    std::vector<SourceLocation> FindSourceLocations(const std::vector<void*>& frames)
    {
        std::vector<SourceLocation> locations;
        for (void* frame : frames)
        {
            Dl_info info{};
            if (frame && dladdr(frame, &info) && info.dli_sname)
            {
                locations.push_back({ info.dli_sname, {}, 0 });
            }
        }
        return locations;
    }
}
