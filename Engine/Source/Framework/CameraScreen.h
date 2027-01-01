#pragma once

#include "UI/Binding.h"

namespace DeimosForge::RHI
{
    class CommandList;
    class Texture;
}

namespace DeimosForge::Platform
{
    class Window;
}

namespace DeimosForge::Framework
{
    class Camera;

    UI::BindingRoots BuildBindingRoots(const Camera& camera, Level::Level& level);
    void RenderCameraScreen(RHI::CommandList& commands, Camera& camera, Level::Level& level, RHI::Texture* target, Platform::Window* window);
}
