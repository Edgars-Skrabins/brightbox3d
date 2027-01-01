#pragma once

#include "Core/Guid.h"
#include "Level/Level.h"
#include "Level/LevelObjectLinking.h"
#include "Level/LevelSerializationOptions.h"
#include "Serialization/Json.h"

#include <memory>

namespace DeimosForge::Assets
{
    class Asset;
}

namespace DeimosForge::Level
{
    class Level;
    class LevelCollection;
    class LevelObject;
}

namespace DeimosForge::Level::LevelReader
{
    struct ReadContext
    {
        Core::Guid derivedRoot;
        Core::Guid asset;
        bool freshIds = false;
        LevelObjectLinking::SourceIndex* bySource = nullptr;
    };

    LevelObject* ReadNode(Level& level, LevelCollection* collection, LevelObject* parent, const Serialization::JsonValue& node, ReadContext& context, bool isAssetRoot);
    Core::Result<const Serialization::JsonValue*> FindAssetRoot(const Core::Guid& asset, std::shared_ptr<Assets::Asset>& holder, TemplateAccess templates);
    Core::Result<LevelObject*> InstantiateAsset(Level& level, const Core::Guid& asset, LevelCollection* collection, LevelObject* parent, const Core::Guid& instanceId, Initialization initialization, TemplateAccess templates);
    void TagForEditing(LevelObject& node);
}
