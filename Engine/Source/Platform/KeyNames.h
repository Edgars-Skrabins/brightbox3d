#pragma once

#include "Platform/Key.h"

#include <optional>
#include <string_view>

namespace DeimosForge::Platform
{
    std::string_view KeyName(Key key);
    std::string_view MouseButtonName(MouseButton button);
    std::optional<Key> FindKey(std::string_view name);
    std::optional<MouseButton> FindMouseButton(std::string_view name);
}
