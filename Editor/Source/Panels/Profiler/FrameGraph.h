#pragma once

#include "Core/Profiler.h"

#include <deque>
#include <optional>
#include <string>

namespace DeimosForge::Editor::FrameGraph
{
    std::optional<size_t> Draw(const std::deque<Core::ProfileFrame>& frames, size_t capacity, std::optional<size_t> selected);
    std::string Describe(const Core::ProfileFrame& frame);
}
