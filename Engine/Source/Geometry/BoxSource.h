#pragma once

#include "Math/Geometry.h"

#include <cstdint>
#include <vector>

namespace BrightBox3D::Geometry
{
    class BoxSource
    {
    public:
        virtual ~BoxSource() = default;

        virtual std::vector<Math::Bounds> BuildBoxes() const = 0;
        virtual uint64_t GetBoxRevision() const = 0;
    };
}
