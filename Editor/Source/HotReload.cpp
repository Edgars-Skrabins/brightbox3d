#include "HotReload.h"

#include "CompileCache.h"
#include "Core/EngineFingerprint.h"
#include "Core/EngineInfo.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Core/StringUtils.h"
#include "EditorContext.h"
#include "EditorLayout.h"
#include "EditorText.h"
#include "Runtime/EngineStamp.h"
#include "Runtime/ProjectLayout.h"
#include "Runtime/ProjectTemplates.h"

#include <algorithm>
#include <array>
#include <regex>
#include <string_view>
#include <thread>

namespace DeimosForge::Editor
{
    namespace
    {
        constexpr std::chrono::milliseconds CancelTimeout(2000);
        constexpr const char* WarningSeverity = "warning";
        constexpr std::array<std::string_view, 2> CompiledExtensions = { ".cpp", ".h" };
        constexpr std::array<std::string_view, 4> WatchedExtensions = { ".cpp", ".h", ".hpp", ".inl" };

        template <size_t Count>
        bool IsOneOf(std::string_view extension, const std::array<std::string_view, Count>& extensions)
        {
            return std::find(extensions.begin(), extensions.end(), extension) != extensions.end();
        }

        std::filesystem::path SdkPath()
        {
            return Core::FileSystem::ExecutableDirectory() / EditorLayout::SdkFileName;
        }

        std::filesystem::path FingerprintScriptPath()
        {
            std::filesystem::path source = Core::FileSystem::EngineSourceDirectory().value_or(Core::FileSystem::ExecutableDirectory());
            return source.parent_path().parent_path() / EditorLayout::CMakeScriptsFolder / EditorLayout::FingerprintScriptFileName;
        }

        std::string CMakeDefinition(const char* variable, const std::string& value)
        {
            return std::string("-D") + variable + "=" + value;
        }

        std::vector<std::string> EngineCheckCommand(const Toolchain& toolchain)
        {
            return {
                toolchain.cmake.string(),
                CMakeDefinition(EditorLayout::SdkVariable, Core::FileSystem::ToGenericString(SdkPath())),
                CMakeDefinition(EditorLayout::ExpectedFingerprintVariable, Core::EngineFingerprint()),
                CMakeDefinition(EditorLayout::MismatchMarkerVariable, EditorLayout::EngineChangedMarker),
                "-P",
                FingerprintScriptPath().string()
            };
        }
    }

    HotReload::HotReload(EditorContext& context) : m_context(context)
    {
    }

    HotReload::~HotReload()
    {
        Cancel();
    }

    std::filesystem::path HotReload::GetModulePath() const
    {
        return m_context.GetProjectService().GetProject().GetGameModulePath();
    }

    std::filesystem::path HotReload::GetStagingModulePath() const
    {
        return m_context.GetProjectService().GetProject().GetStagingModulePath();
    }

    Core::Result<void, EditorError> HotReload::PromoteStagedModule()
    {
        std::filesystem::path staged = GetStagingModulePath();
        std::error_code code;
        if (!std::filesystem::exists(staged, code))
        {
            return EditorError(EditorText::NoModuleProduced, staged.generic_string());
        }
        std::filesystem::path module = GetModulePath();
        std::filesystem::path stamp = module.parent_path() / Runtime::EngineStamp::FileName;
        std::filesystem::remove(stamp, code);
        std::filesystem::copy_file(staged, module, std::filesystem::copy_options::overwrite_existing, code);
        if (code)
        {
            return EditorError(EditorText::CopyFailed, staged.generic_string(), code.message());
        }
        std::filesystem::last_write_time(module, m_compiledSourceTime, code);
        if (!Runtime::EngineStamp::Write(module.parent_path()))
        {
            return EditorError(EditorText::ScriptWriteFailed, stamp.generic_string());
        }
        return {};
    }

    bool HotReload::HasSources(const Runtime::Project& project)
    {
        std::error_code error;
        for (std::filesystem::recursive_directory_iterator it(project.GetScriptsDirectory(), error), end; !error && it != end; it.increment(error))
        {
            std::string extension = it->path().extension().string();
            if (IsOneOf(extension, CompiledExtensions))
            {
                return true;
            }
        }
        return false;
    }

    bool HotReload::IsModuleCurrent(const Runtime::Project& project)
    {
        std::error_code error;
        std::filesystem::file_time_type compiled = std::filesystem::last_write_time(project.GetGameModulePath(), error);
        std::filesystem::path scripts = project.GetScriptsDirectory();
        if (error || std::filesystem::last_write_time(scripts, error) > compiled)
        {
            return false;
        }
        for (std::filesystem::recursive_directory_iterator it(scripts, error), end; !error && it != end; it.increment(error))
        {
            bool isSource = it->is_directory(error) || IsOneOf(Core::ToLower(it->path().extension().string()), WatchedExtensions);
            if (isSource && it->last_write_time(error) > compiled)
            {
                return false;
            }
        }
        return true;
    }

    bool HotReload::GenerateProjectFiles()
    {
        Runtime::Project& project = m_context.GetProjectService().GetProject();
        std::filesystem::path root = project.GetRoot();
        std::filesystem::path cmakeLists = root / Runtime::ProjectLayout::CMakeListsFileName;
        std::optional<std::string> content = Runtime::ProjectTemplates::GameCMakeLists(project.GetGameModuleName(), SdkPath());
        if (!content)
        {
            return false;
        }
        auto existing = Core::FileSystem::ReadText(cmakeLists);
        if (!existing || *existing != *content)
        {
            if (existing && existing->find(Runtime::ProjectTemplates::GeneratedMarker) == std::string::npos)
            {
                Core::Log::Warning(Text(EditorText::CMakeListsNotGenerated, Core::EngineName));
                return true;
            }
            if (!Core::FileSystem::WriteText(cmakeLists, *content))
            {
                return false;
            }
        }
        return true;
    }

    void HotReload::OnProjectOpened()
    {
        GenerateProjectFiles();
        if (!HasSources(m_context.GetProjectService().GetProject()))
        {
            m_statusText = Text(EditorText::NoGameCode);
            return;
        }
        std::filesystem::path module = GetModulePath();
        if (std::filesystem::exists(module) && !Runtime::EngineStamp::IsCurrent(module.parent_path()))
        {
            Core::Log::Info(Text(EditorText::GameModuleOutdated));
            m_statusText = Text(EditorText::GameCodeOutdated);
        }
        else if (std::filesystem::exists(module))
        {
            if (Core::Result<void> loaded = m_module.Load(module, m_context.GetProjectService().GetProject().GetGameModuleName(), m_context.GetProjectService().GetProject().GetHotReloadCacheDirectory()))
            {
                m_statusText = Text(EditorText::GameCodeLoaded);
            }
            else
            {
                Core::Log::Error(Text(EditorText::GameModuleLoadFailed, loaded.GetError().GetText()));
                m_statusText = Text(EditorText::GameCodeLoadFailed);
            }
        }
        RequestCompile();
    }

    void HotReload::OnProjectClosed()
    {
        Cancel();
        if (m_process.HasResult())
        {
            m_process.TakeResult();
        }
        m_module.Unload();
        m_isEngineChanged = false;
        m_state = CompileState::Idle;
        m_statusText = Text(EditorText::NoGameCode);
    }

    void HotReload::NotifySourceChanged(const std::filesystem::path& path)
    {
        std::string extension = Core::ToLower(path.extension().string());
        if (!IsOneOf(extension, WatchedExtensions))
        {
            return;
        }
        NotifySourcesChanged();
    }

    void HotReload::NotifySourcesChanged()
    {
        m_pendingChange = true;
        m_changeTime = std::chrono::steady_clock::now();
    }

    void HotReload::RequestCompile()
    {
        m_compileRequested = true;
    }

    void HotReload::Cancel()
    {
        m_compileRequested = false;
        if (m_state != CompileState::Compiling)
        {
            return;
        }
        m_process.Terminate(CancelTimeout);
        if (m_process.HasResult())
        {
            m_process.TakeResult();
        }
        m_state = CompileState::Idle;
        m_statusText = Text(EditorText::CompileCancelled);
        Core::Log::Write(Core::LogLevel::Info, Text(EditorText::CompileCancelled), Core::LogSource::Engine, Core::LogCategory::Compiler);
    }

    void HotReload::Update()
    {
        if (!m_context.GetProjectService().HasProject())
        {
            return;
        }
        if (m_pendingChange && std::chrono::steady_clock::now() - m_changeTime > std::chrono::milliseconds(350))
        {
            m_pendingChange = false;
            if (m_context.GetProjectService().GetProject().GetAutoHotReload())
            {
                m_compileRequested = true;
            }
            else
            {
                m_statusText = Text(EditorText::SourceChanged);
            }
        }
        if (m_state == CompileState::Compiling && m_toolchainSearch.valid() && m_toolchainSearch.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        {
            FinishToolchainSearch();
        }
        if (m_state == CompileState::Compiling && m_process.HasResult())
        {
            FinishCompile();
        }
        if (m_compileRequested && m_state != CompileState::Compiling)
        {
            m_compileRequested = false;
            StartCompile();
        }
    }

    void HotReload::UnloadRemovedGameCode()
    {
        if (!m_module.IsLoaded())
        {
            return;
        }
        m_context.GetRecoveryService().Write();
        m_module.Unload();
        if (OnReloaded)
        {
            OnReloaded();
        }
    }

    void HotReload::StartCompile()
    {
        m_isEngineChanged = false;
        if (!HasSources(m_context.GetProjectService().GetProject()))
        {
            m_state = CompileState::Idle;
            m_statusText = Text(EditorText::NoGameCode);
            UnloadRemovedGameCode();
            return;
        }
        if (!GenerateProjectFiles())
        {
            Core::Log::Error(Text(EditorText::CMakeListsWriteFailed));
            return;
        }
        if (m_toolchain)
        {
            RunCompiler(*m_toolchain);
            return;
        }
        if (!m_toolchainSearch.valid())
        {
            m_toolchainSearch = std::async(std::launch::async, &Toolchain::Find);
        }
        m_isCompilerMissing = false;
        m_state = CompileState::Compiling;
        m_statusText = Text(EditorText::LookingForCompiler);
    }

    void HotReload::FinishToolchainSearch()
    {
        Core::Result<Toolchain, EditorError> found = m_toolchainSearch.get();
        if (found)
        {
            m_toolchain = *found;
            RunCompiler(*m_toolchain);
            return;
        }
        m_isCompilerMissing = found.GetError().GetId() == EditorText::CompilerNotFoundError;
        m_state = CompileState::Failed;
        m_statusText = Text(m_isCompilerMissing ? EditorText::CompilerNotFound : EditorText::CMakeNotFound);
        Core::Log::Error(found.GetError().GetText());
        if (OnCompileFailed)
        {
            OnCompileFailed();
        }
    }

    void HotReload::RunCompiler(const Toolchain& toolchain)
    {
        Runtime::Project& project = m_context.GetProjectService().GetProject();
        std::filesystem::path buildDirectory = project.GetCompileDirectory();
        std::vector<std::vector<std::string>> commands = { EngineCheckCommand(toolchain) };
        if (!CompileCache::IsCurrent(buildDirectory, { project.GetRoot(), SdkPath(), toolchain }))
        {
            std::error_code error;
            std::filesystem::remove_all(buildDirectory, error);
            CompileCache::WriteVersion(buildDirectory);
            std::vector<std::string> configure = { toolchain.cmake.string(), "-S", project.GetRoot().string(), "-B", buildDirectory.string(), std::string("-DCMAKE_BUILD_TYPE=") + EditorLayout::GameBuildConfiguration, CMakeDefinition(EditorLayout::SdkVariable, Core::FileSystem::ToGenericString(SdkPath())) };
            if (!toolchain.ninja.empty())
            {
                configure.insert(configure.end(), { "-G", EditorLayout::NinjaGenerator, "-DCMAKE_MAKE_PROGRAM=" + Core::FileSystem::ToGenericString(toolchain.ninja) });
            }
            if (!toolchain.compiler.empty())
            {
                configure.push_back("-DCMAKE_CXX_COMPILER=" + Core::FileSystem::ToGenericString(toolchain.compiler));
            }
            commands.push_back(configure);
        }
        unsigned int jobs = std::max(1u, std::thread::hardware_concurrency());
        std::vector<std::string> build = { toolchain.cmake.string(), "--build", buildDirectory.string(), "--target", project.GetGameModuleName(), "--config", EditorLayout::GameBuildConfiguration, "-j", std::to_string(jobs) };
        if (!Runtime::EngineStamp::IsCurrent(buildDirectory))
        {
            std::error_code error;
            std::filesystem::remove(buildDirectory / Runtime::EngineStamp::FileName, error);
            build.push_back("--clean-first");
        }
        commands.push_back(build);
        m_compiledSourceTime = std::filesystem::file_time_type::clock::now();
        m_process.Start(commands, project.GetRoot(), Core::ProcessConsole::Utf8, toolchain.environment);
        m_state = CompileState::Compiling;
        m_statusText = Text(EditorText::Compiling);
        m_compileStart = std::chrono::steady_clock::now();
        Core::Log::Write(Core::LogLevel::Info, Text(EditorText::CompilingGameCode), Core::LogSource::Engine, Core::LogCategory::Compiler);
    }

    void HotReload::ReportCompilerOutput(const std::string& output)
    {
        static const std::regex clangPattern(R"(^(.+?):(\d+):(?:(\d+):)? (fatal error|error|warning): (.*)$)");
        static const std::regex msvcPattern(R"(^\s*(.+?)\((\d+)(?:,\d+)?\)\s*: (fatal error|error|warning) ([A-Z]+\d+): (.*)$)");
        std::istringstream stream(output);
        std::string line;
        int errors = 0;
        while (std::getline(stream, line))
        {
            if (!line.empty() && line.back() == '\r')
            {
                line.pop_back();
            }
            std::smatch match;
            if (std::regex_match(line, match, clangPattern))
            {
                bool isError = match[4].str() != WarningSeverity;
                errors += isError ? 1 : 0;
                Core::Log::Write(isError ? Core::LogLevel::Error : Core::LogLevel::Warning, match[5].str(), Core::LogSource::Game, Core::LogCategory::Compiler, match[1].str(), std::stoi(match[2].str()));
            }
            else if (std::regex_match(line, match, msvcPattern))
            {
                bool isError = match[3].str() != WarningSeverity;
                errors += isError ? 1 : 0;
                Core::Log::Write(isError ? Core::LogLevel::Error : Core::LogLevel::Warning, match[4].str() + ": " + match[5].str(), Core::LogSource::Game, Core::LogCategory::Compiler, match[1].str(), std::stoi(match[2].str()));
            }
        }
        if (errors == 0 && m_state == CompileState::Failed)
        {
            Core::Log::Write(Core::LogLevel::Error, output, Core::LogSource::Game, Core::LogCategory::Compiler);
        }
    }

    void HotReload::RefuseChangedEngine()
    {
        m_isEngineChanged = true;
        m_state = CompileState::Failed;
        m_statusText = Text(EditorText::EngineChanged);
        Core::Log::Error(Text(EditorText::EngineChangedError));
        if (OnCompileFailed)
        {
            OnCompileFailed();
        }
    }

    void HotReload::FinishCompile()
    {
        Core::ProcessResult result = m_process.TakeResult();
        if (result.terminated)
        {
            m_state = CompileState::Idle;
            m_statusText = Text(EditorText::CompileCancelled);
            return;
        }
        if (result.exitCode != 0 && result.output.find(EditorLayout::EngineChangedMarker) != std::string::npos)
        {
            RefuseChangedEngine();
            return;
        }
        double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - m_compileStart).count();
        if (!result.started || result.exitCode != 0)
        {
            m_state = CompileState::Failed;
            m_statusText = Text(EditorText::CompileFailed);
            ReportCompilerOutput(result.output);
            Core::Log::Write(Core::LogLevel::Error, Text(EditorText::GameCodeCompileFailed), Core::LogSource::Game, Core::LogCategory::Compiler);
            if (OnCompileFailed)
            {
                OnCompileFailed();
            }
            return;
        }
        ReportCompilerOutput(result.output);
        Runtime::EngineStamp::Write(m_context.GetProjectService().GetProject().GetCompileDirectory());
        std::filesystem::path module = GetModulePath();
        if (Core::Result<void, EditorError> promoted = PromoteStagedModule(); !promoted)
        {
            m_state = CompileState::Failed;
            m_statusText = Text(EditorText::ReloadFailed);
            Core::Log::Error(Text(EditorText::ModulePromoteFailed, promoted.GetError().GetText()));
            if (OnCompileFailed)
            {
                OnCompileFailed();
            }
            return;
        }
        m_context.GetRecoveryService().Write();
        Core::Result<void> loaded = m_module.IsLoaded() ? m_module.Reload(module)
                                                        : m_module.Load(module, m_context.GetProjectService().GetProject().GetGameModuleName(), m_context.GetProjectService().GetProject().GetHotReloadCacheDirectory());
        if (!loaded)
        {
            m_state = CompileState::Failed;
            m_statusText = Text(EditorText::ReloadFailed);
            Core::Log::Error(Text(EditorText::GameModuleReloadFailed, loaded.GetError().GetText()));
            if (OnCompileFailed)
            {
                OnCompileFailed();
            }
            return;
        }
        m_state = CompileState::Succeeded;
        m_statusText = Text(EditorText::Reloaded, seconds);
        if (OnReloaded)
        {
            OnReloaded();
        }
    }
}
