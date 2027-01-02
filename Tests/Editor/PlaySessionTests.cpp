#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Editor/ProjectFixture.h"
#include "EditorText.h"
#include "Framework/Camera.h"
#include "Framework/Game.h"
#include "Level/LevelStreaming.h"
#include "PlaySession.h"
#include "UI/CameraScreen.h"
#include "UI/Document.h"
#include "UI/ScreenRenderer.h"
#include "UI/UITestTypes.h"

using namespace DeimosForge;
using Tests::CountingController;

namespace
{
    constexpr float FrameTime = 1.0f / 60.0f;

    class PlaySessionTests : public Tests::ProjectFixture
    {
    protected:
        void AddScreen()
        {
            ASSERT_TRUE(Core::FileSystem::WriteText(m_root / "Assets" / "Menu.screen.xml", R"(<Screen controller="CountingController"><TextField name="field" /></Screen>)"));
            Assets::AssetDatabase::Get().Refresh();
            Framework::Camera* camera = *m_context.GetLevelService().GetEditLevel()->CreateObject<Framework::Camera>();
            m_camera = camera->GetId();
            (*camera->AddComponent<UI::CameraScreen>())->SetScreen(Assets::AssetReference<UI::ScreenAsset>(Assets::AssetDatabase::Get().FindRecordByPath("Menu.screen.xml")->guid));
            m_render = Tests::CreateTestRenderContext();
            ASSERT_NE(m_render, nullptr);
            RHI::TextureDesc desc;
            desc.width = 64;
            desc.height = 64;
            desc.format = RHI::Format::BGRA8Unorm;
            desc.usage = RHI::TextureUsageRenderTarget;
            m_target = m_render->GetDevice().CreateTexture(desc);
            CountingController::s_created = CountingController::s_destroyed = 0;
        }

        void DrawScreen(Level::Level& level)
        {
            auto* camera = static_cast<Framework::Camera*>(level.FindObject(m_camera));
            m_render->DrawOverlays(m_render->GetDevice().BeginFrame(), *camera, level, *m_target, nullptr);
            m_render->GetDevice().EndFrame({});
        }

        Core::Guid m_camera;
        std::unique_ptr<Runtime::RenderContext> m_render;
        std::unique_ptr<RHI::Texture> m_target;
    };
}

TEST_F(PlaySessionTests, EveryPlayStartsWithAFreshScreen)
{
    ASSERT_NO_FATAL_FAILURE(AddScreen());
    Editor::PlaySession session(m_context, m_render.get());
    for (int run = 1; run <= 2; ++run)
    {
        ASSERT_TRUE(session.Start());
        DrawScreen(*session.GetLevel());
        EXPECT_EQ(CountingController::s_created, run);
        UI::Document* document = UI::ScreenRenderer::Get().GetDocument(m_camera);
        ASSERT_NE(document, nullptr);
        EXPECT_EQ(document->Find("field")->GetText(), "");
        document->Find("field")->SetText("typed");

        CountingController::s_hadLevel = false;
        session.Stop();
        EXPECT_EQ(CountingController::s_destroyed, run);
        EXPECT_TRUE(CountingController::s_hadLevel);
    }
}

TEST_F(PlaySessionTests, ASwitchShowsTheNewLevelAndStoppingTheEditedOne)
{
    Editor::LevelService& levels = m_context.GetLevelService();
    ASSERT_TRUE(levels.NewLevel("Levels/Next.level"));
    Core::Guid next = levels.GetEditLevel()->GetAsset();
    ASSERT_TRUE(levels.NewLevel("Levels/First.level"));
    Level::Level* edited = levels.GetEditLevel();
    Core::Guid streamed = Assets::AssetDatabase::Get().FindRecordByPath("Levels/Next_Main.collection")->guid;
    ASSERT_NO_FATAL_FAILURE(AddScreen());
    Editor::PlaySession session(m_context, m_render.get());
    levels.SetPlaySession(&session);

    ASSERT_TRUE(session.Start());
    EXPECT_TRUE(session.CanKeepChanges());
    session.ToggleKeepChanges(m_camera);
    session.GetLevel()->FindObject(m_camera)->SetName("Renamed");
    DrawScreen(*session.GetLevel());
    Level::LevelStreaming::LoadAsync(*session.GetLevel(), streamed);
    Framework::Game::OpenLevel(Assets::AssetReference<Level::LevelAsset>(next));
    CountingController::s_hadLevel = false;
    Core::Log::Clear();
    session.Tick(FrameTime);

    EXPECT_EQ(levels.GetActiveLevel()->GetAsset(), next);
    EXPECT_EQ(CountingController::s_destroyed, 1);
    EXPECT_TRUE(CountingController::s_hadLevel);
    EXPECT_FALSE(session.IsKeepingChanges(m_camera));
    EXPECT_FALSE(session.CanKeepChanges());
    int warnings = 0;
    Core::Log::ForEach([&](const Core::LogEntry& entry) { warnings += entry.message == Editor::Text(Editor::EditorText::KeptChangesLost) ? 1 : 0; });
    EXPECT_EQ(warnings, 1);

    session.Tick(FrameTime);
    session.Stop();
    EXPECT_EQ(levels.GetActiveLevel(), edited);
    EXPECT_EQ(edited->FindObject(m_camera)->GetName(), "Camera");
    levels.SetPlaySession(nullptr);
}
