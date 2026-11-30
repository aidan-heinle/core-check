#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

struct DiskInfo {
    std::wstring name, type, bus;
    std::optional<unsigned> number, rpm;
    std::optional<bool> incursSeekPenalty;
    std::uint64_t capacityBytes = 0;
    std::optional<double> readBytesPerSecond, writeBytesPerSecond;
};

std::optional<std::vector<DiskInfo>> readActiveDisks();
