#pragma once

namespace DeimosForge::Platform
{
    class AutoreleasePool
    {
    public:
        AutoreleasePool();
        ~AutoreleasePool();

        AutoreleasePool(const AutoreleasePool&) = delete;
        AutoreleasePool& operator=(const AutoreleasePool&) = delete;

    private:
        void* m_pool = nullptr;
    };
}
