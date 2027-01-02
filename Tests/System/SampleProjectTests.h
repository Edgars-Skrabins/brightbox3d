#pragma once

#include "Core/Process.h"
#include "EditorContext.h"
#include "HotReload.h"
#include "Runtime/ProjectPackages.h"
#include "Runtime/ProjectProfile.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace DeimosForge::Tests
{
    struct SampleDescription
    {
        std::string name;
        Runtime::ProjectKind kind = Runtime::ProjectKind::Game3D;
        std::vector<Runtime::ProjectPackage> packages;
        std::vector<std::string> copiedFolders;
        std::vector<std::string> authoredFolders;
        std::vector<std::string> gameplayTypes;
        std::vector<std::string> logLines;
        std::vector<std::string> furtherLevels;
        std::string input;
    };

    bool Compile(Editor::HotReload& reload);
    Core::Guid FindAsset(const std::string& path);

    class SampleProjectTests : public ::testing::Test
    {
    protected:
        explicit SampleProjectTests(const SampleDescription& sample) : m_sample(sample) {}

        void TearDown() override;
        void AuthorBuildAndRun();
        virtual void AuthorFurtherLevel(Level::Level& level) {}
        virtual void AuthorLevel(Level::Level& level) = 0;
        static void AuthorGameplaySettings(Level::Level& level, const Core::Guid& player, const std::string& gameMode, const std::string& levelBehavior);

        std::unique_ptr<Editor::EditorContext> m_context;

    private:
        std::filesystem::path GetSampleRoot() const;
        void CreateProject();
        void CompileGameCode();
        void AuthorLevels();
        void SaveAuthoredLevel();
        void RunGameTests() const;
        void BuildGame();
        void ExportAuthoredAssets() const;
        Core::ProcessResult RunPackagedGame(const std::filesystem::path& screenshot) const;
        void VerifyRun(const Core::ProcessResult& run, const std::filesystem::path& screenshot) const;

        const SampleDescription& m_sample;
        std::filesystem::path m_root;
        std::filesystem::path m_output;
        std::unique_ptr<Editor::HotReload> m_reload;
    };
}
