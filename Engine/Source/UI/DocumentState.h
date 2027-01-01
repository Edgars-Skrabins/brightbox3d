#pragma once

#include <string>
#include <vector>

namespace DeimosForge::UI
{
    class Element;

    struct ElementState
    {
        std::string typeName;
        std::string name;
        std::string text;
        float value = 0.0f;
        bool isChecked = false;
        bool isFocused = false;
        std::vector<ElementState> children;
    };
}

namespace DeimosForge::UI::DocumentState
{
    ElementState Capture(const Element& element);
    Element* Restore(Element& element, const ElementState& state);
}
