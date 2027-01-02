#pragma once

#include <cstdint>
#include <map>
#include <string>

namespace DeimosForge::Reflection
{
    class ActiveModules
    {
    public:
        static void SetInactive(std::map<std::string, std::string> packagesByModule);
        static bool IsActive(const std::string& module);
        static std::string GetMissingPackage(const std::string& module);
        static uint64_t Revision();
    };
}
