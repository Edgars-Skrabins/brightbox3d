#include "Level/LevelSerializer.h"

#include "Level/LevelObjectLinking.h"
#include "Level/LevelReader.h"

#include <unordered_set>

namespace DeimosForge::Level
{
    namespace
    {
        constexpr const char* PrototypeLevelName = "Prototype";
    }

    LevelObjectLibrary& LevelObjectLibrary::Get()
    {
        static LevelObjectLibrary* library = new LevelObjectLibrary();
        return *library;
    }

    LevelObjectLibrary::LevelObjectLibrary() = default;

    LevelObject* LevelObjectLibrary::GetPrototype(const Core::Guid& asset)
    {
        auto it = m_entries.find(asset);
        if (it != m_entries.end())
        {
            return it->second.root;
        }
        Entry entry;
        entry.level = std::make_unique<Level>(PrototypeLevelName);
        Core::Result<LevelObject*> root = LevelReader::InstantiateAsset(*entry.level, asset, nullptr, nullptr, Core::Guid::Generate(), Initialization::Deferred, TemplateAccess::Allow);
        if (!root)
        {
            return nullptr;
        }
        entry.root = *root;
        entry.bySource = LevelObjectLinking::IndexBySource(*entry.root);
        m_entries[asset] = std::move(entry);
        return *root;
    }

    LevelObject* LevelObjectLibrary::FindPrototypeNode(const Core::Guid& asset, const Core::Guid& sourceId)
    {
        if (!GetPrototype(asset))
        {
            return nullptr;
        }
        auto& bySource = m_entries[asset].bySource;
        auto it = bySource.find(sourceId);
        return it == bySource.end() ? nullptr : it->second;
    }

    void LevelObjectLibrary::LoadForOpenLevels()
    {
        std::unordered_set<Core::Guid> assets;
        for (const Level* level : Level::GetAllLevels())
        {
            for (const auto& object : level->GetObjects())
            {
                if (object->GetLink().isRoot)
                {
                    assets.insert(object->GetLink().asset);
                }
            }
        }
        for (const Core::Guid& asset : assets)
        {
            GetPrototype(asset);
        }
    }

    void LevelObjectLibrary::Invalidate(const Core::Guid& asset)
    {
        m_entries.erase(asset);
    }

    void LevelObjectLibrary::Abandon()
    {
        for (auto& [asset, entry] : m_entries)
        {
            Level::Abandon(*entry.level.release());
        }
        m_entries.clear();
        m_instantiating.clear();
    }

    void LevelObjectLibrary::Clear()
    {
        m_entries.clear();
    }
}
