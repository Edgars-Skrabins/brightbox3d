#pragma once

#include "Picking.h"

namespace DeimosForge::Editor
{
    PickResult PickSprite(const Level::Level& level, const Math::Ray& ray);
}
