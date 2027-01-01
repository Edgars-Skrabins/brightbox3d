#pragma once

#include "RHI/Device.h"

#include <filesystem>
#include <memory>

namespace DeimosForge::Runtime
{
    class RunReport;
}

namespace DeimosForge::Editor
{
    class EditorGui;
    class EditorPlaySession;
    struct EditorOptions;

    class FrameCapture
    {
    public:
        void Configure(const EditorOptions& options);
        bool CountFrame();
        void Save(RHI::Device& device, RHI::CommandList& commands, const RHI::Swapchain& swapchain, EditorGui& gui, EditorPlaySession& playSession, Runtime::RunReport& report) const;

    private:
        static std::unique_ptr<RHI::Texture> CreateTarget(RHI::Device& device, const RHI::Swapchain& swapchain);
        static void SaveTexture(RHI::Device& device, RHI::Texture* texture, const std::filesystem::path& path, Runtime::RunReport& report);

        std::filesystem::path m_screenshot;
        std::filesystem::path m_playScreenshot;
        int m_frameLimit = -1;
        int m_frameCount = 0;
    };
}
