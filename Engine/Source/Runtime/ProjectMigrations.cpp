#include "Runtime/ProjectMigrations.h"

#include "Assets/AssetDatabase.h"
#include "Runtime/GameplayMigration.h"
#include "Runtime/LevelObjectAssetMigration.h"
#include "Runtime/Project.h"

namespace BrightBox3D::Runtime
{
    namespace
    {
        Core::Result<void> ConvertLevelObjectAssets(Project& project)
        {
            if (Core::Result<int> converted = MigrateLegacyLevelObjectAssets(project); !converted)
            {
                return converted.GetError();
            }
            return {};
        }

        Core::Result<void> MoveGameplaySettings(Project& project)
        {
            Assets::AssetDatabase::Get().Open(project.GetRoot());
            Core::Result<void> moved = MigrateLegacyGameplaySettings(project);
            Assets::AssetDatabase::Get().Close();
            return moved;
        }

        constexpr ProjectMigration Migrations[] = {
            { { 0, 2, 0 }, &ConvertLevelObjectAssets },
            { { 0, 2, 0 }, &MoveGameplaySettings },
        };
    }

    std::span<const ProjectMigration> ProjectMigrations()
    {
        return Migrations;
    }
}
