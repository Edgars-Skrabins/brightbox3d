#include "Rendering/TextureImportSettings.h"

namespace BrightBox3D::Rendering
{
    namespace
    {
        TextureProfile s_profile = TextureProfile::Default;
    }

    TextureImportSettings::TextureImportSettings()
    {
        if (s_profile == TextureProfile::PixelArt)
        {
            generateMips = false;
            filter = TextureFilterMode::Point;
            wrap = TextureWrapMode::Clamp;
        }
    }

    void TextureImportSettings::SetProfile(TextureProfile profile)
    {
        s_profile = profile;
    }
}
