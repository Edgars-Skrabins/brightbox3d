#pragma once

#include "Core/Guid.h"

#include <optional>
#include <string>
#include <vector>

namespace DeimosForge::Level
{
    class Level;
    class LevelObject;

    enum class CollectionContent
    {
        Loaded,
        Unreadable
    };

    class LevelCollection
    {
    public:
        LevelCollection(Level& level, std::string name, const Core::Guid& asset);

        Level& GetLevel() const { return m_level; }
        const std::string& GetName() const { return m_name; }
        void SetName(const std::string& name) { m_name = name; }
        const Core::Guid& GetAsset() const { return m_asset; }
        void SetAsset(const Core::Guid& asset) { m_asset = asset; }
        const std::vector<LevelObject*>& GetRoots() const { return m_roots; }
        bool IsDirty() const { return m_isDirty; }
        void SetDirty(bool dirty) { m_isDirty = dirty; }
        CollectionContent GetContent() const { return m_content; }
        void SetContent(CollectionContent content) { m_content = content; }
        bool IsUnreadable() const { return m_content == CollectionContent::Unreadable; }

        void AddRoot(LevelObject* object, std::optional<size_t> position = std::nullopt);
        void RemoveRoot(LevelObject* object);

    private:
        Level& m_level;
        std::string m_name;
        Core::Guid m_asset;
        std::vector<LevelObject*> m_roots;
        bool m_isDirty = false;
        CollectionContent m_content = CollectionContent::Loaded;
    };
}
