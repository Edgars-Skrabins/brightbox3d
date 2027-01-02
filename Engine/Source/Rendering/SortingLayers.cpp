#include "Rendering/SortingLayers.h"

#include "Core/EngineText.h"

#include <algorithm>

namespace DeimosForge::Rendering
{
    SortingLayers& SortingLayers::Get()
    {
        static SortingLayers* layers = new SortingLayers();
        return *layers;
    }

    SortingLayers::SortingLayers()
    {
        SetLayers({});
    }

    void SortingLayers::SetLayers(std::vector<SortingLayer> layers)
    {
        m_layers = std::move(layers);
        if (!Find(DefaultId))
        {
            m_layers.insert(m_layers.begin(), { DefaultId, Core::Text(Core::EngineText::DefaultSortingLayer) });
        }
    }

    const SortingLayer* SortingLayers::Find(int32_t id) const
    {
        auto it = std::ranges::find(m_layers, id, &SortingLayer::id);
        return it == m_layers.end() ? nullptr : &*it;
    }

    size_t SortingLayers::GetOrder(int32_t id) const
    {
        const SortingLayer* layer = Find(id);
        return static_cast<size_t>((layer ? layer : Find(DefaultId)) - m_layers.data());
    }

    int32_t SortingLayers::GetUnusedId() const
    {
        return std::ranges::max(m_layers, {}, &SortingLayer::id).id + 1;
    }

    namespace
    {
        struct Registration
        {
            Registration()
            {
                Runtime::ProjectProfile::OnApplied().Subscribe([](Runtime::ProjectKind, const std::vector<SortingLayer>& layers) { SortingLayers::Get().SetLayers(layers); });
            }
        };

        Registration s_registration;
    }
}
