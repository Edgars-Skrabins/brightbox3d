#include "Sprites/SpriteSource.h"

namespace DeimosForge::Sprites
{
    SpriteSource::Factories& SpriteSource::GetFactories()
    {
        static Factories* factories = new Factories();
        return *factories;
    }
}
