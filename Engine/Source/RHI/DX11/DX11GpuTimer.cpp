#include "RHI/DX11/DX11GpuTimer.h"

#include "Core/Profiler.h"

#include <thread>
#include <utility>

namespace DeimosForge::RHI
{
    namespace
    {
        constexpr double MillisecondsPerSecond = 1000.0;
    }

    void DX11GpuTimer::Initialize(ID3D11Device* device, ID3D11DeviceContext* context)
    {
        m_device = device;
        m_context = context;
    }

    ComPtr<ID3D11Query> DX11GpuTimer::CreateQuery(D3D11_QUERY type) const
    {
        D3D11_QUERY_DESC desc{ type, 0 };
        ComPtr<ID3D11Query> query;
        m_device->CreateQuery(&desc, &query);
        return query;
    }

    ComPtr<ID3D11Query> DX11GpuTimer::StampTime() const
    {
        ComPtr<ID3D11Query> query = CreateQuery(D3D11_QUERY_TIMESTAMP);
        if (query)
        {
            m_context->End(query.Get());
        }
        return query;
    }

    void DX11GpuTimer::BeginFrame()
    {
        while (!m_waiting.empty() && ReadFirstFrame(D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_FALSE)
        {
            m_waiting.pop_front();
        }
        if (!Core::Profiler::IsRecording())
        {
            return;
        }
        ComPtr<ID3D11Query> disjoint = CreateQuery(D3D11_QUERY_TIMESTAMP_DISJOINT);
        if (!disjoint)
        {
            return;
        }
        m_context->Begin(disjoint.Get());
        m_current = TimedFrame{ .number = Core::Profiler::BeginGpuFrame(), .disjoint = disjoint, .start = StampTime() };
    }

    void DX11GpuTimer::BeginPass(const std::string& name)
    {
        if (m_current)
        {
            m_current->passes.push_back({ .name = name, .start = StampTime() });
        }
    }

    void DX11GpuTimer::EndPass()
    {
        if (m_current && !m_current->passes.empty())
        {
            m_current->passes.back().end = StampTime();
        }
    }

    void DX11GpuTimer::EndFrame()
    {
        if (!m_current)
        {
            return;
        }
        m_current->end = StampTime();
        m_context->End(m_current->disjoint.Get());
        m_waiting.push_back(std::move(*m_current));
        m_current.reset();
    }

    void DX11GpuTimer::WaitForResults()
    {
        while (!m_waiting.empty())
        {
            if (ReadFirstFrame(0) == S_FALSE)
            {
                std::this_thread::yield();
                continue;
            }
            m_waiting.pop_front();
        }
    }

    HRESULT DX11GpuTimer::ReadFirstFrame(UINT flags)
    {
        const TimedFrame& frame = m_waiting.front();
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT clock{};
        HRESULT result = m_context->GetData(frame.disjoint.Get(), &clock, sizeof(clock), flags);
        if (result == S_OK && !clock.Disjoint)
        {
            Report(frame, clock.Frequency);
        }
        return result;
    }

    void DX11GpuTimer::Report(const TimedFrame& frame, uint64_t frequency) const
    {
        std::optional<double> total = ReadMilliseconds(frame.start.Get(), frame.end.Get(), frequency);
        if (!total)
        {
            return;
        }
        Core::ProfileGpuFrame measured{ .number = frame.number, .milliseconds = *total };
        for (const TimedPass& pass : frame.passes)
        {
            if (std::optional<double> milliseconds = ReadMilliseconds(pass.start.Get(), pass.end.Get(), frequency))
            {
                measured.passes.push_back({ pass.name, *milliseconds });
            }
        }
        Core::Profiler::AddGpuFrame(std::move(measured));
    }

    std::optional<double> DX11GpuTimer::ReadMilliseconds(ID3D11Query* start, ID3D11Query* end, uint64_t frequency) const
    {
        UINT64 startTime = 0;
        UINT64 endTime = 0;
        if (!start || !end || m_context->GetData(start, &startTime, sizeof(startTime), 0) != S_OK || m_context->GetData(end, &endTime, sizeof(endTime), 0) != S_OK || endTime <= startTime)
        {
            return std::nullopt;
        }
        return static_cast<double>(endTime - startTime) * MillisecondsPerSecond / static_cast<double>(frequency);
    }
}
