#pragma once

#include "Core/Result.h"
#include "Serialization/Json.h"

#include <string>
#include <vector>

namespace DeimosForge::Runtime::PackageSchema
{
    inline constexpr const char* ManifestFileName = "Package.json";
    inline constexpr const char* ProjectFileName = "Packages.json";
    inline constexpr const char* FeaturesFolder = "Features";
    inline constexpr const char* SourceFolder = "Source";
    inline constexpr const char* DownloadsFolder = "Packages";
    inline constexpr char FeatureSeparator = '/';
    inline constexpr int CurrentVersion = 1;

    inline constexpr const char* Name = "name";
    inline constexpr const char* Version = "version";
    inline constexpr const char* Engine = "engine";
    inline constexpr const char* Description = "description";
    inline constexpr const char* Dependencies = "dependencies";
    inline constexpr const char* Features = "features";
    inline constexpr const char* Packages = "packages";
    inline constexpr const char* Source = "source";
    inline constexpr const char* Path = "path";
    inline constexpr const char* Url = "url";
    inline constexpr const char* Revision = "revision";
    inline constexpr const char* Commit = "commit";

    bool IsValidName(const std::string& name);
    bool IsValidAddress(const std::string& text);
    Core::Result<std::string> ReadName(const std::string& name);
    Core::Result<std::string> ReadVersion(const Serialization::JsonValue& object, const std::string& owner);
    Core::Result<std::vector<const Serialization::JsonValue*>> ReadList(const Serialization::JsonValue& object, const char* key);
}
