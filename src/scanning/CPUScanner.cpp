#include "CPUScanner.h"

#include <windows.h>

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
