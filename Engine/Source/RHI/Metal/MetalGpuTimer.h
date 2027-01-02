#pragma once

#include "RHI/Metal/MetalResources.h"

#import <Metal/Metal.h>

#include <cstdint>
#include <string>
#include <vector>

namespace DeimosForge::RHI
{
    class MetalGpuTimer
    {
    public:
        void Initialize(id<MTLDevice> device);
        void BeginFrame(uint32_t frame);
        void SamplePass(MTLRenderPassDescriptor* pass, const std::string& name);
        void EndFrame(id<MTLCommandBuffer> commandBuffer);

    private:
        id<MTLCounterSampleBuffer> CreateSampleBuffer() const;

        id<MTLDevice> m_device;
        id<MTLCounterSet> m_timestamps;
        id<MTLCounterSampleBuffer> m_sampleBuffers[FramesInFlight];
        id<MTLCounterSampleBuffer> m_current;
        MTLTimestamp m_startCpuTime = 0;
        MTLTimestamp m_startGpuTime = 0;
        std::vector<std::string> m_passes;
        uint64_t m_frameNumber = 0;
        bool m_isRecording = false;
    };
}
