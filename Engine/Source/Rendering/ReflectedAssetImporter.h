#pragma once

#include "Assets/AssetImporter.h"
#include "Serialization/ObjectSerializer.h"

#include <memory>

namespace BrightBox3D::Rendering
{
    template <typename T>
    class ReflectedAssetImporter : public Assets::JsonAssetImporter
    {
    protected:
        Core::Result<std::shared_ptr<Assets::Asset>> CreateAsset(Serialization::JsonDocument&& document) override
        {
            auto asset = std::make_shared<T>();
            Serialization::DeserializeProperties(*asset, document);
            return std::shared_ptr<Assets::Asset>(std::move(asset));
        }
    };
}
