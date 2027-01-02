#include "Rendering/RenderFeature.h"

namespace DeimosForge::Rendering
{
    RenderFeature::Factories& RenderFeature::GetFactories()
    {
        static Factories* factories = new Factories();
        return *factories;
    }
}
