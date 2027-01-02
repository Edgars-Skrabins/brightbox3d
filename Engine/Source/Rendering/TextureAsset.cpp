#include "Rendering/TextureAsset.h"

#include "Serialization/BinaryStream.h"

#include <algorithm>

namespace DeimosForge::Rendering
{
    namespace
    {
        constexpr uint32_t TextureFormatVersion = 1;

        bool HasAllPixels(const TextureMip& mip, uint32_t bytesPerPixel)
        {
            uint64_t rowSize = static_cast<uint64_t>(mip.width) * bytesPerPixel;
            uint64_t size = mip.pixels.size();
            return rowSize > 0 && mip.height > 0 && size % rowSize == 0 && size / rowSize == mip.height;
        }

        bool Follows(const TextureMip& mip, const TextureMip& larger)
        {
            return (larger.width > 1 || larger.height > 1) && mip.width == std::max(larger.width / 2, 1u) && mip.height == std::max(larger.height / 2, 1u);
        }

        bool AreMipsValid(const std::vector<TextureMip>& mips, TexturePixelFormat format)
        {
            uint32_t bytesPerPixel = RHI::FormatBytesPerPixel(ToRHIFormat(format));
            for (size_t i = 0; i < mips.size(); ++i)
            {
                if (!HasAllPixels(mips[i], bytesPerPixel) || (i > 0 && !Follows(mips[i], mips[i - 1])))
                {
                    return false;
                }
            }
            return true;
        }
    }

    RHI::Format ToRHIFormat(TexturePixelFormat format)
    {
        switch (format)
        {
        case TexturePixelFormat::RGBA8Srgb:
            return RHI::Format::RGBA8Srgb;
        case TexturePixelFormat::RGBA32Float:
            return RHI::Format::RGBA32Float;
        default:
            return RHI::Format::RGBA8Unorm;
        }
    }

    std::vector<uint8_t> TextureAsset::Serialize() const
    {
        Serialization::BinaryWriter writer;
        writer.Write(TextureFormatVersion);
        writer.Write(static_cast<uint32_t>(m_format));
        writer.Write(static_cast<uint32_t>(m_filter));
        writer.Write(static_cast<uint32_t>(m_wrap));
        writer.Write(static_cast<uint32_t>(m_isNormalMap ? 1 : 0));
        writer.WriteVarUInt(m_mips.size());
        for (const TextureMip& mip : m_mips)
        {
            writer.Write(mip.width);
            writer.Write(mip.height);
            writer.WriteVector(mip.pixels);
        }
        return std::move(writer.GetBuffer());
    }

    bool TextureAsset::Deserialize(const uint8_t* data, size_t size)
    {
        Serialization::BinaryReader reader(data, size);
        uint32_t version = 0;
        uint32_t format = 0;
        uint32_t filter = 0;
        uint32_t wrap = 0;
        uint32_t normal = 0;
        if (!reader.Read(version) || version != TextureFormatVersion)
        {
            return false;
        }
        reader.Read(format);
        reader.Read(filter);
        reader.Read(wrap);
        reader.Read(normal);
        if (reader.Failed() || format > static_cast<uint32_t>(TexturePixelFormat::RGBA32Float) || filter > static_cast<uint32_t>(TextureFilterMode::Anisotropic) || wrap > static_cast<uint32_t>(TextureWrapMode::Mirror))
        {
            return false;
        }
        m_format = static_cast<TexturePixelFormat>(format);
        m_filter = static_cast<TextureFilterMode>(filter);
        m_wrap = static_cast<TextureWrapMode>(wrap);
        m_isNormalMap = normal != 0;
        reader.ReadList(m_mips, [&](TextureMip& mip)
        {
            reader.Read(mip.width);
            reader.Read(mip.height);
            reader.ReadVector(mip.pixels);
        });
        return !reader.Failed() && AreMipsValid(m_mips, m_format);
    }
}
