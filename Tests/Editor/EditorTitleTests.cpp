#include "Core/EngineInfo.h"
#include "Editor/ProjectFixture.h"
#include "EditorText.h"
#include "EditorTitle.h"
#include "PlaySession.h"

#include <string>

using namespace DeimosForge;

using EditorTitleTests = Tests::ProjectFixture;

TEST_F(EditorTitleTests, NamesProjectLevelAndState)
{
    Editor::LevelService& levels = m_context.GetLevelService();
    const std::string saved = std::string(Core::EngineName) + " - EditorTest - " + levels.GetEditLevel()->GetName();
    EXPECT_EQ(Editor::EditorTitle::Make(m_context), saved);

    m_context.GetObjectEditService().CreateObject(Level::LevelObject::StaticType(), "Crate");
    EXPECT_EQ(Editor::EditorTitle::Make(m_context), saved + "*");

    Editor::PlaySession session(m_context);
    levels.SetPlaySession(&session);
    ASSERT_TRUE(session.Start());
    EXPECT_EQ(Editor::EditorTitle::Make(m_context), saved + "*" + Editor::Text(Editor::EditorText::PlayModeTitleSuffix));
    session.Stop();
    levels.SetPlaySession(nullptr);

    m_context.GetProjectService().CloseProject();
    EXPECT_EQ(Editor::EditorTitle::Make(m_context), Core::EngineName);
}
