#pragma once

#include "Framework/WindowSettings.h"
#include "Platform/Window.h"
#include "RHI/Types.h"

#include <string>

namespace DeimosForge::RHI
{
    class Swapchain;
}

namespace DeimosForge::Runtime::WindowSetup
{
    Platform::WindowDesc GetWindowDesc(const std::string& title, const Framework::WindowSettings& settings);
    RHI::PresentMode GetPresentMode(const Framework::WindowSettings& settings);
    void ApplyMode(Platform::Window& window, Framework::WindowMode mode);
    void ApplyChange(Platform::Window& window, RHI::Swapchain& swapchain, const Framework::WindowSettings& before, const Framework::WindowSettings& now);
}
