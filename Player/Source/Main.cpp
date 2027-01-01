#include "Core/CommandLine.h"
#include "Core/Log.h"
#include "PlayerApplication.h"
#include "PlayerCommandLine.h"

#include <string>

using namespace DeimosForge;

int main(int argc, char** argv)
{
    Core::Result<Player::PlayerOptions> options = Core::ParseCommandLine<Player::PlayerOptions>(argc, argv, Player::PlayerCommandLine);
    if (!options)
    {
        Core::Log::Error(options.GetError().GetText());
        Core::Log::Info(Core::CommandLineUsage<Player::PlayerOptions>(std::filesystem::path(argv[0]).filename().string(), Player::PlayerCommandLine));
        return 1;
    }
    Player::PlayerApplication application;
    return application.Execute(*options);
}
