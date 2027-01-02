#include "Runtime/PackageMigration.h"

#include "Core/EngineText.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Runtime/EnginePackages.h"
#include "Runtime/GameSources.h"
#include "Runtime/Project.h"
#include "Runtime/ProjectPackages.h"

#include <filesystem>
#include <optional>
#include <regex>
#include <string>

namespace DeimosForge::Runtime
{
    namespace
    {
        struct MovedCode
        {
            std::string space;
            std::string headers;
            std::string names;
        };

        const MovedCode Moved[] = {
            {
                "Sprites",
                "SortingLayers|SpriteAnimation|SpriteAnimator|SpriteCollector|SpritePass|SpriteRenderer|SpriteSheet|SpriteUv",
                "SortingLayer|SortingLayers|SpritePlayback|SpriteAnimationSample|SpriteAnimation|SpriteAnimator|SpriteVertex|VerticesPerSprite|IndicesPerSprite|SpriteOrder|SpriteMaterial|SpriteItem|SpriteCollector|SpritePass|SpriteQuad|SpriteRenderer|SpriteSlicing|SpriteFrame|SpriteSheet|SpriteUv|MakeSpriteUv|LoadTextureSize"
            },
            {
                "Tilemaps",
                "TileBoxes|TileChunk|TileSet|Tilemap",
                "TileRectangle|MergeTiles|EmptyTile|TileChunkSize|TilePosition|TileChunk|TileSet|TileChange|Tilemap"
            },
        };

        std::string UpdateMovedCode(std::string text)
        {
            for (const MovedCode& moved : Moved)
            {
                std::regex include("(#\\s*include\\s*[\"<])Rendering/(" + moved.headers + ")\\.h");
                std::regex qualified("\\bRendering(\\s*::\\s*(?:" + moved.names + ")\\b)");
                std::regex mentioned("\\b(?:" + moved.names + ")\\b");
                static const std::regex UsingRendering("([ \\t]*)using\\s+namespace\\s+((?:::\\s*)?(?:DeimosForge\\s*::\\s*)?)Rendering\\s*;");
                text = std::regex_replace(text, include, "$1" + moved.space + "/$2.h");
                text = std::regex_replace(text, qualified, moved.space + "$1");
                if (std::regex_search(text, mentioned))
                {
                    text = std::regex_replace(text, UsingRendering, "$&\n$1using namespace $2" + moved.space + ";");
                }
            }
            return text;
        }

        Core::Result<void> UpdateScript(const std::filesystem::path& path)
        {
            std::optional<std::string> text = Core::FileSystem::ReadText(path);
            std::string updated = text ? UpdateMovedCode(*text) : std::string();
            if (!text || (updated != *text && !Core::FileSystem::WriteText(path, updated)))
            {
                return Core::Error(Core::EngineText::FileUpgradeFailed, path.generic_string());
            }
            if (updated != *text)
            {
                Core::Log::Info(Core::Text(Core::EngineText::ScriptUpgraded, path.generic_string()));
            }
            return {};
        }
    }

    Core::Result<void> AddEnginePackages(Project& project)
    {
        if (Core::Result<void> saved = EnginePackages::AllPackages().Save(project.GetRoot()); !saved)
        {
            return saved;
        }
        for (const std::filesystem::path& path : GameSources::FindSources(project.GetScriptsDirectory()))
        {
            if (Core::Result<void> updated = UpdateScript(path); !updated)
            {
                return updated;
            }
        }
        return {};
    }
}
