#include "scanning/HardwareScanner.h"
#include "scanning/HardwareWriter.h"

#include <iostream>

void printHardware(const HardwareInfo& hardware) {
    std::wcout << L"CPU: " << (hardware.cpuName.empty() ? L"Unknown" : hardware.cpuName) << L'\n';
    if (hardware.cpuClockMHz > 0) {
        std::wcout << L"CPU clock (registry): " << hardware.cpuClockMHz / 1000.0 << L" GHz\n";
    } else {
        std::wcout << L"CPU clock (registry): Unknown\n";
    }

    constexpr double bytesPerGiB = 1024.0 * 1024 * 1024;
    if (hardware.gpus.empty()) {
        std::wcout << L"GPU: Unknown\n";
    }
    for (const auto& gpu : hardware.gpus) {
        std::wcout << L"GPU: " << gpu.name << L" (" << gpu.dedicatedVramBytes / bytesPerGiB
                   << L" GiB dedicated VRAM)\n";
    }

    if (hardware.totalRamBytes == 0) {
        std::wcout << L"RAM: Unknown\n";
    } else {
        std::wcout << L"RAM: " << hardware.totalRamBytes / bytesPerGiB << L" GiB\n";
    }

    if (hardware.ramModules.empty()) std::wcout << L"  Module details unavailable\n";
    for (const auto& module : hardware.ramModules) {
        std::wcout << L"  " << (module.slot.empty() ? L"RAM module" : module.slot);
        if (!module.manufacturer.empty()) std::wcout << L"  " << module.manufacturer;
        if (!module.partNumber.empty()) std::wcout << L"  " << module.partNumber;
        if (!module.memoryType.empty()) std::wcout << L"  " << module.memoryType;
        if (module.capacityBytes) std::wcout << L"  " << module.capacityBytes / bytesPerGiB << L" GiB";
        if (module.configuredSpeedMTs) std::wcout << L"  " << module.configuredSpeedMTs << L" MT/s";
        std::wcout << L'\n';
    }

    const auto& board = hardware.motherboard;
    std::wcout << L"Motherboard: " << (board.name.empty() ? L"Unknown" : board.name) << L'\n';
    if (!board.manufacturer.empty()) std::wcout << L"  Manufacturer: " << board.manufacturer << L'\n';
    if (!board.revision.empty()) std::wcout << L"  Revision: " << board.revision << L'\n';
    if (!board.biosVersion.empty()) std::wcout << L"  BIOS version: " << board.biosVersion << L'\n';

    if (!hardware.disks) {
        std::wcout << L"Active disks: Details unavailable\n";
    } else {
        std::wcout << L"Active disks: " << hardware.disks->size() << L'\n';
        for (const auto& disk : *hardware.disks) {
            std::wcout << L"  " << (disk.name.empty() ? L"Unknown disk" : disk.name);
            if (disk.number) std::wcout << L" (Disk " << *disk.number << L")";
            if (disk.capacityBytes) std::wcout << L"  " << disk.capacityBytes / bytesPerGiB << L" GiB";
            if (!disk.type.empty()) std::wcout << L"  " << disk.type;
            if (!disk.bus.empty()) std::wcout << L"  " << disk.bus;
            if (disk.rpm) std::wcout << L"  " << *disk.rpm << L" RPM";
            std::wcout << L'\n';
            if (disk.incursSeekPenalty) std::wcout << L"    Seek penalty: " << (*disk.incursSeekPenalty ? L"Yes" : L"No") << L'\n';
            if (disk.readBytesPerSecond) std::wcout << L"    Current read: " << *disk.readBytesPerSecond / 1e6 << L" MB/s\n";
            if (disk.writeBytesPerSecond) std::wcout << L"    Current write: " << *disk.writeBytesPerSecond / 1e6 << L" MB/s\n";
        }
    }

    if (!hardware.monitors) {
        std::wcout << L"Active monitors: Details unavailable\n";
        return;
    }
    std::wcout << L"Active monitors: " << hardware.monitors->size() << L'\n';
    for (const auto& monitor : *hardware.monitors) {
        std::wcout << L"  " << (monitor.name.empty() ? L"Unknown monitor" : monitor.name)
                   << L" (" << monitor.connection << L")";
        if (monitor.width) std::wcout << L"  " << monitor.width << L" x " << monitor.height;
        if (monitor.refreshHz) std::wcout << L"  " << monitor.refreshHz << L" Hz";
        std::wcout << L'\n';
        if (!monitor.availableRates.empty()) {
            std::wcout << L"    Available rates (Hz):";
            for (auto rate : monitor.availableRates) std::wcout << L' ' << rate;
            std::wcout << L'\n';
        }
    }
}

int main() {
    HardwareScanner scanner;
    const HardwareInfo hardware = scanner.scan();
    printHardware(hardware);
    try {
        const auto path = writeHardwareReport(hardware);
        std::wcout << L"Saved to " << path.wstring() << L'\n';
    } catch (const std::exception& error) {
        std::cerr << "Could not save hardware report: " << error.what() << '\n';
        return 1;
    }
}
