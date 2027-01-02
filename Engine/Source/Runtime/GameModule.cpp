#include "Runtime/GameModule.h"

#include "Core/EngineText.h"
#include "Core/Log.h"
#include "Core/Process.h"
#include "Level/Level.h"
#include "Level/LevelSerializer.h"
#include "Level/ObjectReplacer.h"
#include "Level/LevelSubsystem.h"
#include "Reflection/GameCall.h"
#include "Reflection/TypeRegistry.h"

#include <charconv>
#include <optional>
#include <string_view>

namespace DeimosForge::Runtime
{
    namespace
    {
        constexpr char CopyNameSeparator = '_';

        std::string CopyNamePrefix(const std::filesystem::path& library)
        {
            return library.stem().string() + CopyNameSeparator;
        }

        std::optional<uint32_t> OwnerOfCopy(const std::string& name, const std::string& prefix)
        {
            if (!name.starts_with(prefix))
            {
                return std::nullopt;
            }
            std::string_view rest = std::string_view(name).substr(prefix.size());
            uint32_t process = 0;
            auto [end, error] = std::from_chars(rest.data(), rest.data() + rest.size(), process);
            if (error != std::errc() || end == rest.data() + rest.size() || *end != CopyNameSeparator)
            {
                return std::nullopt;
            }
            return process;
        }
    }

    GameModule::~GameModule()
    {
        if (m_library.IsLoaded())
        {
            UnloadLibrary();
        }
    }

    Core::Result<void> GameModule::LoadLibraryGuarded(const std::filesystem::path& library)
    {
        Reflection::RegisteredTypes registered = Reflection::TypeRegistry::GetRegistered();
        Core::Result<void> loaded;
        std::optional<Core::Fault> fault = Core::FaultGuard::Run([&] { loaded = m_library.Load(library); });
        if (fault)
        {
            Reflection::GameCall::ReportStepFault(*fault);
            loaded = Core::Error(Core::EngineText::LibraryStartFailed, Core::DescribeFault(*fault));
        }
        if (!loaded)
        {
            Reflection::TypeRegistry::SetRegistered(std::move(registered));
        }
        m_faultsAtLoad = Reflection::GameErrors::GetFaultCount();
        return loaded;
    }

    void GameModule::UnloadLibrary()
    {
        m_isKeptLoaded = Reflection::GameErrors::GetFaultCount() != m_faultsAtLoad;
        if (!m_isKeptLoaded)
        {
            if (std::optional<Core::Fault> fault = Core::FaultGuard::Run([&] { m_library.Unload(); }))
            {
                Reflection::GameCall::ReportStepFault(*fault);
                m_isKeptLoaded = true;
            }
        }
        if (m_isKeptLoaded)
        {
            Core::Log::Warning(Core::Text(Core::EngineText::ModuleKeptAfterFault));
            for (const Reflection::TypeInfo* type : Reflection::TypeRegistry::GetFromModule(m_name))
            {
                Level::LevelSubsystemRegistry::Unregister(*type);
            }
            Reflection::TypeRegistry::UnregisterModule(m_name);
            m_library.KeepLoaded();
        }
    }

    void GameModule::RemoveAbandonedCopies(const std::filesystem::path& library) const
    {
        std::string prefix = CopyNamePrefix(library);
        std::vector<std::filesystem::path> abandoned;
        std::error_code ec;
        for (std::filesystem::directory_iterator it(m_shadowDirectory, ec), end; !ec && it != end; it.increment(ec))
        {
            std::optional<uint32_t> owner = OwnerOfCopy(it->path().filename().string(), prefix);
            if (owner && !Core::Process::IsRunning(*owner))
            {
                abandoned.push_back(it->path());
            }
        }
        for (const std::filesystem::path& copy : abandoned)
        {
            std::filesystem::remove(copy, ec);
        }
    }

    Core::Result<void> GameModule::LoadCopy(const std::filesystem::path& library)
    {
        std::error_code ec;
        std::filesystem::create_directories(m_shadowDirectory, ec);
        ++m_generation;
        std::filesystem::path copy = m_shadowDirectory / (CopyNamePrefix(library) + std::to_string(Core::Process::CurrentId()) + CopyNameSeparator + std::to_string(m_generation) + library.extension().string());
        std::filesystem::copy_file(library, copy, std::filesystem::copy_options::overwrite_existing, ec);
        if (ec)
        {
            return Core::Error(Core::EngineText::ModuleCopyFailed, ec.message());
        }
        if (Core::Result<void> loaded = LoadLibraryGuarded(copy); !loaded)
        {
            std::filesystem::remove(copy, ec);
            return loaded;
        }
        if (!m_loadedCopy.empty() && m_loadedCopy != copy)
        {
            std::filesystem::remove(m_loadedCopy, ec);
        }
        m_loadedCopy = copy;
        return {};
    }

    Core::Result<void> GameModule::Load(const std::filesystem::path& library, const std::string& name, const std::filesystem::path& shadowDirectory)
    {
        m_name = name;
        m_shadowDirectory = shadowDirectory;
        if (!std::filesystem::exists(library))
        {
            return Core::Error(Core::EngineText::ModuleMissing, library.generic_string());
        }
        RemoveAbandonedCopies(library);
        if (Core::Result<void> loaded = LoadCopy(library); !loaded)
        {
            return loaded;
        }
        RestoreReturnedObjects();
        Level::LevelObjectLibrary::Get().LoadForOpenLevels();
        size_t count = Reflection::TypeRegistry::GetFromModule(m_name).size();
        Core::Log::Info(Core::Text(Core::EngineText::GameModuleLoaded, m_name, count));
        return {};
    }

    void GameModule::ExtractModuleObjects(Level::ReplacementBatch& batch)
    {
        std::string name = m_name;
        Reflection::TypeRegistry::OnModuleUnloading().Broadcast(name);
        auto predicate = [name](const Reflection::TypeInfo& type) { return type.GetModuleName() == name; };
        Level::LevelObjectLibrary::Get().Clear();
        for (Level::Level* level : Level::Level::GetAllLevels())
        {
            Level::ObjectReplacer::Extract(*level, predicate, batch);
        }
        Level::ObjectReplacer::DestroyExtracted(batch);
    }

    void GameModule::RestoreReturnedObjects()
    {
        Level::LevelObjectLibrary::Get().Clear();
        Level::ReplacementBatch batch;
        for (Level::Level* level : Level::Level::GetAllLevels())
        {
            Level::ObjectReplacer::ExtractReturned(*level, batch);
        }
        Level::ObjectReplacer::DestroyExtracted(batch);
        Level::ObjectReplacer::Restore(batch);
    }

    void GameModule::RestorePreviousModule(const std::filesystem::path& previous, const Reflection::RegisteredTypes& registered)
    {
        Core::Result<void> restored = LoadLibraryGuarded(previous);
        if (restored)
        {
            if (m_isKeptLoaded)
            {
                Reflection::TypeRegistry::SetRegistered(registered);
            }
            m_loadedCopy = previous;
            Core::Log::Error(Core::Text(Core::EngineText::ModuleRestored));
            return;
        }
        Core::Log::Error(Core::Text(Core::EngineText::ModuleRestoreFailed, restored.GetError().GetText()));
        std::error_code ec;
        std::filesystem::remove(previous, ec);
        m_loadedCopy.clear();
    }

    void GameModule::Unload()
    {
        if (!m_library.IsLoaded())
        {
            return;
        }
        Level::ReplacementBatch batch;
        ExtractModuleObjects(batch);
        UnloadLibrary();
        Level::ObjectReplacer::Restore(batch);
        Level::LevelObjectLibrary::Get().LoadForOpenLevels();
    }

    Core::Result<void> GameModule::Reload(const std::filesystem::path& library)
    {
        if (!std::filesystem::exists(library))
        {
            return Core::Error(Core::EngineText::ModuleMissing, library.generic_string());
        }
        Level::ReplacementBatch batch;
        ExtractModuleObjects(batch);
        std::filesystem::path previous = m_loadedCopy;
        Reflection::RegisteredTypes registered = Reflection::TypeRegistry::GetRegistered();
        UnloadLibrary();
        Core::Result<void> loaded = LoadCopy(library);
        if (!loaded && !previous.empty())
        {
            RestorePreviousModule(previous, registered);
        }
        Reflection::GameErrors::ForgetReported();
        size_t restored = batch.Count();
        Level::ObjectReplacer::Restore(batch);
        if (loaded)
        {
            RestoreReturnedObjects();
            Core::Log::Info(Core::Text(Core::EngineText::GameModuleReloaded, m_name, m_generation, restored));
        }
        Level::LevelObjectLibrary::Get().LoadForOpenLevels();
        return loaded;
    }
}
