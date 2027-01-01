#include "EditorApplication.h"

int main(int argc, char** argv)
{
    DeimosForge::Editor::EditorApplication application;
    if (!application.Initialize(argc, argv))
    {
        return 1;
    }
    application.Run();
    application.Shutdown();
    return application.GetExitCode();
}
