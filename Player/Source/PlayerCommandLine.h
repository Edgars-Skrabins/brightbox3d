#pragma once

#include "Core/CommandLine.h"
#include "Runtime/ProfileReport.h"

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
        std::filesystem::path profile;
        std::string level;
        bool test = false;
        std::string testName;
    };

    inline const Core::CommandLineOption<PlayerOptions> PlayerCommandLine[] = {
        { "--project", &PlayerOptions::project },
        { "--frames", &PlayerOptions::frames },
        { "--screenshot", &PlayerOptions::screenshot },
        { "--input", &PlayerOptions::input },
        { "--results", &PlayerOptions::results },
        { "--profile", &PlayerOptions::profile },
        { "--level", &PlayerOptions::level },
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

    inline bool RendersToTexture(const PlayerOptions& options)
    {
        return RunsTests(options) || !options.profile.empty();
    }

    inline Core::Result<void> CheckOptions(const PlayerOptions& options)
    {
        if (RunsTests(options) && options.project.empty())
        {
            return Core::Error(Core::EngineText::CommandLineNeedsOption, "--test", "--project");
        }
        if (RunsTests(options) && (options.frames >= 0 || !options.screenshot.empty() || !options.input.empty() || !options.profile.empty() || !options.level.empty()))
        {
            return Core::Error(Core::EngineText::CommandLineConflict, "--test", "--frames, --screenshot, --input, --profile, --level");
        }
        if (!options.results.empty() && !IsAutomated(options))
        {
            return Core::Error(Core::EngineText::CommandLineNeedsOption, "--results", "--frames, --test");
        }
        if (!options.profile.empty() && options.frames <= Runtime::ProfileReport::WarmupFrames)
        {
            return Core::Error(Core::EngineText::CommandLineNeedsMoreFrames, "--profile", Runtime::ProfileReport::WarmupFrames);
        }
        if (!options.level.empty() && options.project.empty())
        {
            return Core::Error(Core::EngineText::CommandLineNeedsOption, "--level", "--project");
        }
        return {};
    }
}
