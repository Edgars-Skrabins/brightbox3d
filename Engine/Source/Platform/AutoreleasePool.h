#pragma once

namespace BrightBox3D::Platform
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
