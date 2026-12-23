#pragma once

#include "Rendering/SpriteSheet.h"

#include <imgui.h>

#include <cstdint>
#include <functional>
#include <optional>

namespace BrightBox3D::Editor
{
    class EditorApplication;

    namespace SpriteSheetView
    {
        using FrameColor = std::function<std::optional<ImU32>(int32_t frame)>;

        std::optional<int32_t> Draw(EditorApplication& application, const Rendering::SpriteSheet& sheet, const FrameColor& frameColor);
        void DrawFrame(EditorApplication& application, const Rendering::SpriteSheet& sheet, int32_t frame);
    }
}
