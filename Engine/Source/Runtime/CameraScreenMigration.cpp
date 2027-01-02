#include "Runtime/CameraScreenMigration.h"

#include "Assets/AssetDatabase.h"
#include "Core/EngineText.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Core/StringUtils.h"
#include "Level/LevelFileSchema.h"
#include "Runtime/GameSources.h"
#include "Runtime/Project.h"
#include "Serialization/Json.h"
#include "Serialization/ObjectSerializer.h"

#include <algorithm>
#include <regex>
#include <string>
#include <utility>
#include <vector>

namespace DeimosForge::Runtime
{
    namespace
    {
        using Serialization::JsonAllocator;
        using Serialization::JsonDocument;
        using Serialization::JsonValue;
        namespace Schema = Level::LevelFileSchema;

        constexpr const char* ActiveScreen = "m_activeScreen";
        constexpr const char* CameraProperty = "m_nearPlane";
        constexpr const char* ScreenProperty = "m_screen";
        constexpr const char* ScreenComponent = "CameraScreen";
        constexpr Core::Guid ScreenComponentId{ 0x43616d6572615363, 0x7265656e00000001 };
        constexpr Assets::AssetType ObjectAssets[] = { Assets::AssetType::LevelCollection, Assets::AssetType::LevelObjectVariant, Assets::AssetType::LevelObjectTemplate };

        enum class EmptyScreens
        {
            Drop,
            Keep
        };

        bool IsScreenOverride(const JsonValue& value)
        {
            return Serialization::GetString(value, Schema::Property) == ActiveScreen && !value.HasMember(Schema::Component);
        }

        bool HasScreenOverride(const JsonValue& value)
        {
            if (value.IsArray())
            {
                return std::any_of(value.Begin(), value.End(), HasScreenOverride);
            }
            return value.IsObject() && (IsScreenOverride(value) || std::any_of(value.MemberBegin(), value.MemberEnd(), [](const auto& member) { return HasScreenOverride(member.value); }));
        }

        JsonValue MakeScreenComponent(JsonValue screen, JsonAllocator& allocator)
        {
            JsonValue properties(rapidjson::kObjectType);
            Serialization::SetMember(properties, ScreenProperty, std::move(screen), allocator);
            JsonValue component(rapidjson::kObjectType);
            Serialization::SetMember(component, Schema::Id, Serialization::MakeString(ScreenComponentId.ToString(), allocator), allocator);
            Serialization::SetMember(component, Serialization::TypeKey, Serialization::MakeString(ScreenComponent, allocator), allocator);
            Serialization::SetMember(component, Schema::Enabled, JsonValue(true), allocator);
            Serialization::SetMember(component, Schema::Properties, std::move(properties), allocator);
            return component;
        }

        bool MoveScreenToComponent(JsonValue& node, EmptyScreens emptyScreens, JsonAllocator& allocator)
        {
            const JsonValue* saved = Serialization::FindMember(node, Schema::Properties);
            if (!saved || !saved->IsObject() || !saved->HasMember(ActiveScreen) || !saved->HasMember(CameraProperty))
            {
                return false;
            }
            JsonValue& properties = node[Schema::Properties];
            JsonValue screen(std::move(properties[ActiveScreen]));
            properties.EraseMember(ActiveScreen);
            if (screen.IsString() || emptyScreens == EmptyScreens::Keep)
            {
                if (!node.HasMember(Schema::Components))
                {
                    Serialization::SetMember(node, Schema::Components, JsonValue(rapidjson::kArrayType), allocator);
                }
                node[Schema::Components].PushBack(MakeScreenComponent(std::move(screen), allocator), allocator);
            }
            return true;
        }

        bool MoveScreens(JsonValue& value, EmptyScreens emptyScreens, JsonAllocator& allocator)
        {
            bool hasMoved = false;
            if (value.IsArray())
            {
                for (JsonValue& entry : value.GetArray())
                {
                    hasMoved |= MoveScreens(entry, emptyScreens, allocator);
                }
                return hasMoved;
            }
            if (!value.IsObject())
            {
                return false;
            }
            if (IsScreenOverride(value))
            {
                Serialization::SetMember(value, Schema::Component, Serialization::MakeString(ScreenComponentId.ToString(), allocator), allocator);
                Serialization::SetMember(value, Schema::Property, Serialization::MakeString(ScreenProperty, allocator), allocator);
                return true;
            }
            hasMoved = MoveScreenToComponent(value, emptyScreens, allocator);
            for (auto member = value.MemberBegin(); member != value.MemberEnd(); ++member)
            {
                hasMoved |= MoveScreens(member->value, emptyScreens, allocator);
            }
            return hasMoved;
        }

        void WarnAboutScripts(const Project& project)
        {
            static const std::regex Removed("\\b[GS]etActiveScreen\\b");
            for (const std::filesystem::path& path : GameSources::FindSources(project.GetScriptsDirectory()))
            {
                std::vector<std::string> lines = Core::Split(Core::FileSystem::ReadText(path).value_or(""), '\n');
                for (size_t line = 0; line < lines.size(); ++line)
                {
                    if (std::smatch match; std::regex_search(lines[line], match, Removed))
                    {
                        Core::Log::Warning(Core::Text(Core::EngineText::ActiveScreenRemoved, path.generic_string(), line + 1, match.str(), ScreenComponent));
                    }
                }
            }
        }
    }

    Core::Result<void> MoveCameraScreens(Project& project)
    {
        Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
        std::vector<std::pair<Assets::AssetRecord, JsonDocument>> assets;
        EmptyScreens emptyScreens = EmptyScreens::Drop;
        for (Assets::AssetType type : ObjectAssets)
        {
            for (const Assets::AssetRecord& record : database.GetRecords(type))
            {
                JsonDocument document;
                if (!Serialization::LoadJsonFile(database.GetAbsolutePath(record), document))
                {
                    continue;
                }
                if (HasScreenOverride(document))
                {
                    emptyScreens = EmptyScreens::Keep;
                }
                assets.emplace_back(record, std::move(document));
            }
        }
        for (auto& [record, document] : assets)
        {
            if (MoveScreens(document, emptyScreens, document.GetAllocator()) && !database.SaveJsonAsset(record.guid, document))
            {
                return Core::Error(Core::EngineText::FileUpgradeFailed, record.path);
            }
        }
        WarnAboutScripts(project);
        return {};
    }
}
