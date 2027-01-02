#include "Runtime/PackageSchema.h"

#include "Core/EngineText.h"
#include "Core/Version.h"

#include <algorithm>
#include <string_view>

namespace DeimosForge::Runtime::PackageSchema
{
    namespace
    {
        constexpr std::string_view Letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
        constexpr std::string_view OtherNameCharacters = "0123456789_";

        bool IsLetter(char c)
        {
            return Letters.find(c) != std::string_view::npos;
        }
    }

    bool IsValidName(const std::string& name)
    {
        return !name.empty() && IsLetter(name.front()) && std::ranges::all_of(name, [](char c) { return IsLetter(c) || OtherNameCharacters.find(c) != std::string_view::npos; });
    }

    bool IsValidAddress(const std::string& text)
    {
        return !text.empty() && text.front() != '-';
    }

    Core::Result<std::string> ReadName(const std::string& name)
    {
        if (!IsValidName(name))
        {
            return Core::Error(Core::EngineText::PackageNameInvalid, name);
        }
        return name;
    }

    Core::Result<std::string> ReadVersion(const Serialization::JsonValue& object, const std::string& owner)
    {
        std::string version = Serialization::GetString(object, Version);
        if (Serialization::FindMember(object, Version) && !Core::Version::Parse(version))
        {
            return Core::Error(Core::EngineText::PackageFieldInvalid, Version, owner);
        }
        return version;
    }

    Core::Result<std::vector<const Serialization::JsonValue*>> ReadList(const Serialization::JsonValue& object, const char* key)
    {
        std::vector<const Serialization::JsonValue*> entries;
        const Serialization::JsonValue* list = Serialization::FindMember(object, key);
        if (!list)
        {
            return entries;
        }
        if (!list->IsArray() || !std::ranges::all_of(list->GetArray(), [](const Serialization::JsonValue& entry) { return entry.IsObject(); }))
        {
            return Core::Error(Core::EngineText::PackageListInvalid, key);
        }
        for (const Serialization::JsonValue& entry : list->GetArray())
        {
            entries.push_back(&entry);
        }
        return entries;
    }
}
