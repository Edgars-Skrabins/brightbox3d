#pragma once

#include "Runtime/ProjectUpgrade.h"

#include <filesystem>
#include <optional>
#include <string>

namespace BrightBox3D::Editor
{
    class ProjectUpgradeDialog
    {
    public:
        void Open(const std::filesystem::path& project, const Runtime::ProjectVersionStatus& status);
        std::optional<std::filesystem::path> Draw();

    private:
        bool Run();

        std::filesystem::path m_project;
        Runtime::ProjectVersionStatus m_status;
        std::string m_error;
        bool m_openRequested = false;
    };
}
