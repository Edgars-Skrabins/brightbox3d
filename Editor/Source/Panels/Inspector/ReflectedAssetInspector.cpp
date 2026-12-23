#include "Panels/Inspector/ReflectedAssetInspector.h"

#include "PropertyDrawer.h"
#include "Serialization/ObjectSerializer.h"

#include <imgui.h>

namespace BrightBox3D::Editor
{
    void ReflectedAssetInspector::DrawProperties(const Core::Guid& guid, Assets::Asset& asset)
    {
        PropertyDrawOptions options;
        options.instanceContext = false;
        options.access = Assets::AssetDatabase::Get().IsBuiltin(guid) ? FieldAccess::ReadOnly : FieldAccess::Editable;
        if (PropertyDrawer::DrawObject(asset, options))
        {
            m_editing = true;
        }
    }

    void ReflectedAssetInspector::SaveWhenIdle(const Core::Guid& guid, const Assets::Asset& asset)
    {
        if (!m_editing || ImGui::IsAnyItemActive())
        {
            return;
        }
        m_editing = false;
        Serialization::JsonDocument document;
        Serialization::SerializeProperties(asset, document, document.GetAllocator());
        Assets::AssetDatabase::Get().SaveJsonAsset(guid, document);
    }
}
