#pragma once

#include "Core/Guid.h"
#include "EditorText.h"
#include "Level/LevelCollection.h"
#include "Serialization/Json.h"
#include "Services/UndoCommands.h"
#include "UndoStack.h"

#include <cstddef>
#include <memory>
#include <string>

namespace BrightBox3D::Editor
{
    class LevelSettingsCommand : public UndoCommand
    {
    public:
        LevelSettingsCommand(std::shared_ptr<Serialization::JsonDocument> before, std::shared_ptr<Serialization::JsonDocument> after) : m_before(std::move(before)), m_after(std::move(after)) {}

        void Undo(EditorContext& context) override { Apply(context, *m_before); }
        void Redo(EditorContext& context) override { Apply(context, *m_after); }
        std::string GetName() const override { return Text(EditorText::UndoEditProperty); }

    private:
        void Apply(EditorContext& context, const Serialization::JsonValue& settings);

        std::shared_ptr<Serialization::JsonDocument> m_before;
        std::shared_ptr<Serialization::JsonDocument> m_after;
    };

    class CollectionExistenceCommand : public UndoCommand
    {
    public:
        CollectionExistenceCommand(std::string name, size_t index, ExistenceChange change) : m_name(std::move(name)), m_index(index), m_change(change) {}

        void Undo(EditorContext& context) override { m_change == ExistenceChange::Created ? Remove(context) : Restore(context); }
        void Redo(EditorContext& context) override { m_change == ExistenceChange::Created ? Restore(context) : Remove(context); }
        std::string GetName() const override { return m_name; }

        static bool SaveUnsaved(Level::LevelCollection& collection);

    private:
        struct RemovedCollection
        {
            std::string name;
            Core::Guid asset;
            Level::CollectionContent content = Level::CollectionContent::Loaded;
            bool isDirty = false;
            Serialization::JsonDocument document;
        };

        void Remove(EditorContext& context);
        void Restore(EditorContext& context);

        std::string m_name;
        size_t m_index;
        ExistenceChange m_change;
        RemovedCollection m_removed;
    };

    class CollectionRenameCommand : public UndoCommand
    {
    public:
        CollectionRenameCommand(size_t index, std::string before, std::string after) : m_index(index), m_before(std::move(before)), m_after(std::move(after)) {}

        void Undo(EditorContext& context) override { Apply(context, m_before); }
        void Redo(EditorContext& context) override { Apply(context, m_after); }
        std::string GetName() const override { return Text(EditorText::Rename); }

    private:
        void Apply(EditorContext& context, const std::string& name);

        size_t m_index;
        std::string m_before;
        std::string m_after;
    };
}
