#pragma once

#include "Core/Event.h"
#include "Core/Guid.h"
#include "RHI/Device.h"

#include <memory>
#include <unordered_map>
#include <vector>

namespace DeimosForge::Editor
{
    class TexturePreviews
    {
    public:
        explicit TexturePreviews(RHI::Device& device);
        ~TexturePreviews();

        RHI::Texture* Get(const Core::Guid& asset);
        void Clear();

    private:
        std::unique_ptr<RHI::Texture> Create(const Core::Guid& asset);

        RHI::Device& m_device;
        std::unordered_map<Core::Guid, std::unique_ptr<RHI::Texture>> m_textures;
        std::vector<std::unique_ptr<RHI::Texture>> m_retired;
        Core::EventHandle m_changedHandle = 0;
    };
}
