#include "Sprites/SpritePass.h"

#include "Rendering/FrameContext.h"
#include "Rendering/GpuResourceCache.h"
#include "Rendering/ShaderLibrary.h"
#include "Shaders/ShaderBindings.h"

#include <cstddef>

namespace DeimosForge::Sprites
{
    namespace
    {
        constexpr uint32_t MaxBatchSprites = 1024;
        struct SpriteConstants
        {
            Math::Matrix4 world;
            float color[4];
            float params[4];
        };

        constexpr uint16_t QuadIndices[IndicesPerSprite] = { 0, 1, 2, 0, 2, 3 };

        RHI::VertexLayout SpriteLayout()
        {
            RHI::VertexLayout layout;
            layout.attributes = {
                { RHI::VertexSemantic::Position, 0, RHI::Format::RGB32Float, offsetof(SpriteVertex, position), 0 },
                { RHI::VertexSemantic::TexCoord, 0, RHI::Format::RG32Float, offsetof(SpriteVertex, uv), 0 },
                { RHI::VertexSemantic::Color, 0, RHI::Format::RGBA32Float, offsetof(SpriteVertex, color), 0 }
            };
            layout.strides[0] = sizeof(SpriteVertex);
            return layout;
        }
    }

    SpritePass::SpritePass(const Rendering::RenderPassResources& resources, const std::vector<SpriteItem>& items) : Rendering::RenderPass(resources), m_items(items)
    {
        std::vector<uint16_t> indices;
        indices.reserve(MaxBatchSprites * IndicesPerSprite);
        for (uint32_t sprite = 0; sprite < MaxBatchSprites; ++sprite)
        {
            for (uint16_t index : QuadIndices)
            {
                indices.push_back(static_cast<uint16_t>(sprite * VerticesPerSprite + index));
            }
        }
        m_indices = m_device.CreateBuffer({ indices.size() * sizeof(uint16_t), RHI::BufferUsage::Index, false, "SpriteIndices" }, indices.data());
    }

    RHI::Pipeline* SpritePass::GetSpritePipeline()
    {
        RHI::PipelineDesc desc;
        desc.vertexShader = m_shaders.Get(Rendering::ShaderProgram::Sprite, RHI::ShaderStage::Vertex);
        desc.pixelShader = m_shaders.Get(Rendering::ShaderProgram::Sprite, RHI::ShaderStage::Pixel);
        desc.vertexLayout = SpriteLayout();
        desc.rasterizer.cullMode = RHI::CullMode::None;
        desc.depthStencil.depthTest = true;
        desc.depthStencil.depthWrite = false;
        desc.colorFormats = { Rendering::SceneColorFormat };
        desc.depthFormat = Rendering::DepthFormat;
        desc.blend[0] = RHI::BlendState::Premultiplied();
        return m_shaders.GetPipeline(Rendering::ShaderProgram::Sprite, desc);
    }

    void SpritePass::BindMaterial(RHI::CommandList& commands, const SpriteItem& item)
    {
        const SpriteMaterial& material = item.material;
        SpriteConstants constants{};
        constants.world = item.chunk ? item.world : Math::Matrix4();
        Rendering::StoreColor(constants.color, item.color, item.color.a);
        Rendering::Store(constants.params, material.isLit ? 1.0f : 0.0f, material.normalMap ? 1.0f : 0.0f, 0.0f, 0.0f);
        commands.SetConstants(DEIMOS_SLOT_OBJECT_CONSTANTS, constants);
        commands.SetTexture(DEIMOS_SLOT_BASE_COLOR_MAP, material.texture);
        commands.SetTexture(DEIMOS_SLOT_NORMAL_MAP, material.normalMap ? material.normalMap : m_resources.GetFlatNormalTexture());
        commands.SetSampler(DEIMOS_SLOT_BASE_COLOR_SAMPLER, material.sampler);
    }

    void SpritePass::DrawSprites(RHI::CommandList& commands, uint32_t count)
    {
        commands.DrawIndexed(count * IndicesPerSprite);
        ++m_statistics.drawCalls;
    }

    void SpritePass::Execute(Rendering::FrameContext& frame)
    {
        if (m_items.empty())
        {
            return;
        }
        RHI::CommandList& commands = frame.commands;
        RHI::RenderPassDesc pass;
        pass.colors.push_back({ frame.targets.sceneColor.get(), 0, 0, RHI::LoadAction::Load });
        pass.depth.texture = frame.targets.depth.get();
        pass.depth.load = RHI::LoadAction::Load;
        pass.debugName = "Sprites";
        commands.BeginRenderPass(pass);
        frame.lighting.Bind(commands, frame.viewConstants, m_resources);
        if (RHI::Pipeline* pipeline = GetSpritePipeline())
        {
            commands.SetPipeline(pipeline);
            commands.SetIndexBuffer(m_indices.get(), RHI::IndexFormat::UInt16);
            for (size_t index = 0; index < m_items.size();)
            {
                const SpriteItem& first = m_items[index];
                BindMaterial(commands, first);
                if (first.chunk)
                {
                    commands.SetVertexBuffer(0, first.chunk);
                    DrawSprites(commands, first.chunkSprites);
                    ++index;
                    continue;
                }
                m_batch.clear();
                while (index < m_items.size() && !m_items[index].chunk && m_items[index].material == first.material && m_batch.size() < MaxBatchSprites * VerticesPerSprite)
                {
                    m_batch.insert(m_batch.end(), std::begin(m_items[index].vertices), std::end(m_items[index].vertices));
                    ++index;
                }
                commands.SetVertexData(0, m_batch.data(), m_batch.size() * sizeof(SpriteVertex));
                DrawSprites(commands, static_cast<uint32_t>(m_batch.size() / VerticesPerSprite));
            }
        }
        commands.EndRenderPass();
    }
}
