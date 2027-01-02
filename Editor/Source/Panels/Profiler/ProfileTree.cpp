#include "Panels/Profiler/ProfileTree.h"

#include "EditorText.h"
#include "Theme.h"

#include <imgui.h>

#include <string>

namespace DeimosForge::Editor::ProfileTree
{
    namespace
    {
        constexpr int OpenDepth = 3;
        constexpr ImGuiTableFlags TableFlags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_Resizable;

        void SetupNumberColumn(EditorText title)
        {
            ImGui::TableSetupColumn(Text(title), ImGuiTableColumnFlags_WidthFixed, ScaledMetric(EditorMetric::ProfilerNumberWidth));
        }

        void DrawNumber(const std::string& text)
        {
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(text.c_str());
        }

        void DrawNode(const Core::ProfileNode& node, const std::string& label, int depth)
        {
            ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_SpanAllColumns | (depth < OpenDepth ? ImGuiTreeNodeFlags_DefaultOpen : 0);
            if (node.children.empty())
            {
                flags |= ImGuiTreeNodeFlags_Leaf;
            }
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            bool open = ImGui::TreeNodeEx(label.c_str(), flags);
            DrawNumber(Text(EditorText::ProfilerMilliseconds, node.totalMilliseconds));
            DrawNumber(Text(EditorText::ProfilerMilliseconds, node.ownMilliseconds));
            DrawNumber(std::to_string(node.calls));
            if (!open)
            {
                return;
            }
            for (const Core::ProfileNode& child : node.children)
            {
                DrawNode(child, child.name, depth + 1);
            }
            ImGui::TreePop();
        }
    }

    void DrawScopes(const std::vector<Core::ProfileNode>& nodes)
    {
        if (!ImGui::BeginTable("Scopes", 4, TableFlags))
        {
            return;
        }
        ImGui::TableSetupColumn(Text(EditorText::ProfilerColumnCpu), ImGuiTableColumnFlags_WidthStretch);
        SetupNumberColumn(EditorText::ProfilerColumnTime);
        SetupNumberColumn(EditorText::ProfilerColumnOwn);
        SetupNumberColumn(EditorText::ProfilerColumnCalls);
        ImGui::TableHeadersRow();
        for (const Core::ProfileNode& node : nodes)
        {
            DrawNode(node, Text(EditorText::ProfilerThreadScope, node.name, node.thread), 0);
        }
        ImGui::EndTable();
    }

    void DrawGpuPasses(const std::vector<Core::ProfileGpuPass>& passes)
    {
        if (passes.empty() || !ImGui::BeginTable("GpuPasses", 2, TableFlags))
        {
            return;
        }
        ImGui::TableSetupColumn(Text(EditorText::ProfilerColumnGpu), ImGuiTableColumnFlags_WidthStretch);
        SetupNumberColumn(EditorText::ProfilerColumnTime);
        ImGui::TableHeadersRow();
        for (const Core::ProfileGpuPass& pass : passes)
        {
            ImGui::TableNextRow();
            DrawNumber(pass.name);
            DrawNumber(Text(EditorText::ProfilerMilliseconds, pass.milliseconds));
        }
        ImGui::EndTable();
        ImGui::TextWrapped("%s", Text(EditorText::ProfilerGpuOverlap));
    }
}
