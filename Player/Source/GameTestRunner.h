#pragma once

#include "Core/Result.h"
#include "Framework/GameHost.h"
#include "Level/Level.h"
#include "Runtime/GameManifest.h"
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
        using HostFactory = std::function<std::unique_ptr<Framework::GameHost>()>;
        using FrameFunction = std::function<void(Framework::GameHost& host, int frame)>;

        GameTestRunner(Runtime::RunReport& report, const Runtime::GameManifest& manifest, HostFactory createHost, FrameFunction runFrame);

        void Run(const std::string& testName);
        void ReportCrash();

    private:
        void RunTest(const Reflection::TypeInfo& type);
        void PlayTest(const Reflection::TypeInfo& type);
        Core::Result<std::unique_ptr<Level::Level>> LoadLevel(const Reflection::TypeInfo& type) const;
        void RunFrames(Framework::GameTest& test);
        void AddFailure(const std::string& message);
        void FinishTest();

        Runtime::RunReport& m_report;
        const Runtime::GameManifest& m_manifest;
        HostFactory m_createHost;
        FrameFunction m_runFrame;
        std::deque<const Reflection::TypeInfo*> m_waiting;
        std::optional<Runtime::GameTestResult> m_running;
        std::unique_ptr<Framework::GameHost> m_host;
        uint64_t m_errorsBefore = 0;
    };
}
