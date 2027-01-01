#pragma once

#include "Core/CommandLine.h"

#include <filesystem>
#include <string>

namespace DeimosForge::Player
{
    struct PlayerOptions
    {
        std::filesystem::path project;
        int frames = -1;
        std::filesystem::path screenshot;
        std::filesystem::path input;
        std::filesystem::path results;
        bool test = false;
        std::string testName;
    };

    inline const Core::CommandLineOption<PlayerOptions> PlayerCommandLine[] = {
        { "--project", &PlayerOptions::project },
        { "--frames", &PlayerOptions::frames },
        { "--screenshot", &PlayerOptions::screenshot },
        { "--input", &PlayerOptions::input },
        { "--results", &PlayerOptions::results },
        { "--test", &PlayerOptions::test },
        { "--test-name", &PlayerOptions::testName },
    };

    inline bool RunsTests(const PlayerOptions& options)
    {
        return options.test || !options.testName.empty();
    }

    inline bool IsAutomated(const PlayerOptions& options)
    {
        return options.frames >= 0 || RunsTests(options);
    }

    inline Core::Result<void> CheckOptions(const PlayerOptions& options)
    {
        if (RunsTests(options) && options.project.empty())
        {
            return Core::Error(Core::EngineText::CommandLineNeedsOption, "--test", "--project");
        }
        if (RunsTests(options) && (options.frames >= 0 || !options.screenshot.empty() || !options.input.empty()))
        {
            return Core::Error(Core::EngineText::CommandLineConflict, "--test", "--frames, --screenshot, --input");
        }
        if (!options.results.empty() && !IsAutomated(options))
        {
            return Core::Error(Core::EngineText::CommandLineNeedsOption, "--results", "--frames, --test");
        }
        return {};
    }
}
