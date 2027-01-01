#pragma once

#include "Level/Categories.h"
#include "Level/LevelObject.h"

namespace DeimosForge::Framework
{
    class Camera;
    class PlayerController;

    DeimosClass(.category = Categories::Gameplay, .icon = Icon::User)
    class PlayableLevelObject : public Level::LevelObject
    {
        DeimosBody()
    public:
        PlayerController* GetController() const { return m_controller; }
        Camera* FindCamera() const;

        virtual void OnPossessed(PlayerController& controller) {}
        virtual void OnUnpossessed() {}

        void CarryReferences(Reflection::ReferenceCarrier& carrier) override;

    private:
        friend class PlayerController;

        PlayerController* m_controller = nullptr;
    };
}
