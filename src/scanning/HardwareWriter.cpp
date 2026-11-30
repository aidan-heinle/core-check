#include "HardwareWriter.h"
#include "HardwareScanner.h"

#include <windows.h>

#include <fstream>
#include <iomanip>
#include <sstream>
#include <system_error>

namespace fs = std::filesystem;

namespace {
std::string jsonString(const std::wstring& value) {
    if (value.empty()) {
        return "null";
    }

    std::ostringstream result;
    result << '"' << std::hex << std::setfill('0');
    for (wchar_t character : value) {
        if (character == L'"' || character == L'\\') {
            result << '\\' << static_cast<char>(character);
        } else if (character >= 32 && character <= 126) {
            result << static_cast<char>(character);
        } else {
            // Windows strings use UTF-16, the same code units as JSON \u escapes.
            result << "\\u" << std::setw(4) << static_cast<unsigned>(character);
        }
    }
    result << '"';
    return result.str();
}

std::string numberOrNull(std::uint64_t value) {
    return value ? std::to_string(value) : "null";
}

void writeMonitors(std::ostream& out, const std::optional<std::vector<HardwareInfo::Monitor>>& monitors) {
    if (!monitors) {
        out << "null";
        return;
    }
    out << '[';
    for (std::size_t i = 0; i < monitors->size(); ++i) {
        const auto& monitor = (*monitors)[i];
        if (i) out << ',';
        out << "\n    {\"name\": " << jsonString(monitor.name)
            << ", \"connection\": " << jsonString(monitor.connection)
            << ", \"width\": " << numberOrNull(monitor.width)
            << ", \"height\": " << numberOrNull(monitor.height)
            << ", \"refresh_hz\": ";
        if (monitor.refreshHz) out << monitor.refreshHz;
        else out << "null";
        out << ", \"available_refresh_rates_hz\": [";
        for (std::size_t j = 0; j < monitor.availableRates.size(); ++j) {
            if (j) out << ", ";
            out << monitor.availableRates[j];
        }
        out << "]}";
    }
    out << ']';
}

void writeDisks(std::ostream& out, const std::optional<std::vector<DiskInfo>>& disks) {
    if (!disks) {
        out << "null";
        return;
    }
    out << '[';
    for (std::size_t i = 0; i < disks->size(); ++i) {
        const auto& disk = (*disks)[i];
        if (i) out << ',';
        out << "\n    {\"name\": " << jsonString(disk.name)
            << ", \"disk_number\": " << (disk.number ? std::to_string(*disk.number) : "null")
            << ", \"type\": " << jsonString(disk.type)
            << ", \"bus\": " << jsonString(disk.bus)
            << ", \"capacity_bytes\": " << numberOrNull(disk.capacityBytes)
            << ", \"spindle_rpm\": " << numberOrNull(disk.rpm.value_or(0))
            << ", \"incurs_seek_penalty\": ";
        if (disk.incursSeekPenalty) out << (*disk.incursSeekPenalty ? "true" : "false");
        else out << "null";
        out << ", \"read_bytes_per_second\": " << (disk.readBytesPerSecond ? std::to_string(*disk.readBytesPerSecond) : "null")
            << ", \"write_bytes_per_second\": " << (disk.writeBytesPerSecond ? std::to_string(*disk.writeBytesPerSecond) : "null") << '}';
    }
    out << ']';
}

void writeJson(std::ostream& out, const HardwareInfo& hardware) {
    out << "{\n  \"cpu\": {\n    \"name\": " << jsonString(hardware.cpuName)
        << ",\n    \"clock_mhz\": ";
    if (hardware.cpuClockMHz > 0) {
        out << hardware.cpuClockMHz;
    } else {
        out << "null";
    }
    out << "\n  },\n  \"gpus\": [";
    for (std::size_t index = 0; index < hardware.gpus.size(); ++index) {
        if (index > 0) out << ", ";
        const auto& gpu = hardware.gpus[index];
        out << "{\"name\": " << jsonString(gpu.name)
            << ", \"dedicated_vram_bytes\": " << gpu.dedicatedVramBytes << "}";
    }
    out << "],\n  \"ram\": {\n    \"total_bytes\": " << numberOrNull(hardware.totalRamBytes)
        << ",\n    \"modules\": [";
    for (std::size_t index = 0; index < hardware.ramModules.size(); ++index) {
        const auto& module = hardware.ramModules[index];
        if (index > 0) out << ',';
        out << "\n      {\"slot\": " << jsonString(module.slot)
            << ", \"manufacturer\": " << jsonString(module.manufacturer)
            << ", \"part_number\": " << jsonString(module.partNumber)
            << ", \"type\": " << jsonString(module.memoryType)
            << ", \"capacity_bytes\": " << numberOrNull(module.capacityBytes)
            << ", \"configured_speed_mt_s\": " << numberOrNull(module.configuredSpeedMTs) << "}";
    }
    const auto& board = hardware.motherboard;
    out << "\n    ]\n  },\n  \"motherboard\": {\n    \"name\": " << jsonString(board.name)
        << ",\n    \"manufacturer\": " << jsonString(board.manufacturer)
        << ",\n    \"revision\": " << jsonString(board.revision)
        << ",\n    \"bios_version\": " << jsonString(board.biosVersion) << "\n  },\n  \"monitors\": ";
    writeMonitors(out, hardware.monitors);
    out << ",\n  \"disks\": ";
    writeDisks(out, hardware.disks);
    out << "\n}\n";
}

std::string localTimestamp() {
    SYSTEMTIME now;
    GetLocalTime(&now);
    std::ostringstream stamp;
    stamp << std::setfill('0') << now.wYear << '-' << std::setw(2) << now.wMonth
          << '-' << std::setw(2) << now.wDay << '_' << std::setw(2) << now.wHour
          << '-' << std::setw(2) << now.wMinute << '-' << std::setw(2) << now.wSecond;
    return stamp.str();
}
}

fs::path writeHardwareReport(const HardwareInfo& hardware) {
    const fs::path directory = "scan-output";
    fs::create_directories(directory);
    const auto stamp = localTimestamp();
    wchar_t temporary[MAX_PATH];
    if (!GetTempFileNameW(directory.c_str(), L"cch", 0, temporary)) {
        throw std::system_error(GetLastError(), std::system_category(), "Create temporary report");
    }

    try {
        std::ofstream out;
        out.exceptions(std::ios::failbit | std::ios::badbit);
        out.open(fs::path(temporary));
        writeJson(out, hardware);
        out.close();

        // Publish the completed file, adding a suffix if another scan used this second.
        for (unsigned index = 0; ; ++index) {
            const std::string suffix = index == 0 ? "" : "_" + std::to_string(index);
            const auto path = directory / (stamp + suffix + ".json");
            if (MoveFileW(temporary, path.c_str())) return path;
            const auto error = GetLastError();
            if (error != ERROR_ALREADY_EXISTS && error != ERROR_FILE_EXISTS) {
                throw std::system_error(error, std::system_category(), "Save report");
            }
        }
    } catch (...) {
        DeleteFileW(temporary);
        throw;
    }
}
