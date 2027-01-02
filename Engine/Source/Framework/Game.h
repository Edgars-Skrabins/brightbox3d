#pragma once

#include "Assets/AssetDatabase.h"
#include "Framework/GameData.h"
#include "Framework/SaveStore.h"
#include "Framework/WindowSettings.h"
#include "Level/LevelAssets.h"

#include <string>
#include <vector>

namespace DeimosForge::Framework
{
    class Game
    {
    public:
        static void OpenLevel(const Assets::AssetReference<Level::LevelAsset>& level);
        static void Quit();
        static bool IsQuitRequested();

        template <typename T>
        static T* GetData()
        {
            return Reflection::Cast<T>(GetData(T::StaticType()));
        }

        static Core::Result<void> Save(const std::string& slot);
        static Core::Result<void> Load(const std::string& slot);
        static Core::Result<void> DeleteSave(const std::string& slot);
        static std::vector<SaveInfo> GetSaves();

        static WindowSettings GetWindowSettings();
        static void SetWindowMode(WindowMode mode);
        static void SetWindowSize(int width, int height);
        static void SetVSync(VSync vSync);

    private:
        static GameData* GetData(const Reflection::TypeInfo& type);
    };
}
