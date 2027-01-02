#include "Panels/Profiler/FrameGraph.h"

#include "EditorPreferences.h"
#include "EditorText.h"
#include "Theme.h"

#include <imgui.h>

#include <algorithm>
#include <vector>

namespace DeimosForge::Editor::FrameGraph
{
    namespace
    {
        constexpr double MinimumScaleMilliseconds = 1000.0 / 60.0;
        constexpr double MaximumScaleInMedians = 4.0;
        constexpr float GpuLineThickness = 2.0f;
        constexpr float CpuBarAlpha = 0.6f;
        constexpr float SelectionAlpha = 0.35f;

        double ScaleMilliseconds(const std::deque<Core::ProfileFrame>& frames)
        {
            std::vector<double> times;
            for (const Core::ProfileFrame& frame : frames)
            {
                times.push_back(std::max(frame.cpuMilliseconds, frame.gpuMilliseconds.value_or(0.0)));
            }
            std::ranges::sort(times);
            double median = times[times.size() / 2];
            return std::max(MinimumScaleMilliseconds, std::min(times.back(), median * MaximumScaleInMedians));
        }
    }

    std::string Describe(const Core::ProfileFrame& frame)
    {
        if (!frame.gpuMilliseconds)
        {
            return Text(EditorText::ProfilerFrameWithoutGpu, frame.cpuMilliseconds, frame.gpuWaitMilliseconds);
        }
        return Text(EditorText::ProfilerFrame, frame.cpuMilliseconds, *frame.gpuMilliseconds, frame.gpuWaitMilliseconds);
    }

    std::optional<size_t> Draw(const std::deque<Core::ProfileFrame>& frames, size_t capacity, std::optional<size_t> selected)
    {
        ImVec2 size(std::max(ImGui::GetContentRegionAvail().x, 1.0f), ScaledMetric(EditorMetric::FrameGraphHeight));
        ImVec2 origin = ImGui::GetCursorScreenPos();
        bool clicked = ImGui::InvisibleButton("FrameGraph", size);
        ImDrawList& drawList = *ImGui::GetWindowDrawList();
        ImVec2 corner(origin.x + size.x, origin.y + size.y);
        drawList.AddRectFilled(origin, corner, EditorColorU32(EditorColor::Field));

        double scale = ScaleMilliseconds(frames);
        float width = size.x / static_cast<float>(capacity);
        auto heightOf = [&](double milliseconds) { return corner.y - static_cast<float>(std::min(milliseconds / scale, 1.0)) * size.y; };
        for (size_t index = 0; index < frames.size(); ++index)
        {
            const Core::ProfileFrame& frame = frames[index];
            float left = origin.x + static_cast<float>(index) * width;
            float right = left + width;
            if (index == selected)
            {
                drawList.AddRectFilled(ImVec2(left, origin.y), ImVec2(right, corner.y), EditorColorU32(EditorColor::Accent, SelectionAlpha));
            }
            drawList.AddRectFilled(ImVec2(left, heightOf(frame.cpuMilliseconds)), ImVec2(right, corner.y), EditorColorU32(EditorColor::ProfilerCpu, CpuBarAlpha));
            if (frame.gpuMilliseconds)
            {
                float top = heightOf(*frame.gpuMilliseconds);
                drawList.AddLine(ImVec2(left, top), ImVec2(right, top), EditorColorU32(EditorColor::ProfilerGpu), GpuLineThickness);
            }
        }
        drawList.AddText(ImVec2(origin.x + ImGui::GetStyle().FramePadding.x, origin.y), EditorColorU32(EditorColor::TextDim), Text(EditorText::ProfilerGraphScale, scale).c_str());

        size_t hovered = static_cast<size_t>(std::max((ImGui::GetMousePos().x - origin.x) / width, 0.0f));
        if (!ImGui::IsItemHovered() || hovered >= frames.size())
        {
            return std::nullopt;
        }
        ImGui::SetTooltip("%s", Describe(frames[hovered]).c_str());
        return clicked ? std::optional(hovered) : std::nullopt;
    }
}
