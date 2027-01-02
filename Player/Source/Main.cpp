#include "Core/CommandLine.h"
#include "Core/Log.h"
#include "Platform/Window.h"
#include "PlayerApplication.h"
#include "PlayerCommandLine.h"

#include <string>

using namespace DeimosForge;

int main(int argc, char** argv)
{
    Core::Result<Player::PlayerOptions> options = Core::ParseCommandLine<Player::PlayerOptions>(argc, argv, Player::PlayerCommandLine);
    Core::Result<void> checked = options ? Player::CheckOptions(*options) : options.GetError();
    if (!checked)
    {
        Core::Log::Error(checked.GetError().GetText());
        Core::Log::Info(Core::CommandLineUsage<Player::PlayerOptions>(std::filesystem::path(argv[0]).filename().string(), Player::PlayerCommandLine));
        return 1;
    }
    if (Player::IsAutomated(*options))
    {
        Platform::Window::KeepInBackground();
    }
    Player::PlayerApplication application(*options);
    return application.Execute();
}
