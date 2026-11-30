#include "HardwareScanner.h"

#include <windows.h>
#include <dxgi.h>
#include <wrl/client.h>

namespace {
std::wstring readRegistryString(const wchar_t* key, const wchar_t* value) {
    wchar_t buffer[256]{};
    DWORD size = sizeof(buffer);
    const auto status = RegGetValueW(HKEY_LOCAL_MACHINE, key, value,
                                     RRF_RT_REG_SZ, nullptr, buffer, &size);
    if (status != ERROR_SUCCESS) {
        return {};
    }

    std::wstring name = buffer;
    while (!name.empty() && (name.back() == L' ' || name.back() == L'\t')) {
        name.pop_back();
    }
    return name;
}

std::wstring readCpuName() {
    constexpr auto processorKey = L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0";
    return readRegistryString(processorKey, L"ProcessorNameString");
}

std::wstring readMotherboardName() {
    constexpr auto biosKey = L"HARDWARE\\DESCRIPTION\\System\\BIOS";
    return readRegistryString(biosKey, L"BaseBoardProduct");
}

std::uint64_t readRamBytes() {
    ULONGLONG installedKiB = 0;
    if (!GetPhysicallyInstalledSystemMemory(&installedKiB)) {
        return 0;
    }
    return installedKiB * 1024;
}

std::vector<std::wstring> readGpuNames() {
    using Microsoft::WRL::ComPtr;
    ComPtr<IDXGIFactory1> factory;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(factory.GetAddressOf())))) {
        return {};
    }

    std::vector<std::wstring> names;
    for (UINT index = 0; ; ++index) {
        ComPtr<IDXGIAdapter1> adapter;
        if (FAILED(factory->EnumAdapters1(index, adapter.GetAddressOf()))) {
            break;
        }

        DXGI_ADAPTER_DESC1 description{};
        if (SUCCEEDED(adapter->GetDesc1(&description)) &&
            (description.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0) {
            names.emplace_back(description.Description);
        }
    }
    return names;
}
}

HardwareInfo HardwareScanner::scan() const {
    HardwareInfo hardware;
    hardware.cpuName = readCpuName();
    hardware.gpuNames = readGpuNames();
    hardware.totalRamBytes = readRamBytes();
    hardware.motherboardName = readMotherboardName();
    return hardware;
}
