#include "Core/FileSystem.h"
#include "Editor/ProjectFixture.h"
#include "Framework/Camera.h"
#include "PlaySession.h"
#include "UI/CameraScreen.h"
#include "UI/Document.h"
#include "UI/ScreenRenderer.h"
#include "UI/UITestTypes.h"

using namespace DeimosForge;
using Tests::CountingController;

using PlaySessionTests = Tests::ProjectFixture;

TEST_F(PlaySessionTests, EveryPlayStartsWithAFreshScreen)
{
    ASSERT_TRUE(Core::FileSystem::WriteText(m_root / "Assets" / "Menu.screen.xml", R"(<Screen controller="CountingController"><TextField name="field" /></Screen>)"));
    Assets::AssetDatabase::Get().Refresh();
    Framework::Camera* camera = *m_context.GetLevelService().GetEditLevel()->CreateObject<Framework::Camera>();
    Core::Guid id = camera->GetId();
    (*camera->AddComponent<UI::CameraScreen>())->SetScreen(Assets::AssetReference<UI::ScreenAsset>(Assets::AssetDatabase::Get().FindRecordByPath("Menu.screen.xml")->guid));
    std::unique_ptr<Runtime::RenderContext> context = Tests::CreateTestRenderContext();
    ASSERT_NE(context, nullptr);
    RHI::TextureDesc desc;
    desc.width = 64;
    desc.height = 64;
    desc.format = RHI::Format::BGRA8Unorm;
    desc.usage = RHI::TextureUsageRenderTarget;
    std::unique_ptr<RHI::Texture> target = context->GetDevice().CreateTexture(desc);

    CountingController::s_created = CountingController::s_destroyed = 0;
    Editor::PlaySession session(m_context, context.get());
    for (int run = 1; run <= 2; ++run)
    {
        ASSERT_TRUE(session.Start());
        auto* played = static_cast<Framework::Camera*>(session.GetLevel()->FindObject(id));
        context->DrawOverlays(context->GetDevice().BeginFrame(), *played, *session.GetLevel(), *target, nullptr);
        context->GetDevice().EndFrame({});
        EXPECT_EQ(CountingController::s_created, run);
        UI::Document* document = UI::ScreenRenderer::Get().GetDocument(id);
        ASSERT_NE(document, nullptr);
        EXPECT_EQ(document->Find("field")->GetText(), "");
        document->Find("field")->SetText("typed");

        CountingController::s_hadLevel = false;
        session.Stop();
        EXPECT_EQ(CountingController::s_destroyed, run);
        EXPECT_TRUE(CountingController::s_hadLevel);
    }
}
