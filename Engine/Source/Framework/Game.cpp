#include "Framework/Game.h"

#include "Core/EngineText.h"
#include "Core/Log.h"
#include "Framework/GameHost.h"

namespace DeimosForge::Framework
{
    namespace
    {
        GameHost* FindHost()
        {
            GameHost* host = GameHost::GetCurrent();
            if (!host)
            {
                Core::Log::Warning(Core::Text(Core::EngineText::NoGameRunning));
            }
            return host;
        }

        template <typename Function>
        void ChangeWindow(WindowChange change, Function&& apply)
        {
            if (GameHost* host = FindHost())
            {
                WindowSettings settings = host->GetWindowSettings();
                apply(settings);
                host->ChangeWindowSettings(settings, change);
            }
        }
    }

    void Game::OpenLevel(const Assets::AssetReference<Level::LevelAsset>& level)
    {
        if (GameHost* host = FindHost())
        {
            host->RequestLevel(level.guid);
        }
    }

    void Game::Quit()
    {
        if (GameHost* host = FindHost())
        {
            host->RequestQuit();
        }
    }

    bool Game::IsQuitRequested()
    {
        GameHost* host = FindHost();
        return host && host->IsQuitRequested();
    }

    GameData* Game::GetData(const Reflection::TypeInfo& type)
    {
        GameHost* host = FindHost();
        return host ? GameData::GetOrCreate(*host->GetLevel(), type) : nullptr;
    }

    Core::Result<void> Game::Save(const std::string& slot)
    {
        GameHost* host = GameHost::GetCurrent();
        return host ? host->GetSaveStore().Save(slot, *host->GetLevel()) : Core::Error(Core::EngineText::NoGameRunning);
    }

    Core::Result<void> Game::Load(const std::string& slot)
    {
        GameHost* host = GameHost::GetCurrent();
        return host ? host->GetSaveStore().Load(slot, *host->GetLevel()) : Core::Error(Core::EngineText::NoGameRunning);
    }

    Core::Result<void> Game::DeleteSave(const std::string& slot)
    {
        GameHost* host = GameHost::GetCurrent();
        return host ? host->GetSaveStore().Delete(slot) : Core::Error(Core::EngineText::NoGameRunning);
    }

    std::vector<SaveInfo> Game::GetSaves()
    {
        GameHost* host = FindHost();
        return host ? host->GetSaveStore().GetSaves() : std::vector<SaveInfo>();
    }

    WindowSettings Game::GetWindowSettings()
    {
        GameHost* host = FindHost();
        return host ? host->GetWindowSettings() : WindowSettings();
    }

    void Game::SetWindowMode(WindowMode mode)
    {
        ChangeWindow(WindowChange::Mode, [&](WindowSettings& settings) { settings.mode = mode; });
    }

    void Game::SetWindowSize(int width, int height)
    {
        ChangeWindow(WindowChange::Size, [&](WindowSettings& settings)
        {
            settings.width = width;
            settings.height = height;
        });
    }

    void Game::SetVSync(VSync vSync)
    {
        ChangeWindow(WindowChange::VSync, [&](WindowSettings& settings) { settings.vSync = vSync == VSync::On; });
    }
}
