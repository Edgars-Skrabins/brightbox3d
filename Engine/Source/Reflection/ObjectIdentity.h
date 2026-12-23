#pragma once

#include "Core/Guid.h"

#include <string>

namespace BrightBox3D::Reflection
{
    struct ObjectIdentity
    {
        Core::Guid id;
        std::string name;
    };
}
