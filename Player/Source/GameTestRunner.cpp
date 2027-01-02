#include "GameTestRunner.h"

#include "Assets/AssetDatabase.h"
#include "Core/EngineText.h"
#include "Core/Log.h"
#include "Framework/GameSession.h"
#include "Framework/GameTest.h"
#include "Level/LevelSerializer.h"
#include "Platform/Input.h"
#include "Platform/Window.h"
#include "Reflection/GameCall.h"
#include "Reflection/TypeRegistry.h"
#include "Runtime/FrameClock.h"

#include <algorithm>
#include <utility>
#include <vector>

namespace DeimosForge::Player
{
    using Core::EngineText;
    using Framework::GameTest;
    using Reflection::GameCall;
    using Reflection::GameCallback;
    using Reflection::GameErrors;

    GameTestRunner::GameTestRunner(Runtime::RunReport& report, const Runtime::GameManifest& manifest, Runtime::RenderContext& renderContext, FrameFunction runFrame) : m_report(report), m_manifest(manifest), m_renderContext(renderContext), m_runFrame(std::move(runFrame))
    {
    }

    void GameTestRunner::Run(const std::string& testName)
    {
        std::vector<const Reflection::TypeInfo*> tests = Reflection::TypeRegistry::GetDerived(GameTest::StaticType());
        if (!testName.empty())
        {
            std::erase_if(tests, [&](const Reflection::TypeInfo* type) { return type->GetName() != testName; });
        }
        if (tests.empty())
        {
            Core::Log::Error(testName.empty() ? std::string(Core::Text(EngineText::NoGameTests)) : Core::Text(EngineText::UnknownGameTest, testName));
            return;
        }
        std::ranges::sort(tests, {}, [](const Reflection::TypeInfo* type) { return type->GetName(); });
        m_waiting.assign(tests.begin(), tests.end());
        while (!m_waiting.empty())
        {
            const Reflection::TypeInfo& type = *m_waiting.front();
            m_waiting.pop_front();
            RunTest(type);
        }
    }

    void GameTestRunner::ReportCrash()
    {
        if (m_running)
        {
            AddFailure(Core::Text(EngineText::GameTestLoggedErrors));
            FinishTest();
        }
        for (const Reflection::TypeInfo* type : m_waiting)
        {
            m_report.AddTest({ .name = type->GetName() });
        }
    }

    void GameTestRunner::RunTest(const Reflection::TypeInfo& type)
    {
        GameErrors::Take();
        GameErrors::ForgetReported();
        m_errorsBefore = Core::Log::TotalErrors();
        m_running = Runtime::GameTestResult{ .name = type.GetName() };
        Platform::Input::GetWindow()->GetInput() = {};
        PlayTest(type);
        CloseLevel();
        if (Core::Log::TotalErrors() != m_errorsBefore)
        {
            AddFailure(Core::Text(EngineText::GameTestLoggedErrors));
        }
        FinishTest();
    }

    void GameTestRunner::PlayTest(const Reflection::TypeInfo& type)
    {
        Core::Result<std::unique_ptr<Level::Level>> level = LoadLevel(type);
        if (!level)
        {
            AddFailure(level.GetError().GetText());
            return;
        }
        m_level = std::move(*level);
        m_level->SetFixedDeltaTime(m_manifest.fixedTimeStep);
        m_level->NumberNewObjects();
        if (auto* test = Reflection::Cast<GameTest>(m_level->CreateEngineObject(type)))
        {
            Framework::GameSession::Start(*m_level);
            RunFrames(*test);
        }
    }

    Core::Result<std::unique_ptr<Level::Level>> GameTestRunner::LoadLevel(const Reflection::TypeInfo& type) const
    {
        std::string path;
        std::unique_ptr<Reflection::EngineObject> test(type.CreateInstance());
        if (test)
        {
            GameCall::Invoke(*test, GameCallback::GameTestSetup, [&] { path = static_cast<GameTest&>(*test).GetLevelPath(); });
        }
        GameCall::Delete(std::move(test));
        if (path.empty())
        {
            return Level::LevelSerializer::LoadLevel(m_manifest.startupLevel);
        }
        const Assets::AssetRecord* record = Assets::AssetDatabase::Get().FindRecordByPath(path);
        if (!record)
        {
            return Core::Error(EngineText::GameTestLevelMissing, path);
        }
        return Level::LevelSerializer::LoadLevel(record->guid);
    }

    void GameTestRunner::RunFrames(GameTest& test)
    {
        float timeLimit = GameTest::DefaultTimeLimit;
        GameCall::Invoke(test, GameCallback::GameTestSetup, [&] { timeLimit = test.GetTimeLimit(); });
        int& frames = m_running->frames;
        bool isOutOfTime = false;
        while (!test.IsFinished() && !isOutOfTime && Core::Log::TotalErrors() == m_errorsBefore)
        {
            ++frames;
            m_runFrame(*m_level, frames);
            isOutOfTime = static_cast<float>(frames) * Runtime::FrameClock::AutomatedDeltaTime >= timeLimit;
        }
        m_running->failures = test.GetFailures();
        if (isOutOfTime && !test.IsFinished())
        {
            AddFailure(Core::Text(EngineText::GameTestTimedOut, timeLimit));
        }
    }

    void GameTestRunner::CloseLevel()
    {
        m_renderContext.OnLevelClosed();
        if (m_level)
        {
            m_level->EndPlay();
            m_level.reset();
        }
    }

    void GameTestRunner::AddFailure(const std::string& message)
    {
        m_running->failures.push_back({ .message = message });
    }

    void GameTestRunner::FinishTest()
    {
        Runtime::GameTestResult& result = *m_running;
        result.outcome = result.failures.empty() ? Runtime::GameTestOutcome::Passed : Runtime::GameTestOutcome::Failed;
        if (result.failures.empty())
        {
            Core::Log::Info(Core::Text(EngineText::GameTestPassed, result.name, result.frames));
        }
        for (const Framework::GameTestFailure& failure : result.failures)
        {
            Core::Log::Write(Core::LogLevel::Error, Core::Text(EngineText::GameTestFailed, result.name, failure.message), Core::LogSource::Engine, Core::LogCategory::General, failure.file, failure.line);
        }
        m_report.AddTest(std::move(result));
        m_running.reset();
    }
}
