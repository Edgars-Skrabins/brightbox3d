#pragma once

#include <d3d11.h>
#include <wrl/client.h>

namespace DeimosForge::RHI::DX11DeviceCreation
{
    enum class DebugLayer
    {
        Off,
        On
    };

    struct CreatedDevice
    {
        Microsoft::WRL::ComPtr<ID3D11Device> device;
        Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
        DebugLayer debugLayer = DebugLayer::Off;

        explicit operator bool() const { return device != nullptr; }
    };

    CreatedDevice Create(PFN_D3D11_CREATE_DEVICE createDevice, DebugLayer debugLayer);
}
