#pragma once

#include "Reflection/EngineObject.h"
#include "Rendering/TextureAsset.h"

namespace DeimosForge::Rendering
{
    enum class TextureProfile
    {
        Default,
        PixelArt
    };

    DeimosClass()
    struct TextureImportSettings : public Reflection::EngineObject
    {
        DeimosBody()
    public:
        TextureImportSettings();
        static void SetProfile(TextureProfile profile);

        DeimosProperty(.edit = Edit::Anywhere)
        bool srgb = true;

        DeimosProperty(.edit = Edit::Anywhere)
        bool normalMap = false;

        DeimosProperty(.edit = Edit::Anywhere)
        bool generateMips = true;

        DeimosProperty(.edit = Edit::Anywhere)
        TextureFilterMode filter = TextureFilterMode::Trilinear;

        DeimosProperty(.edit = Edit::Anywhere)
        TextureWrapMode wrap = TextureWrapMode::Repeat;
    };
}
