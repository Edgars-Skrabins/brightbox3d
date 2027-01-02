#pragma once

namespace DeimosForge::Runtime::RunReportSchema
{
    inline constexpr int CurrentVersion = 1;

    inline constexpr const char* Version = "version";
    inline constexpr const char* EngineVersion = "engineVersion";
    inline constexpr const char* Program = "program";
    inline constexpr const char* Project = "project";
    inline constexpr const char* Finished = "finished";
    inline constexpr const char* Succeeded = "succeeded";
    inline constexpr const char* ExitCode = "exitCode";
    inline constexpr const char* Frames = "frames";
    inline constexpr const char* Seconds = "seconds";
    inline constexpr const char* Errors = "errors";
    inline constexpr const char* Warnings = "warnings";
    inline constexpr const char* GameLog = "gameLog";
    inline constexpr const char* OmittedEntries = "omittedEntries";
    inline constexpr const char* Tests = "tests";
    inline constexpr const char* Screenshots = "screenshots";
    inline constexpr const char* Packages = "packages";

    inline constexpr const char* Message = "message";
    inline constexpr const char* Level = "level";
    inline constexpr const char* Category = "category";
    inline constexpr const char* Source = "source";
    inline constexpr const char* File = "file";
    inline constexpr const char* Line = "line";

    inline constexpr const char* Name = "name";
    inline constexpr const char* Outcome = "outcome";
    inline constexpr const char* Failures = "failures";
}
