#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct HardwareInfo {
    std::wstring cpuName;
    std::vector<std::wstring> gpuNames;
    std::uint64_t totalRamBytes = 0;
    std::wstring motherboardName;
};

class HardwareScanner {
public:
    HardwareInfo scan() const;
};
