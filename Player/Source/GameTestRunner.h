#pragma once

#include "Core/Result.h"
#include "Level/Level.h"
#include "Runtime/GameManifest.h"
#include "Runtime/RenderContext.h"
#include "Runtime/RunReport.h"

#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace DeimosForge::Framework
{
    class GameTest;
}

namespace DeimosForge::Player
{
    class GameTestRunner
    {
    public:
        using FrameFunction = std::function<void(Level::Level& level, int frame)>;

        GameTestRunner(Runtime::RunReport& report, const Runtime::GameManifest& manifest, Runtime::RenderContext& renderContext, FrameFunction runFrame);

        void Run(const std::string& testName);
        void ReportCrash();

    private:
        void RunTest(const Reflection::TypeInfo& type);
        void PlayTest(const Reflection::TypeInfo& type);
        Core::Result<std::unique_ptr<Level::Level>> LoadLevel(const Reflection::TypeInfo& type) const;
        void RunFrames(Framework::GameTest& test);
        void CloseLevel();
        void AddFailure(const std::string& message);
        void FinishTest();

        Runtime::RunReport& m_report;
        const Runtime::GameManifest& m_manifest;
        Runtime::RenderContext& m_renderContext;
        FrameFunction m_runFrame;
        std::deque<const Reflection::TypeInfo*> m_waiting;
        std::optional<Runtime::GameTestResult> m_running;
        std::unique_ptr<Level::Level> m_level;
        uint64_t m_errorsBefore = 0;
    };
}
