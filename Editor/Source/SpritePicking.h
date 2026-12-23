#pragma once

#include "Picking.h"

namespace BrightBox3D::Editor
{
    PickResult PickSprite(const Level::Level& level, const Math::Ray& ray);
}
