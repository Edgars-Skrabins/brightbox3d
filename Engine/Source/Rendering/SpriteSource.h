#pragma once

#include "Core/FactoryList.h"
#include "Rendering/RenderPass.h"
#include "Rendering/SpriteItem.h"

#include <vector>

namespace DeimosForge::Level
{
    class Level;
}

namespace DeimosForge::Rendering
{
    class SpriteSource
    {
    public:
        using Factories = Core::FactoryList<SpriteSource, const RenderPassResources&>;

        static Factories& GetFactories();

        virtual ~SpriteSource() = default;

        virtual void Collect(const Level::Level& level, const RenderView& view, const Math::Frustum& frustum, std::vector<SpriteItem>& items) = 0;
    };
}
