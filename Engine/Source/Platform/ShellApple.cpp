#include "Platform/Shell.h"

#include "Platform/ShellLaunch.h"

#include <CoreFoundation/CoreFoundation.h>

#include <algorithm>
#include <cstdlib>
#include <string>

namespace DeimosForge::Platform::Shell
{
    namespace
    {
        const char* CodeEditorCandidates[] = { "/usr/local/bin/code", "/opt/homebrew/bin/code" };
    }

    void OpenInCodeEditor(const std::filesystem::path& file, int line)
    {
        for (const char* candidate : CodeEditorCandidates)
        {
            if (std::filesystem::exists(candidate))
            {
                Launch({ candidate, "-g", file.string() + ":" + std::to_string(std::max(line, 1)) });
                return;
            }
        }
        Launch({ "open", "-t", file.string() });
    }

    void RevealInFileBrowser(const std::filesystem::path& path)
    {
        Launch({ "open", "-R", path.string() });
    }

    void ShowError(const std::string& title, const std::string& message)
    {
        CFStringRef header = CFStringCreateWithCString(nullptr, title.c_str(), kCFStringEncodingUTF8);
        CFStringRef body = CFStringCreateWithCString(nullptr, message.c_str(), kCFStringEncodingUTF8);
        CFUserNotificationDisplayAlert(0, kCFUserNotificationStopAlertLevel, nullptr, nullptr, nullptr, header, body, nullptr, nullptr, nullptr, nullptr);
        CFRelease(header);
        CFRelease(body);
    }

    std::filesystem::path UserDirectory()
    {
        const char* home = std::getenv("HOME");
        return home ? std::filesystem::path(home) : std::filesystem::path();
    }

    std::filesystem::path ApplicationDataDirectory()
    {
        return UserDirectory() / "Library" / "Application Support";
    }
}
