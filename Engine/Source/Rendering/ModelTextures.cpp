#include "Rendering/ModelTextures.h"

#include "Assets/AssetDatabase.h"
#include "Core/EngineText.h"
#include "Core/Log.h"

#include <algorithm>
#include <compare>
#include <filesystem>
#include <iterator>
#include <vector>

namespace BrightBox3D::Rendering
{
    namespace
    {
        struct TextureCloseness
        {
            size_t sharedFolders = 0;
            size_t matchingParents = 0;

            auto operator<=>(const TextureCloseness& other) const = default;
        };

        size_t CountSharedFolders(const std::filesystem::path& a, const std::filesystem::path& b)
        {
            return static_cast<size_t>(std::distance(a.begin(), std::ranges::mismatch(a, b).in1));
        }

        size_t CountMatchingParents(std::filesystem::path a, std::filesystem::path b)
        {
            size_t count = 0;
            while (a.has_filename() && b.has_filename() && a.filename() == b.filename())
            {
                ++count;
                a = a.parent_path();
                b = b.parent_path();
            }
            return count;
        }

        Core::Guid FindClosestTexture(const std::string& modelPath, const std::filesystem::path& file)
        {
            std::filesystem::path modelFolder = std::filesystem::path(modelPath).parent_path();
            TextureCloseness closest;
            std::vector<Assets::AssetRecord> matches;
            for (const Assets::AssetRecord& record : Assets::AssetDatabase::Get().GetRecords(Assets::AssetType::Texture))
            {
                std::filesystem::path path(record.path);
                if (path.filename() != file.filename())
                {
                    continue;
                }
                TextureCloseness closeness{ CountSharedFolders(modelFolder, path.parent_path()), CountMatchingParents(file.parent_path(), path.parent_path()) };
                if (matches.empty() || closeness > closest)
                {
                    closest = closeness;
                    matches.clear();
                }
                if (closeness == closest)
                {
                    matches.push_back(record);
                }
            }
            if (matches.size() > 1)
            {
                Core::Log::Warning(Core::Text(Core::EngineText::ModelTextureAmbiguous, modelPath, file.filename().generic_string(), matches[0].path, matches[1].path));
                return {};
            }
            return matches.empty() ? Core::Guid{} : matches.front().guid;
        }

        Core::Guid FindTextureAsset(const std::string& modelPath, std::string textureFile)
        {
            std::ranges::replace(textureFile, '\\', '/');
            Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
            std::filesystem::path folder = std::filesystem::path(modelPath).parent_path();
            std::filesystem::path file(textureFile);
            for (const std::filesystem::path& candidate : { folder / file, folder / file.filename() })
            {
                const Assets::AssetRecord* record = database.FindRecordByPath(candidate.lexically_normal().generic_string());
                if (record && record->type == Assets::AssetType::Texture)
                {
                    return record->guid;
                }
            }
            return FindClosestTexture(modelPath, file);
        }
    }

    Core::Guid ModelTextures::Find(const std::string& modelPath, const std::string& textureFile)
    {
        if (textureFile.empty())
        {
            return {};
        }
        uint64_t revision = Assets::AssetDatabase::Get().GetRevision();
        if (m_revision != revision)
        {
            m_found.clear();
            m_revision = revision;
        }
        auto [it, isNew] = m_found.try_emplace({ modelPath, textureFile });
        if (isNew)
        {
            it->second = FindTextureAsset(modelPath, textureFile);
        }
        return it->second;
    }
}
