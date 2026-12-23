#pragma once

#include "Assets/AssetDatabase.h"

namespace BrightBox3D::Editor
{
    class ReflectedAssetInspector
    {
    public:
        template <typename T>
        std::shared_ptr<T> Draw(const Core::Guid& guid)
        {
            Core::Result<std::shared_ptr<T>> asset = Assets::AssetDatabase::Get().Load<T>(guid);
            if (!asset)
            {
                Assets::ReportLoadFailure(asset.GetError());
                return nullptr;
            }
            DrawProperties(guid, **asset);
            return *asset;
        }

        void MarkEdited() { m_editing = true; }
        void SaveWhenIdle(const Core::Guid& guid, const Assets::Asset& asset);

    private:
        void DrawProperties(const Core::Guid& guid, Assets::Asset& asset);

        bool m_editing = false;
    };
}
