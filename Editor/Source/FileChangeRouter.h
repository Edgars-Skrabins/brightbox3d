#pragma once

#include "Core/FileWatcher.h"

#include <memory>
#include <vector>

namespace DeimosForge::Runtime
{
    class Project;
}

namespace DeimosForge::Editor
{
    class HotReload;
    class ProjectService;
    class ScriptLibrary;

    class FileChangeRouter
    {
    public:
        void Watch(const Runtime::Project& project);
        void Stop();
        void Process(const ProjectService& projects, HotReload& hotReload, ScriptLibrary& scripts);

    private:
        Core::FileWatcher m_watcher;
        std::vector<std::unique_ptr<Core::FileWatcher>> m_packageWatchers;
    };
}
