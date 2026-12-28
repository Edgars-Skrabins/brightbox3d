#pragma once

#include <cstddef>
#include <functional>
#include <string>

namespace BrightBox3D::Level
{
    class LevelObject;
    class LevelObjectComponent;
}

namespace BrightBox3D::Editor
{
    class EditorApplication;
    struct PropertyDrawOptions;

    enum class ComponentEditing
    {
        Structure,
        ValuesOnly
    };

    class ComponentInspector
    {
    public:
        explicit ComponentInspector(EditorApplication& application);

        bool Draw(Level::LevelObject& object, Level::LevelObjectComponent& component, size_t index, size_t count, ComponentEditing editing);
        bool DrawAddComponent(Level::LevelObject& object);
        void AddOverrideHandlers(PropertyDrawOptions& options, Level::LevelObject& object, Level::LevelObjectComponent* component);
        void RunRequestedApply();

    private:
        bool DrawContextMenu(Level::LevelObject& object, Level::LevelObjectComponent& component, size_t index, size_t count, ComponentEditing editing, bool& removed);
        bool DrawEnabledToggle(Level::LevelObjectComponent& component);
        bool DrawProperties(Level::LevelObject& object, Level::LevelObjectComponent& component);

        EditorApplication& m_application;
        std::string m_filter;
        std::function<void()> m_requestedApply;
    };
}
