#include "Rendering/ModelTextures.h"

#include "Assets/AssetDatabase.h"

#include <algorithm>
#include <filesystem>

namespace BrightBox3D::Rendering
{
    namespace
    {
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
            for (const Assets::AssetRecord& record : database.GetRecords(Assets::AssetType::Texture))
            {
                if (std::filesystem::path(record.path).filename() == file.filename())
                {
                    return record.guid;
                }
            }
            return {};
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
