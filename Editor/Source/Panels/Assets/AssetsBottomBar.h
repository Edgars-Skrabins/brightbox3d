#pragma once

namespace DeimosForge::Editor
{
    class EditorApplication;

    enum class SizeSlider
    {
        Hidden,
        Shown
    };
}

namespace DeimosForge::Editor::AssetsBottomBar
{
    float Height();
    void Draw(EditorApplication& application, SizeSlider slider);
}
