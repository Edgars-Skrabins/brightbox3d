#pragma once

#include "Core/Guid.h"

#include <cstdint>
#include <map>
#include <string>
#include <utility>

namespace BrightBox3D::Rendering
{
    class ModelTextures
    {
    public:
        Core::Guid Find(const std::string& modelPath, const std::string& textureFile);

    private:
        std::map<std::pair<std::string, std::string>, Core::Guid> m_found;
        uint64_t m_revision = 0;
    };
}
