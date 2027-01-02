#pragma once

#include "RHI/DX11/DX11Resources.h"

#include <d3d11_1.h>

#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <vector>

namespace DeimosForge::RHI
{
    class DX11GpuTimer
    {
    public:
        void Initialize(ID3D11Device* device, ID3D11DeviceContext* context);
        void BeginFrame();
        void BeginPass(const std::string& name);
        void EndPass();
        void EndFrame();
        void WaitForResults();

    private:
        struct TimedPass
        {
            std::string name;
            ComPtr<ID3D11Query> start;
            ComPtr<ID3D11Query> end;
        };

        struct TimedFrame
        {
            uint64_t number = 0;
            ComPtr<ID3D11Query> disjoint;
            ComPtr<ID3D11Query> start;
            ComPtr<ID3D11Query> end;
            std::vector<TimedPass> passes;
        };

        ComPtr<ID3D11Query> CreateQuery(D3D11_QUERY type) const;
        ComPtr<ID3D11Query> StampTime() const;
        std::optional<double> ReadMilliseconds(ID3D11Query* start, ID3D11Query* end, uint64_t frequency) const;
        HRESULT ReadFirstFrame(UINT flags);
        void Report(const TimedFrame& frame, uint64_t frequency) const;

        ID3D11Device* m_device = nullptr;
        ID3D11DeviceContext* m_context = nullptr;
        std::optional<TimedFrame> m_current;
        std::deque<TimedFrame> m_waiting;
    };
}
