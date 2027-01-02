#include "Common/TestUtilities.h"
#include "EditorApplication.h"
#include "PanelHost.h"
#include "PanelLayoutFile.h"
#include "Panels/Profiler/ProfilerPanel.h"

#include <gtest/gtest.h>

#include <filesystem>

using namespace DeimosForge;
using Editor::EditorPanel;
using Editor::EditorWindow;

namespace
{
    class PanelHostTests : public ::testing::Test
    {
    protected:
        std::filesystem::path LayoutPath() const { return m_directory / Editor::PanelLayoutFile::FileName; }

        size_t CountOpen(const Editor::PanelHost& panels) const
        {
            size_t count = 0;
            for (const std::unique_ptr<EditorPanel>& panel : panels.GetPanels())
            {
                count += panel->IsOpen() ? 1 : 0;
            }
            return count;
        }

        std::filesystem::path m_directory = Tests::MakeTempDirectory("PanelHost");
        Editor::EditorApplication m_application{ Editor::EditorOptions() };
        Editor::PanelHost m_panels{ m_application };
    };
}

TEST_F(PanelHostTests, InstanceNumbersOfClosedPanelsAreReused)
{
    EXPECT_EQ(m_panels.Create(EditorWindow::Inspector).GetInstanceIndex(), 1);
    EditorPanel& second = m_panels.Create(EditorWindow::Inspector);
    EXPECT_EQ(second.GetInstanceIndex(), 2);
    EXPECT_EQ(m_panels.Create(EditorWindow::Inspector).GetInstanceIndex(), 3);
    EXPECT_EQ(m_panels.Create(EditorWindow::Terminal).GetInstanceIndex(), 1);
    second.Close();
    EXPECT_EQ(m_panels.Create(EditorWindow::Inspector).GetInstanceIndex(), 2);
}

TEST_F(PanelHostTests, ActivePanelIsPreferredUntilItIsClosed)
{
    EXPECT_EQ(m_panels.FindActive(EditorWindow::Inspector), nullptr);
    EditorPanel& first = m_panels.Create(EditorWindow::Inspector);
    EditorPanel& second = m_panels.Create(EditorWindow::Inspector);
    EXPECT_EQ(m_panels.FindActive(EditorWindow::Inspector), &first);
    m_panels.SetActive(second);
    EXPECT_EQ(m_panels.FindActive(EditorWindow::Inspector), &second);
    EXPECT_EQ(m_panels.Find(EditorWindow::Inspector), &first);
    second.Close();
    EXPECT_EQ(m_panels.FindActive(EditorWindow::Inspector), &first);
}

TEST_F(PanelHostTests, ClosedPanelsAreRemoved)
{
    m_panels.Create(EditorWindow::Inspector).Close();
    EditorPanel& terminal = m_panels.Create(EditorWindow::Terminal);
    m_panels.RemoveClosed();
    ASSERT_EQ(m_panels.GetPanels().size(), 1u);
    EXPECT_EQ(m_panels.GetPanels().front().get(), &terminal);
}

TEST_F(PanelHostTests, OpenPanelsSurviveSavingAndLoading)
{
    m_panels.Create(EditorWindow::Terminal);
    m_panels.Create(EditorWindow::Inspector).Close();
    m_panels.Create(EditorWindow::Assets);
    m_panels.Create(EditorWindow::Assets);
    m_panels.Save(LayoutPath());

    Editor::PanelHost loaded(m_application);
    loaded.Load(LayoutPath());
    ASSERT_EQ(loaded.GetPanels().size(), 3u);
    EXPECT_EQ(loaded.GetPanels()[0]->GetWindowType(), EditorWindow::Terminal);
    EXPECT_EQ(loaded.GetPanels()[1]->GetWindowType(), EditorWindow::Assets);
    EXPECT_EQ(loaded.GetPanels()[2]->GetWindowType(), EditorWindow::Assets);
    EXPECT_EQ(loaded.GetPanels()[2]->GetInstanceIndex(), 2);
}

TEST_F(PanelHostTests, MissingFileOpensTheDefaultPanels)
{
    m_panels.Load(LayoutPath());
    EXPECT_EQ(CountOpen(m_panels), 5u);
    for (EditorWindow type : { EditorWindow::LevelView, EditorWindow::LevelContents, EditorWindow::Inspector, EditorWindow::Assets, EditorWindow::Terminal })
    {
        EXPECT_NE(m_panels.Find(type), nullptr);
    }
}

TEST_F(PanelHostTests, ResetClosesExtraPanelsAndRestoresMissingOnes)
{
    m_panels.Load(LayoutPath());
    EditorPanel* assets = m_panels.Find(EditorWindow::Assets);
    EditorPanel& extra = m_panels.Create(EditorWindow::Assets);
    m_panels.Find(EditorWindow::Inspector)->Close();
    m_panels.Reset();
    EXPECT_FALSE(extra.IsOpen());
    EXPECT_EQ(m_panels.Find(EditorWindow::Assets), assets);
    ASSERT_NE(m_panels.Find(EditorWindow::Inspector), nullptr);
    EXPECT_EQ(m_panels.Find(EditorWindow::Inspector)->GetInstanceIndex(), 1);
    EXPECT_EQ(CountOpen(m_panels), 5u);
}

TEST_F(PanelHostTests, ProfilersRecordIndependentlyUntilTheyAreClosed)
{
    auto& first = static_cast<Editor::ProfilerPanel&>(m_panels.Create(EditorWindow::Profiler));
    auto& second = static_cast<Editor::ProfilerPanel&>(m_panels.Create(EditorWindow::Profiler));
    EXPECT_FALSE(Core::Profiler::IsRecording());
    first.StartRecording();
    Core::Profiler::EndFrame();
    second.StartRecording();
    first.StopRecording();
    Core::Profiler::EndFrame();
    EXPECT_EQ(first.GetFrames().size(), 1u);
    EXPECT_EQ(second.GetFrames().size(), 1u);
    second.Close();
    m_panels.RemoveClosed();
    EXPECT_FALSE(Core::Profiler::IsRecording());
}

TEST_F(PanelHostTests, AProfilerKeepsOnlyItsLastFrames)
{
    auto& profiler = static_cast<Editor::ProfilerPanel&>(m_panels.Create(EditorWindow::Profiler));
    profiler.StartRecording();
    for (size_t frame = 0; frame < Editor::ProfilerPanel::MaxFrames + 2; ++frame)
    {
        Core::Profiler::EndFrame();
    }
    ASSERT_EQ(profiler.GetFrames().size(), Editor::ProfilerPanel::MaxFrames);
    EXPECT_EQ(profiler.GetFrames().back().number - profiler.GetFrames().front().number, Editor::ProfilerPanel::MaxFrames - 1);
}
