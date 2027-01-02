#pragma once

#include "Core/FactoryList.h"
#include "Rendering/RenderPass.h"
#include "Sprites/SpriteItem.h"

#include <vector>

namespace DeimosForge::Level
{
    class Level;
}

namespace DeimosForge::Sprites
{
    class SpriteSource
    {
    public:
        using Factories = Core::FactoryList<SpriteSource, const Rendering::RenderPassResources&>;

        static Factories& GetFactories();

        virtual ~SpriteSource() = default;

        virtual void Collect(const Level::Level& level, const Rendering::RenderView& view, const Math::Frustum& frustum, std::vector<SpriteItem>& items) = 0;
    };
}
