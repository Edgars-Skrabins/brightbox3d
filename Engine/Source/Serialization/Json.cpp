#include "Serialization/Json.h"

#include "Core/EngineText.h"
#include "Core/FileSystem.h"

#include <rapidjson/error/en.h>
#include <rapidjson/prettywriter.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>

#include <algorithm>
#include <charconv>
#include <cstdlib>

namespace DeimosForge::Serialization
{
    namespace
    {
        bool IsWithinDepth(const JsonValue& value, int depth)
        {
            if (depth > MaximumJsonDepth)
            {
                return false;
            }
            if (value.IsArray())
            {
                return std::all_of(value.Begin(), value.End(), [depth](const JsonValue& element) { return IsWithinDepth(element, depth + 1); });
            }
            return !value.IsObject() || std::all_of(value.MemberBegin(), value.MemberEnd(), [depth](const auto& member) { return IsWithinDepth(member.value, depth + 1); });
        }
    }

    Core::Result<void> ParseJson(const std::string& text, JsonDocument& document)
    {
        document.Parse<rapidjson::kParseIterativeFlag | rapidjson::kParseCommentsFlag | rapidjson::kParseTrailingCommasFlag | rapidjson::kParseNanAndInfFlag>(text.c_str(), text.size());
        if (!document.HasParseError())
        {
            return {};
        }
        size_t offset = document.GetErrorOffset();
        int line = 1;
        for (size_t i = 0; i < offset && i < text.size(); ++i)
        {
            if (text[i] == '\n')
            {
                ++line;
            }
        }
        return Core::Error(Core::EngineText::JsonParseError, rapidjson::GetParseError_En(document.GetParseError()), line);
    }

    Core::Result<void> LoadJsonFile(const std::filesystem::path& path, JsonDocument& document)
    {
        auto text = Core::FileSystem::ReadText(path);
        if (!text)
        {
            return Core::Error(Core::EngineText::CannotReadFile);
        }
        if (Core::Result<void> parsed = ParseJson(*text, document); !parsed)
        {
            return parsed;
        }
        return CheckJsonDepth(document);
    }

    std::string WriteJson(const JsonValue& value, JsonFormat format)
    {
        rapidjson::StringBuffer buffer;
        if (format == JsonFormat::Pretty)
        {
            rapidjson::PrettyWriter<rapidjson::StringBuffer, rapidjson::UTF8<>, rapidjson::UTF8<>, rapidjson::CrtAllocator, rapidjson::kWriteNanAndInfFlag> writer(buffer);
            writer.SetIndent(' ', 4);
            writer.SetFormatOptions(rapidjson::kFormatSingleLineArray);
            value.Accept(writer);
        }
        else
        {
            rapidjson::Writer<rapidjson::StringBuffer, rapidjson::UTF8<>, rapidjson::UTF8<>, rapidjson::CrtAllocator, rapidjson::kWriteNanAndInfFlag> writer(buffer);
            value.Accept(writer);
        }
        std::string text(buffer.GetString(), buffer.GetSize());
        if (format == JsonFormat::Pretty)
        {
            text += '\n';
        }
        return text;
    }

    bool SaveJsonFile(const std::filesystem::path& path, const JsonValue& value)
    {
        return Core::FileSystem::WriteText(path, WriteJson(value, JsonFormat::Pretty));
    }

    Core::Result<void> CheckJsonDepth(const JsonValue& value)
    {
        if (!IsWithinDepth(value, 0))
        {
            return Core::Error(Core::EngineText::JsonTooDeep, MaximumJsonDepth);
        }
        return {};
    }

    JsonValue MakeString(const std::string& text, JsonAllocator& allocator)
    {
        JsonValue value;
        value.SetString(text.c_str(), static_cast<rapidjson::SizeType>(text.size()), allocator);
        return value;
    }

    double FloatToJsonNumber(float value)
    {
        char buffer[64];
        auto result = std::to_chars(buffer, buffer + sizeof(buffer), value);
        *result.ptr = '\0';
        return std::strtod(buffer, nullptr);
    }

    const JsonValue* FindMember(const JsonValue& object, const char* name)
    {
        if (!object.IsObject())
        {
            return nullptr;
        }
        auto it = object.FindMember(name);
        return it == object.MemberEnd() ? nullptr : &it->value;
    }

    std::string GetString(const JsonValue& object, const char* name, const std::string& fallback)
    {
        const JsonValue* value = FindMember(object, name);
        return value && value->IsString() ? std::string(value->GetString(), value->GetStringLength()) : fallback;
    }

    double GetNumber(const JsonValue& object, const char* name, double fallback)
    {
        const JsonValue* value = FindMember(object, name);
        return value && value->IsNumber() ? value->GetDouble() : fallback;
    }

    bool GetBool(const JsonValue& object, const char* name, bool fallback)
    {
        const JsonValue* value = FindMember(object, name);
        return value && value->IsBool() ? value->GetBool() : fallback;
    }

    void SetMember(JsonValue& object, const char* name, JsonValue value, JsonAllocator& allocator)
    {
        auto it = object.FindMember(name);
        if (it != object.MemberEnd())
        {
            it->value = std::move(value);
            return;
        }
        object.AddMember(JsonValue(name, allocator), std::move(value), allocator);
    }
}
