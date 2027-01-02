#include "Rendering/SpriteSource.h"

namespace DeimosForge::Rendering
{
    SpriteSource::Factories& SpriteSource::GetFactories()
    {
        static Factories* factories = new Factories();
        return *factories;
    }
}
