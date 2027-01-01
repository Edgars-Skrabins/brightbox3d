#pragma once

namespace DeimosForge::Level
{
    class Level;
}

namespace DeimosForge::Reflection
{
    struct ValueDescriptor;
}

namespace DeimosForge::Editor
{
    enum class FieldAccess
    {
        Editable,
        ReadOnly
    };
}

namespace DeimosForge::Editor::ValueDrawers
{
    bool Draw(const char* label, const Reflection::ValueDescriptor& descriptor, void* value, FieldAccess access, const Level::Level* level);
}
