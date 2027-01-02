#include "Panels/Profiler/ProfilerPanel.h"

#include "EditorText.h"
#include "Labels.h"
#include "Panels/Profiler/FrameGraph.h"
#include "Panels/Profiler/ProfileTree.h"

namespace DeimosForge::Editor
{
    void ProfilerPanel::StartRecording()
    {
        m_frames.clear();
        m_selected.reset();
        m_recorder.emplace([this](const Core::ProfileFrame& frame) { AddFrame(frame); });
    }

    void ProfilerPanel::AddFrame(const Core::ProfileFrame& frame)
    {
        if (m_frames.size() == MaxFrames)
        {
            m_frames.pop_front();
        }
        m_frames.push_back(frame);
    }

    void ProfilerPanel::DrawRecordButton()
    {
        if (m_recorder)
        {
            if (ImGui::Button(IconLabel(Icon::Square, EditorText::ProfilerStop).c_str()))
            {
                StopRecording();
            }
        }
        else if (ImGui::Button(IconLabel(Icon::Circle, EditorText::ProfilerRecord).c_str()))
        {
            StartRecording();
        }
    }

    void ProfilerPanel::DrawFrames()
    {
        if (m_frames.empty())
        {
            ImGui::TextWrapped("%s", Text(m_recorder ? EditorText::ProfilerWaiting : EditorText::ProfilerHint));
            return;
        }
        if (std::optional<size_t> clicked = FrameGraph::Draw(m_frames, MaxFrames, m_selected))
        {
            m_selected = clicked;
            StopRecording();
        }
        const Core::ProfileFrame& frame = m_selected ? m_frames[*m_selected] : m_frames.back();
        ImGui::TextUnformatted(FrameGraph::Describe(frame).c_str());
        ImGui::BeginChild("Times");
        ProfileTree::DrawScopes(frame.nodes);
        ProfileTree::DrawGpuPasses(frame.gpuPasses);
        ImGui::EndChild();
    }

    void ProfilerPanel::Draw()
    {
        if (BeginWindow())
        {
            DrawRecordButton();
            DrawFrames();
        }
        ImGui::End();
    }
}
