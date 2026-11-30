#include "HardwareScanner.h"
#include "RamScanner.h"
#include "MonitorScanner.h"

#include <windows.h>
#include <dxgi.h>
#include <wrl/client.h>

namespace {
constexpr auto processorKey = L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0";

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
    return readRegistryString(processorKey, L"ProcessorNameString");
}

std::uint32_t readCpuClockMHz() {
    DWORD clockMHz = 0;
    DWORD size = sizeof(clockMHz);
    const auto status = RegGetValueW(HKEY_LOCAL_MACHINE, processorKey, L"~MHz",
                                     RRF_RT_REG_DWORD, nullptr, &clockMHz, &size);
    return status == ERROR_SUCCESS ? clockMHz : 0;
}

HardwareInfo::Motherboard readMotherboard() {
    constexpr auto biosKey = L"HARDWARE\\DESCRIPTION\\System\\BIOS";
    HardwareInfo::Motherboard board;
    board.name = readRegistryString(biosKey, L"BaseBoardProduct");
    board.manufacturer = readRegistryString(biosKey, L"BaseBoardManufacturer");
    board.revision = readRegistryString(biosKey, L"BaseBoardVersion");
    if (board.revision == L"x.x") board.revision.clear();
    board.biosVersion = readRegistryString(biosKey, L"BIOSVersion");
    return board;
}

std::uint64_t readRamBytes() {
    ULONGLONG installedKiB = 0;
    if (!GetPhysicallyInstalledSystemMemory(&installedKiB)) {
        return 0;
    }
    return installedKiB * 1024;
}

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
}

HardwareInfo HardwareScanner::scan() const {
    HardwareInfo hardware;
    hardware.cpuName = readCpuName();
    hardware.cpuClockMHz = readCpuClockMHz();
    hardware.gpus = readGpus();
    hardware.totalRamBytes = readRamBytes();
    hardware.ramModules = readRamModules();
    hardware.motherboard = readMotherboard();
    hardware.monitors = readActiveMonitors();
    hardware.disks = readActiveDisks();
    return hardware;
}
