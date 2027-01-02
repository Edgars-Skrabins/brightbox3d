#include "Editor/ProjectFixture.h"
#include "Framework/Game.h"
#include "PlayModeController.h"
#include "PlaySession.h"
#include "UnsavedChangesDialog.h"

using namespace DeimosForge;

namespace
{
    constexpr float FrameTime = 1.0f / 60.0f;

    class StoppableSession : public Editor::PlaySession
    {
    public:
        using PlaySession::PlaySession;

        bool WantsStop() const override { return wantsStop || PlaySession::WantsStop(); }

        bool wantsStop = false;
    };

    class PlayModeControllerTests : public Tests::ProjectFixture
    {
    protected:
        void SetUp() override
        {
            ProjectFixture::SetUp();
            m_context.GetLevelService().SetPlaySession(&m_session);
        }

        void TearDown() override
        {
            m_session.Stop();
            m_context.GetLevelService().SetPlaySession(nullptr);
            ProjectFixture::TearDown();
        }

        StoppableSession m_session{ m_context };
        Editor::UnsavedChangesDialog m_unsavedChanges;
        Editor::PlayModeController m_controller{ m_context, m_session, m_unsavedChanges };
    };
}

TEST_F(PlayModeControllerTests, RequestsAreCarriedOutOnTheNextUpdate)
{
    m_controller.RequestPlay();
    EXPECT_FALSE(m_session.IsActive());
    m_controller.Update(FrameTime);
    EXPECT_TRUE(m_session.IsActive());
    m_controller.RequestStop();
    EXPECT_TRUE(m_session.IsActive());
    m_controller.Update(FrameTime);
    EXPECT_FALSE(m_session.IsActive());
}

TEST_F(PlayModeControllerTests, StopWinsOverPlay)
{
    m_controller.RequestPlay();
    m_controller.RequestStop();
    m_controller.Update(FrameTime);
    EXPECT_FALSE(m_session.IsActive());
    m_controller.Update(FrameTime);
    EXPECT_FALSE(m_session.IsActive());
}

TEST_F(PlayModeControllerTests, SessionCanAskToStop)
{
    m_controller.RequestPlay();
    m_controller.Update(FrameTime);
    ASSERT_TRUE(m_session.IsActive());
    m_session.wantsStop = true;
    m_controller.Update(FrameTime);
    EXPECT_FALSE(m_session.IsActive());
}

TEST_F(PlayModeControllerTests, AGameThatQuitsStops)
{
    m_controller.RequestPlay();
    m_controller.Update(FrameTime);
    ASSERT_TRUE(m_session.IsActive());
    Framework::Game::Quit();
    m_controller.Update(FrameTime);
    EXPECT_FALSE(m_session.IsActive());
    m_controller.RequestPlay();
    m_controller.Update(FrameTime);
    m_controller.Update(FrameTime);
    EXPECT_TRUE(m_session.IsActive()) << "the next game has not quit";
}

TEST_F(PlayModeControllerTests, PlayLeavesTheEditedVariantFirst)
{
    Level::LevelObject* object = m_context.GetObjectEditService().CreateObject(Level::LevelObject::StaticType(), "Source");
    Core::Guid variant = m_context.GetAssetCreationService().CreateVariantAsset(*object, "");
    ASSERT_TRUE(m_context.GetLevelObjectEditService().OpenLevelObjectEditor(variant));

    m_controller.RequestPlay();
    m_controller.Update(FrameTime);
    EXPECT_FALSE(m_session.IsActive());
    m_unsavedChanges.Update(m_context);
    EXPECT_FALSE(m_context.GetLevelObjectEditService().IsEditingLevelObject());
    m_controller.Update(FrameTime);
    EXPECT_TRUE(m_session.IsActive());
}
