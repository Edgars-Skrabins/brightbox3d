#include "Platform/AutoreleasePool.h"

#include <gtest/gtest.h>

#if defined(__APPLE__)
#include <objc/runtime.h>

extern "C" id objc_autorelease(id object);
extern "C" id objc_initWeak(id* location, id object);
extern "C" id objc_loadWeakRetained(id* location);
extern "C" void objc_destroyWeak(id* location);

using namespace BrightBox3D;

TEST(AutoreleasePoolTests, ReleasesObjectsWhenTheScopeEnds)
{
    id weak = nullptr;
    {
        Platform::AutoreleasePool pool;
        id object = class_createInstance(reinterpret_cast<Class>(objc_getClass("NSObject")), 0);
        ASSERT_NE(object, nullptr);
        objc_initWeak(&weak, object);
        objc_autorelease(object);
    }
    EXPECT_EQ(objc_loadWeakRetained(&weak), nullptr);
    objc_destroyWeak(&weak);
}
#endif
