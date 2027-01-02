#pragma once

#include "Core/Result.h"

#include <rapidjson/document.h>

#include <filesystem>
#include <optional>
#include <string>

namespace DeimosForge::Serialization
{
    using JsonDocument = rapidjson::Document;
    using JsonValue = rapidjson::Value;
    using JsonAllocator = rapidjson::Document::AllocatorType;

    constexpr int MaximumJsonDepth = 512;

    enum class JsonFormat
    {
        Pretty,
        Compact
    };

    Core::Result<void> ParseJson(const std::string& text, JsonDocument& document);
    Core::Result<void> LoadJsonFile(const std::filesystem::path& path, JsonDocument& document);
    std::string WriteJson(const JsonValue& value, JsonFormat format = JsonFormat::Pretty);
    bool SaveJsonFile(const std::filesystem::path& path, const JsonValue& value);

    Core::Result<void> CheckJsonDepth(const JsonValue& value);

    JsonValue MakeString(const std::string& text, JsonAllocator& allocator);
    double FloatToJsonNumber(float value);

    const JsonValue* FindMember(const JsonValue& object, const char* name);
    std::string GetString(const JsonValue& object, const char* name, const std::string& fallback = {});
    double GetNumber(const JsonValue& object, const char* name, double fallback = 0.0);
    bool GetBool(const JsonValue& object, const char* name, bool fallback = false);
    void SetMember(JsonValue& object, const char* name, JsonValue value, JsonAllocator& allocator);
}
