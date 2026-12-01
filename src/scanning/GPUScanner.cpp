#include "GPUScanner.h"

#include <windows.h>
#include <dxgi.h>
#include <wrl/client.h>

std::vector<GpuInfo> readGpus() {
    using Microsoft::WRL::ComPtr;
    ComPtr<IDXGIFactory1> factory;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(factory.GetAddressOf())))) {
        return {};
    }

    std::vector<GpuInfo> gpus;
    for (UINT index = 0; ; ++index) {
        ComPtr<IDXGIAdapter1> adapter;
        if (FAILED(factory->EnumAdapters1(index, adapter.GetAddressOf()))) {
            break;
        }

        DXGI_ADAPTER_DESC1 description{};
        if (SUCCEEDED(adapter->GetDesc1(&description)) &&
            (description.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0) {
            gpus.push_back({description.Description, description.DedicatedVideoMemory});
        }
    }
    return gpus;
}
