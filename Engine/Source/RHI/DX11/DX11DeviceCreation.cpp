#include "RHI/DX11/DX11DeviceCreation.h"

namespace DeimosForge::RHI::DX11DeviceCreation
{
    namespace
    {
        constexpr D3D_FEATURE_LEVEL FeatureLevels[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0 };
        constexpr D3D_DRIVER_TYPE DriverTypes[] = { D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP };

        CreatedDevice TryCreate(PFN_D3D11_CREATE_DEVICE createDevice, D3D_DRIVER_TYPE driver, DebugLayer debugLayer)
        {
            UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT | (debugLayer == DebugLayer::On ? D3D11_CREATE_DEVICE_DEBUG : 0);
            CreatedDevice created;
            HRESULT result = createDevice(nullptr, driver, nullptr, flags, FeatureLevels, 2, D3D11_SDK_VERSION, &created.device, nullptr, &created.context);
            if (FAILED(result))
            {
                result = createDevice(nullptr, driver, nullptr, flags, FeatureLevels + 1, 1, D3D11_SDK_VERSION, &created.device, nullptr, &created.context);
            }
            created.debugLayer = debugLayer;
            return SUCCEEDED(result) ? created : CreatedDevice{};
        }
    }

    CreatedDevice Create(PFN_D3D11_CREATE_DEVICE createDevice, DebugLayer debugLayer)
    {
        for (D3D_DRIVER_TYPE driver : DriverTypes)
        {
            if (debugLayer == DebugLayer::On)
            {
                if (CreatedDevice created = TryCreate(createDevice, driver, DebugLayer::On))
                {
                    return created;
                }
            }
            if (CreatedDevice created = TryCreate(createDevice, driver, DebugLayer::Off))
            {
                return created;
            }
        }
        return {};
    }
}
