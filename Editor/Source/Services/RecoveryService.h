#pragma once

#include "EditorText.h"
#include "Serialization/Json.h"

#include <filesystem>

namespace DeimosForge::Level
{
    class Level;
}

namespace DeimosForge::Editor
{
    class EditorContext;

    class RecoveryService
    {
    public:
        static constexpr float WriteInterval = 60.0f;

        explicit RecoveryService(EditorContext& context) : m_context(context) {}

        void OnProjectOpened();
        void OnProjectClosing();
        void OnSaved();
        void Write();
        void Update(float deltaTime);
        void KeepForNextSession();
        bool IsPending() const { return m_isPending; }
        Core::Result<void, EditorError> Restore();
        void Discard();

    private:
        std::filesystem::path GetPath() const;
        const Level::Level* GetRecoveredLevel() const;
        void WriteEditedObject(Serialization::JsonDocument& document) const;
        void RemoveFile();

        EditorContext& m_context;
        bool m_isPending = false;
        float m_timeSinceWrite = 0.0f;
    };
}
