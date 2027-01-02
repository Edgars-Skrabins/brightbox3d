#pragma once

#include "Core/Event.h"
#include "Reflection/TypeInfo.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace DeimosForge::Reflection
{
    enum class AbstractTypes
    {
        Exclude,
        Include
    };

    struct RegisteredTypes
    {
        std::unordered_map<std::string, const TypeInfo*> types;
        std::unordered_map<std::string, const EnumInfo*> enums;
    };

    class TypeRegistry
    {
    public:
        static void Register(const TypeInfo& type);
        static void Unregister(const TypeInfo& type);
        static void RegisterEnum(const EnumInfo& info);
        static void UnregisterEnum(const EnumInfo& info);

        static const TypeInfo* Find(const std::string& name);
        static const TypeInfo* FindInactive(const std::string& name);
        static const EnumInfo* FindEnum(const std::string& name);
        static std::vector<const TypeInfo*> GetAll();
        static std::vector<const TypeInfo*> GetDerived(const TypeInfo& base, AbstractTypes abstractTypes = AbstractTypes::Exclude);
        static std::vector<const TypeInfo*> GetFromModule(const std::string& moduleName);
        static RegisteredTypes GetRegistered();
        static void SetRegistered(RegisteredTypes registered);
        static void UnregisterModule(const std::string& moduleName);
        static uint64_t Revision();

        static Core::Event<const std::string&>& OnModuleUnloading();
    };

    class TypeRegistration
    {
    public:
        using Getter = const TypeInfo& (*)();

        explicit TypeRegistration(Getter getter);
        ~TypeRegistration();

        TypeRegistration(const TypeRegistration&) = delete;
        TypeRegistration& operator=(const TypeRegistration&) = delete;

    private:
        const TypeInfo* m_type = nullptr;
    };

    class EnumRegistration
    {
    public:
        explicit EnumRegistration(const EnumInfo& info);
        ~EnumRegistration();

        EnumRegistration(const EnumRegistration&) = delete;
        EnumRegistration& operator=(const EnumRegistration&) = delete;

    private:
        const EnumInfo* m_info = nullptr;
    };
}
