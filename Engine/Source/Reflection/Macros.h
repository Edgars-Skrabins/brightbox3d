#pragma once

#include "Reflection/Metadata.h"

#define DEIMOS_REFLECTION_METADATA(MetadataType, ...) \
    static_assert(::DeimosForge::Reflection::Validate([]() { using namespace ::DeimosForge::Reflection::Specifiers; return ::DeimosForge::Reflection::MetadataType{ __VA_ARGS__ }; }()), "Invalid reflection metadata")

#define DeimosClass(...) DEIMOS_REFLECTION_METADATA(ClassMetadata, __VA_ARGS__);
#define DeimosEnum(...) DEIMOS_REFLECTION_METADATA(EnumMetadata, __VA_ARGS__);
#define DeimosProperty(...) DEIMOS_REFLECTION_METADATA(PropertyMetadata, __VA_ARGS__);
#define DeimosUIProperty(...) DEIMOS_REFLECTION_METADATA(UIPropertyMetadata, __VA_ARGS__);

#define DeimosBody() \
public: \
    static const ::DeimosForge::Reflection::TypeInfo& StaticType(); \
    const ::DeimosForge::Reflection::TypeInfo& GetType() const override; \
    static ::DeimosForge::Reflection::ClassMetadata DeimosClassMetadata(); \
    static void DeimosRegisterProperties(::DeimosForge::Reflection::TypeInfo& type); \
    template <typename> \
    friend struct ::DeimosForge::Reflection::TypeBuilder; \
\
private:
