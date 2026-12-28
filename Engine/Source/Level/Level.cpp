#include "Level/Level.h"

#include "Core/EngineText.h"
#include "Reflection/GameCall.h"

#include <algorithm>
#include <cstddef>
#include <mutex>

namespace BrightBox3D::Level
{
    namespace
    {
        std::mutex& LevelsMutex()
        {
            static std::mutex* mutex = new std::mutex();
            return *mutex;
        }

        std::vector<Level*>& LiveLevels()
        {
            static std::vector<Level*>* levels = new std::vector<Level*>();
            return *levels;
        }
    }

    std::vector<Level*> Level::GetAllLevels()
    {
        std::lock_guard<std::mutex> lock(LevelsMutex());
        return LiveLevels();
    }

    void Level::Abandon(Level& level)
    {
        std::lock_guard<std::mutex> lock(LevelsMutex());
        std::erase(LiveLevels(), &level);
    }

    Level::Level(std::string name) : m_name(std::move(name))
    {
        m_settings.SetObject();
        CreateSubsystems();
        std::lock_guard<std::mutex> lock(LevelsMutex());
        LiveLevels().push_back(this);
    }

    Level::~Level()
    {
        {
            std::lock_guard<std::mutex> lock(LevelsMutex());
            auto& levels = LiveLevels();
            levels.erase(std::remove(levels.begin(), levels.end(), this), levels.end());
        }
        if (m_isPlaying)
        {
            EndPlay();
        }
        for (auto& object : m_objects)
        {
            for (const auto& component : object->GetComponents())
            {
                for (auto& subsystem : m_subsystems)
                {
                    subsystem->OnComponentRemoved(*component);
                }
            }
        }
        m_index.clear();
        while (!m_objects.empty())
        {
            std::unique_ptr<LevelObject> object = std::move(m_objects.back());
            m_objects.pop_back();
            Reflection::GameCall::Delete(std::move(object));
        }
        m_subsystems.clear();
        m_collections.clear();
    }

    void Level::CreateSubsystems()
    {
        m_subsystems.clear();
        for (auto& [name, factory] : LevelSubsystemRegistry::GetAll())
        {
            if (auto subsystem = factory(*this))
            {
                m_subsystems.push_back(std::move(subsystem));
            }
        }
    }

    LevelCollection* Level::AddCollection(const std::string& name, const Core::Guid& asset, std::optional<size_t> position)
    {
        size_t index = std::min(position.value_or(m_collections.size()), m_collections.size());
        auto added = m_collections.insert(m_collections.begin() + static_cast<std::ptrdiff_t>(index), std::make_unique<LevelCollection>(*this, name, asset));
        MarkHierarchyChanged();
        return added->get();
    }

    void Level::RemoveCollection(LevelCollection* collection)
    {
        if (!collection)
        {
            return;
        }
        std::vector<LevelObject*> roots = collection->GetRoots();
        for (LevelObject* root : roots)
        {
            DestroyObjectImmediate(root);
        }
        m_collections.erase(std::remove_if(m_collections.begin(), m_collections.end(), [&](const auto& entry) { return entry.get() == collection; }), m_collections.end());
        MarkHierarchyChanged();
    }

    LevelCollection* Level::FindCollection(const Core::Guid& asset) const
    {
        for (const auto& collection : m_collections)
        {
            if (collection->GetAsset() == asset)
            {
                return collection.get();
            }
        }
        return nullptr;
    }

    LevelCollection* Level::FindCollectionByName(const std::string& name) const
    {
        for (const auto& collection : m_collections)
        {
            if (collection->GetName() == name)
            {
                return collection.get();
            }
        }
        return nullptr;
    }

    LevelCollection* Level::GetDefaultCollection()
    {
        for (const auto& collection : m_collections)
        {
            if (!collection->IsUnreadable())
            {
                return collection.get();
            }
        }
        return AddCollection(Core::Text(Core::EngineText::MainCollectionName));
    }

    void Level::MoveToCollection(LevelObject& object, LevelCollection* collection)
    {
        object.m_collection = collection;
        for (LevelObject* child : object.m_children)
        {
            MoveToCollection(*child, collection);
        }
    }

    void Level::SetRootCollection(LevelObject& root, LevelCollection* collection, std::optional<size_t> siblingPosition)
    {
        if (!collection || root.m_parent)
        {
            return;
        }
        if (root.m_collection)
        {
            root.m_collection->RemoveRoot(&root);
        }
        MoveToCollection(root, collection);
        collection->AddRoot(&root, siblingPosition);
        MarkHierarchyChanged();
    }

    LevelObject* Level::FindObject(const Core::Guid& id) const
    {
        auto it = m_index.find(id);
        return it == m_index.end() ? nullptr : it->second;
    }

    LevelObject* Level::FindObjectByName(const std::string& name) const
    {
        for (const auto& object : m_objects)
        {
            if (object->GetName() == name && !object->IsPendingDestroy())
            {
                return object.get();
            }
        }
        return nullptr;
    }

    void Level::ForEachObject(const std::function<void(LevelObject&)>& visitor) const
    {
        for (size_t i = 0; i < m_objects.size(); ++i)
        {
            visitor(*m_objects[i]);
        }
    }

    LevelCollection* Level::GetRuntimeCollection()
    {
        LevelCollection* collection = FindCollectionByName(RuntimeCollectionName);
        return collection ? collection : AddCollection(RuntimeCollectionName);
    }
}
