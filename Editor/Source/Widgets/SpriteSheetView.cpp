#include "Widgets/SpriteSheetView.h"

#include "EditorApplication.h"
#include "EditorPreferences.h"
#include "EditorText.h"
#include "ImGui/ImGuiRenderer.h"
#include "Rendering/SpriteUv.h"
#include "TexturePreviews.h"
#include "Theme.h"

#include <algorithm>

namespace DeimosForge::Editor::SpriteSheetView
{
    namespace
    {
        constexpr float OutlineThickness = 1.0f;
        constexpr float HighlightThickness = 2.0f;
        constexpr float GridAlpha = 0.35f;

        struct SheetImage
        {
            RHI::Texture* texture = nullptr;
            Math::Vector2 size;
        };

        std::optional<SheetImage> LoadImage(EditorApplication& application, const Rendering::SpriteSheet& sheet)
        {
            std::optional<Math::Vector2> size = Rendering::LoadTextureSize(sheet);
            RHI::Texture* texture = size ? application.GetTexturePreviews().Get(sheet.m_texture.guid) : nullptr;
            if (!texture)
            {
                ImGui::TextDisabled("%s", Text(EditorText::SheetWithoutTexture));
                return std::nullopt;
            }
            return SheetImage{ texture, *size };
        }
    }

    std::optional<int32_t> Draw(EditorApplication& application, const Rendering::SpriteSheet& sheet, const FrameColor& frameColor)
    {
        std::optional<SheetImage> image = LoadImage(application, sheet);
        if (!image)
        {
            return std::nullopt;
        }
        float scale = std::min(ImGui::GetContentRegionAvail().x / image->size.x, ScaledMetric(EditorMetric::SpriteSheetViewMaxHeight) / image->size.y);
        ImVec2 origin = ImGui::GetCursorScreenPos();
        ImGui::Image(ImGuiRenderer::ToTextureId(image->texture), ImVec2(image->size.x * scale, image->size.y * scale));
        bool hovered = ImGui::IsItemHovered();
        ImVec2 mouse = ImGui::GetIO().MousePos;
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        std::optional<int32_t> clicked;
        for (int32_t index = 0; index < sheet.GetFrameCount(image->size); ++index)
        {
            std::optional<Rendering::SpriteFrame> frame = sheet.GetFrame(index, image->size);
            if (!frame)
            {
                continue;
            }
            ImVec2 minimum(origin.x + frame->position.x * scale, origin.y + frame->position.y * scale);
            ImVec2 maximum(minimum.x + frame->size.x * scale, minimum.y + frame->size.y * scale);
            drawList->AddRect(minimum, maximum, EditorColorU32(EditorColor::TextDim, GridAlpha), 0.0f, 0, OutlineThickness);
            if (std::optional<ImU32> color = frameColor ? frameColor(index) : std::nullopt)
            {
                drawList->AddRect(minimum, maximum, *color, 0.0f, 0, HighlightThickness);
            }
            if (hovered && mouse.x >= minimum.x && mouse.y >= minimum.y && mouse.x < maximum.x && mouse.y < maximum.y)
            {
                drawList->AddRect(minimum, maximum, EditorColorU32(EditorColor::Text), 0.0f, 0, HighlightThickness);
                ImGui::SetTooltip("%s", Text(EditorText::SpriteFrameTooltip, index).c_str());
                if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
                {
                    clicked = index;
                }
            }
        }
        return clicked;
    }

    void DrawFrame(EditorApplication& application, const Rendering::SpriteSheet& sheet, int32_t index)
    {
        std::optional<SheetImage> image = LoadImage(application, sheet);
        std::optional<Rendering::SpriteFrame> frame = image ? sheet.GetFrame(index, image->size) : std::nullopt;
        if (!frame)
        {
            return;
        }
        Rendering::SpriteUv uv = Rendering::MakeSpriteUv(*frame, image->size);
        float size = ScaledMetric(EditorMetric::SpritePreviewSize);
        float scale = std::min(size / frame->size.x, size / frame->size.y);
        ImGui::Image(ImGuiRenderer::ToTextureId(image->texture), ImVec2(frame->size.x * scale, frame->size.y * scale), ImVec2(uv.minimum.x, uv.minimum.y), ImVec2(uv.maximum.x, uv.maximum.y));
    }
}
