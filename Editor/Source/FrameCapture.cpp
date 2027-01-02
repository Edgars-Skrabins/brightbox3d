#include "FrameCapture.h"

#include "Core/Log.h"
#include "EditorCommandLine.h"
#include "EditorGui.h"
#include "EditorPlaySession.h"
#include "EditorText.h"
#include "Rendering/TextureCapture.h"
#include "Runtime/RunReport.h"

#include <algorithm>

namespace DeimosForge::Editor
{
    void FrameCapture::Configure(const EditorOptions& options)
    {
        m_screenshot = options.screenshot;
        m_playScreenshot = options.playScreenshot;
        bool isOneShot = options.frames < 0 && IsAutomated(options);
        m_frameLimit = isOneShot ? 1 : options.frames;
    }

    bool FrameCapture::CountFrame()
    {
        ++m_frameCount;
        return m_frameLimit > 0 && m_frameCount == m_frameLimit;
    }

    void FrameCapture::Save(RHI::Device& device, RHI::CommandList& commands, const RHI::Swapchain& swapchain, EditorGui& gui, EditorPlaySession& playSession, Runtime::RunReport& report) const
    {
        std::unique_ptr<RHI::Texture> target = CreateTarget(device, swapchain);
        gui.Render(commands, target.get());
        std::unique_ptr<RHI::Texture> playTarget;
        if (playSession.IsActive() && playSession.GetSwapchain() && !m_playScreenshot.empty())
        {
            playTarget = CreateTarget(device, *playSession.GetSwapchain());
            playSession.RenderTo(commands, playTarget.get());
        }
        device.EndFrame({});
        SaveTexture(device, target.get(), m_screenshot, report);
        SaveTexture(device, playTarget.get(), m_playScreenshot, report);
        device.BeginFrame();
    }

    std::unique_ptr<RHI::Texture> FrameCapture::CreateTarget(RHI::Device& device, const RHI::Swapchain& swapchain)
    {
        RHI::TextureDesc desc;
        desc.width = std::max<uint32_t>(swapchain.GetWidth(), 1);
        desc.height = std::max<uint32_t>(swapchain.GetHeight(), 1);
        desc.format = RHI::Format::BGRA8Unorm;
        desc.usage = RHI::TextureUsageRenderTarget | RHI::TextureUsageSampled;
        return device.CreateTexture(desc);
    }

    void FrameCapture::SaveTexture(RHI::Device& device, RHI::Texture* texture, const std::filesystem::path& path, Runtime::RunReport& report)
    {
        if (path.empty())
        {
            return;
        }
        if (!texture || !Rendering::SavePng(device, *texture, path))
        {
            Core::Log::Error(Core::Text(Core::EngineText::ScreenshotFailed, path.string()));
            return;
        }
        report.AddScreenshot(path);
        Core::Log::Info(Text(EditorText::SavedScreenshot, path.string()));
    }
}
