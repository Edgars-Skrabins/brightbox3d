#pragma once

#include "Core/FileWatcher.h"
#include "Core/Process.h"
#include "EditorText.h"
#include "Runtime/GameModule.h"
#include "Runtime/Project.h"
#include "Toolchain.h"

#include <chrono>
#include <filesystem>
#include <functional>
#include <future>
#include <optional>
#include <string>
#include <vector>

namespace DeimosForge::Editor
{
    class EditorContext;

    enum class CompileState
    {
        Idle,
        Compiling,
        Succeeded,
        Failed
    };

    class HotReload
    {
    public:
        explicit HotReload(EditorContext& context);
        ~HotReload();

        void OnProjectOpened();
        void OnProjectClosed();
        void Update();
        void RequestCompile();
        void Cancel();
        void NotifySourceChanged(const std::filesystem::path& path);
        void NotifySourcesChanged();

        CompileState GetState() const { return m_state; }
        bool IsCompiling() const { return m_state == CompileState::Compiling; }
        bool IsCompilerMissing() const { return m_isCompilerMissing; }
        bool IsEngineChanged() const { return m_isEngineChanged; }
        const std::string& GetStatusText() const { return m_statusText; }
        Runtime::GameModule& GetModule() { return m_module; }
        std::filesystem::path GetModulePath() const;
        static bool HasSources(const Runtime::Project& project);
        static bool IsModuleCurrent(const Runtime::Project& project);

        std::function<void()> OnCompileFailed;
        std::function<void()> OnReloaded;

    private:
        bool GenerateProjectFiles();
        void StartCompile();
        void UnloadRemovedGameCode();
        void FinishToolchainSearch();
        void RunCompiler(const Toolchain& toolchain);
        void FinishCompile();
        void RefuseChangedEngine();
        void ReportCompilerOutput(const std::string& output);
        std::filesystem::path GetStagingModulePath() const;
        Core::Result<void, EditorError> PromoteStagedModule();

        EditorContext& m_context;
        std::future<Core::Result<Toolchain, EditorError>> m_toolchainSearch;
        std::optional<Toolchain> m_toolchain;
        bool m_isCompilerMissing = false;
        bool m_isEngineChanged = false;
        Core::AsyncProcess m_process;
        Runtime::GameModule m_module;
        CompileState m_state = CompileState::Idle;
        std::string m_statusText = Text(EditorText::NoGameCode);
        bool m_compileRequested = false;
        bool m_pendingChange = false;
        std::chrono::steady_clock::time_point m_changeTime;
        std::chrono::steady_clock::time_point m_compileStart;
        std::filesystem::file_time_type m_compiledSourceTime;
    };
}
