#include "Panels/ProjectSettings/PackagesSection.h"

#include "Core/Log.h"
#include "EditorApplication.h"
#include "EditorPreferences.h"
#include "Packages/PackageInstaller.h"
#include "Runtime/EnginePackages.h"
#include "Runtime/PackageSchema.h"
#include "Runtime/Project.h"
#include "Theme.h"

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include <utility>

namespace DeimosForge::Editor
{
    void PackagesSection::Draw(EditorApplication& application)
    {
        Refresh(application.GetContext().GetProjectService().GetProject());
        for (const Row& row : m_rows)
        {
            ImGui::PushID(row.package.name.c_str());
            DrawPackage(application, row);
            DrawFeatures(application, row);
            ImGui::PopID();
        }
        DrawAddPackage(application);
        if (!m_error.empty())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, EditorColorVec4(EditorColor::Error));
            ImGui::TextWrapped("%s", m_error.c_str());
            ImGui::PopStyleColor();
        }
    }

    void PackagesSection::Refresh(const Runtime::Project& project)
    {
        if (m_root == project.GetRoot() && m_packages.GetAll() == project.GetPackages().GetAll())
        {
            return;
        }
        if (m_root != project.GetRoot())
        {
            m_error.clear();
        }
        m_root = project.GetRoot();
        m_packages = project.GetPackages();
        Runtime::ProjectPackages shown;
        for (const Runtime::EnginePackages::Module& module : Runtime::EnginePackages::GetModules())
        {
            shown.Set({ .name = module.package });
        }
        for (const Runtime::ProjectPackage& package : m_packages.GetAll())
        {
            shown.Set(package);
        }
        m_rows.clear();
        for (const Runtime::ProjectPackage& package : shown.GetAll())
        {
            Core::Result<Runtime::PackageManifest> manifest = Runtime::PackageManifest::Load(package.GetFolder(m_root));
            m_rows.push_back({ package, manifest ? std::move(*manifest) : Runtime::PackageManifest() });
        }
    }

    void PackagesSection::DrawPackage(EditorApplication& application, const Row& row)
    {
        const Runtime::ProjectPackage& package = row.package;
        if (package.source == Runtime::PackageSource::Engine)
        {
            bool isAdded = m_packages.Find(package.name) != nullptr;
            if (ImGui::Checkbox(package.name.c_str(), &isAdded))
            {
                isAdded ? Add(application, package.name) : Remove(application, package.name);
            }
        }
        else
        {
            if (IconButton(Icon::Trash2, EditorText::RemovePackage))
            {
                Remove(application, package.name);
            }
            ImGui::SameLine();
            ImGui::TextUnformatted(Text(EditorText::PackageSummary, package.name, package.version).c_str());
            ImGui::SameLine();
            ImGui::TextDisabled("%s", (package.source == Runtime::PackageSource::Git ? package.url : package.path).c_str());
        }
        if (!row.manifest.description.empty())
        {
            ImGui::SameLine();
            ImGui::TextDisabled("%s", row.manifest.description.c_str());
        }
    }

    void PackagesSection::DrawFeatures(EditorApplication& application, const Row& row)
    {
        ImGui::Indent();
        ImGui::BeginDisabled(!m_packages.Find(row.package.name));
        for (const Runtime::PackageFeature& feature : row.manifest.features)
        {
            bool isAdded = row.package.HasFeature(feature.name);
            if (ImGui::Checkbox(feature.name.c_str(), &isAdded))
            {
                std::string name = row.package.name + Runtime::PackageSchema::FeatureSeparator + feature.name;
                isAdded ? Add(application, name) : Remove(application, name);
            }
            ImGui::SameLine();
            ImGui::TextDisabled("%s", feature.description.c_str());
        }
        ImGui::EndDisabled();
        ImGui::Unindent();
    }

    void PackagesSection::DrawAddPackage(EditorApplication& application)
    {
        const char* label = Text(EditorText::AddPackage);
        float buttonWidth = ImGui::CalcTextSize(label).x + ImGui::GetStyle().FramePadding.x * 2.0f;
        ImGui::SetNextItemWidth(-buttonWidth - ImGui::GetStyle().ItemSpacing.x);
        ImGui::InputTextWithHint("##package", Text(EditorText::AddPackageHint), &m_address);
        ImGui::SameLine();
        ImGui::BeginDisabled(m_address.empty());
        if (ImGui::Button(label))
        {
            Add(application, m_address);
        }
        ImGui::EndDisabled();
    }

    void PackagesSection::Add(EditorApplication& application, const std::string& address)
    {
        Change(application, [root = m_root, address] { return PackageInstaller::Add(root, address); });
    }

    void PackagesSection::Remove(EditorApplication& application, const std::string& name)
    {
        Change(application, [root = m_root, name] { return PackageInstaller::Remove(root, name); });
    }

    void PackagesSection::Change(EditorApplication& application, std::function<Core::Result<void, EditorError>()> change)
    {
        application.RequestPackageChange([this, change = std::move(change)]
        {
            Core::Result<void, EditorError> changed = change();
            m_error = changed ? std::string() : changed.GetError().GetText();
            if (!changed)
            {
                Core::Log::Error(m_error);
                return false;
            }
            m_address.clear();
            return true;
        });
    }
}
