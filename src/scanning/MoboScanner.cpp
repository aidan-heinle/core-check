#include "MoboScanner.h"

#include <windows.h>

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
