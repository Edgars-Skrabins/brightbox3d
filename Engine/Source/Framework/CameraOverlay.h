#pragma once

#include "Core/FactoryList.h"
#include "Core/Profiler.h"

namespace DeimosForge::RHI
{
    class CommandList;
    class Device;
    class Texture;
}

namespace DeimosForge::Platform
{
    class Window;
}

namespace DeimosForge::Level
{
    class Level;
}

namespace DeimosForge::Rendering
{
    class GpuResourceCache;
    class ShaderLibrary;
}

namespace DeimosForge::Framework
{
    class Camera;

    class CameraOverlay
    {
    public:
        using Factories = Core::FactoryList<CameraOverlay, RHI::Device&, Rendering::ShaderLibrary&, Rendering::GpuResourceCache&>;

        static Factories& GetFactories();

        virtual ~CameraOverlay() = default;

        virtual Core::ProfileMarker GetMarker() const = 0;
        virtual void Draw(RHI::CommandList& commands, Camera& camera, Level::Level& level, RHI::Texture& target, Platform::Window* window) = 0;
        virtual void OnLevelClosed() = 0;
    };
}
