#pragma once

#include "Framework/CameraOverlay.h"
#include "Platform/Window.h"
#include "Rendering/GpuResourceCache.h"
#include "Rendering/Renderer.h"
#include "Rendering/ShaderLibrary.h"
#include "RHI/Device.h"

#include <filesystem>
#include <memory>
#include <vector>

namespace DeimosForge::Runtime
{
    class RenderContext
    {
    public:
        static std::unique_ptr<RenderContext> Create(Platform::Window* window, const std::filesystem::path& shaderDirectory, RHI::PresentMode presentMode = RHI::PresentMode::VSync);
        static std::filesystem::path DefaultShaderDirectory();

        ~RenderContext();
        RenderContext(const RenderContext&) = delete;
        RenderContext& operator=(const RenderContext&) = delete;

        RHI::Device& GetDevice() { return *m_device; }
        RHI::Swapchain* GetSwapchain() { return m_swapchain.get(); }
        Rendering::ShaderLibrary& GetShaders() { return *m_shaders; }
        Rendering::GpuResourceCache& GetResources() { return *m_resources; }
        Rendering::Renderer& GetRenderer() { return *m_renderer; }

        void DrawOverlays(RHI::CommandList& commands, Framework::Camera& camera, Level::Level& level, RHI::Texture& target, Platform::Window* window);
        void OnLevelClosed();

    private:
        RenderContext() = default;

        std::unique_ptr<RHI::Device> m_device;
        std::unique_ptr<RHI::Swapchain> m_swapchain;
        std::unique_ptr<Rendering::ShaderLibrary> m_shaders;
        std::unique_ptr<Rendering::GpuResourceCache> m_resources;
        std::unique_ptr<Rendering::Renderer> m_renderer;
        std::vector<std::unique_ptr<Framework::CameraOverlay>> m_overlays;
    };
}
