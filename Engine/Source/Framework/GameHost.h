#pragma once

#include "Core/Event.h"
#include "Core/Guid.h"
#include "Framework/SaveStore.h"
#include "Framework/WindowSettings.h"

#include <filesystem>
#include <memory>
#include <optional>

namespace DeimosForge::Level
{
    class Level;
}

namespace DeimosForge::Framework
{
    enum class ObjectIds
    {
        Random,
        Numbered
    };

    struct GameHostSettings
    {
        std::filesystem::path saveDirectory;
        WindowSettings window;
        ObjectIds objectIds = ObjectIds::Random;
    };

    class GameHost
    {
    public:
        explicit GameHost(const GameHostSettings& settings);
        ~GameHost();

        GameHost(const GameHost&) = delete;
        GameHost& operator=(const GameHost&) = delete;

        static GameHost* GetCurrent();

        void Start(std::unique_ptr<Level::Level> level);
        void Update(float deltaTime);
        std::unique_ptr<Level::Level> Stop();
        void Abandon();
        Level::Level* GetLevel() const { return m_level.get(); }

        void RequestLevel(const Core::Guid& level) { m_requestedLevel = level; }
        void RequestQuit() { m_isQuitRequested = true; }
        bool IsQuitRequested() const { return m_isQuitRequested; }
        const SaveStore& GetSaveStore() const { return m_saveStore; }
        const WindowSettings& GetWindowSettings() const { return m_window; }
        void ChangeWindowSettings(WindowSettings settings, WindowChange change);

        Core::Event<Level::Level&> OnLevelClosing;
        Core::Event<Level::Level&> OnLevelOpened;
        Core::Event<const WindowSettings&, WindowChange> OnWindowSettingsChanged;

    private:
        void StartLevel();
        void SwitchLevel(const Core::Guid& asset);

        SaveStore m_saveStore;
        WindowSettings m_window;
        ObjectIds m_objectIds;
        std::unique_ptr<Level::Level> m_level;
        std::unique_ptr<Level::Level> m_closingLevel;
        std::optional<Core::Guid> m_requestedLevel;
        bool m_isQuitRequested = false;
    };
}
