#pragma once

#include "Core/Result.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace DeimosForge::Level
{
    class Level;
}

namespace DeimosForge::Framework
{
    struct SaveInfo
    {
        std::string slot;
        int64_t savedAt = 0;
    };

    class SaveStore
    {
    public:
        explicit SaveStore(std::filesystem::path directory) : m_directory(std::move(directory)) {}

        Core::Result<void> Save(const std::string& slot, const Level::Level& level) const;
        Core::Result<void> Load(const std::string& slot, Level::Level& level) const;
        Core::Result<void> Delete(const std::string& slot) const;
        std::vector<SaveInfo> GetSaves() const;

    private:
        std::filesystem::path GetPath(const std::string& slot) const;

        std::filesystem::path m_directory;
    };
}
