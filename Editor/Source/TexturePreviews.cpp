#include "TexturePreviews.h"

#include "Assets/AssetDatabase.h"
#include "Rendering/TextureAsset.h"

#include <algorithm>
#include <cstring>

namespace DeimosForge::Editor
{
    namespace
    {
        constexpr size_t MaxRetired = 16;
        constexpr uint32_t PreviewSize = 1024;
        constexpr uint32_t PixelBytes = 4;

        std::vector<uint8_t> Enlarge(const Rendering::TextureMip& mip, uint32_t factor)
        {
            uint32_t width = mip.width * factor;
            uint32_t height = mip.height * factor;
            std::vector<uint8_t> pixels(static_cast<size_t>(width) * height * PixelBytes);
            for (uint32_t y = 0; y < height; ++y)
            {
                for (uint32_t x = 0; x < width; ++x)
                {
                    size_t source = (static_cast<size_t>(y / factor) * mip.width + x / factor) * PixelBytes;
                    std::memcpy(&pixels[(static_cast<size_t>(y) * width + x) * PixelBytes], &mip.pixels[source], PixelBytes);
                }
            }
            return pixels;
        }
    }

    TexturePreviews::TexturePreviews(RHI::Device& device) : m_device(device)
    {
        m_changedHandle = Assets::AssetDatabase::Get().OnAssetChanged.Subscribe([this](const Core::Guid& guid)
        {
            auto it = m_textures.find(guid);
            if (it != m_textures.end())
            {
                m_retired.push_back(std::move(it->second));
                m_textures.erase(it);
            }
        });
    }

    TexturePreviews::~TexturePreviews()
    {
        Assets::AssetDatabase::Get().OnAssetChanged.Unsubscribe(m_changedHandle);
        Clear();
    }

    void TexturePreviews::Clear()
    {
        m_device.WaitIdle();
        m_textures.clear();
        m_retired.clear();
    }

    RHI::Texture* TexturePreviews::Get(const Core::Guid& asset)
    {
        if (m_retired.size() > MaxRetired)
        {
            m_device.WaitIdle();
            m_retired.clear();
        }
        auto [it, created] = m_textures.try_emplace(asset);
        if (created)
        {
            it->second = Create(asset);
        }
        return it->second.get();
    }

    std::unique_ptr<RHI::Texture> TexturePreviews::Create(const Core::Guid& asset)
    {
        auto texture = Assets::AssetDatabase::Get().Load<Rendering::TextureAsset>(asset);
        if (!texture)
        {
            Assets::ReportLoadFailure(texture.GetError());
            return nullptr;
        }
        if (texture->GetMips().empty() || texture->GetPixelFormat() == Rendering::TexturePixelFormat::RGBA32Float)
        {
            return nullptr;
        }
        const Rendering::TextureMip& mip = texture->GetMips().front();
        uint32_t factor = std::max(PreviewSize / std::max(mip.width, mip.height), 1u);
        RHI::TextureDesc desc;
        desc.width = mip.width * factor;
        desc.height = mip.height * factor;
        desc.format = RHI::Format::RGBA8Unorm;
        desc.debugName = "TexturePreview";
        std::unique_ptr<RHI::Texture> preview = m_device.CreateTexture(desc);
        m_device.UpdateTexture(preview.get(), 0, 0, Enlarge(mip, factor).data(), desc.width * PixelBytes);
        return preview;
    }
}
