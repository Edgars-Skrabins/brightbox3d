#pragma once

#include "Core/Guid.h"
#include "Panels/EditorPanel.h"
#include "Panels/Inspector/AssetInspector.h"
#include "Panels/Inspector/LevelInspector.h"
#include "Panels/Inspector/ObjectInspector.h"
#include "Services/SelectionService.h"

#include <optional>

namespace BrightBox3D::Editor
{
    class EditorApplication;

    struct InspectorTarget
    {
        SelectionFocus focus = SelectionFocus::None;
        Core::Guid object;
        Core::Guid asset;
        Level::LevelCollection* collection = nullptr;

        bool operator==(const InspectorTarget& other) const = default;
    };

    class InspectorPanel : public EditorPanel
    {
    public:
        InspectorPanel(EditorApplication& application, int instanceIndex);
        ~InspectorPanel();

        void Draw() override;
        bool IsLocked() const { return m_locked.has_value(); }
        void SetLocked(bool locked);
        void SaveState(Serialization::JsonValue& state, Serialization::JsonAllocator& allocator) const override;
        void LoadState(const Serialization::JsonValue& state) override;

    private:
        InspectorTarget SelectedTarget() const;
        bool TargetExists(const InspectorTarget& target) const;
        void DrawLockButton();
        void DrawObject(const Core::Guid& id);
        void DrawTarget(const InspectorTarget& target);
        void DrawMissingTarget();
        void FinishEdits();
        const InspectorTarget& ChooseTarget();

        EditorApplication& m_application;
        ObjectInspector m_object;
        AssetInspector m_asset;
        LevelInspector m_level;
        InspectorTarget m_drawn;
        bool m_isLeavingTarget = false;
        std::optional<InspectorTarget> m_locked;
        bool m_lockPending = false;
    };
}
