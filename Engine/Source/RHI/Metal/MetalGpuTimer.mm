#include "RHI/Metal/MetalGpuTimer.h"

#include "Core/Profiler.h"

#include <utility>

namespace DeimosForge::RHI
{
    namespace
    {
        constexpr NSUInteger MaxTimedPasses = 256;
        constexpr NSUInteger SamplesPerStage = 2;
        constexpr NSUInteger SamplesPerPass = 2 * SamplesPerStage;
        constexpr double MillisecondsPerNanosecond = 1e-6;
        constexpr double MillisecondsPerSecond = 1000.0;

        uint64_t StageTicks(const MTLCounterResultTimestamp* samples)
        {
            uint64_t start = samples[0].timestamp;
            uint64_t end = samples[1].timestamp;
            return start != MTLCounterErrorValue && end != MTLCounterErrorValue && end > start ? end - start : 0;
        }

        std::vector<Core::ProfileGpuPass> ReadPasses(id<MTLCounterSampleBuffer> sampleBuffer, const std::vector<std::string>& names, double millisecondsPerTick)
        {
            std::vector<Core::ProfileGpuPass> passes;
            NSData* data = names.empty() ? nil : [sampleBuffer resolveCounterRange:NSMakeRange(0, names.size() * SamplesPerPass)];
            if (!data)
            {
                return passes;
            }
            const auto* samples = static_cast<const MTLCounterResultTimestamp*>(data.bytes);
            for (size_t index = 0; index < names.size(); ++index)
            {
                const MTLCounterResultTimestamp* vertexStage = samples + index * SamplesPerPass;
                if (uint64_t ticks = StageTicks(vertexStage) + StageTicks(vertexStage + SamplesPerStage))
                {
                    passes.push_back({ names[index], static_cast<double>(ticks) * millisecondsPerTick });
                }
            }
            return passes;
        }
    }

    void MetalGpuTimer::Initialize(id<MTLDevice> device)
    {
        m_device = device;
        if (![device supportsCounterSampling:MTLCounterSamplingPointAtStageBoundary])
        {
            return;
        }
        for (id<MTLCounterSet> counters in device.counterSets)
        {
            if ([counters.name isEqualToString:MTLCommonCounterSetTimestamp])
            {
                m_timestamps = counters;
            }
        }
        [device sampleTimestamps:&m_startCpuTime gpuTimestamp:&m_startGpuTime];
    }

    id<MTLCounterSampleBuffer> MetalGpuTimer::CreateSampleBuffer() const
    {
        if (!m_timestamps)
        {
            return nil;
        }
        MTLCounterSampleBufferDescriptor* descriptor = [[MTLCounterSampleBufferDescriptor alloc] init];
        descriptor.counterSet = m_timestamps;
        descriptor.sampleCount = MaxTimedPasses * SamplesPerPass;
        descriptor.storageMode = MTLStorageModeShared;
        return [m_device newCounterSampleBufferWithDescriptor:descriptor error:nil];
    }

    void MetalGpuTimer::BeginFrame(uint32_t frame)
    {
        m_isRecording = Core::Profiler::IsRecording();
        m_current = nil;
        m_passes.clear();
        if (!m_isRecording)
        {
            return;
        }
        m_frameNumber = Core::Profiler::BeginGpuFrame();
        id<MTLCounterSampleBuffer> __strong& sampleBuffer = m_sampleBuffers[frame % FramesInFlight];
        if (!sampleBuffer)
        {
            sampleBuffer = CreateSampleBuffer();
        }
        m_current = sampleBuffer;
    }

    void MetalGpuTimer::SamplePass(MTLRenderPassDescriptor* pass, const std::string& name)
    {
        if (!m_current || m_passes.size() == MaxTimedPasses)
        {
            return;
        }
        NSUInteger firstSample = m_passes.size() * SamplesPerPass;
        MTLRenderPassSampleBufferAttachmentDescriptor* samples = pass.sampleBufferAttachments[0];
        samples.sampleBuffer = m_current;
        samples.startOfVertexSampleIndex = firstSample;
        samples.endOfVertexSampleIndex = firstSample + 1;
        samples.startOfFragmentSampleIndex = firstSample + SamplesPerStage;
        samples.endOfFragmentSampleIndex = firstSample + SamplesPerStage + 1;
        m_passes.push_back(name);
    }

    void MetalGpuTimer::EndFrame(id<MTLCommandBuffer> commandBuffer)
    {
        if (!m_isRecording)
        {
            return;
        }
        id<MTLDevice> device = m_device;
        id<MTLCounterSampleBuffer> sampleBuffer = m_current;
        MTLTimestamp startCpuTime = m_startCpuTime;
        MTLTimestamp startGpuTime = m_startGpuTime;
        uint64_t number = m_frameNumber;
        std::vector<std::string> names = std::move(m_passes);
        [commandBuffer addCompletedHandler:^(id<MTLCommandBuffer> completed) {
            MTLTimestamp cpuTime = 0;
            MTLTimestamp gpuTime = 0;
            [device sampleTimestamps:&cpuTime gpuTimestamp:&gpuTime];
            double nanosecondsPerTick = static_cast<double>(cpuTime - startCpuTime) / static_cast<double>(gpuTime - startGpuTime);
            Core::Profiler::AddGpuFrame({
                .number = number,
                .milliseconds = (completed.GPUEndTime - completed.GPUStartTime) * MillisecondsPerSecond,
                .passes = ReadPasses(sampleBuffer, names, nanosecondsPerTick * MillisecondsPerNanosecond),
            });
        }];
    }
}
