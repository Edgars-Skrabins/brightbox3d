#include "Level/LevelFileStamps.h"

namespace DeimosForge::Level
{
    void LevelFileStamps::Remember(const Core::Guid& asset)
    {
        const Assets::AssetRecord* record = Assets::AssetDatabase::Get().FindRecord(asset);
        m_stamps[asset] = record ? record->sourceStamp : Assets::FileStamp{};
    }

    bool LevelFileStamps::IsChanged(const Core::Guid& asset) const
    {
        const Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
        const Assets::AssetRecord* record = database.FindRecord(asset);
        Assets::FileStamp onDisk = record ? Assets::AssetDatabase::ReadStamp(database.GetAbsolutePath(*record)) : Assets::FileStamp{};
        return onDisk != Get(asset);
    }

    Assets::FileStamp LevelFileStamps::Get(const Core::Guid& asset) const
    {
        auto stamp = m_stamps.find(asset);
        return stamp == m_stamps.end() ? Assets::FileStamp{} : stamp->second;
    }
}
