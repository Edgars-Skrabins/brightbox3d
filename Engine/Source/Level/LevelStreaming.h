#pragma once

#include "Core/Guid.h"
#include "Core/Result.h"
#include "Level/LevelSubsystem.h"

#include <functional>
#include <future>
#include <memory>
#include <vector>

namespace DeimosForge::Level
{
    class LevelCollection;
    class LevelCollectionAsset;

    DeimosClass()
    class LevelStreaming : public LevelSubsystem
    {
        DeimosBody()
    public:
        using Callback = std::function<void(LevelCollection*)>;

        explicit LevelStreaming(Level& level);
        ~LevelStreaming() override;

        void OnGameUpdate(float deltaTime) override;
        void OnGameEnd() override;

        void LoadCollectionAsync(const Core::Guid& collection, Callback callback = {});
        bool UnloadCollection(const Core::Guid& collection);
        bool IsLoaded(const Core::Guid& collection) const;
        bool IsLoading(const Core::Guid& collection) const;
        void FlushPending();
        size_t DropCallbacks();

        static LevelStreaming* Get(const Level* level);
        static void LoadAsync(Level& level, const Core::Guid& collection, Callback callback = {});
        static bool Unload(Level& level, const Core::Guid& collection);

    private:
        struct Request
        {
            Core::Guid collection;
            std::future<Core::Result<std::shared_ptr<LevelCollectionAsset>>> asset;
            std::vector<Callback> callbacks;
            bool isCancelled = false;
        };

        bool IsUnloading(const Core::Guid& collection) const;
        Request* FindRequest(const Core::Guid& collection) const;
        bool CancelRequest(const Core::Guid& collection);
        void RemoveUnloaded();
        void Notify(const Callback& callback, LevelCollection* collection);
        void Complete(Request& request, const Core::Result<std::shared_ptr<LevelCollectionAsset>>& asset);

        std::vector<std::unique_ptr<Request>> m_requests;
        std::vector<Core::Guid> m_pendingRemovals;
    };
}
