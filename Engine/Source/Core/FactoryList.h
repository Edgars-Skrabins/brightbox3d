#pragma once

#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace DeimosForge::Core
{
    template <typename T, typename... Args>
    class FactoryList
    {
    public:
        using Factory = std::function<std::unique_ptr<T>(Args...)>;

        void Register(Factory factory) { m_factories.push_back(std::move(factory)); }

        template <typename Implementation>
        void Register()
        {
            Register([](Args... args) { return std::make_unique<Implementation>(args...); });
        }

        std::vector<std::unique_ptr<T>> CreateAll(Args... args) const
        {
            std::vector<std::unique_ptr<T>> created;
            for (const Factory& factory : m_factories)
            {
                created.push_back(factory(args...));
            }
            return created;
        }

    private:
        std::vector<Factory> m_factories;
    };
}
