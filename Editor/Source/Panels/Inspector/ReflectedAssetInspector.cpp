#include "Panels/Inspector/ReflectedAssetInspector.h"

#include "PropertyDrawer.h"
#include "Serialization/ObjectSerializer.h"

#include <imgui.h>

namespace DeimosForge::Editor
{
    void ReflectedAssetInspector::DrawProperties()
    {
        PropertyDrawOptions options;
        options.instanceContext = false;
        options.access = Assets::AssetDatabase::Get().IsBuiltin(m_guid) ? FieldAccess::ReadOnly : FieldAccess::Editable;
        if (PropertyDrawer::DrawObject(*m_asset, options))
        {
            m_editing = true;
        }
    }

    void ReflectedAssetInspector::SaveWhenIdle()
    {
        if (!ImGui::IsAnyItemActive())
        {
            FinishEdit();
        }
    }

    void ReflectedAssetInspector::FinishEdit()
    {
        std::shared_ptr<Assets::Asset> asset = std::move(m_asset);
        if (!asset || !m_editing)
        {
            return;
        }
        m_editing = false;
        Serialization::JsonDocument document;
        Serialization::SerializeProperties(*asset, document, document.GetAllocator());
        Assets::AssetDatabase::Get().SaveJsonAsset(m_guid, document);
    }
}
