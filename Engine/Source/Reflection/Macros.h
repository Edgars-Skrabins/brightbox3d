#pragma once

#include "Reflection/Metadata.h"

#define BRIGHT_REFLECTION_METADATA(MetadataType, ...) \
    static_assert(::DeimosForge::Reflection::Validate([]() { using namespace ::DeimosForge::Reflection::Specifiers; return ::DeimosForge::Reflection::MetadataType{ __VA_ARGS__ }; }()), "Invalid reflection metadata")

#define BrightClass(...) BRIGHT_REFLECTION_METADATA(ClassMetadata, __VA_ARGS__);
#define BrightEnum(...) BRIGHT_REFLECTION_METADATA(EnumMetadata, __VA_ARGS__);
#define BrightProperty(...) BRIGHT_REFLECTION_METADATA(PropertyMetadata, __VA_ARGS__);
#define BrightUIProperty(...) BRIGHT_REFLECTION_METADATA(UIPropertyMetadata, __VA_ARGS__);

#define BrightBody() \
public: \
    static const ::DeimosForge::Reflection::TypeInfo& StaticType(); \
    const ::DeimosForge::Reflection::TypeInfo& GetType() const override; \
    static ::DeimosForge::Reflection::ClassMetadata BrightClassMetadata(); \
    static void BrightRegisterProperties(::DeimosForge::Reflection::TypeInfo& type); \
    template <typename> \
    friend struct ::DeimosForge::Reflection::TypeBuilder; \
\
private:
