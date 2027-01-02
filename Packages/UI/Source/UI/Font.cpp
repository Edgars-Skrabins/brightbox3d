#include "UI/Font.h"

#include "Assets/AssetDatabase.h"
#include "Core/EngineInfo.h"
#include "Core/EngineLayout.h"
#include "Core/EngineText.h"
#include "Core/FileSystem.h"
#include "Core/Hash.h"
#include "Core/Log.h"
#include "Core/StringUtils.h"
#include "Core/Utf8.h"
#include "UI/UIAssets.h"

namespace DeimosForge::UI
{
    namespace
    {
        constexpr const char* PackageName = "UI";
        constexpr const char* DefaultFontCachePrefix = "DefaultFont_";
        constexpr const char* FontCacheExtension = ".bin";
    }

    RHI::Texture* Font::GetTexture(RHI::Device& device)
    {
        if (!m_texture && m_data.atlasWidth > 0)
        {
            RHI::TextureDesc desc;
            desc.width = m_data.atlasWidth;
            desc.height = m_data.atlasHeight;
            desc.format = RHI::Format::RGBA8Unorm;
            desc.debugName = "FontAtlas";
            m_texture = device.CreateTexture(desc);
            device.UpdateTexture(m_texture.get(), 0, 0, m_data.pixels.data(), m_data.atlasWidth * 4);
        }
        return m_texture.get();
    }

    float Font::MeasureWidth(const std::string& text, float size) const
    {
        float width = 0.0f;
        float lineWidth = 0.0f;
        uint32_t previous = 0;
        for (uint32_t codepoint : Core::Utf8::Decode(text))
        {
            if (codepoint == '\n')
            {
                width = std::max(width, lineWidth);
                lineWidth = 0.0f;
                previous = 0;
                continue;
            }
            const FontGlyph* glyph = m_data.FindGlyph(codepoint);
            if (!glyph)
            {
                glyph = m_data.FindGlyph('?');
            }
            if (glyph)
            {
                lineWidth += (glyph->advance + (previous ? m_data.GetKerning(previous, codepoint) : 0.0f)) * size;
            }
            previous = codepoint;
        }
        return std::max(width, lineWidth);
    }

    std::vector<TextLine> Font::LayoutLines(const std::string& text, float size, float maxWidth) const
    {
        std::vector<TextLine> lines;
        for (const std::string& paragraph : Core::Split(text, '\n'))
        {
            if (maxWidth <= 0.0f || MeasureWidth(paragraph, size) <= maxWidth)
            {
                lines.push_back({ paragraph, MeasureWidth(paragraph, size) });
                continue;
            }
            std::string current;
            for (const std::string& word : Core::Split(paragraph, ' '))
            {
                std::string candidate = current.empty() ? word : current + " " + word;
                if (!current.empty() && MeasureWidth(candidate, size) > maxWidth)
                {
                    lines.push_back({ current, MeasureWidth(current, size) });
                    current = word;
                }
                else
                {
                    current = candidate;
                }
            }
            lines.push_back({ current, MeasureWidth(current, size) });
        }
        return lines;
    }

    FontLibrary& FontLibrary::Get()
    {
        static FontLibrary* library = new FontLibrary();
        return *library;
    }

    Font* FontLibrary::GetDefault()
    {
        if (m_default || m_defaultFailed)
        {
            return m_default.get();
        }
        std::filesystem::path source = Core::FileSystem::PackageContentDirectory(PackageName) / Core::EngineLayout::FontsFolder / Core::EngineLayout::DefaultFontFileName;
        auto bytes = Core::FileSystem::ReadBinary(source);
        if (!bytes)
        {
            Core::Log::Error(Core::Text(Core::EngineText::DefaultFontMissing, source.generic_string()));
            m_defaultFailed = true;
            return nullptr;
        }
        uint64_t hash = Core::HashBytes(bytes->data(), bytes->size());
        std::filesystem::path cache = std::filesystem::temp_directory_path() / Core::EngineName / (DefaultFontCachePrefix + std::to_string(hash) + FontCacheExtension);
        FontData data;
        bool loaded = false;
        if (auto cached = Core::FileSystem::ReadBinary(cache))
        {
            loaded = data.Deserialize(cached->data(), cached->size());
        }
        if (!loaded)
        {
            Core::Result<FontData> generated = GenerateFontData(source);
            if (!generated)
            {
                Core::Log::Error(Core::Text(Core::EngineText::DefaultFontFailed, generated.GetError().GetText()));
                m_defaultFailed = true;
                return nullptr;
            }
            data = std::move(*generated);
            std::vector<uint8_t> serialized = data.Serialize();
            Core::FileSystem::WriteBinary(cache, serialized.data(), serialized.size());
        }
        m_default = std::make_unique<Font>(std::move(data));
        return m_default.get();
    }

    Font* FontLibrary::Get(const std::string& family)
    {
        if (family.empty())
        {
            return GetDefault();
        }
        RemoveOutdated();
        auto it = m_fonts.find(family);
        if (it != m_fonts.end())
        {
            return it->second.font ? it->second.font.get() : GetDefault();
        }
        Entry& entry = m_fonts[family];
        entry.source = FindSource(family);
        auto asset = Assets::AssetDatabase::Get().Load<FontAsset>(entry.source.asset);
        if (!asset)
        {
            if (Assets::IsAbsentAsset(asset.GetError()))
            {
                Core::Log::Warning(Core::Text(Core::EngineText::FontNotFound, family));
            }
            else
            {
                Core::Log::Error(asset.GetError().GetText());
            }
            return GetDefault();
        }
        FontData copy = asset->GetData();
        copy.BuildIndex();
        entry.font = std::make_unique<Font>(std::move(copy));
        return entry.font.get();
    }

    FontLibrary::Source FontLibrary::FindSource(const std::string& family)
    {
        const Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
        Core::Guid asset = database.ResolveReference(family);
        const Assets::AssetRecord* record = database.FindRecord(asset);
        return { asset, record ? record->contentVersion : 0 };
    }

    void FontLibrary::RemoveOutdated()
    {
        uint64_t revision = Assets::AssetDatabase::Get().GetRevision();
        if (m_assetRevision == revision)
        {
            return;
        }
        m_assetRevision = revision;
        std::erase_if(m_fonts, [](const auto& entry) { return entry.second.source != FindSource(entry.first); });
    }

    void FontLibrary::ReleaseTextures()
    {
        if (m_default)
        {
            m_default->ReleaseTexture();
        }
        for (auto& [family, entry] : m_fonts)
        {
            if (entry.font)
            {
                entry.font->ReleaseTexture();
            }
        }
    }
}
