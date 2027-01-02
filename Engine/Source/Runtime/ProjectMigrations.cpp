#include "Runtime/ProjectMigrations.h"

#include "Assets/AssetDatabase.h"
#include "Runtime/CameraScreenMigration.h"
#include "Runtime/GameplayMigration.h"
#include "Runtime/LevelObjectAssetMigration.h"
#include "Runtime/PackageMigration.h"
#include "Runtime/Project.h"

namespace DeimosForge::Runtime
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

        template <Core::Result<void> (*Migrate)(Project&)>
        Core::Result<void> WithAssets(Project& project)
        {
            Assets::AssetDatabase::Get().Open(project.GetRoot());
            Core::Result<void> migrated = Migrate(project);
            Assets::AssetDatabase::Get().Close();
            return migrated;
        }

        constexpr ProjectMigration Migrations[] = {
            { { 0, 2, 0 }, &ConvertLevelObjectAssets },
            { { 0, 2, 0 }, &WithAssets<&MigrateLegacyGameplaySettings> },
            { { 0, 3, 0 }, &AddEnginePackages },
            { { 0, 3, 0 }, &WithAssets<&MoveCameraScreens> },
        };
    }

    std::span<const ProjectMigration> ProjectMigrations()
    {
        return Migrations;
    }
}
