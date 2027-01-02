#include "Runtime/RenderContext.h"

#include "Core/EngineLayout.h"
#include "Core/FileSystem.h"

namespace DeimosForge::Runtime
{
    namespace
    {
        constexpr RHI::PresentMode WindowPresentMode = RHI::PresentMode::VSync;
    }

    std::unique_ptr<RenderContext> RenderContext::Create(Platform::Window* window, const std::filesystem::path& shaderDirectory)
    {
        std::unique_ptr<RHI::Device> device = RHI::Device::Create();
        if (!device)
        {
            return nullptr;
        }
        std::unique_ptr<RHI::Swapchain> swapchain = window ? device->CreateSwapchain(*window, WindowPresentMode) : nullptr;
        if (window && !swapchain)
        {
            return nullptr;
        }
        std::unique_ptr<RenderContext> context(new RenderContext());
        context->m_device = std::move(device);
        context->m_swapchain = std::move(swapchain);
        context->m_shaders = std::make_unique<Rendering::ShaderLibrary>(*context->m_device, shaderDirectory);
        context->m_resources = std::make_unique<Rendering::GpuResourceCache>(*context->m_device);
        context->m_renderer = std::make_unique<Rendering::Renderer>(*context->m_device, *context->m_shaders, *context->m_resources);
        context->m_overlays = Framework::CameraOverlay::GetFactories().CreateAll(*context->m_device, *context->m_shaders, *context->m_resources);
        return context;
    }

    std::filesystem::path RenderContext::DefaultShaderDirectory()
    {
        return Core::FileSystem::EngineContentDirectory() / Core::EngineLayout::ShadersFolder;
    }

    void RenderContext::DrawOverlays(RHI::CommandList& commands, Framework::Camera& camera, Level::Level& level, RHI::Texture& target, Platform::Window* window)
    {
        for (const std::unique_ptr<Framework::CameraOverlay>& overlay : m_overlays)
        {
            Core::ProfileScope scope(overlay->GetMarker());
            overlay->Draw(commands, camera, level, target, window);
        }
    }

    void RenderContext::OnLevelClosed()
    {
        for (const std::unique_ptr<Framework::CameraOverlay>& overlay : m_overlays)
        {
            overlay->OnLevelClosed();
        }
    }

    RenderContext::~RenderContext()
    {
        m_device->WaitIdle();
        m_overlays.clear();
        m_renderer.reset();
        m_resources.reset();
        m_shaders.reset();
        m_swapchain.reset();
        m_device.reset();
    }
}
