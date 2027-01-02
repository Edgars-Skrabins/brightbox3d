#include "Runtime/WindowSetup.h"

#include "RHI/Resources.h"

namespace DeimosForge::Runtime::WindowSetup
{
    namespace
    {
        float GetDesktopScale(const Platform::Window& window)
        {
            float pixels = window.GetFramebufferSize().x;
            return pixels > 0.0f ? window.GetContentScale().x * window.GetSize().x / pixels : 1.0f;
        }
    }

    Platform::WindowDesc GetWindowDesc(const std::string& title, const Framework::WindowSettings& settings)
    {
        Platform::WindowDesc desc;
        desc.title = title;
        desc.width = settings.width;
        desc.height = settings.height;
        desc.resizable = settings.resizable;
        return desc;
    }

    RHI::PresentMode GetPresentMode(const Framework::WindowSettings& settings)
    {
        return settings.vSync ? RHI::PresentMode::VSync : RHI::PresentMode::Immediate;
    }

    void ApplyMode(Platform::Window& window, Framework::WindowMode mode)
    {
        if (mode == Framework::WindowMode::Windowed)
        {
            window.LeaveFullscreen();
        }
        else if (!Platform::Window::IsInBackground())
        {
            window.EnterFullscreen();
        }
    }

    void ApplyChange(Platform::Window& window, RHI::Swapchain& swapchain, const Framework::WindowSettings& settings, Framework::WindowChange change)
    {
        switch (change)
        {
        case Framework::WindowChange::Size:
            window.SetSize(Math::Vector2(static_cast<float>(settings.width), static_cast<float>(settings.height)) * GetDesktopScale(window));
            break;
        case Framework::WindowChange::Mode:
            ApplyMode(window, settings.mode);
            break;
        case Framework::WindowChange::VSync:
            swapchain.SetVSync(settings.vSync);
            break;
        }
    }
}
