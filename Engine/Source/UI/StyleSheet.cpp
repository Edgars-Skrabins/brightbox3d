#include "UI/StyleSheet.h"

#include "Core/EngineText.h"
#include "Core/StringUtils.h"
#include "UI/CssProperties.h"

#include <cctype>
#include <optional>
#include <utility>

namespace DeimosForge::UI
{
    namespace
    {
        constexpr std::string_view CommentStart = "/*";
        constexpr std::string_view CommentEnd = "*/";
        constexpr char ClassPrefix = '.';
        constexpr char IdPrefix = '#';
        constexpr char PseudoPrefix = ':';
        constexpr char Universal = '*';
        constexpr char ChildCombinator = '>';
        constexpr int IdSpecificity = 100;
        constexpr int ClassSpecificity = 10;
        constexpr int TypeSpecificity = 1;

        std::string StripComments(std::string_view text)
        {
            std::string result;
            for (size_t i = 0; i < text.size(); ++i)
            {
                if (text.substr(i, CommentStart.size()) == CommentStart)
                {
                    size_t end = text.find(CommentEnd, i + CommentStart.size());
                    if (end == std::string_view::npos)
                    {
                        break;
                    }
                    i = end + CommentEnd.size() - 1;
                    continue;
                }
                result += text[i];
            }
            return result;
        }

        class SelectorParser
        {
        public:
            explicit SelectorParser(std::string_view text) : m_text(text) {}

            Core::Result<Selector> Parse()
            {
                Selector selector;
                Combinator combinator = Combinator::Descendant;
                for (SkipSpace(); m_position < m_text.size(); SkipSpace())
                {
                    if (m_text[m_position] == ChildCombinator)
                    {
                        if (selector.parts.empty() || combinator == Combinator::Child)
                        {
                            return Unsupported();
                        }
                        combinator = Combinator::Child;
                        ++m_position;
                        continue;
                    }
                    Core::Result<SimpleSelector> part = ParsePart(selector.specificity);
                    if (!part)
                    {
                        return part.GetError();
                    }
                    part->combinator = std::exchange(combinator, Combinator::Descendant);
                    selector.parts.push_back(std::move(*part));
                }
                if (combinator == Combinator::Child)
                {
                    return Unsupported();
                }
                return selector;
            }

        private:
            Core::Error Unsupported() const
            {
                return Core::Error(Core::EngineText::CssUnsupportedSelector, std::string(m_text));
            }

            bool IsAtSpace() const
            {
                return std::isspace(static_cast<unsigned char>(m_text[m_position])) != 0;
            }

            void SkipSpace()
            {
                while (m_position < m_text.size() && IsAtSpace())
                {
                    ++m_position;
                }
            }

            std::string ReadName()
            {
                size_t start = m_position;
                while (m_position < m_text.size() && (std::isalnum(static_cast<unsigned char>(m_text[m_position])) || m_text[m_position] == '-' || m_text[m_position] == '_'))
                {
                    ++m_position;
                }
                return std::string(m_text.substr(start, m_position - start));
            }

            Core::Result<SimpleSelector> ParsePart(int& specificity)
            {
                SimpleSelector part;
                while (m_position < m_text.size() && !IsAtSpace() && m_text[m_position] != ChildCombinator)
                {
                    char prefix = m_text[m_position];
                    if (prefix == Universal)
                    {
                        ++m_position;
                        continue;
                    }
                    bool hasPrefix = prefix == ClassPrefix || prefix == IdPrefix || prefix == PseudoPrefix;
                    m_position += hasPrefix ? 1 : 0;
                    std::string name = ReadName();
                    if (name.empty())
                    {
                        return Unsupported();
                    }
                    if (prefix == ClassPrefix)
                    {
                        part.classes.push_back(std::move(name));
                        specificity += ClassSpecificity;
                    }
                    else if (prefix == IdPrefix)
                    {
                        part.id = std::move(name);
                        specificity += IdSpecificity;
                    }
                    else if (prefix == PseudoPrefix)
                    {
                        std::optional<PseudoClass> pseudo = ParseKeyword<PseudoClass>(PseudoClassKeywords, name);
                        if (!pseudo)
                        {
                            return Core::Error(Core::EngineText::CssUnknownPseudoClass, name);
                        }
                        part.pseudo.push_back(*pseudo);
                        specificity += ClassSpecificity;
                    }
                    else
                    {
                        part.type = std::move(name);
                        specificity += TypeSpecificity;
                    }
                }
                return part;
            }

            std::string_view m_text;
            size_t m_position = 0;
        };
    }

    Core::Result<void> StyleSheet::Parse(std::string_view source)
    {
        std::string text = StripComments(source);
        size_t position = 0;
        uint32_t order = static_cast<uint32_t>(m_rules.size());
        while (true)
        {
            size_t open = text.find('{', position);
            if (open == std::string::npos)
            {
                break;
            }
            size_t close = text.find('}', open);
            if (close == std::string::npos)
            {
                return Core::Error(Core::EngineText::CssMissingBrace);
            }
            StyleRule rule;
            rule.order = order++;
            for (const std::string& selectorText : Core::Split(std::string_view(text).substr(position, open - position), ','))
            {
                std::string trimmed = Core::Trim(selectorText);
                if (trimmed.empty())
                {
                    continue;
                }
                Core::Result<Selector> selector = SelectorParser(trimmed).Parse();
                if (!selector)
                {
                    m_warnings.push_back(selector.GetError().GetText());
                    continue;
                }
                rule.selectors.push_back(std::move(*selector));
            }
            rule.declarations = ParseDeclarations(std::string_view(text).substr(open + 1, close - open - 1), m_warnings);
            if (!rule.selectors.empty())
            {
                m_rules.push_back(std::move(rule));
            }
            position = close + 1;
        }
        return {};
    }

    void StyleSheet::Append(const StyleSheet& other)
    {
        uint32_t base = static_cast<uint32_t>(m_rules.size());
        for (StyleRule rule : other.m_rules)
        {
            rule.order += base;
            m_rules.push_back(std::move(rule));
        }
        m_warnings.insert(m_warnings.end(), other.m_warnings.begin(), other.m_warnings.end());
    }
}
