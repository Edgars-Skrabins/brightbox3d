#include "Platform/AutoreleasePool.h"

#if defined(__APPLE__)
extern "C" void* objc_autoreleasePoolPush();
extern "C" void objc_autoreleasePoolPop(void* pool);
#endif

namespace DeimosForge::Platform
{
#if defined(__APPLE__)
    AutoreleasePool::AutoreleasePool() : m_pool(objc_autoreleasePoolPush())
    {
    }

    AutoreleasePool::~AutoreleasePool()
    {
        objc_autoreleasePoolPop(m_pool);
    }
#else
    AutoreleasePool::AutoreleasePool() = default;
    AutoreleasePool::~AutoreleasePool() = default;
#endif
}
