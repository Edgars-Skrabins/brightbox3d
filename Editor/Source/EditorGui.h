#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

namespace BrightBox3D::Platform
{
    class Window;
}

namespace BrightBox3D::Rendering
{
    class ShaderLibrary;
}

namespace BrightBox3D::RHI
{
    class CommandList;
    class Device;
    class Texture;
}

namespace BrightBox3D::Editor
{
    class ImGuiPlatform;
    class ImGuiRenderer;

    class EditorGui
    {
    public:
        EditorGui(Platform::Window& window, RHI::Device& device, Rendering::ShaderLibrary& shaders, const std::filesystem::path& layoutPath);
        ~EditorGui();

        EditorGui(const EditorGui&) = delete;
        EditorGui& operator=(const EditorGui&) = delete;

        void BeginFrame(float deltaTime);
        void EndFrame();
        void Render(RHI::CommandList& commands, RHI::Texture* target);

    private:
        void ApplyTheme();

        std::string m_layoutPath;
        std::unique_ptr<ImGuiPlatform> m_platform;
        std::unique_ptr<ImGuiRenderer> m_renderer;
        uint32_t m_themeRevision = 0;
    };
}
