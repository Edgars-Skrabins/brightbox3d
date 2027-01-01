#pragma once

#include "Assets/Asset.h"
#include "Serialization/Json.h"

namespace DeimosForge::Assets
{
    DeimosClass()
    class JsonAsset : public Asset
    {
        DeimosBody()
    public:
        Serialization::JsonDocument& GetDocument() { return m_document; }
        const Serialization::JsonDocument& GetDocument() const { return m_document; }

    private:
        Serialization::JsonDocument m_document;
    };
}
