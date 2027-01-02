#include "Rendering/LinePass.h"

#include "Rendering/DebugDraw.h"
#include "Rendering/FrameContext.h"
#include "Rendering/RenderView.h"
#include "Rendering/ShaderLibrary.h"
#include "Shaders/ShaderBindings.h"

#include <cmath>

namespace DeimosForge::Rendering
{
    namespace
    {
        constexpr float GridSpacing = 1.0f;
        constexpr int GridExtent = 100;
        constexpr int GridMajorInterval = 10;
        constexpr float GridHeight = 0.01f;
        constexpr float GridFadeDistance = 80.0f;
        constexpr float NoFade = 0.0f;
        constexpr float MaxVerticalGridLines = 100.0f;

        RHI::VertexLayout LineLayout()
        {
            RHI::VertexLayout layout;
            layout.attributes = {
                { RHI::VertexSemantic::Position, 0, RHI::Format::RGB32Float, 0, 0 },
                { RHI::VertexSemantic::Color, 0, RHI::Format::RGBA8Unorm, 12, 0 }
            };
            layout.strides[0] = sizeof(LineVertex);
            return layout;
        }

        std::vector<LineVertex> BuildVerticalGrid(const RenderView& view)
        {
            float spacing = GridSpacing;
            while (view.orthographicSize / spacing > MaxVerticalGridLines)
            {
                spacing *= static_cast<float>(GridMajorInterval);
            }
            std::vector<LineVertex> grid;
            float halfHeight = view.orthographicSize * 0.5f;
            float halfWidth = halfHeight * static_cast<float>(view.width) / static_cast<float>(view.height);
            float left = view.position.x - halfWidth;
            float right = view.position.x + halfWidth;
            float bottom = view.position.y - halfHeight;
            float top = view.position.y + halfHeight;
            auto colorOf = [&](int64_t index, const Math::Color& axis)
            {
                return (index == 0 ? axis : (index % GridMajorInterval == 0 ? view.gridMajorColor : view.gridColor)).ToRgba8();
            };
            for (int64_t i = static_cast<int64_t>(std::ceil(left / spacing)); static_cast<float>(i) * spacing <= right; ++i)
            {
                float x = static_cast<float>(i) * spacing;
                uint32_t color = colorOf(i, view.gridAxisYColor);
                grid.push_back({ { x, bottom, 0.0f }, color });
                grid.push_back({ { x, top, 0.0f }, color });
            }
            for (int64_t i = static_cast<int64_t>(std::ceil(bottom / spacing)); static_cast<float>(i) * spacing <= top; ++i)
            {
                float y = static_cast<float>(i) * spacing;
                uint32_t color = colorOf(i, view.gridAxisXColor);
                grid.push_back({ { left, y, 0.0f }, color });
                grid.push_back({ { right, y, 0.0f }, color });
            }
            return grid;
        }

        std::vector<LineVertex> BuildGrid(const RenderView& view)
        {
            std::vector<LineVertex> grid;
            if (!view.showGrid)
            {
                return grid;
            }
            if (view.gridPlane == GridPlane::Vertical)
            {
                return BuildVerticalGrid(view);
            }
            Math::Vector3 center(std::round(view.position.x), 0.0f, std::round(view.position.z));
            uint32_t minorColor = view.gridColor.ToRgba8();
            uint32_t majorColor = view.gridMajorColor.ToRgba8();
            uint32_t axisXColor = view.gridAxisXColor.ToRgba8();
            uint32_t axisZColor = view.gridAxisZColor.ToRgba8();
            for (int i = -GridExtent; i <= GridExtent; ++i)
            {
                bool major = (static_cast<int>(center.x) + i) % GridMajorInterval == 0;
                uint32_t color = major ? majorColor : minorColor;
                float x = center.x + i * GridSpacing;
                grid.push_back({ { x, GridHeight, center.z - GridExtent * GridSpacing }, (static_cast<int>(x) == 0) ? axisZColor : color });
                grid.push_back({ { x, GridHeight, center.z + GridExtent * GridSpacing }, (static_cast<int>(x) == 0) ? axisZColor : color });
                bool majorZ = (static_cast<int>(center.z) + i) % GridMajorInterval == 0;
                uint32_t colorZ = majorZ ? majorColor : minorColor;
                float z = center.z + i * GridSpacing;
                grid.push_back({ { center.x - GridExtent * GridSpacing, GridHeight, z }, (static_cast<int>(z) == 0) ? axisXColor : colorZ });
                grid.push_back({ { center.x + GridExtent * GridSpacing, GridHeight, z }, (static_cast<int>(z) == 0) ? axisXColor : colorZ });
            }
            return grid;
        }

        std::vector<LineVertex> VisibleLines(const RenderView& view, DepthTest depthTest)
        {
            std::vector<LineVertex> lines = DebugDraw::GetLines(LineVisibility::EveryView, depthTest);
            if (view.isEditorView)
            {
                const std::vector<LineVertex>& editorLines = DebugDraw::GetLines(LineVisibility::EditorViews, depthTest);
                lines.insert(lines.end(), editorLines.begin(), editorLines.end());
            }
            return lines;
        }
    }

    RHI::Pipeline* LinePass::GetLinePipeline(RHI::Format format, DepthTest depthTest)
    {
        RHI::PipelineDesc desc;
        desc.vertexShader = m_shaders.Get(ShaderProgram::Lines, RHI::ShaderStage::Vertex);
        desc.pixelShader = m_shaders.Get(ShaderProgram::Lines, RHI::ShaderStage::Pixel);
        desc.vertexLayout = LineLayout();
        desc.topology = RHI::PrimitiveTopology::LineList;
        desc.rasterizer.cullMode = RHI::CullMode::None;
        desc.depthStencil.depthTest = depthTest == DepthTest::On;
        desc.depthStencil.depthWrite = false;
        desc.colorFormats = { format };
        desc.depthFormat = DepthFormat;
        desc.blend[0] = RHI::BlendState::AlphaBlend();
        return m_shaders.GetPipeline(ShaderProgram::Lines, desc);
    }

    void LinePass::DrawLines(RHI::CommandList& commands, const std::vector<LineVertex>& lines, RHI::Format format, DepthTest depthTest, float gridFade)
    {
        if (lines.empty())
        {
            return;
        }
        LineConstants constants{};
        Store(constants.params, gridFade, 0.0f, 0.0f, 0.0f);
        commands.SetPipeline(GetLinePipeline(format, depthTest));
        commands.SetConstants(DEIMOS_SLOT_PASS_CONSTANTS, constants);
        commands.SetVertexData(0, lines.data(), lines.size() * sizeof(LineVertex));
        commands.Draw(static_cast<uint32_t>(lines.size()));
    }

    void LinePass::Execute(FrameContext& frame)
    {
        std::vector<LineVertex> grid = BuildGrid(frame.view);
        std::vector<LineVertex> depthTested = VisibleLines(frame.view, DepthTest::On);
        std::vector<LineVertex> overlay = VisibleLines(frame.view, DepthTest::Off);
        if (grid.empty() && depthTested.empty() && overlay.empty())
        {
            return;
        }
        RHI::CommandList& commands = frame.commands;
        RHI::Format format = frame.output->GetFormat();
        RHI::RenderPassDesc pass;
        pass.colors.push_back({ frame.output, 0, 0, RHI::LoadAction::Load });
        pass.depth.texture = frame.targets.depth.get();
        pass.depth.load = RHI::LoadAction::Load;
        pass.debugName = "Lines";
        commands.BeginRenderPass(pass);
        commands.SetConstants(DEIMOS_SLOT_VIEW_CONSTANTS, frame.viewConstants);
        DrawLines(commands, grid, format, DepthTest::On, frame.view.gridPlane == GridPlane::Ground ? GridFadeDistance : NoFade);
        DrawLines(commands, depthTested, format, DepthTest::On, NoFade);
        DrawLines(commands, overlay, format, DepthTest::Off, NoFade);
        commands.EndRenderPass();
    }
}
