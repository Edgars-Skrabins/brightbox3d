#pragma once

#include "Core/Stopwatch.h"
#include "Framework/GameTest.h"
#include "Runtime/ProjectPackages.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace DeimosForge::Runtime
{
    enum class GameTestOutcome
    {
        Passed,
        Failed,
        NotRun,
        Count
    };

    struct GameTestResult
    {
        std::string name;
        GameTestOutcome outcome = GameTestOutcome::NotRun;
        int frames = 0;
        std::vector<Framework::GameTestFailure> failures;
    };

    class RunReport
    {
    public:
        explicit RunReport(std::filesystem::path path);
        ~RunReport();

        RunReport(const RunReport&) = delete;
        RunReport& operator=(const RunReport&) = delete;

        void SetProject(const std::string& name, const std::filesystem::path& root);
        void SetPackages(std::vector<ProjectPackage> packages);
        void CountFrame() { ++m_frames; }
        void AddScreenshot(const std::filesystem::path& path);
        void AddTest(GameTestResult result);
        int Finish(int crashExitCode = 0);

    private:
        enum class Progress
        {
            Started,
            Finished
        };

        struct CollectedEntries;

        bool Write(Progress progress, int exitCode) const;

        std::filesystem::path m_path;
        std::shared_ptr<CollectedEntries> m_entries;
        uint64_t m_errorsBefore = 0;
        Core::Stopwatch m_stopwatch;
        std::string m_projectName;
        std::filesystem::path m_projectRoot;
        std::optional<std::vector<ProjectPackage>> m_packages;
        int m_frames = 0;
        std::vector<std::filesystem::path> m_screenshots;
        std::vector<GameTestResult> m_tests;
    };
}
