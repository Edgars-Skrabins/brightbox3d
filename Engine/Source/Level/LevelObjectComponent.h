#pragma once

#include "Core/Guid.h"
#include "Reflection/EngineObject.h"

namespace DeimosForge::Level
{
    class Level;
    class LevelObject;
    class Transform;

    struct ComponentState
    {
        Core::Guid localId;
        bool isEnabled = true;
    };

    DeimosClass(.abstract = true)
    class LevelObjectComponent : public Reflection::EngineObject
    {
        DeimosBody()
    public:
        LevelObject* GetOwner() const { return m_owner; }
        Transform& GetTransform() const;
        Level* GetLevel() const override;
        Reflection::ObjectIdentity GetIdentity() const override;
        bool IsEnabled() const { return m_state.isEnabled; }
        void SetEnabled(bool enabled);
        bool IsActiveAndEnabled() const;
        const Core::Guid& GetLocalId() const { return m_state.localId; }
        void SetLocalId(const Core::Guid& localId) { m_state.localId = localId; }

    private:
        friend class LevelObject;
        friend class Level;

        LevelObject* m_owner = nullptr;
        ComponentState m_state;
    };
}
