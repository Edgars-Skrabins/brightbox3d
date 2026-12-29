#pragma once

#include "RHI/Device.h"

#include <filesystem>
#include <memory>

namespace BrightBox3D::Editor
{
    class EditorGui;
    class EditorPlaySession;
    struct EditorOptions;

    class FrameCapture
    {
    public:
        void Configure(const EditorOptions& options);
        void SetFrameLimit(int frames) { m_frameLimit = frames; }
        bool HasFrameLimit() const { return m_frameLimit >= 0; }
        void RestartCount() { m_frameCount = 0; }
        bool CountFrame();
        void Save(RHI::Device& device, RHI::CommandList& commands, const RHI::Swapchain& swapchain, EditorGui& gui, EditorPlaySession& playSession) const;

    private:
        static std::unique_ptr<RHI::Texture> CreateTarget(RHI::Device& device, const RHI::Swapchain& swapchain);
        static void SaveTexture(RHI::Device& device, RHI::Texture* texture, const std::filesystem::path& path);

        std::filesystem::path m_screenshot;
        std::filesystem::path m_playScreenshot;
        int m_frameLimit = -1;
        int m_frameCount = 0;
    };
}
