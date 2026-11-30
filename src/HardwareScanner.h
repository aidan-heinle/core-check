#pragma once
#include "DiskScanner.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

struct GpuInfo {
    std::wstring name;
    std::uint64_t dedicatedVramBytes = 0;
};

struct HardwareInfo {
    struct Monitor {
        std::wstring name, connection;
        unsigned width = 0, height = 0;
        double refreshHz = 0;
        std::vector<unsigned> availableRates;
    };

    struct RamModule {
        std::wstring slot, manufacturer, partNumber, memoryType;
        std::uint64_t capacityBytes = 0;
        std::uint32_t configuredSpeedMTs = 0;
    };

    struct Motherboard {
        std::wstring name, manufacturer, revision, biosVersion;
    };

    std::wstring cpuName;
    std::uint32_t cpuClockMHz = 0;
    std::vector<GpuInfo> gpus;
    std::uint64_t totalRamBytes = 0;
    std::vector<RamModule> ramModules;
    Motherboard motherboard;
    std::optional<std::vector<DiskInfo>> disks;
    std::optional<std::vector<Monitor>> monitors;
};

class HardwareScanner {
public:
    HardwareInfo scan() const;
};
