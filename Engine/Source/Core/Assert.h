#pragma once

#include <string>

namespace DeimosForge::Core
{
    [[noreturn]] void AssertionFailed(const char* expression, const std::string& message, const char* file, int line);
}

#define DeimosAssert(condition, message) \
    do \
    { \
        if (!(condition)) \
        { \
            ::DeimosForge::Core::AssertionFailed(#condition, message, __FILE__, __LINE__); \
        } \
    } while (false)
