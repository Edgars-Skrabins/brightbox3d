#include "Rendering/ShaderLibrary.h"

#include "Core/EngineLayout.h"
#include "Core/EngineText.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "RHI/ShaderCompiler.h"

namespace DeimosForge::Rendering
{
    ShaderLibrary::ShaderLibrary(RHI::Device& device, std::filesystem::path directory) : m_device(device), m_directory(std::move(directory))
    {
        for (size_t index = 0; index < m_files.size(); ++index)
        {
            const ShaderProgramInfo& info = GetShaderProgramInfo(static_cast<ShaderProgram>(index));
            std::filesystem::path folder = info.package ? Core::FileSystem::PackageContentDirectory(info.package) / Core::EngineLayout::ShadersFolder : m_directory;
            m_files[index] = (folder / info.file).generic_string();
        }
    }

    size_t ShaderLibrary::ShaderKeyHash::operator()(const ShaderKey& key) const
    {
        std::hash<std::string> hashText;
        size_t hash = hashText(key.file);
        hash = hash * 31 + hashText(key.entryPoint);
        hash = hash * 31 + static_cast<size_t>(key.stage);
        for (const auto& [name, value] : key.defines)
        {
            hash = hash * 31 + hashText(name);
            hash = hash * 31 + hashText(value);
        }
        return hash;
    }

    RHI::Shader* ShaderLibrary::Get(ShaderProgram program, RHI::ShaderStage stage)
    {
        const ShaderProgramInfo& info = GetShaderProgramInfo(program);
        return Get(m_files[static_cast<size_t>(program)], stage == RHI::ShaderStage::Vertex ? info.vertexEntry : info.pixelEntry, stage);
    }

    RHI::Shader* ShaderLibrary::Get(const std::string& file, const std::string& entryPoint, RHI::ShaderStage stage, const ShaderDefines& defines)
    {
        ShaderKey key{ file, entryPoint, stage, defines };
        auto it = m_shaders.find(key);
        if (it != m_shaders.end())
        {
            return it->second.get();
        }

        auto source = m_sources.find(file);
        if (source == m_sources.end())
        {
            Core::Result<std::string> text = RHI::ShaderCompiler::Preprocess(file, m_directory);
            if (!text)
            {
                Core::Log::Error(Core::Text(Core::EngineText::ShaderLoadFailed, file, text.GetError().GetText()));
                m_shaders[key] = nullptr;
                return nullptr;
            }
            source = m_sources.emplace(file, std::move(*text)).first;
        }

        RHI::ShaderDesc desc;
        desc.source = source->second;
        desc.entryPoint = entryPoint;
        desc.stage = stage;
        desc.defines = defines;
        desc.debugName = std::filesystem::path(file).filename().string() + ":" + entryPoint;
        Core::Result<std::unique_ptr<RHI::Shader>> shader = m_device.CreateShader(desc);
        if (!shader)
        {
            Core::Log::Write(Core::LogLevel::Error, Core::Text(Core::EngineText::ShaderCompileFailed, desc.debugName, shader.GetError().GetText()), Core::LogSource::Engine, Core::LogCategory::Shader, file, 0);
            m_shaders[key] = nullptr;
            return nullptr;
        }
        RHI::Shader* raw = shader.GetValue().get();
        m_shaders[key] = std::move(*shader);
        return raw;
    }

    RHI::Pipeline* ShaderLibrary::GetPipeline(ShaderProgram program, const RHI::PipelineDesc& desc)
    {
        PipelineKey key(program, desc);
        auto it = m_pipelines.find(key);
        if (it != m_pipelines.end())
        {
            return it->second.get();
        }
        if (!desc.vertexShader || !desc.pixelShader)
        {
            m_pipelines[key] = nullptr;
            return nullptr;
        }
        RHI::PipelineDesc named = desc;
        named.debugName = GetShaderProgramInfo(program).name;
        Core::Result<std::unique_ptr<RHI::Pipeline>> pipeline = m_device.CreatePipeline(named);
        if (!pipeline)
        {
            Core::Log::Error(Core::Text(Core::EngineText::PipelineFailed, named.debugName, pipeline.GetError().GetText()));
            m_pipelines[key] = nullptr;
            return nullptr;
        }
        RHI::Pipeline* raw = pipeline.GetValue().get();
        m_pipelines[key] = std::move(*pipeline);
        return raw;
    }

    void ShaderLibrary::Clear()
    {
        m_pipelines.clear();
        m_shaders.clear();
        m_sources.clear();
        ++m_revision;
    }
}
