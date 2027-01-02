#include "Platform/Window.h"

namespace
{
    const bool s_isInBackground = []
    {
        DeimosForge::Platform::Window::KeepInBackground();
        return true;
    }();
}
