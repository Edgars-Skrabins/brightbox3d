#pragma once

#include "UI/Style.h"

namespace DeimosForge::UI
{
    class Element;
    class StyleSheet;
}

namespace DeimosForge::UI::StyleResolver
{
    void ComputeStyles(Element& element, const StyleSheet& styles, const ComputedStyle* parent = nullptr);
}
