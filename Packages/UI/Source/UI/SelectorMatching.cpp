#include "UI/SelectorMatching.h"

#include "UI/Element.h"

#include <span>

namespace DeimosForge::UI
{
    namespace
    {
        bool MatchesPseudo(PseudoClass pseudo, const Element& element)
        {
            switch (pseudo)
            {
            case PseudoClass::Hover:
                return element.IsHovered();
            case PseudoClass::Active:
                return element.IsPressed();
            case PseudoClass::Focus:
                return element.IsFocused();
            case PseudoClass::Disabled:
                return element.IsDisabled();
            case PseudoClass::Checked:
                return element.GetBool();
            }
            return false;
        }

        bool MatchesSimple(const SimpleSelector& selector, const Element& element)
        {
            if (!selector.type.empty() && selector.type != element.GetTypeName())
            {
                return false;
            }
            if (!selector.id.empty() && selector.id != element.GetName())
            {
                return false;
            }
            for (const std::string& name : selector.classes)
            {
                if (!element.HasClass(name))
                {
                    return false;
                }
            }
            for (PseudoClass pseudo : selector.pseudo)
            {
                if (!MatchesPseudo(pseudo, element))
                {
                    return false;
                }
            }
            return true;
        }

        bool MatchesParts(std::span<const SimpleSelector> parts, const Element& element)
        {
            const SimpleSelector& last = parts.back();
            if (!MatchesSimple(last, element))
            {
                return false;
            }
            std::span<const SimpleSelector> before = parts.first(parts.size() - 1);
            if (before.empty())
            {
                return true;
            }
            const Element* parent = element.GetParent();
            if (last.combinator == Combinator::Child)
            {
                return parent && MatchesParts(before, *parent);
            }
            for (const Element* ancestor = parent; ancestor; ancestor = ancestor->GetParent())
            {
                if (MatchesParts(before, *ancestor))
                {
                    return true;
                }
            }
            return false;
        }
    }

    bool Matches(const Selector& selector, const Element& element)
    {
        return !selector.parts.empty() && MatchesParts(selector.parts, element);
    }
}
