#include "Framework/GameHost.h"

#include "Core/EngineText.h"
#include "Core/Log.h"
#include "Framework/GameData.h"
#include "Framework/GameSession.h"
#include "Framework/GameTest.h"
#include "Level/Level.h"
#include "Level/LevelSerializer.h"

#include <utility>
#include <vector>

namespace DeimosForge::Framework
{
    namespace
    {
        GameHost* s_current = nullptr;

        void MoveLastingObjects(Level::Level& from, Level::Level& to)
        {
            std::vector<Reflection::EngineObject*> lasting;
            for (const auto& object : from.GetEngineObjects())
            {
                if (object->IsA(GameData::StaticType()) || object->IsA(GameTest::StaticType()))
                {
                    lasting.push_back(object.get());
                }
            }
            for (Reflection::EngineObject* object : lasting)
            {
                from.MoveEngineObject(*object, to);
            }
        }

        void AbandonLevel(std::unique_ptr<Level::Level>& level)
        {
            if (level)
            {
                Level::Level::Abandon(*level);
                static_cast<void>(level.release());
            }
        }
    }

    GameHost::GameHost(const GameHostSettings& settings) : m_saveStore(settings.saveDirectory), m_window(settings.window), m_objectIds(settings.objectIds)
    {
    }

    GameHost::~GameHost()
    {
        Stop();
    }

    GameHost* GameHost::GetCurrent()
    {
        return s_current;
    }

    void GameHost::Start(std::unique_ptr<Level::Level> level)
    {
        m_level = std::move(level);
        s_current = this;
        StartLevel();
    }

    void GameHost::StartLevel()
    {
        if (m_objectIds == ObjectIds::Numbered)
        {
            m_level->NumberNewObjects();
        }
        GameSession::Start(*m_level);
    }

    void GameHost::Update(float deltaTime)
    {
        m_level->Update(deltaTime);
        if (std::optional<Core::Guid> requested = std::exchange(m_requestedLevel, std::nullopt))
        {
            SwitchLevel(*requested);
        }
    }

    void GameHost::SwitchLevel(const Core::Guid& asset)
    {
        Core::Result<std::unique_ptr<Level::Level>> opened = Level::LevelSerializer::LoadLevel(asset);
        if (!opened)
        {
            Core::Log::Error(Core::Text(Core::EngineText::GameLevelNotOpened, opened.GetError().GetText()));
            return;
        }
        (*opened)->SetFixedDeltaTime(m_level->GetFixedDeltaTime());
        OnLevelClosing.Broadcast(*m_level);
        MoveLastingObjects(*m_level, **opened);
        m_closingLevel = std::exchange(m_level, std::move(*opened));
        m_closingLevel->EndPlay();
        m_closingLevel.reset();
        StartLevel();
        OnLevelOpened.Broadcast(*m_level);
    }

    std::unique_ptr<Level::Level> GameHost::Stop()
    {
        if (!m_level)
        {
            return nullptr;
        }
        OnLevelClosing.Broadcast(*m_level);
        m_level->EndPlay();
        s_current = nullptr;
        return std::move(m_level);
    }

    void GameHost::Abandon()
    {
        AbandonLevel(m_level);
        AbandonLevel(m_closingLevel);
        s_current = nullptr;
    }

    void GameHost::ChangeWindowSettings(WindowSettings settings)
    {
        settings.LimitSize();
        WindowSettings before = std::exchange(m_window, settings);
        OnWindowSettingsChanged.Broadcast(before, m_window);
    }
}
