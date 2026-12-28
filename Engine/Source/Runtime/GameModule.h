#pragma once

#include "Core/SharedLibrary.h"
#include "Reflection/TypeRegistry.h"

#include <filesystem>
#include <string>
#include <vector>

namespace BrightBox3D::Level
{
    struct ReplacementBatch;
}

namespace BrightBox3D::Runtime
{
    class GameModule
    {
    public:
        GameModule() = default;
        ~GameModule();

        Core::Result<void> Load(const std::filesystem::path& library, const std::string& name, const std::filesystem::path& shadowDirectory);
        Core::Result<void> Reload(const std::filesystem::path& library);
        void Unload();
        bool IsLoaded() const { return m_library.IsLoaded(); }
        const std::string& GetName() const { return m_name; }
        uint32_t GetGeneration() const { return m_generation; }
        const std::filesystem::path& GetLoadedCopy() const { return m_loadedCopy; }

    private:
        void RemoveAbandonedCopies(const std::filesystem::path& library) const;
        Core::Result<void> LoadCopy(const std::filesystem::path& library);
        Core::Result<void> LoadLibraryGuarded(const std::filesystem::path& library);
        void UnloadLibrary();
        void ExtractModuleObjects(Level::ReplacementBatch& batch);
        void RestoreReturnedObjects();
        void RestorePreviousModule(const std::filesystem::path& previous, const Reflection::RegisteredTypes& registered);

        Core::SharedLibrary m_library;
        std::string m_name;
        std::filesystem::path m_shadowDirectory;
        std::filesystem::path m_loadedCopy;
        uint32_t m_generation = 0;
        size_t m_faultsAtLoad = 0;
        bool m_isKeptLoaded = false;
    };
}
