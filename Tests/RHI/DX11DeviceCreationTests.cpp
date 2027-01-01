#if defined(_WIN32)

#include "RHI/DX11/DX11DeviceCreation.h"

#include <gtest/gtest.h>

using namespace DeimosForge::RHI::DX11DeviceCreation;

namespace
{
    HRESULT WINAPI CreateWithoutDebugLayer(IDXGIAdapter* adapter, D3D_DRIVER_TYPE driver, HMODULE software, UINT flags, const D3D_FEATURE_LEVEL* levels, UINT levelCount, UINT version, ID3D11Device** device, D3D_FEATURE_LEVEL* obtained, ID3D11DeviceContext** context)
    {
        if (flags & D3D11_CREATE_DEVICE_DEBUG)
        {
            return DXGI_ERROR_SDK_COMPONENT_MISSING;
        }
        return D3D11CreateDevice(adapter, driver, software, flags, levels, levelCount, version, device, obtained, context);
    }

    HRESULT WINAPI CreateNothing(IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL*, UINT, UINT, ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**)
    {
        return DXGI_ERROR_UNSUPPORTED;
    }
}

TEST(DX11DeviceCreationTests, StartsWithoutTheDebugLayerWhenItIsMissing)
{
    CreatedDevice created = Create(&CreateWithoutDebugLayer, DebugLayer::On);
    ASSERT_TRUE(created);
    EXPECT_NE(created.context, nullptr);
    EXPECT_EQ(created.debugLayer, DebugLayer::Off);
}

TEST(DX11DeviceCreationTests, ReportsWhenNoDriverWorks)
{
    EXPECT_FALSE(Create(&CreateNothing, DebugLayer::On));
    EXPECT_FALSE(Create(&CreateNothing, DebugLayer::Off));
}

#endif
