#pragma once

#include "Math/Geometry.h"

namespace BrightBox3D::Editor
{
    class EditorApplication;
}

namespace BrightBox3D::Editor::LevelViewDropTarget
{
    void Handle(EditorApplication& application, const Math::Ray& mouseRay);
}
