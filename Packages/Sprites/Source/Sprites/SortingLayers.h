#pragma once

#include "Runtime/ProjectProfile.h"

#include <cstdint>
#include <vector>

namespace DeimosForge::Rendering
{
    using Runtime::SortingLayer;

    class SortingLayers
    {
    public:
        static constexpr int32_t DefaultId = 0;

        static SortingLayers& Get();

        const std::vector<SortingLayer>& GetLayers() const { return m_layers; }
        void SetLayers(std::vector<SortingLayer> layers);
        size_t GetOrder(int32_t id) const;
        const SortingLayer* Find(int32_t id) const;
        int32_t GetUnusedId() const;

    private:
        SortingLayers();

        std::vector<SortingLayer> m_layers;
    };
}
