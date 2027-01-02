#pragma once

namespace DeimosForge::Runtime::ProfileReportSchema
{
    inline constexpr int CurrentVersion = 1;

    inline constexpr const char* Version = "version";
    inline constexpr const char* EngineVersion = "engineVersion";
    inline constexpr const char* Machine = "machine";
    inline constexpr const char* Device = "device";
    inline constexpr const char* Cores = "cores";
    inline constexpr const char* BuildType = "buildType";
    inline constexpr const char* Level = "level";
    inline constexpr const char* Frames = "frames";
    inline constexpr const char* Cpu = "cpu";
    inline constexpr const char* Gpu = "gpu";
    inline constexpr const char* WaitForGpu = "waitForGpu";
    inline constexpr const char* Scopes = "scopes";
    inline constexpr const char* GpuPasses = "gpuPasses";
    inline constexpr const char* Statistics = "statistics";
    inline constexpr const char* Memory = "memory";
    inline constexpr const char* WorstFrame = "worstFrame";

    inline constexpr const char* Mean = "mean";
    inline constexpr const char* Median = "median";
    inline constexpr const char* Percentile95 = "p95";
    inline constexpr const char* Max = "max";

    inline constexpr const char* Path = "path";
    inline constexpr const char* Thread = "thread";
    inline constexpr const char* Calls = "calls";
    inline constexpr const char* OwnMean = "ownMean";
    inline constexpr const char* Name = "name";
    inline constexpr const char* Milliseconds = "milliseconds";
    inline constexpr const char* Frame = "frame";

    inline constexpr const char* Process = "process";
    inline constexpr const char* ProcessPeak = "processPeak";
}
