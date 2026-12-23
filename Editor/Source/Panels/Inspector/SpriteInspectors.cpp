#include "Panels/Inspector/SpriteInspectors.h"

#include "EditorApplication.h"
#include "EditorPreferences.h"
#include "EditorText.h"
#include "Rendering/SpriteAnimation.h"
#include "Rendering/SpriteUv.h"
#include "Rendering/TileSet.h"
#include "Widgets/SpriteSheetView.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>

namespace BrightBox3D::Editor::SpriteInspectors
{
    namespace
    {
        std::shared_ptr<Rendering::SpriteSheet> LoadSheet(const Assets::AssetReference<Rendering::SpriteSheet>& reference)
        {
            Core::Result<std::shared_ptr<Rendering::SpriteSheet>> sheet = reference.Load();
            if (!sheet)
            {
                Assets::ReportLoadFailure(sheet.GetError());
                return nullptr;
            }
            return *sheet;
        }
    }

    void DrawSheet(EditorApplication& application, ReflectedAssetInspector& inspector, const Core::Guid& guid)
    {
        std::shared_ptr<Rendering::SpriteSheet> sheet = inspector.Draw<Rendering::SpriteSheet>(guid);
        if (!sheet)
        {
            return;
        }
        ImGui::SeparatorText(Text(EditorText::Preview));
        if (std::optional<Math::Vector2> size = Rendering::LoadTextureSize(*sheet))
        {
            ImGui::TextDisabled("%s", Text(EditorText::SpriteFrameCount, sheet->GetFrameCount(*size)).c_str());
        }
        SpriteSheetView::Draw(application, *sheet, nullptr);
        inspector.SaveWhenIdle(guid, *sheet);
    }

    void DrawAnimation(EditorApplication& application, ReflectedAssetInspector& inspector, const Core::Guid& guid)
    {
        std::shared_ptr<Rendering::SpriteAnimation> animation = inspector.Draw<Rendering::SpriteAnimation>(guid);
        if (!animation)
        {
            return;
        }
        ImGui::SeparatorText(Text(EditorText::Preview));
        if (std::shared_ptr<Rendering::SpriteSheet> sheet = LoadSheet(animation->m_sheet))
        {
            if (!animation->m_frames.empty())
            {
                float time = std::fmod(static_cast<float>(ImGui::GetTime()), std::max(animation->GetLength(), ImGui::GetIO().DeltaTime));
                SpriteSheetView::DrawFrame(application, *sheet, animation->Sample(time).frame);
            }
            ImGui::TextWrapped("%s", Text(EditorText::AnimationClickHint));
            auto highlight = [&](int32_t frame)
            {
                return std::ranges::find(animation->m_frames, frame) != animation->m_frames.end() ? std::optional(EditorColorU32(EditorColor::Accent)) : std::nullopt;
            };
            if (std::optional<int32_t> clicked = SpriteSheetView::Draw(application, *sheet, highlight))
            {
                animation->m_frames.push_back(*clicked);
                inspector.MarkEdited();
            }
        }
        inspector.SaveWhenIdle(guid, *animation);
    }

    void DrawTileSet(EditorApplication& application, ReflectedAssetInspector& inspector, const Core::Guid& guid)
    {
        std::shared_ptr<Rendering::TileSet> tileSet = inspector.Draw<Rendering::TileSet>(guid);
        if (!tileSet)
        {
            return;
        }
        ImGui::SeparatorText(Text(EditorText::SolidTiles));
        if (std::shared_ptr<Rendering::SpriteSheet> sheet = LoadSheet(tileSet->m_sheet))
        {
            ImGui::TextWrapped("%s", Text(EditorText::SolidTilesHint));
            auto highlight = [&](int32_t tile) { return tileSet->IsSolid(tile) ? std::optional(EditorColorU32(EditorColor::Collider)) : std::nullopt; };
            if (std::optional<int32_t> clicked = SpriteSheetView::Draw(application, *sheet, highlight))
            {
                tileSet->ToggleSolid(*clicked);
                inspector.MarkEdited();
            }
        }
        inspector.SaveWhenIdle(guid, *tileSet);
    }
}
