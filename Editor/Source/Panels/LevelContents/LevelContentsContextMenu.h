#pragma once

namespace DeimosForge::Level
{
    class LevelCollection;
    class LevelObject;
}

namespace DeimosForge::Editor
{
    class EditorApplication;
}

namespace DeimosForge::Editor::LevelContentsContextMenu
{
    void DrawCreateMenu(EditorApplication& application, Level::LevelObject* parent);
    void DrawObjectMenu(EditorApplication& application, Level::LevelObject& object);
    void DrawCollectionMenu(EditorApplication& application, Level::LevelCollection& collection);
}
