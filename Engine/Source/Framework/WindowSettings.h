#pragma once

#include "Reflection/Macros.h"

#include <algorithm>

namespace DeimosForge::Framework
{
    DeimosEnum()
    enum class WindowMode
    {
        Windowed,
        Fullscreen
    };

    enum class VSync
    {
        Off,
        On
    };

    enum class WindowChange
    {
        Size,
        Mode,
        VSync
    };

    struct WindowSettings
    {
        static constexpr int MinWidth = 320;
        static constexpr int MinHeight = 240;
        static constexpr int MaxWidth = 7680;
        static constexpr int MaxHeight = 4320;

        int width = 1280;
        int height = 720;
        bool resizable = true;
        WindowMode mode = WindowMode::Windowed;
        bool vSync = true;

        void LimitSize()
        {
            width = std::clamp(width, MinWidth, MaxWidth);
            height = std::clamp(height, MinHeight, MaxHeight);
        }
    };
}
