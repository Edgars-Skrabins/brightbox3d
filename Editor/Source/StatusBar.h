#pragma once

#include <string>

namespace DeimosForge::Level
{
    class Level;
}

namespace DeimosForge::Rendering
{
    struct RenderStatistics;
}

namespace DeimosForge::Editor::StatusBar
{
    void Draw(const std::string& deviceName, const Rendering::RenderStatistics& statistics, const Level::Level* level, const std::string& interruption);
}
