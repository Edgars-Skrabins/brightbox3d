#include "Core/FileSystem.h"

#include "Core/EngineLayout.h"

#include <algorithm>
#include <fstream>
#include <string_view>
#include <system_error>

#if defined(_WIN32)
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#else
#include <unistd.h>
#endif

namespace DeimosForge::Core
{
    namespace
    {
        constexpr int MaxContentSearchDepth = 6;
        constexpr std::string_view InvalidFileNameCharacters = "<>:\"/\\|?*";
        constexpr char FirstPrintableCharacter = ' ';

        constexpr char FileNameReplacement = '_';

        bool IsInvalidInFileName(char character)
        {
            return (character >= 0 && character < FirstPrintableCharacter) || InvalidFileNameCharacters.find(character) != std::string_view::npos;
        }

        bool IsInvalidFileNameEnd(char character)
        {
            return character == '.' || character == ' ';
        }

        void RemoveQuietly(const std::filesystem::path& path)
        {
            std::error_code error;
            std::filesystem::remove(path, error);
        }

        std::optional<std::filesystem::path> EngineContentSearch()
        {
            return FileSystem::FindContentDirectory(EngineLayout::ContentFolder, std::filesystem::path(EngineLayout::SourceTreeEngineFolder) / EngineLayout::SourceTreeContentFolder);
        }
    }

    std::optional<std::string> FileSystem::ReadText(const std::filesystem::path& path)
    {
        std::ifstream stream(path, std::ios::binary);
        if (!stream)
        {
            return std::nullopt;
        }
        std::string text((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
        return text;
    }

    std::optional<std::vector<uint8_t>> FileSystem::ReadBinary(const std::filesystem::path& path)
    {
        std::ifstream stream(path, std::ios::binary | std::ios::ate);
        if (!stream)
        {
            return std::nullopt;
        }
        std::streamsize size = stream.tellg();
        stream.seekg(0, std::ios::beg);
        std::vector<uint8_t> data(static_cast<size_t>(size));
        if (size > 0 && !stream.read(reinterpret_cast<char*>(data.data()), size))
        {
            return std::nullopt;
        }
        return data;
    }

    bool FileSystem::WriteText(const std::filesystem::path& path, const std::string& text)
    {
        return WriteBinary(path, text.data(), text.size());
    }

    bool FileSystem::WriteBinary(const std::filesystem::path& path, const void* data, size_t size)
    {
        if (path.has_parent_path() && !EnsureDirectory(path.parent_path()))
        {
            return false;
        }
        std::filesystem::path temporary = path;
        temporary += TempExtension;
        {
            std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
            if (!stream)
            {
                return false;
            }
            stream.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
            stream.close();
            if (!stream)
            {
                RemoveQuietly(temporary);
                return false;
            }
        }
        std::error_code error;
        std::filesystem::rename(temporary, path, error);
        if (error)
        {
            RemoveQuietly(temporary);
            return false;
        }
        return true;
    }

    bool FileSystem::EnsureDirectory(const std::filesystem::path& path)
    {
        std::error_code error;
        if (std::filesystem::is_directory(path, error))
        {
            return true;
        }
        std::filesystem::create_directories(path, error);
        return !error;
    }

    std::filesystem::path FileSystem::ExecutablePath()
    {
#if defined(_WIN32)
        wchar_t buffer[MAX_PATH];
        DWORD length = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
        return std::filesystem::path(std::wstring(buffer, length));
#elif defined(__APPLE__)
        char buffer[4096];
        uint32_t size = sizeof(buffer);
        if (_NSGetExecutablePath(buffer, &size) != 0)
        {
            return {};
        }
        std::error_code error;
        std::filesystem::path path = std::filesystem::canonical(buffer, error);
        return error ? std::filesystem::path(buffer) : path;
#else
        char buffer[4096];
        ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
        if (length <= 0)
        {
            return {};
        }
        return std::filesystem::path(std::string(buffer, static_cast<size_t>(length)));
#endif
    }

    std::filesystem::path FileSystem::ExecutableDirectory()
    {
        std::filesystem::path path = ExecutablePath();
        return path.empty() ? std::filesystem::current_path() : path.parent_path();
    }

    std::optional<std::filesystem::path> FileSystem::FindContentDirectory(const std::filesystem::path& installedFolder, const std::filesystem::path& sourceTreeFolder)
    {
        std::filesystem::path directory = ExecutableDirectory();
        for (int i = 0; i < MaxContentSearchDepth && !directory.empty(); ++i)
        {
            if (std::filesystem::exists(directory / installedFolder))
            {
                return directory / installedFolder;
            }
            if (std::filesystem::exists(directory / sourceTreeFolder))
            {
                return directory / sourceTreeFolder;
            }
            if (!directory.has_parent_path() || directory.parent_path() == directory)
            {
                break;
            }
            directory = directory.parent_path();
        }
        return std::nullopt;
    }

    std::filesystem::path FileSystem::EngineDirectory()
    {
        std::optional<std::filesystem::path> content = EngineContentSearch();
        return content ? content->parent_path() : ExecutableDirectory();
    }

    std::filesystem::path FileSystem::EngineContentDirectory()
    {
        return EngineContentSearch().value_or(ExecutableDirectory() / EngineLayout::ContentFolder);
    }

    std::filesystem::path FileSystem::PackageContentDirectory(const std::string& package)
    {
        std::filesystem::path installed = std::filesystem::path(EngineLayout::PackageContentFolder) / package;
        std::filesystem::path sourceTree = std::filesystem::path(EngineLayout::PackagesFolder) / package / EngineLayout::SourceTreeContentFolder;
        return FindContentDirectory(installed, sourceTree).value_or(ExecutableDirectory() / installed);
    }

    std::optional<std::filesystem::path> FileSystem::EngineSourceDirectory()
    {
        std::filesystem::path sourceTree = std::filesystem::path(EngineLayout::SourceTreeEngineFolder) / EngineLayout::SourceTreeSourceFolder;
        return FindContentDirectory(sourceTree, sourceTree);
    }

    std::string FileSystem::ToGenericString(const std::filesystem::path& path)
    {
        return path.generic_string();
    }

    bool FileSystem::IsSameFile(const std::filesystem::path& a, const std::filesystem::path& b)
    {
        std::error_code error;
        return std::filesystem::equivalent(a, b, error) && !error;
    }

    bool FileSystem::IsValidFileName(const std::string& name)
    {
        return !name.empty() && !IsInvalidFileNameEnd(name.back()) && std::ranges::none_of(name, &IsInvalidInFileName);
    }

    std::string FileSystem::ToValidFileName(std::string name)
    {
        std::ranges::replace_if(name, &IsInvalidInFileName, FileNameReplacement);
        if (name.empty())
        {
            return std::string(1, FileNameReplacement);
        }
        if (name.front() == '.')
        {
            name.front() = FileNameReplacement;
        }
        if (IsInvalidFileNameEnd(name.back()))
        {
            name.back() = FileNameReplacement;
        }
        return name;
    }

    int64_t FileSystem::LastWriteTime(const std::filesystem::path& path)
    {
        std::error_code error;
        auto time = std::filesystem::last_write_time(path, error);
        if (error)
        {
            return 0;
        }
        return static_cast<int64_t>(time.time_since_epoch().count());
    }
}
