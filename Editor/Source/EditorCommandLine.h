#pragma once

#include "Core/CommandLine.h"

#include <filesystem>
#include <string>

namespace DeimosForge::Editor
{
    struct EditorOptions
    {
        std::filesystem::path project;
        std::filesystem::path screenshot;
        std::filesystem::path playScreenshot;
        int frames = -1;
        std::string select;
        bool compile = false;
        bool build = false;
        bool play = false;
        std::filesystem::path createProject;
        bool create2D = false;
        std::string addPanel;
        std::filesystem::path input;
        std::filesystem::path results;
    };

    inline const Core::CommandLineOption<EditorOptions> EditorCommandLine[] = {
        { nullptr, &EditorOptions::project },
        { "--screenshot", &EditorOptions::screenshot },
        { "--play-screenshot", &EditorOptions::playScreenshot },
        { "--frames", &EditorOptions::frames },
        { "--select", &EditorOptions::select },
        { "--compile", &EditorOptions::compile },
        { "--build", &EditorOptions::build },
        { "--play", &EditorOptions::play },
        { "--create-project", &EditorOptions::createProject },
        { "--2d", &EditorOptions::create2D },
        { "--add-panel", &EditorOptions::addPanel },
        { "--input", &EditorOptions::input },
        { "--results", &EditorOptions::results },
    };

    inline bool IsAutomated(const EditorOptions& options)
    {
        return options.frames >= 0 || options.compile || options.build;
    }

    inline bool NeedsWindow(const EditorOptions& options)
    {
        return options.play || !(options.compile || options.build);
    }

    inline Core::Result<void> CheckOptions(const EditorOptions& options)
    {
        if (!options.input.empty() && !options.play)
        {
            return Core::Error(Core::EngineText::CommandLineNeedsOption, "--input", "--play");
        }
        if (!options.results.empty() && !IsAutomated(options))
        {
            return Core::Error(Core::EngineText::CommandLineNeedsOption, "--results", "--frames, --compile, --build");
        }
        return {};
    }
}
