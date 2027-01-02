#pragma once

#include "Core/Profiler.h"
#include "Panels/EditorPanel.h"

#include <deque>
#include <optional>

namespace DeimosForge::Editor
{
    class ProfilerPanel : public EditorPanel
    {
    public:
        static constexpr size_t MaxFrames = 300;

        explicit ProfilerPanel(int instanceIndex) : EditorPanel(EditorWindow::Profiler, instanceIndex) {}

        void Draw() override;
        void StartRecording();
        void StopRecording() { m_recorder.reset(); }
        const std::deque<Core::ProfileFrame>& GetFrames() const { return m_frames; }

    private:
        void AddFrame(const Core::ProfileFrame& frame);
        void DrawRecordButton();
        void DrawFrames();

        std::optional<Core::ProfileRecorder> m_recorder;
        std::deque<Core::ProfileFrame> m_frames;
        std::optional<size_t> m_selected;
    };
}
