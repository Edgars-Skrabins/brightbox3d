#include "UI/DocumentState.h"

#include "UI/Element.h"

#include <algorithm>

namespace DeimosForge::UI
{
    ElementState DocumentState::Capture(const Element& element)
    {
        ElementState state;
        state.typeName = element.GetTypeName();
        state.name = element.GetName();
        state.text = element.GetText();
        state.value = element.GetValue();
        state.isChecked = element.GetBool();
        state.isFocused = element.IsFocused();
        for (const auto& child : element.GetChildren())
        {
            state.children.push_back(Capture(*child));
        }
        return state;
    }

    Element* DocumentState::Restore(Element& element, const ElementState& state)
    {
        if (element.GetTypeName() != state.typeName || element.GetName() != state.name)
        {
            return nullptr;
        }
        element.SetText(state.text);
        element.SetValue(state.value);
        element.SetBool(state.isChecked);
        Element* focused = state.isFocused ? &element : nullptr;
        size_t count = std::min(element.GetChildren().size(), state.children.size());
        for (size_t index = 0; index < count; ++index)
        {
            if (Element* child = Restore(*element.GetChildren()[index], state.children[index]))
            {
                focused = child;
            }
        }
        return focused;
    }
}
