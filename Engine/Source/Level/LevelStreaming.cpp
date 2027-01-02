#include "Level/LevelStreaming.h"

#include "Assets/AssetDatabase.h"
#include "Core/EngineText.h"
#include "Core/Log.h"
#include "Level/Level.h"
#include "Level/LevelAssets.h"
#include "Level/LevelFileSchema.h"
#include "Level/LevelSerializer.h"
#include "Level/ProfileMarkers.h"
#include "Reflection/GameCall.h"
#include "Reflection/TypeRegistry.h"

#include <algorithm>
#include <chrono>

namespace DeimosForge::Level
{
    namespace
    {
        constexpr const char* StreamingThreadName = "Streaming";
    }

    LevelStreaming::LevelStreaming(Level& level) : LevelSubsystem(level)
    {
    }

    LevelStreaming::~LevelStreaming()
    {
        for (auto& request : m_requests)
        {
            if (request->asset.valid())
            {
                request->asset.wait();
            }
        }
    }

    LevelStreaming* LevelStreaming::Get(const Level* level)
    {
        return level ? level->GetSubsystem<LevelStreaming>() : nullptr;
    }

    void LevelStreaming::LoadAsync(Level& level, const Core::Guid& collection, Callback callback)
    {
        if (LevelStreaming* streaming = Get(&level))
        {
            streaming->LoadCollectionAsync(collection, std::move(callback));
        }
    }

    bool LevelStreaming::Unload(Level& level, const Core::Guid& collection)
    {
        LevelStreaming* streaming = Get(&level);
        return streaming && streaming->UnloadCollection(collection);
    }

    bool LevelStreaming::IsLoaded(const Core::Guid& collection) const
    {
        return GetLevel()->FindCollection(collection) != nullptr && !IsUnloading(collection);
    }

    bool LevelStreaming::IsUnloading(const Core::Guid& collection) const
    {
        return std::find(m_pendingRemovals.begin(), m_pendingRemovals.end(), collection) != m_pendingRemovals.end();
    }

    bool LevelStreaming::IsLoading(const Core::Guid& collection) const
    {
        const Request* request = FindRequest(collection);
        return request && !request->isCancelled;
    }

    LevelStreaming::Request* LevelStreaming::FindRequest(const Core::Guid& collection) const
    {
        auto it = std::ranges::find_if(m_requests, [&](const std::unique_ptr<Request>& request) { return request->collection == collection; });
        return it == m_requests.end() ? nullptr : it->get();
    }

    bool LevelStreaming::CancelRequest(const Core::Guid& collection)
    {
        Request* request = FindRequest(collection);
        if (!request || request->isCancelled)
        {
            return false;
        }
        request->isCancelled = true;
        std::vector<Callback> callbacks = std::move(request->callbacks);
        request->callbacks.clear();
        for (const Callback& callback : callbacks)
        {
            Notify(callback, nullptr);
        }
        return true;
    }

    void LevelStreaming::LoadCollectionAsync(const Core::Guid& collection, Callback callback)
    {
        if (IsLoaded(collection))
        {
            if (callback)
            {
                Notify(callback, GetLevel()->FindCollection(collection));
            }
            return;
        }
        if (Request* pending = FindRequest(collection))
        {
            pending->isCancelled = false;
            if (callback)
            {
                pending->callbacks.push_back(std::move(callback));
            }
            return;
        }
        auto request = std::make_unique<Request>();
        request->collection = collection;
        if (callback)
        {
            request->callbacks.push_back(std::move(callback));
        }
        request->asset = std::async(std::launch::async, [collection]
        {
            Core::Profiler::NameThread(StreamingThreadName);
            return Assets::AssetDatabase::Get().Load<LevelCollectionAsset>(collection);
        });
        m_requests.push_back(std::move(request));
    }

    void LevelStreaming::Complete(Request& request, const Core::Result<std::shared_ptr<LevelCollectionAsset>>& asset)
    {
        if (request.isCancelled)
        {
            return;
        }
        Core::ProfileScope scope(ProfileMarkers::StreamCollection);
        LevelCollection* collection = nullptr;
        if (!asset)
        {
            Core::Log::Error(Core::Text(Core::EngineText::StreamingFailed, Assets::AssetTypeName(Assets::AssetType::LevelCollection), request.collection.ToString(), asset.GetError().GetText()));
        }
        else if (!(collection = GetLevel()->FindCollection(request.collection)))
        {
            collection = GetLevel()->AddCollection(Serialization::GetString(asset->GetDocument(), LevelFileSchema::Name, asset->GetName()), request.collection);
            LevelSerializer::ReadCollection(*GetLevel(), *collection, asset->GetDocument());
            collection->SetDirty(false);
        }
        for (const Callback& callback : request.callbacks)
        {
            Notify(callback, collection);
        }
    }

    void LevelStreaming::Notify(const Callback& callback, LevelCollection* collection)
    {
        Reflection::GameCall::Invoke(*this, Reflection::GameCallback::StreamingFinished, [&] { callback(collection); });
    }

    void LevelStreaming::RemoveUnloaded()
    {
        std::vector<Core::Guid> removals;
        removals.swap(m_pendingRemovals);
        for (const Core::Guid& guid : removals)
        {
            if (LevelCollection* collection = GetLevel()->FindCollection(guid))
            {
                GetLevel()->RemoveCollection(collection);
            }
        }
    }

    void LevelStreaming::OnGameUpdate(float deltaTime)
    {
        RemoveUnloaded();
        for (size_t i = 0; i < m_requests.size();)
        {
            Request& request = *m_requests[i];
            if (IsUnloading(request.collection) || request.asset.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            {
                ++i;
                continue;
            }
            std::unique_ptr<Request> finished = std::move(m_requests[i]);
            m_requests.erase(m_requests.begin() + static_cast<std::ptrdiff_t>(i));
            Complete(*finished, finished->asset.get());
        }
    }

    void LevelStreaming::FlushPending()
    {
        while (!m_requests.empty())
        {
            RemoveUnloaded();
            std::unique_ptr<Request> request = std::move(m_requests.front());
            m_requests.erase(m_requests.begin());
            Complete(*request, request->asset.get());
        }
    }

    size_t LevelStreaming::DropCallbacks()
    {
        size_t count = 0;
        for (auto& request : m_requests)
        {
            count += request->callbacks.size();
            request->callbacks.clear();
        }
        return count;
    }

    void LevelStreaming::OnGameEnd()
    {
        for (auto& request : m_requests)
        {
            if (request->asset.valid())
            {
                request->asset.wait();
            }
        }
        m_requests.clear();
    }

    bool LevelStreaming::UnloadCollection(const Core::Guid& collection)
    {
        LevelCollection* loaded = GetLevel()->FindCollection(collection);
        if (!loaded || IsUnloading(collection))
        {
            return CancelRequest(collection);
        }
        if (!GetLevel()->IsPlaying())
        {
            GetLevel()->RemoveCollection(loaded);
            return true;
        }
        std::vector<LevelObject*> roots = loaded->GetRoots();
        for (LevelObject* root : roots)
        {
            GetLevel()->DestroyObject(root);
        }
        m_pendingRemovals.push_back(collection);
        return true;
    }

    namespace
    {
        struct Registration
        {
            Registration()
            {
                LevelSubsystemRegistry::Register<LevelStreaming>();
            }
        };

        Registration s_registration;

        void DropAllCallbacks()
        {
            size_t count = 0;
            for (Level* level : Level::GetAllLevels())
            {
                if (LevelStreaming* streaming = LevelStreaming::Get(level))
                {
                    count += streaming->DropCallbacks();
                }
            }
            if (count > 0)
            {
                Core::Log::Warning(Core::Text(Core::EngineText::StreamingCallbacksDropped, count));
            }
        }

        const Core::EventHandle s_moduleUnloading = Reflection::TypeRegistry::OnModuleUnloading().Subscribe([](const std::string&) { DropAllCallbacks(); });
    }
}
