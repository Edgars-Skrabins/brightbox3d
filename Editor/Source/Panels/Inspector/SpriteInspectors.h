#pragma once

#include "Panels/Inspector/ReflectedAssetInspector.h"

namespace BrightBox3D::Editor
{
    class EditorApplication;

    namespace SpriteInspectors
    {
        void DrawSheet(EditorApplication& application, ReflectedAssetInspector& inspector, const Core::Guid& guid);
        void DrawAnimation(EditorApplication& application, ReflectedAssetInspector& inspector, const Core::Guid& guid);
        void DrawTileSet(EditorApplication& application, ReflectedAssetInspector& inspector, const Core::Guid& guid);
    }
}
