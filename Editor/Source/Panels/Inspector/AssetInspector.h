#pragma once

#include "Core/Guid.h"
#include "Panels/Inspector/ImportSettingsInspector.h"
#include "Panels/Inspector/ReflectedAssetInspector.h"

namespace DeimosForge::Assets
{
    struct AssetRecord;
}

namespace DeimosForge::Editor
{
    class EditorApplication;

    class AssetInspector
    {
    public:
        explicit AssetInspector(EditorApplication& application);

        void Draw(const Core::Guid& guid);
        void FinishEdit() { m_reflected.FinishEdit(); }

    private:
        void DrawHeader(const Assets::AssetRecord& record);
        void DrawLevel(const Core::Guid& guid);
        void DrawVariant(const Core::Guid& guid);
        void DrawTemplate(const Core::Guid& guid);
        void DrawMaterial(const Core::Guid& guid);
        void DrawTexture(const Core::Guid& guid);
        void DrawModel(const Assets::AssetRecord& record);
        void DrawTextAsset(const Assets::AssetRecord& record);

        EditorApplication& m_application;
        ReflectedAssetInspector m_reflected;
        ImportSettingsInspector m_importSettings;
    };
}
