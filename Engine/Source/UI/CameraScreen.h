#pragma once

#include "Assets/AssetDatabase.h"
#include "Level/LevelObjectComponent.h"
#include "UI/Categories.h"
#include "UI/UIAssets.h"

namespace DeimosForge::UI
{
    DeimosClass(.category = Categories::UI, .icon = Icon::Monitor)
    class CameraScreen : public Level::LevelObjectComponent
    {
        DeimosBody()
    public:
        const Assets::AssetReference<ScreenAsset>& GetScreen() const { return m_screen; }
        void SetScreen(const Assets::AssetReference<ScreenAsset>& screen) { m_screen = screen; }

    private:
        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::UI)
        Assets::AssetReference<ScreenAsset> m_screen;
    };
}
