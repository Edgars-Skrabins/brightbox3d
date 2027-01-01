#pragma once

#include "Math/Geometry.h"

namespace DeimosForge::Editor
{
    class EditorApplication;
}

namespace DeimosForge::Editor::LevelViewDropTarget
{
    void Handle(EditorApplication& application, const Math::Ray& mouseRay);
}
