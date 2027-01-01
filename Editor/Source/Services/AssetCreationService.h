#pragma once

#include "Core/Guid.h"
#include "Level/Level.h"

#include <string>

namespace DeimosForge::Editor
{
    class EditorContext;

    class AssetCreationService
    {
    public:
        explicit AssetCreationService(EditorContext& context) : m_context(context) {}

        Core::Guid CreateVariantAsset(Level::LevelObject& object, const std::string& folder);
        Core::Guid CreateTemplateAsset(Level::LevelObject* object, const std::string& folder);
        Core::Guid CreateVariantFromTemplate(const Core::Guid& templateAsset);
        Core::Guid CreateSpriteSheet(const Core::Guid& texture);

    private:
        EditorContext& m_context;
    };
}
