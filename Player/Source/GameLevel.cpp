#include "GameLevel.h"

#include "Assets/AssetDatabase.h"
#include "Core/EngineText.h"
#include "Level/LevelSerializer.h"

namespace DeimosForge::Player::GameLevel
{
    Core::Result<std::unique_ptr<Level::Level>> Load(const Runtime::GameManifest& manifest, const std::string& path)
    {
        Core::Guid asset = manifest.startupLevel;
        if (!path.empty())
        {
            const Assets::AssetRecord* record = Assets::AssetDatabase::Get().FindRecordByPath(path);
            if (!record)
            {
                return Core::Error(Core::EngineText::LevelNotFound, path);
            }
            asset = record->guid;
        }
        Core::Result<std::unique_ptr<Level::Level>> level = Level::LevelSerializer::LoadLevel(asset);
        if (level)
        {
            (*level)->SetFixedDeltaTime(manifest.fixedTimeStep);
        }
        return level;
    }
}
