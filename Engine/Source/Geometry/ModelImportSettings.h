#pragma once

#include "Reflection/EngineObject.h"

namespace DeimosForge::Geometry
{
    DeimosClass()
    struct ModelImportSettings : public Reflection::EngineObject
    {
        DeimosBody()
    public:
        DeimosProperty(.edit = Edit::Anywhere)
        float scale = 1.0f;

        DeimosProperty(.edit = Edit::Anywhere)
        bool generateNormals = false;
    };
}
