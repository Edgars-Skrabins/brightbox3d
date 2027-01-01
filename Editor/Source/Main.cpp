#include "Core/CommandLine.h"
#include "Core/Log.h"
#include "EditorApplication.h"
#include "EditorCommandLine.h"
#include "Platform/Window.h"

#include <string>

using namespace DeimosForge;

int main(int argc, char** argv)
{
    Core::Result<Editor::EditorOptions> options = Core::ParseCommandLine<Editor::EditorOptions>(argc, argv, Editor::EditorCommandLine);
    Core::Result<void> checked = options ? Editor::CheckOptions(*options) : options.GetError();
    if (!checked)
    {
        Core::Log::Error(checked.GetError().GetText());
        Core::Log::Info(Core::CommandLineUsage<Editor::EditorOptions>(std::filesystem::path(argv[0]).filename().string(), Editor::EditorCommandLine));
        return 1;
    }
    if (Editor::IsAutomated(*options))
    {
        Platform::Window::KeepInBackground();
    }
    Editor::EditorApplication application(*options);
    return application.Execute();
}
