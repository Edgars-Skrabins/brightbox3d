#pragma once

#include "Core/Guid.h"
#include "RHI/Device.h"
#include "UI/FontData.h"

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace DeimosForge::UI
{
    struct TextLine
    {
        std::string text;
        float width = 0.0f;
    };

    class Font
    {
    public:
        explicit Font(FontData data) : m_data(std::move(data)) {}

        const FontData& GetData() const { return m_data; }
        RHI::Texture* GetTexture(RHI::Device& device);
        bool HasTexture() const { return m_texture != nullptr; }
        void ReleaseTexture() { m_texture.reset(); }
        float MeasureWidth(const std::string& text, float size) const;
        std::vector<TextLine> LayoutLines(const std::string& text, float size, float maxWidth) const;
        float LineHeight(float size) const { return m_data.lineHeight * size; }


    private:
        FontData m_data;
        std::unique_ptr<RHI::Texture> m_texture;
    };

    class FontLibrary
    {
    public:
        static FontLibrary& Get();

        Font* GetDefault();
        Font* Get(const std::string& family);
        void ReleaseTextures();

    private:
        struct Source
        {
            Core::Guid asset;
            uint64_t contentVersion = 0;

            bool operator==(const Source&) const = default;
        };

        struct Entry
        {
            Source source;
            std::unique_ptr<Font> font;
        };

        static Source FindSource(const std::string& family);
        void RemoveOutdated();

        std::unique_ptr<Font> m_default;
        bool m_defaultFailed = false;
        std::unordered_map<std::string, Entry> m_fonts;
        uint64_t m_assetRevision = 0;
    };
}
