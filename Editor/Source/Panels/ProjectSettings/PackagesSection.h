#pragma once

#include "EditorText.h"
#include "Runtime/PackageManifest.h"
#include "Runtime/ProjectPackages.h"

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace DeimosForge::Runtime
{
    class Project;
}

namespace DeimosForge::Editor
{
    class EditorApplication;

    class PackagesSection
    {
    public:
        void Draw(EditorApplication& application);

    private:
        struct Row
        {
            Runtime::ProjectPackage package;
            Runtime::PackageManifest manifest;
        };

        void Refresh(const Runtime::Project& project);
        void DrawPackage(EditorApplication& application, const Row& row);
        void DrawFeatures(EditorApplication& application, const Row& row);
        void DrawAddPackage(EditorApplication& application);
        void Add(EditorApplication& application, const std::string& address);
        void Remove(EditorApplication& application, const std::string& name);
        void Change(EditorApplication& application, std::function<Core::Result<void, EditorError>()> change);

        std::filesystem::path m_root;
        Runtime::ProjectPackages m_packages;
        std::vector<Row> m_rows;
        std::string m_address;
        std::string m_error;
    };
}
