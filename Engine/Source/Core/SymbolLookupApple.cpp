#include "Core/SymbolLookup.h"

#include "Core/Process.h"

#include <dlfcn.h>

#include <cstdint>
#include <filesystem>
#include <format>
#include <map>
#include <regex>
#include <sstream>
#include <system_error>

namespace BrightBox3D::Core
{
    namespace
    {
        constexpr const char* DeveloperFolderTool = "/usr/bin/xcode-select";
        constexpr const char* SymbolTool = "/usr/bin/atos";

        struct Image
        {
            uintptr_t base = 0;
            std::vector<size_t> frames;
        };

        bool HasSymbolTool()
        {
            static const bool available = Process::Run({ DeveloperFolderTool, "-p" }).exitCode == 0;
            return available;
        }

        const void* EngineImage()
        {
            Dl_info info{};
            return dladdr(reinterpret_cast<const void*>(&FindSourceLocations), &info) ? info.dli_fbase : nullptr;
        }

        std::string ToHex(uintptr_t address)
        {
            return std::format("{:#x}", address);
        }

        uintptr_t CallAddress(const std::vector<void*>& frames, size_t index)
        {
            uintptr_t address = reinterpret_cast<uintptr_t>(frames[index]);
            return index == 0 ? address : address - 1;
        }

        void ReadLines(const Image& image, const std::string& path, const std::vector<void*>& frames, std::vector<SourceLocation>& locations)
        {
            static const std::regex pattern(R"(^(.+?) \(in .+?\) \((.+):(\d+)\)$)");
            std::vector<std::string> arguments = { SymbolTool, "-o", path, "-l", ToHex(image.base), "-fullPath" };
            for (size_t index : image.frames)
            {
                arguments.push_back(ToHex(CallAddress(frames, index)));
            }
            std::istringstream output(Process::Run(arguments).output);
            std::string line;
            for (size_t index : image.frames)
            {
                std::smatch match;
                if (!std::getline(output, line))
                {
                    return;
                }
                int number = std::regex_match(line, match, pattern) ? std::stoi(match[3].str()) : 0;
                if (number > 0)
                {
                    locations[index] = { match[1].str(), match[2].str(), number };
                }
            }
        }
    }

    std::vector<SourceLocation> FindSourceLocations(const std::vector<void*>& frames)
    {
        std::vector<SourceLocation> locations(frames.size());
        std::map<std::string, Image> images;
        const void* engine = EngineImage();
        for (size_t index = 0; index < frames.size(); ++index)
        {
            Dl_info info{};
            if (!frames[index] || !dladdr(frames[index], &info))
            {
                continue;
            }
            locations[index].function = info.dli_sname ? info.dli_sname : "";
            std::error_code error;
            if (info.dli_fname && info.dli_fbase != engine && std::filesystem::exists(info.dli_fname, error))
            {
                Image& image = images[info.dli_fname];
                image.base = reinterpret_cast<uintptr_t>(info.dli_fbase);
                image.frames.push_back(index);
            }
        }
        if (HasSymbolTool())
        {
            for (const auto& [path, image] : images)
            {
                ReadLines(image, path, frames, locations);
            }
        }
        std::erase_if(locations, [](const SourceLocation& location) { return location.function.empty(); });
        return locations;
    }
}
