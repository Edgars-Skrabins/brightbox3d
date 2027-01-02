#pragma once

#include "Assets/AssetDatabase.h"
#include "Core/Guid.h"

#include <unordered_map>

namespace DeimosForge::Level
{
    class LevelFileStamps
    {
    public:
        void Remember(const Core::Guid& asset);
        bool IsChanged(const Core::Guid& asset) const;
        Assets::FileStamp Get(const Core::Guid& asset) const;
        void Set(const Core::Guid& asset, const Assets::FileStamp& stamp) { m_stamps[asset] = stamp; }

    private:
        std::unordered_map<Core::Guid, Assets::FileStamp> m_stamps;
    };
}
