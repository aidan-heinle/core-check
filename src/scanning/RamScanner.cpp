#include "RamScanner.h"

#include <windows.h>
#include <algorithm>
#include <cstring>

namespace {
using Byte = unsigned char;

// A missing field in an older SMBIOS record reads as unknown (zero).
template<class T>
T field(const Byte* record, unsigned offset) {
    T value{};
    if (offset + sizeof(T) <= record[1]) {
        std::memcpy(&value, record + offset, sizeof(T));
    }
    return value;
}

std::wstring recordString(const Byte* record, unsigned offset, const Byte* end) {
    unsigned index = field<Byte>(record, offset);
    const Byte* start = record + record[1];
    while (index > 0 && start < end) {
        const Byte* stop = std::find(start, end, 0);
        if (--index == 0) {
            while (start < stop && *start == ' ') ++start;
            while (stop > start && stop[-1] == ' ') --stop;
            const char* text = reinterpret_cast<const char*>(start);
            const int length = static_cast<int>(stop - start);
            const int count = MultiByteToWideChar(CP_UTF8, 0, text, length, nullptr, 0);
            std::wstring result(count, L' ');
            if (count) MultiByteToWideChar(CP_UTF8, 0, text, length, result.data(), count);
            return result;
        }
        start = stop + 1;
    }
    return {};
}

std::wstring memoryType(Byte code) {
    switch (code) {
        case 0x0f: return L"SDRAM";
        case 0x12: return L"DDR";
        case 0x13: return L"DDR2";
        case 0x14: return L"DDR2 FB-DIMM";
        case 0x18: return L"DDR3";
        case 0x1a: return L"DDR4";
        case 0x1b: return L"LPDDR";
        case 0x1c: return L"LPDDR2";
        case 0x1d: return L"LPDDR3";
        case 0x1e: return L"LPDDR4";
        case 0x22: return L"DDR5";
        case 0x23: return L"LPDDR5";
        default: return {};
    }
}

HardwareInfo::RamModule readModule(const Byte* record, const Byte* stringsEnd) {
    HardwareInfo::RamModule module;
    // Offsets are defined by SMBIOS Memory Device (type 17).
    module.slot = recordString(record, 0x10, stringsEnd);
    module.manufacturer = recordString(record, 0x17, stringsEnd);
    module.partNumber = recordString(record, 0x1a, stringsEnd);
    module.memoryType = memoryType(field<Byte>(record, 0x12));

    const auto size = field<std::uint16_t>(record, 0x0c);
    if (size == 0x7fff) {
        module.capacityBytes = (field<std::uint32_t>(record, 0x1c) & 0x7fffffff) * 1048576ULL;
    } else if (size != 0xffff) {
        const auto unit = (size & 0x8000) ? 1024ULL : 1048576ULL;
        module.capacityBytes = (size & 0x7fff) * unit;
    }
    module.configuredSpeedMTs = field<std::uint16_t>(record, 0x20);
    if (module.configuredSpeedMTs == 0xffff) {
        module.configuredSpeedMTs = field<std::uint32_t>(record, 0x58);
    }
    return module;
}

}

std::vector<HardwareInfo::RamModule> readRamModules() {
    constexpr DWORD rawSmbios = 0x52534d42; // Windows 'RSMB' provider
    const UINT size = GetSystemFirmwareTable(rawSmbios, 0, nullptr, 0);
    std::vector<Byte> data(size);
    const UINT received = GetSystemFirmwareTable(rawSmbios, 0, data.data(), size);
    if (received < 8 || received > size) return {};

    std::uint32_t length;
    std::memcpy(&length, data.data() + 4, sizeof(length));
    if (length > received - 8) return {};
    const Byte* record = data.data() + 8;
    const Byte* end = record + length;
    std::vector<HardwareInfo::RamModule> modules;
    while (end - record >= 4 && record[0] != 127) {
        if (record[1] < 4 || record[1] > end - record) break;
        const Byte* stringsEnd = record + record[1];
        while (end - stringsEnd >= 2 && (stringsEnd[0] || stringsEnd[1])) ++stringsEnd;
        if (end - stringsEnd < 2) break;
        if (record[0] == 17 && field<std::uint16_t>(record, 0x0c) != 0) {
            modules.push_back(readModule(record, stringsEnd));
        }
        record = stringsEnd + 2;
    }
    return modules;
}

std::uint64_t readRamBytes() {
    ULONGLONG installedKiB = 0;
    if (!GetPhysicallyInstalledSystemMemory(&installedKiB)) {
        return 0;
    }
    return installedKiB * 1024;
}
