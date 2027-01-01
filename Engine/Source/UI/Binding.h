#pragma once

#include "Core/Result.h"
#include "Reflection/EngineObject.h"

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace DeimosForge::Level
{
    class Level;
    class LevelObject;
}

namespace DeimosForge::UI
{
    enum class BindingRoot
    {
        Player,
        GameMode,
        GameState,
        Controller,
        LevelBehavior,
        Count
    };

    const char* BindingRootName(BindingRoot root);
    bool FindBindingRoot(const std::string& name, BindingRoot& root);

    struct BindingRoots
    {
        Level::Level* level = nullptr;

        void Set(BindingRoot root, Reflection::EngineObject* object) { m_objects[static_cast<size_t>(root)] = object; }
        Reflection::EngineObject* Get(BindingRoot root) const { return m_objects[static_cast<size_t>(root)]; }

    private:
        std::array<Reflection::EngineObject*, static_cast<size_t>(BindingRoot::Count)> m_objects{};
    };

    struct BoundProperty
    {
        Reflection::EngineObject* object = nullptr;
        const Reflection::PropertyInfo* property = nullptr;

        explicit operator bool() const { return object && property; }
        std::string Format(int decimals) const;
        std::string FormatForEditing(int decimals) const;
        bool ReadNumber(double& value) const;
        bool ReadBool(bool& value) const;
        bool WriteNumber(double value) const;
        bool WriteBool(bool value) const;
        bool WriteString(const std::string& value) const;
        bool Trigger() const;
    };

    enum class BindingAccess
    {
        Read,
        Write
    };

    Core::Result<BoundProperty> ResolveBinding(const std::string& path, const BindingRoots& roots, BindingAccess access);

    struct TextTemplate
    {
        struct Segment
        {
            bool isPath = false;
            std::string text;
            int decimals = -1;
        };

        std::vector<Segment> segments;

        static TextTemplate Parse(const std::string& text);
        bool HasBindings() const;
        bool IsSingleBinding() const { return segments.size() == 1 && segments[0].isPath; }
        Core::Result<std::string> Evaluate(const BindingRoots& roots) const;
    };
}
