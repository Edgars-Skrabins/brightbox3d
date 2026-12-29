#include "PlayModeController.h"

#include "EditorContext.h"
#include "PlaySession.h"
#include "UnsavedChangesDialog.h"

#include <utility>

namespace BrightBox3D::Editor
{
    PlayModeController::PlayModeController(EditorContext& context, PlaySession& session, UnsavedChangesDialog& unsavedChanges) : m_context(context), m_session(session), m_unsavedChanges(unsavedChanges)
    {
    }

    void PlayModeController::Update(float deltaTime)
    {
        if (std::exchange(m_stopRequested, false))
        {
            m_playRequested = false;
            m_session.Stop();
        }
        if (std::exchange(m_playRequested, false))
        {
            Play();
        }
        Tick(deltaTime);
    }

    void PlayModeController::Play()
    {
        if (m_context.GetLevelService().IsPlaying() || !m_context.GetLevelService().GetEditLevel())
        {
            return;
        }
        if (!m_context.GetLevelObjectEditService().IsEditingLevelObject())
        {
            m_session.Start();
            return;
        }
        m_unsavedChanges.Request([this]
        {
            m_context.GetLevelObjectEditService().CloseLevelObjectEditor(EditorChanges::Discard);
            RequestPlay();
        }, UnsavedChangesScope::EditedLevelObject);
    }

    void PlayModeController::Tick(float deltaTime)
    {
        if (!m_context.GetLevelService().IsPlaying())
        {
            return;
        }
        m_session.Tick(deltaTime);
        if (m_session.WantsStop())
        {
            m_session.Stop();
        }
    }
}
