#pragma once

#include "PlaySession.h"
#include "Platform/Window.h"
#include "RHI/Device.h"
#include "Runtime/InputScript.h"

#include <filesystem>
#include <memory>
#include <optional>

namespace DeimosForge::Rendering
{
    class Renderer;
}

namespace DeimosForge::Editor
{
    class EditorApplication;

    class EditorPlaySession : public PlaySession
    {
    public:
        EditorPlaySession(EditorContext& context, EditorApplication& application);
        ~EditorPlaySession() override;

        bool LoadInputScript(const std::filesystem::path& path);
        bool Start() override;
        void Tick(float deltaTime) override;
        void Render(RHI::CommandList& commands);
        void FinishFrame();
        void RenderTo(RHI::CommandList& commands, RHI::Texture* target);
        RHI::Swapchain* GetSwapchain() const { return m_swapchain.get(); }
        bool WantsStop() const override { return m_wantsStop || PlaySession::WantsStop(); }
        Platform::Window* GetWindow() const { return m_window.get(); }
        void FocusWindow();

    protected:
        bool IsAutomated() const override;
        void ReleaseView() override;

    private:
        void RenderLevel(RHI::CommandList& commands, RHI::Texture& backbuffer);

        EditorApplication& m_application;
        std::unique_ptr<Platform::Window> m_window;
        std::unique_ptr<RHI::Swapchain> m_swapchain;
        std::optional<Runtime::InputScript> m_inputScript;
        int m_frame = 0;
        bool m_wantsStop = false;
        bool m_hasRenderFault = false;
    };
}
