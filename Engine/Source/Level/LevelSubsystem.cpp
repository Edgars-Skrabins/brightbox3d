#include "Level/LevelSubsystem.h"

#include "Reflection/ActiveModules.h"

#include <algorithm>
#include <mutex>

namespace DeimosForge::Level
{
    namespace
    {
        struct Registration
        {
            std::string name;
            std::string module;
            LevelSubsystemRegistry::Factory factory;
        };

        struct RegistryState
        {
            std::mutex mutex;
            std::vector<Registration> factories;
        };

        RegistryState& State()
        {
            static RegistryState* state = new RegistryState();
            return *state;
        }
    }

    void LevelSubsystemRegistry::Register(const Reflection::TypeInfo& type, Factory factory)
    {
        const std::string& name = type.GetName();
        RegistryState& state = State();
        std::lock_guard<std::mutex> lock(state.mutex);
        for (auto& entry : state.factories)
        {
            if (entry.name == name)
            {
                entry.factory = std::move(factory);
                return;
            }
        }
        state.factories.push_back({ name, type.GetModuleName(), std::move(factory) });
    }

    void LevelSubsystemRegistry::Unregister(const Reflection::TypeInfo& type)
    {
        const std::string& name = type.GetName();
        RegistryState& state = State();
        std::lock_guard<std::mutex> lock(state.mutex);
        state.factories.erase(std::remove_if(state.factories.begin(), state.factories.end(), [&](const auto& entry) { return entry.name == name; }), state.factories.end());
    }

    void LevelSubsystemRegistry::UnregisterModule(const std::string& module)
    {
        RegistryState& state = State();
        std::lock_guard<std::mutex> lock(state.mutex);
        std::erase_if(state.factories, [&](const Registration& entry) { return entry.module == module; });
    }

    std::unique_ptr<LevelSubsystem> LevelSubsystemRegistry::Create(const Reflection::TypeInfo& type, Level& level)
    {
        Factory factory;
        {
            RegistryState& state = State();
            std::lock_guard<std::mutex> lock(state.mutex);
            auto it = std::ranges::find(state.factories, type.GetName(), &Registration::name);
            if (it == state.factories.end())
            {
                return nullptr;
            }
            factory = it->factory;
        }
        return factory(level);
    }

    std::vector<LevelSubsystemRegistry::Factory> LevelSubsystemRegistry::GetActive()
    {
        RegistryState& state = State();
        std::lock_guard<std::mutex> lock(state.mutex);
        std::vector<Factory> factories;
        for (const Registration& entry : state.factories)
        {
            if (Reflection::ActiveModules::IsActive(entry.module))
            {
                factories.push_back(entry.factory);
            }
        }
        return factories;
    }
}
