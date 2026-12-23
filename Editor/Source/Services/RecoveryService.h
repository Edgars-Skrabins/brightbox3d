#pragma once

#include "EditorText.h"
#include "Serialization/Json.h"

#include <filesystem>

namespace BrightBox3D::Level
{
    class Level;
}

namespace BrightBox3D::Editor
{
    class EditorContext;

    class RecoveryService
    {
    public:
        explicit RecoveryService(EditorContext& context) : m_context(context) {}

        void OnProjectOpened();
        void OnProjectClosing();
        void OnSaved();
        void Write();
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
    };
}
