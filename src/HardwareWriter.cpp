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

void writeJson(std::ostream& out, const HardwareInfo& hardware) {
    out << "{\n  \"cpu_name\": " << jsonString(hardware.cpuName)
        << ",\n  \"gpu_names\": [";
    for (std::size_t index = 0; index < hardware.gpuNames.size(); ++index) {
        if (index > 0) out << ", ";
        out << jsonString(hardware.gpuNames[index]);
    }
    out << "],\n  \"total_ram_bytes\": ";
    if (hardware.totalRamBytes > 0) {
        out << hardware.totalRamBytes;
    } else {
        out << "null";
    }
    out << ",\n  \"motherboard_name\": " << jsonString(hardware.motherboardName) << "\n}\n";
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
    const fs::path directory = "output";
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
