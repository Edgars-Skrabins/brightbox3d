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
            m_guid = guid;
            m_asset = *asset;
            DrawProperties();
            return *asset;
        }

        void MarkEdited() { m_editing = true; }
        void SaveWhenIdle();
        void FinishEdit();

    private:
        void DrawProperties();

        Core::Guid m_guid;
        std::shared_ptr<Assets::Asset> m_asset;
        bool m_editing = false;
    };
}
