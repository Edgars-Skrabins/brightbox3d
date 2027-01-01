#include "UI/CssKeywords.h"
#include "UI/CssProperties.h"
#include "UI/Element.h"
#include "UI/SelectorMatching.h"
#include "UI/StyleSheet.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

using namespace DeimosForge::UI;

namespace
{
    template <typename Value>
    void ExpectEveryKeywordParses(CssProperty property, std::span<const CssKeyword<Value>> keywords, Value ComputedStyle::* field)
    {
        for (const CssKeyword<Value>& keyword : keywords)
        {
            std::optional<CssDeclaration> declaration = ParseDeclaration(property, keyword.name);
            ASSERT_TRUE(declaration) << CssPropertyName(property) << ": " << keyword.name;
            ComputedStyle style;
            declaration->apply(style);
            EXPECT_EQ(style.*field, keyword.value) << CssPropertyName(property) << ": " << keyword.name;
        }
    }

    ComputedStyle Apply(const std::string& declarations)
    {
        std::vector<std::string> warnings;
        ComputedStyle style;
        for (const CssDeclaration& declaration : ParseDeclarations(declarations, warnings))
        {
            declaration.apply(style);
        }
        EXPECT_TRUE(warnings.empty());
        return style;
    }

    Element* AddElement(Element& parent, const char* type, const char* styleClass)
    {
        auto element = std::make_unique<Element>(ElementType::Panel, type);
        element->AddClass(styleClass);
        return parent.AddChild(std::move(element));
    }

    bool MatchesText(const std::string& selector, const Element& element)
    {
        StyleSheet sheet;
        EXPECT_TRUE(sheet.Parse(selector + " { color: red; }"));
        EXPECT_TRUE(sheet.GetWarnings().empty()) << selector;
        return sheet.GetRules().size() == 1 && Matches(sheet.GetRules()[0].selectors[0], element);
    }
}

TEST(CssTests, EveryKeywordParses)
{
    ExpectEveryKeywordParses<Display>(CssProperty::Display, DisplayKeywords, &ComputedStyle::display);
    ExpectEveryKeywordParses<FlexDirection>(CssProperty::FlexDirection, FlexDirectionKeywords, &ComputedStyle::flexDirection);
    ExpectEveryKeywordParses<Justify>(CssProperty::JustifyContent, JustifyKeywords, &ComputedStyle::justifyContent);
    ExpectEveryKeywordParses<Align>(CssProperty::AlignItems, AlignKeywords, &ComputedStyle::alignItems);
    ExpectEveryKeywordParses<Align>(CssProperty::AlignSelf, AlignKeywords, &ComputedStyle::alignSelf);
    ExpectEveryKeywordParses<Align>(CssProperty::AlignContent, AlignKeywords, &ComputedStyle::alignContent);
    ExpectEveryKeywordParses<FlexWrap>(CssProperty::FlexWrap, FlexWrapKeywords, &ComputedStyle::flexWrap);
    ExpectEveryKeywordParses<PositionType>(CssProperty::Position, PositionKeywords, &ComputedStyle::position);
    ExpectEveryKeywordParses<Overflow>(CssProperty::Overflow, OverflowKeywords, &ComputedStyle::overflow);
    ExpectEveryKeywordParses<TextAlign>(CssProperty::TextAlign, TextAlignKeywords, &ComputedStyle::textAlign);
}

TEST(CssTests, EveryPropertyNameIsFound)
{
    for (int index = 0; index < static_cast<int>(CssProperty::Count); ++index)
    {
        CssProperty property = static_cast<CssProperty>(index);
        EXPECT_EQ(FindCssProperty(CssPropertyName(property)), property);
    }
}

TEST(CssTests, ShorthandsAndValuesApply)
{
    ComputedStyle style = Apply("flex: 2 0 10px; padding: 1px 2px 3px; margin-left: 5%; border: 2px #ff0000; JUSTIFY-CONTENT: CENTER");
    EXPECT_FLOAT_EQ(style.flexGrow, 2.0f);
    EXPECT_FLOAT_EQ(style.flexShrink, 0.0f);
    EXPECT_EQ(style.flexBasis.unit, LengthUnit::Pixels);
    EXPECT_FLOAT_EQ(style.padding[BoxLeft].value, 2.0f);
    EXPECT_FLOAT_EQ(style.padding[BoxBottom].value, 3.0f);
    EXPECT_EQ(style.margin[BoxLeft].unit, LengthUnit::Percent);
    EXPECT_FLOAT_EQ(style.borderWidth, 2.0f);
    EXPECT_FLOAT_EQ(style.borderColor.r, 1.0f);
    EXPECT_EQ(style.justifyContent, Justify::Center);
}

TEST(CssTests, UnknownPropertyAndKeywordAreReported)
{
    std::vector<std::string> warnings;
    std::vector<CssDeclaration> declarations = ParseDeclarations("colour: red; justify-content: middle; color: blue", warnings);
    EXPECT_EQ(declarations.size(), 1u);
    ASSERT_EQ(warnings.size(), 2u);
    EXPECT_NE(warnings[0].find("colour"), std::string::npos);
    EXPECT_NE(warnings[1].find("middle"), std::string::npos);
}

TEST(CssTests, UnknownPseudoClassIsReported)
{
    StyleSheet sheet;
    ASSERT_TRUE(sheet.Parse("Button:wobble { color: red; } Button:hover { color: blue; }"));
    ASSERT_EQ(sheet.GetWarnings().size(), 1u);
    EXPECT_NE(sheet.GetWarnings()[0].find("wobble"), std::string::npos);
    EXPECT_EQ(sheet.GetRules()[0].selectors[0].parts[0].pseudo, std::vector<PseudoClass>{ PseudoClass::Hover });
}

TEST(CssTests, InvalidValuesAreRejectedAndReported)
{
    for (const char* text : { "width: 10quux", "width: ", "opacity: half", "opacity: nan", "padding: 1px two", "padding: 1px 2px 3px 4px 5px", "margin-left: 5%%", "flex: 1 x", "border: 2pt red", "border: #ggg", "color: #12345g", "color: #xyz", "color: rgb(1, 2)", "color: rgb(1, 2, three)", "font-size: big" })
    {
        std::vector<std::string> warnings;
        EXPECT_TRUE(ParseDeclarations(text, warnings).empty()) << text;
        EXPECT_EQ(warnings.size(), 1u) << text;
    }
}

TEST(CssTests, ValidNumbersAndColorsStillParse)
{
    ComputedStyle style = Apply("opacity: .5; width: 12; flex: 1\t0  5%; border: 1px solid rgba(0, 255, 0, 1); color: rgba(255, 0, 0, 0.5)");
    EXPECT_FLOAT_EQ(style.opacity, 0.5f);
    EXPECT_FLOAT_EQ(style.width.value, 12.0f);
    EXPECT_FLOAT_EQ(style.flexShrink, 0.0f);
    EXPECT_EQ(style.flexBasis.unit, LengthUnit::Percent);
    EXPECT_FLOAT_EQ(style.borderWidth, 1.0f);
    EXPECT_FLOAT_EQ(style.borderColor.g, 1.0f);
    EXPECT_FLOAT_EQ(style.color.r, 1.0f);
    EXPECT_FLOAT_EQ(style.color.a, 0.5f);
}

TEST(CssTests, ChildAndDescendantSelectorsMatch)
{
    Element root(ElementType::Panel, "Screen");
    Element* outer = AddElement(root, "Panel", "a");
    Element* middle = AddElement(*outer, "Panel", "b");
    Element* inner = AddElement(*middle, "Panel", "b");
    Element* leaf = AddElement(*inner, "Button", "c");
    for (const char* selector : { "Panel > Button", "Panel>Button", ".b >.c", ".a .c", ".a\n.c", ".a\t.c", ".a\r\n  .c", ".a > .b .c", "Screen > .a > .b > .b > .c", ".a > * > * > .c" })
    {
        EXPECT_TRUE(MatchesText(selector, *leaf)) << selector;
    }
    for (const char* selector : { ".a > .c", "Screen > Button", ".a > .b > .c", ".c .b" })
    {
        EXPECT_FALSE(MatchesText(selector, *leaf)) << selector;
    }
}

TEST(CssTests, UnsupportedSelectorsAreReportedAndDropped)
{
    for (const char* selector : { ".a + .b", ".a ~ .b", ".a[name]", "> .a", ".a >", ".a > > .b", ".", "#", "Button:hover(2)" })
    {
        StyleSheet sheet;
        ASSERT_TRUE(sheet.Parse(std::string(selector) + ", .kept { color: red; }"));
        EXPECT_EQ(sheet.GetWarnings().size(), 1u) << selector;
        ASSERT_EQ(sheet.GetRules().size(), 1u) << selector;
        ASSERT_EQ(sheet.GetRules()[0].selectors.size(), 1u) << selector;
        EXPECT_EQ(sheet.GetRules()[0].selectors[0].parts[0].classes, std::vector<std::string>{ "kept" }) << selector;
    }
}

TEST(CssTests, PixelPropertiesRefuseOtherUnits)
{
    for (const char* declaration : { "font-size: 50%", "gap: auto", "border-width: 10%", "border-radius: 50%", "border: 10% red" })
    {
        StyleSheet sheet;
        ASSERT_TRUE(sheet.Parse(std::string(".a { ") + declaration + "; }"));
        EXPECT_EQ(sheet.GetWarnings().size(), 1u) << declaration;
    }
    StyleSheet sheet;
    ASSERT_TRUE(sheet.Parse(".a { font-size: 12px; gap: 4; border: 2px red; width: 50%; margin: auto; }"));
    EXPECT_TRUE(sheet.GetWarnings().empty());
}
