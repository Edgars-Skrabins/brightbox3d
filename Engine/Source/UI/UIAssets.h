#pragma once

#include "Assets/TextAsset.h"
#include "UI/FontData.h"

namespace DeimosForge::UI
{
    DeimosClass()
    class ScreenAsset : public Assets::TextAsset
    {
        DeimosBody()
    public:
        static constexpr Assets::AssetType Type = Assets::AssetType::Screen;
    };

    DeimosClass()
    class WidgetAsset : public Assets::TextAsset
    {
        DeimosBody()
    public:
        static constexpr Assets::AssetType Type = Assets::AssetType::Widget;
    };

    DeimosClass()
    class StyleSheetAsset : public Assets::TextAsset
    {
        DeimosBody()
    public:
        static constexpr Assets::AssetType Type = Assets::AssetType::StyleSheet;
    };

    DeimosClass()
    class FontAsset : public Assets::Asset
    {
        DeimosBody()
    public:
        static constexpr Assets::AssetType Type = Assets::AssetType::Font;

        FontData& GetData() { return m_data; }
        const FontData& GetData() const { return m_data; }

    private:
        FontData m_data;
    };

    void RegisterUIAssets();
}
