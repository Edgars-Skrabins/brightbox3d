#pragma once

#include "Reflection/EngineObject.h"

namespace DeimosForge::Geometry
{
    BrightClass()
    struct ModelImportSettings : public Reflection::EngineObject
    {
        BrightBody()
    public:
        BrightProperty(.edit = Edit::Anywhere)
        float scale = 1.0f;

        BrightProperty(.edit = Edit::Anywhere)
        bool generateNormals = false;
    };
}
