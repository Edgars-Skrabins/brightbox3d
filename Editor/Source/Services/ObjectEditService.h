#pragma once

#include "Core/Guid.h"
#include "Level/Level.h"
#include "Math/Vector3.h"
#include "Rendering/Light.h"
#include "Serialization/Json.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace BrightBox3D::Editor
{
    class EditorContext;

    class ObjectEditService
    {
    public:
        explicit ObjectEditService(EditorContext& context) : m_context(context) {}

        Level::LevelObject* CreateObject(const Reflection::TypeInfo& type, const std::string& name, Level::LevelObject* parent = nullptr);
        Level::LevelObject* CreateModelObject(const Core::Guid& model, const std::string& name, const Math::Vector3& position, Level::LevelObject* parent = nullptr);
        Level::LevelObject* CreateSpriteObject(const Core::Guid& sheet, const std::string& name, const Math::Vector3& position, Level::LevelObject* parent = nullptr);
        Level::LevelObject* CreateTilemapObject(const std::string& name, const Math::Vector3& position, Level::LevelObject* parent = nullptr);
        Level::LevelObject* InstantiateLevelObject(const Core::Guid& asset, const Math::Vector3& position, Level::LevelObject* parent = nullptr);
        Level::LevelObject* CreateLight(Rendering::LightType type);
        static bool CanAddComponents(const Level::LevelObject& object);
        Core::Result<Level::LevelObjectComponent*> AddComponent(Level::LevelObject& object, const Reflection::TypeInfo& type);
        void DeleteSelection();
        void DuplicateSelection();
        void Reparent(Level::LevelObject& object, Level::LevelObject* parent, Level::LevelCollection* collection, std::optional<size_t> siblingPosition);

        bool ApplyPropertyToAsset(Level::LevelObject& object, Level::LevelObjectComponent* component, const std::string& property);
        bool ApplyAllToAsset(Level::LevelObject& linkRoot);

        bool IsInstanceChild(const Level::LevelObject& object) const;

        static void Snapshot(const Level::LevelObject& object, Serialization::JsonDocument& document);
        Level::LevelObject* RestoreSnapshot(const Serialization::JsonValue& snapshot, const Core::Guid& parentId, std::optional<size_t> collectionIndex, size_t siblingIndex);

    private:
        Level::LevelObject* ResolveParent(Level::LevelObject* parent) const;
        Level::LevelObject* CreateEmpty(const std::string& name, const Math::Vector3& position, Level::LevelObject* parent);
        void FinishCreation(Level::LevelObject& object);
        std::vector<Level::LevelObject*> GetSelectedRoots() const;
        bool ApplyUndoably(Level::LevelObject& linkRoot, const std::function<bool()>& apply);

        EditorContext& m_context;
    };
}
