#include "Common/TempDirectories.h"

#include "Core/Guid.h"

#include <fstream>
#include <system_error>

namespace DeimosForge::Tests
{
    namespace
    {
        constexpr const char* TempPrefix = "DeimosTests_";
        constexpr const char* MarkerFileName = "DeleteOnNextRun";
    }

    TempDirectories& TempDirectories::Get()
    {
        static TempDirectories* directories = []
        {
            RemoveMarked();
            auto* created = new TempDirectories();
            ::testing::UnitTest::GetInstance()->listeners().Append(created);
            return created;
        }();
        return *directories;
    }

    std::filesystem::path TempDirectories::Create(const std::string& name)
    {
        std::filesystem::path directory = std::filesystem::temp_directory_path() / (TempPrefix + name + "_" + Core::Guid::Generate().ToString());
        std::filesystem::create_directories(directory);
        m_directories.push_back(directory);
        return directory;
    }

    void TempDirectories::RemoveAll()
    {
        std::erase_if(m_directories, [](const std::filesystem::path& directory)
        {
            std::error_code error;
            std::filesystem::remove_all(directory, error);
            return !error;
        });
    }

    void TempDirectories::MarkRemaining() const
    {
        for (const std::filesystem::path& directory : m_directories)
        {
            std::ofstream marker(directory / MarkerFileName);
        }
    }

    void TempDirectories::RemoveMarked()
    {
        std::vector<std::filesystem::path> marked;
        std::error_code error;
        for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(std::filesystem::temp_directory_path(), error))
        {
            std::error_code ignored;
            if (entry.path().filename().string().starts_with(TempPrefix) && std::filesystem::exists(entry.path() / MarkerFileName, ignored))
            {
                marked.push_back(entry.path());
            }
        }
        for (const std::filesystem::path& directory : marked)
        {
            std::filesystem::remove_all(directory, error);
        }
    }

    void TempDirectories::OnTestEnd(const ::testing::TestInfo&)
    {
        RemoveAll();
    }

    void TempDirectories::OnTestProgramEnd(const ::testing::UnitTest&)
    {
        RemoveAll();
        MarkRemaining();
    }
}
