#include "Core/SymbolLookup.h"

#include <windows.h>
#include <dbghelp.h>

#include <algorithm>
#include <cstddef>
#include <mutex>

namespace DeimosForge::Core
{
    namespace
    {
        constexpr size_t MaxSymbolName = 512;

        std::mutex& LookupMutex()
        {
            static std::mutex* mutex = new std::mutex();
            return *mutex;
        }

        std::string FindFunction(HANDLE process, DWORD64 address)
        {
            alignas(SYMBOL_INFO) std::byte storage[sizeof(SYMBOL_INFO) + MaxSymbolName]{};
            SYMBOL_INFO& symbol = *reinterpret_cast<SYMBOL_INFO*>(storage);
            symbol.SizeOfStruct = sizeof(SYMBOL_INFO);
            symbol.MaxNameLen = static_cast<ULONG>(MaxSymbolName);
            DWORD64 displacement = 0;
            return SymFromAddr(process, address, &displacement, &symbol) ? std::string(symbol.Name, symbol.NameLen) : std::string();
        }
    }

    std::vector<SourceLocation> FindSourceLocations(const std::vector<void*>& frames)
    {
        std::lock_guard<std::mutex> lock(LookupMutex());
        std::vector<SourceLocation> locations;
        HANDLE process = GetCurrentProcess();
        SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_FAIL_CRITICAL_ERRORS);
        if (!SymInitialize(process, nullptr, TRUE))
        {
            return locations;
        }
        for (void* frame : frames)
        {
            DWORD64 address = reinterpret_cast<DWORD64>(frame);
            IMAGEHLP_LINE64 line{};
            line.SizeOfStruct = sizeof(line);
            DWORD displacement = 0;
            if (address != 0 && SymGetLineFromAddr64(process, address, &displacement, &line))
            {
                locations.push_back({ FindFunction(process, address), line.FileName, static_cast<int>(line.LineNumber) });
            }
        }
        SymCleanup(process);
        return locations;
    }
}
