#pragma once

#include "Core/Guid.h"

#include <string>

namespace DeimosForge::Reflection
{
    struct ObjectIdentity
    {
        Core::Guid id;
        std::string name;
    };
}
