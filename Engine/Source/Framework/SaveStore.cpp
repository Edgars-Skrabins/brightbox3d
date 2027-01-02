#include "Framework/SaveStore.h"

#include "Core/EngineText.h"
#include "Core/Log.h"
#include "Framework/GameData.h"
#include "Framework/SaveFileSchema.h"
#include "Level/Level.h"
#include "Reflection/TypeRegistry.h"
#include "Serialization/ObjectSerializer.h"

#include <algorithm>
#include <chrono>
#include <memory>
#include <system_error>
#include <tuple>
#include <unordered_map>

namespace DeimosForge::Framework
{
    namespace
    {
        constexpr size_t MaxSlotLength = 64;

        using SavedProperties = std::unordered_map<const Reflection::TypeInfo*, const Serialization::JsonValue*>;

        bool IsSlotCharacter(char character)
        {
            return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') || (character >= '0' && character <= '9') || character == ' ' || character == '-' || character == '_';
        }

        bool IsValidSlot(const std::string& slot)
        {
            return !slot.empty() && slot.size() <= MaxSlotLength && std::ranges::all_of(slot, IsSlotCharacter);
        }

        std::vector<GameData*> FindGameData(const Level::Level& level)
        {
            std::vector<GameData*> found;
            for (const auto& object : level.GetEngineObjects())
            {
                GameData* data = Reflection::Cast<GameData>(object.get());
                if (data && !data->IsPendingDestroy())
                {
                    found.push_back(data);
                }
            }
            return found;
        }

        Core::Result<void> ReadSave(const std::filesystem::path& path, Serialization::JsonDocument& document)
        {
            if (Core::Result<void> loaded = Serialization::LoadJsonFile(path, document); !loaded)
            {
                return loaded;
            }
            const Serialization::JsonValue* version = Serialization::FindMember(document, SaveFileSchema::Version);
            const Serialization::JsonValue* savedAt = Serialization::FindMember(document, SaveFileSchema::SavedAt);
            const Serialization::JsonValue* data = Serialization::FindMember(document, SaveFileSchema::Data);
            bool isValid = version && version->IsInt() && version->GetInt() == SaveFileSchema::CurrentVersion && savedAt && savedAt->IsInt64() && data && data->IsArray();
            isValid = isValid && std::ranges::all_of(data->GetArray(), [](const Serialization::JsonValue& entry)
            {
                const Serialization::JsonValue* type = Serialization::FindMember(entry, Serialization::TypeKey);
                const Serialization::JsonValue* properties = Serialization::FindMember(entry, SaveFileSchema::Properties);
                return type && type->IsString() && properties && properties->IsObject();
            });
            return isValid ? Core::Result<void>() : Core::Error(Core::EngineText::SaveDamaged);
        }

        SavedProperties FindSavedProperties(const Serialization::JsonDocument& document)
        {
            SavedProperties saved;
            for (const Serialization::JsonValue& entry : Serialization::FindMember(document, SaveFileSchema::Data)->GetArray())
            {
                std::string typeName = Serialization::GetString(entry, Serialization::TypeKey);
                const Reflection::TypeInfo* type = Reflection::TypeRegistry::Find(typeName);
                if (!type || !type->IsA(GameData::StaticType()) || type->IsAbstract())
                {
                    Core::Log::Warning(Core::Text(Core::EngineText::SaveTypeMissing, typeName));
                    continue;
                }
                saved[type] = Serialization::FindMember(entry, SaveFileSchema::Properties);
            }
            return saved;
        }

        void ResetProperties(GameData& data)
        {
            std::unique_ptr<Reflection::EngineObject> defaults(data.GetType().CreateInstance());
            if (defaults)
            {
                Serialization::CopyProperties(*defaults, data);
            }
        }
    }

    std::filesystem::path SaveStore::GetPath(const std::string& slot) const
    {
        return m_directory / (slot + SaveFileSchema::Extension);
    }

    Core::Result<void> SaveStore::Save(const std::string& slot, const Level::Level& level) const
    {
        if (!IsValidSlot(slot))
        {
            return Core::Error(Core::EngineText::SaveSlotInvalid, slot, MaxSlotLength);
        }
        Serialization::JsonDocument document;
        document.SetObject();
        Serialization::JsonAllocator& allocator = document.GetAllocator();
        Serialization::JsonValue list(rapidjson::kArrayType);
        for (const GameData* data : FindGameData(level))
        {
            Serialization::JsonValue properties;
            Serialization::SerializeProperties(*data, properties, allocator);
            Serialization::JsonValue entry(rapidjson::kObjectType);
            Serialization::SetMember(entry, Serialization::TypeKey, Serialization::MakeString(data->GetType().GetName(), allocator), allocator);
            Serialization::SetMember(entry, SaveFileSchema::Properties, std::move(properties), allocator);
            list.PushBack(entry, allocator);
        }
        int64_t now = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
        Serialization::SetMember(document, SaveFileSchema::Version, Serialization::JsonValue(SaveFileSchema::CurrentVersion), allocator);
        Serialization::SetMember(document, SaveFileSchema::SavedAt, Serialization::JsonValue(now), allocator);
        Serialization::SetMember(document, SaveFileSchema::Data, std::move(list), allocator);
        if (!Serialization::SaveJsonFile(GetPath(slot), document))
        {
            return Core::Error(Core::EngineText::SaveWriteFailed, slot);
        }
        return {};
    }

    Core::Result<void> SaveStore::Load(const std::string& slot, Level::Level& level) const
    {
        if (!IsValidSlot(slot))
        {
            return Core::Error(Core::EngineText::SaveSlotInvalid, slot, MaxSlotLength);
        }
        Serialization::JsonDocument document;
        if (Core::Result<void> read = ReadSave(GetPath(slot), document); !read)
        {
            return Core::Error(Core::EngineText::SaveReadFailed, slot, read.GetError().GetText());
        }
        SavedProperties saved = FindSavedProperties(document);
        for (const auto& [type, properties] : saved)
        {
            GameData::GetOrCreate(level, *type);
        }
        for (GameData* data : FindGameData(level))
        {
            ResetProperties(*data);
            if (auto entry = saved.find(&data->GetType()); entry != saved.end())
            {
                Serialization::DeserializeProperties(*data, *entry->second);
            }
        }
        return {};
    }

    Core::Result<void> SaveStore::Delete(const std::string& slot) const
    {
        if (!IsValidSlot(slot))
        {
            return Core::Error(Core::EngineText::SaveSlotInvalid, slot, MaxSlotLength);
        }
        std::error_code error;
        if (!std::filesystem::remove(GetPath(slot), error))
        {
            return Core::Error(Core::EngineText::SaveDeleteFailed, slot, (error ? error : std::make_error_code(std::errc::no_such_file_or_directory)).message());
        }
        return {};
    }

    std::vector<SaveInfo> SaveStore::GetSaves() const
    {
        std::vector<SaveInfo> saves;
        std::error_code error;
        for (std::filesystem::directory_iterator it(m_directory, error), end; !error && it != end; it.increment(error))
        {
            std::string slot = it->path().stem().string();
            Serialization::JsonDocument document;
            if (it->path().extension() == SaveFileSchema::Extension && IsValidSlot(slot) && ReadSave(it->path(), document))
            {
                saves.push_back({ slot, Serialization::FindMember(document, SaveFileSchema::SavedAt)->GetInt64() });
            }
        }
        std::ranges::sort(saves, [](const SaveInfo& a, const SaveInfo& b) { return std::tie(b.savedAt, a.slot) < std::tie(a.savedAt, b.slot); });
        return saves;
    }
}
