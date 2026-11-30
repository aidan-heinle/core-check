#include "HardwareScanner.h"

#include <iostream>

void printHardware(const HardwareInfo& hardware) {
    std::wcout << L"CPU: " << (hardware.cpuName.empty() ? L"Unknown" : hardware.cpuName) << L'\n';

    if (hardware.gpuNames.empty()) {
        std::wcout << L"GPU: Unknown\n";
    }
    for (const auto& gpuName : hardware.gpuNames) {
        std::wcout << L"GPU: " << gpuName << L'\n';
    }

    constexpr double bytesPerGiB = 1024.0 * 1024 * 1024;
    if (hardware.totalRamBytes == 0) {
        std::wcout << L"RAM: Unknown\n";
    } else {
        std::wcout << L"RAM: " << hardware.totalRamBytes / bytesPerGiB << L" GiB\n";
    }

    const auto& motherboard = hardware.motherboardName;
    std::wcout << L"Motherboard: " << (motherboard.empty() ? L"Unknown" : motherboard) << L'\n';
}

int main() {
    HardwareScanner scanner;
    const HardwareInfo hardware = scanner.scan();
    printHardware(hardware);
}
