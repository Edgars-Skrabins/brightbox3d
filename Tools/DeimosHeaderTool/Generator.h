#pragma once

#include "Parser.h"

#include <string>

namespace DeimosForge::HeaderTool
{
    struct GeneratorResult
    {
        std::string code;
        std::vector<Diagnostic> errors;
    };

    GeneratorResult Generate(const ParseResult& parsed, const std::string& headerFile, const std::string& includePath, const std::string& uniqueId);
}
