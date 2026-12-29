#pragma once

namespace BrightBox3D::Editor
{
    class EditorContext;
    class PlaySession;
    class UnsavedChangesDialog;

    class PlayModeController
    {
    public:
        PlayModeController(EditorContext& context, PlaySession& session, UnsavedChangesDialog& unsavedChanges);

        void RequestPlay() { m_playRequested = true; }
        void RequestStop() { m_stopRequested = true; }
        void Update(float deltaTime);

    private:
        void Play();
        void Tick(float deltaTime);

        EditorContext& m_context;
        PlaySession& m_session;
        UnsavedChangesDialog& m_unsavedChanges;
        bool m_playRequested = false;
        bool m_stopRequested = false;
    };
}
