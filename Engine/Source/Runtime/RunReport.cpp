#include "Runtime/RunReport.h"

#include "Core/EngineInfo.h"
#include "Core/EngineText.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Runtime/RunReportSchema.h"
#include "Serialization/Json.h"

#include <array>
#include <mutex>
#include <utility>

namespace DeimosForge::Runtime
{
    namespace Schema = RunReportSchema;
    using Serialization::JsonDocument;
    using Serialization::JsonValue;

    namespace
    {
        constexpr size_t MaxEntriesPerList = 1000;
        constexpr int FailedExitCode = 1;

        constexpr std::array<const char*, static_cast<size_t>(Core::LogLevel::Count)> LevelNames = { "Info", "Warning", "Error" };
        constexpr std::array<const char*, static_cast<size_t>(Core::LogSource::Count)> SourceNames = { "Engine", "Game" };
        constexpr std::array<const char*, static_cast<size_t>(Core::LogCategory::Count)> CategoryNames = { "General", "Assert", "Shader", "Compiler", "Game" };
        constexpr std::array<const char*, static_cast<size_t>(GameTestOutcome::Count)> OutcomeNames = { "Passed", "Failed", "NotRun" };

        template <size_t Count, typename Enum>
        const char* NameOf(const std::array<const char*, Count>& names, Enum value)
        {
            return names[static_cast<size_t>(value)];
        }

        std::string ToReportedPath(const std::filesystem::path& path, const std::filesystem::path& projectRoot)
        {
            if (!projectRoot.empty() && path.is_absolute())
            {
                std::filesystem::path relative = path.lexically_normal().lexically_relative(projectRoot);
                if (!relative.empty() && *relative.begin() != "..")
                {
                    return Core::FileSystem::ToGenericString(relative);
                }
            }
            return Core::FileSystem::ToGenericString(path);
        }

        class ReportDocument
        {
        public:
            explicit ReportDocument(const std::filesystem::path& projectRoot) : m_projectRoot(projectRoot) { m_document.SetObject(); }

            JsonDocument& GetRoot() { return m_document; }

            template <typename T>
            void Add(JsonValue& object, const char* name, T value)
            {
                Serialization::SetMember(object, name, JsonValue(std::move(value)), m_document.GetAllocator());
            }

            void AddText(JsonValue& object, const char* name, const std::string& text)
            {
                Serialization::SetMember(object, name, MakeString(text), m_document.GetAllocator());
            }

            void AddLocation(JsonValue& object, const std::string& file, int line)
            {
                if (!file.empty())
                {
                    AddText(object, Schema::File, ToReportedPath(file, m_projectRoot));
                    Add(object, Schema::Line, line);
                }
            }

            template <typename Item, typename Writer>
            void AddList(JsonValue& object, const char* name, const std::vector<Item>& items, Writer&& write)
            {
                JsonValue list(rapidjson::kArrayType);
                for (const Item& item : items)
                {
                    list.PushBack(write(item), m_document.GetAllocator());
                }
                Add(object, name, std::move(list));
            }

            void AddProblems(const char* name, const std::vector<Core::LogEntry>& entries)
            {
                AddList(m_document, name, entries, [&](const Core::LogEntry& entry)
                {
                    JsonValue item(rapidjson::kObjectType);
                    AddText(item, Schema::Message, entry.message);
                    AddText(item, Schema::Category, NameOf(CategoryNames, entry.category));
                    AddText(item, Schema::Source, NameOf(SourceNames, entry.source));
                    AddLocation(item, entry.file, entry.line);
                    return item;
                });
            }

            void AddGameLog(const std::vector<Core::LogEntry>& entries)
            {
                AddList(m_document, Schema::GameLog, entries, [&](const Core::LogEntry& entry)
                {
                    JsonValue item(rapidjson::kObjectType);
                    AddText(item, Schema::Message, entry.message);
                    AddText(item, Schema::Level, NameOf(LevelNames, entry.level));
                    AddLocation(item, entry.file, entry.line);
                    return item;
                });
            }

            void AddTests(const std::vector<GameTestResult>& tests)
            {
                AddList(m_document, Schema::Tests, tests, [&](const GameTestResult& test)
                {
                    JsonValue item(rapidjson::kObjectType);
                    AddText(item, Schema::Name, test.name);
                    AddText(item, Schema::Outcome, NameOf(OutcomeNames, test.outcome));
                    Add(item, Schema::Frames, test.frames);
                    AddList(item, Schema::Failures, test.failures, [&](const Framework::GameTestFailure& failure)
                    {
                        JsonValue entry(rapidjson::kObjectType);
                        AddText(entry, Schema::Message, failure.message);
                        AddLocation(entry, failure.file, failure.line);
                        return entry;
                    });
                    return item;
                });
            }

            void AddScreenshots(const std::vector<std::filesystem::path>& screenshots)
            {
                AddList(m_document, Schema::Screenshots, screenshots, [&](const std::filesystem::path& screenshot) { return MakeString(ToReportedPath(screenshot, m_projectRoot)); });
            }

        private:
            JsonValue MakeString(const std::string& text) { return Serialization::MakeString(text, m_document.GetAllocator()); }

            const std::filesystem::path& m_projectRoot;
            JsonDocument m_document;
        };
    }

    struct RunReport::CollectedEntries
    {
        std::mutex mutex;
        std::vector<Core::LogEntry> errors;
        std::vector<Core::LogEntry> warnings;
        std::vector<Core::LogEntry> gameLog;
        size_t omitted = 0;

        void Add(const Core::LogEntry& entry)
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (entry.level == Core::LogLevel::Error)
            {
                AddTo(errors, entry);
            }
            else if (entry.level == Core::LogLevel::Warning)
            {
                AddTo(warnings, entry);
            }
            if (entry.category == Core::LogCategory::Game)
            {
                AddTo(gameLog, entry);
            }
        }

        void AddTo(std::vector<Core::LogEntry>& list, const Core::LogEntry& entry)
        {
            if (list.size() < MaxEntriesPerList)
            {
                list.push_back(entry);
            }
            else
            {
                ++omitted;
            }
        }
    };

    RunReport::RunReport(std::filesystem::path path) : m_path(std::move(path)), m_entries(std::make_shared<CollectedEntries>()), m_errorsBefore(Core::Log::TotalErrors())
    {
        Core::Log::SetListener([entries = m_entries](const Core::LogEntry& entry) { entries->Add(entry); });
        Write(Progress::Started, FailedExitCode);
    }

    RunReport::~RunReport()
    {
        Core::Log::SetListener({});
    }

    void RunReport::SetProject(const std::string& name, const std::filesystem::path& root)
    {
        m_projectName = name;
        m_projectRoot = root;
    }

    void RunReport::SetPackages(std::vector<ProjectPackage> packages)
    {
        m_packages = std::move(packages);
    }

    void RunReport::AddScreenshot(const std::filesystem::path& path)
    {
        m_screenshots.push_back(path);
    }

    void RunReport::AddTest(GameTestResult result)
    {
        m_tests.push_back(std::move(result));
    }

    int RunReport::Finish(int crashExitCode)
    {
        int exitCode = crashExitCode;
        if (exitCode == 0 && Core::Log::TotalErrors() != m_errorsBefore)
        {
            exitCode = FailedExitCode;
        }
        if (!Write(Progress::Finished, exitCode) && exitCode == 0)
        {
            exitCode = FailedExitCode;
        }
        return exitCode;
    }

    bool RunReport::Write(Progress progress, int exitCode) const
    {
        if (m_path.empty())
        {
            return true;
        }
        ReportDocument report(m_projectRoot);
        JsonDocument& root = report.GetRoot();
        report.Add(root, Schema::Version, Schema::CurrentVersion);
        report.AddText(root, Schema::EngineVersion, Core::EngineVersion);
        report.AddText(root, Schema::Program, Core::FileSystem::ToGenericString(Core::FileSystem::ExecutablePath().stem()));
        report.AddText(root, Schema::Project, m_projectName);
        report.Add(root, Schema::Finished, progress == Progress::Finished);
        report.Add(root, Schema::Succeeded, exitCode == 0);
        report.Add(root, Schema::ExitCode, exitCode);
        report.Add(root, Schema::Frames, m_frames);
        report.Add(root, Schema::Seconds, m_stopwatch.ElapsedSeconds());
        {
            std::lock_guard<std::mutex> lock(m_entries->mutex);
            report.AddProblems(Schema::Errors, m_entries->errors);
            report.AddProblems(Schema::Warnings, m_entries->warnings);
            report.AddGameLog(m_entries->gameLog);
            report.Add(root, Schema::OmittedEntries, static_cast<uint64_t>(m_entries->omitted));
        }
        report.AddTests(m_tests);
        report.AddScreenshots(m_screenshots);
        if (m_packages)
        {
            report.AddList(root, Schema::Packages, *m_packages, [&](const ProjectPackage& package) { return WritePackage(package, root.GetAllocator()); });
        }
        if (!Serialization::SaveJsonFile(m_path, root))
        {
            Core::Log::Error(Core::Text(Core::EngineText::RunResultsFailed, m_path.string()));
            return false;
        }
        return true;
    }
}
