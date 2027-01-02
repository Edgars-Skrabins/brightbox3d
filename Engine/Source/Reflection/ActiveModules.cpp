#include "Reflection/ActiveModules.h"

#include <mutex>
#include <shared_mutex>
#include <utility>

namespace DeimosForge::Reflection
{
    namespace
    {
        struct InactiveState
        {
            std::shared_mutex mutex;
            std::map<std::string, std::string> packagesByModule;
            uint64_t revision = 0;
        };

        InactiveState& State()
        {
            static InactiveState* state = new InactiveState();
            return *state;
        }
    }

    void ActiveModules::SetInactive(std::map<std::string, std::string> packagesByModule)
    {
        InactiveState& state = State();
        std::unique_lock lock(state.mutex);
        state.packagesByModule = std::move(packagesByModule);
        state.revision++;
    }

    bool ActiveModules::IsActive(const std::string& module)
    {
        InactiveState& state = State();
        std::shared_lock lock(state.mutex);
        return !state.packagesByModule.contains(module);
    }

    std::string ActiveModules::GetMissingPackage(const std::string& module)
    {
        InactiveState& state = State();
        std::shared_lock lock(state.mutex);
        auto it = state.packagesByModule.find(module);
        return it == state.packagesByModule.end() ? std::string() : it->second;
    }

    uint64_t ActiveModules::Revision()
    {
        InactiveState& state = State();
        std::shared_lock lock(state.mutex);
        return state.revision;
    }
}
