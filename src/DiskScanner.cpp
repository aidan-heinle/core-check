#include "DiskScanner.h"

#include <windows.h>
#include <initguid.h>
#include <winioctl.h>
#include <setupapi.h>
#include <ntddscsi.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <algorithm>
#include <cwchar>
#include <memory>

namespace {
using Device = std::unique_ptr<void, decltype(&CloseHandle)>;

Device openDevice(const wchar_t* path, DWORD access) {
    HANDLE handle = CreateFileW(path, access, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                nullptr, OPEN_EXISTING, 0, nullptr);
    return Device(handle == INVALID_HANDLE_VALUE ? nullptr : handle, CloseHandle);
}

std::wstring busName(unsigned bus) {
    switch (bus) {
        case BusTypeScsi: return L"SCSI";
        case BusTypeAta: return L"ATA";
        case BusTypeUsb: return L"USB";
        case BusTypeRAID: return L"RAID";
        case BusTypeSas: return L"SAS";
        case BusTypeSata: return L"SATA";
        case 12: return L"SD";
        case 13: return L"MMC";
        case 14: case 15: return L"Virtual";
        case 16: return L"Storage Spaces";
        case 17: return L"NVMe";
        default: return {};
    }
}

// SCSI block device characteristics page: 1 means non-rotating, 0x401..0xfffe is RPM.
void readRotation(const wchar_t* path, DiskInfo& disk) {
    auto device = openDevice(path, GENERIC_READ | GENERIC_WRITE);
    if (!device) return;
    struct Inquiry {
        SCSI_PASS_THROUGH command{};
        BYTE sense[32]{};
        BYTE page[64]{};
    } inquiry;
    auto& cmd = inquiry.command;
    cmd.Length = sizeof(cmd);
    cmd.CdbLength = 6;
    cmd.SenseInfoLength = sizeof(inquiry.sense);
    cmd.SenseInfoOffset = offsetof(Inquiry, sense);
    cmd.DataIn = SCSI_IOCTL_DATA_IN;
    cmd.DataBufferOffset = offsetof(Inquiry, page);
    cmd.DataTransferLength = sizeof(inquiry.page);
    cmd.TimeOutValue = 2;
    cmd.Cdb[0] = 0x12; // INQUIRY, read-only
    cmd.Cdb[1] = 1;
    cmd.Cdb[2] = 0xb1;
    cmd.Cdb[4] = sizeof(inquiry.page);
    DWORD bytes = 0;
    if (!DeviceIoControl(device.get(), IOCTL_SCSI_PASS_THROUGH, &inquiry, sizeof(inquiry),
                         &inquiry, sizeof(inquiry), &bytes, nullptr) || cmd.ScsiStatus ||
        bytes < offsetof(Inquiry, page) + 6 || cmd.DataTransferLength < 6 || inquiry.page[1] != 0xb1) return;
    unsigned rate = inquiry.page[4] * 256u + inquiry.page[5];
    if (rate == 1) disk.type = L"SSD";
    if (rate >= 0x401 && rate < 0xffff) {
        disk.type = L"HDD";
        disk.rpm = rate;
    }
}

void readProperties(const wchar_t* path, DiskInfo& disk) {
    auto device = openDevice(path, 0);
    if (!device) return;
    DWORD bytes = 0;
    STORAGE_DEVICE_NUMBER id{};
    if (DeviceIoControl(device.get(), IOCTL_STORAGE_GET_DEVICE_NUMBER, nullptr, 0,
                        &id, sizeof(id), &bytes, nullptr)) disk.number = id.DeviceNumber;
    DISK_GEOMETRY_EX geometry{};
    if (DeviceIoControl(device.get(), IOCTL_DISK_GET_DRIVE_GEOMETRY_EX, nullptr, 0,
                        &geometry, sizeof(geometry), &bytes, nullptr)) disk.capacityBytes = geometry.DiskSize.QuadPart;

    STORAGE_PROPERTY_QUERY query{};
    STORAGE_DEVICE_DESCRIPTOR descriptor{};
    if (DeviceIoControl(device.get(), IOCTL_STORAGE_QUERY_PROPERTY, &query, sizeof(query),
                        &descriptor, sizeof(descriptor), &bytes, nullptr) && bytes >= offsetof(STORAGE_DEVICE_DESCRIPTOR, RawPropertiesLength)) {
        disk.bus = busName(descriptor.BusType);
    }
    query.PropertyId = StorageDeviceSeekPenaltyProperty;
    DEVICE_SEEK_PENALTY_DESCRIPTOR seek{};
    if (DeviceIoControl(device.get(), IOCTL_STORAGE_QUERY_PROPERTY, &query, sizeof(query),
                        &seek, sizeof(seek), &bytes, nullptr) && bytes >= sizeof(seek)) {
        disk.incursSeekPenalty = seek.IncursSeekPenalty != FALSE;
    }
    if (disk.bus == L"Virtual" || disk.bus == L"Storage Spaces") disk.type = L"Virtual";
    else if (disk.bus == L"SD" || disk.bus == L"MMC") disk.type = L"Flash";
    else if (disk.bus == L"NVMe") disk.type = L"SSD";
    else {
        if (disk.incursSeekPenalty && (disk.bus == L"SATA" || disk.bus == L"ATA" || disk.bus == L"SAS")) {
            disk.type = *disk.incursSeekPenalty ? L"HDD" : L"SSD";
        }
        readRotation(path, disk);
        if (disk.type.empty()) {
            // Some USB bridges only expose the medium type in the product name.
            const auto words = L" " + disk.name + L" ";
            if (words.find(L" HDD ") != std::wstring::npos) disk.type = L"HDD";
            else if (words.find(L" SSD ") != std::wstring::npos) disk.type = L"SSD";
        }
    }
}

void collectRates(PDH_HCOUNTER counter, std::vector<DiskInfo>& disks, std::optional<double> DiskInfo::*metric) {
    DWORD bytes = 0, count = 0;
    const auto status = PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &bytes, &count, nullptr);
    if (status != static_cast<PDH_STATUS>(PDH_MORE_DATA)) return;
    std::vector<BYTE> buffer(bytes);
    auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buffer.data());
    if (PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &bytes, &count, items) != ERROR_SUCCESS) return;
    for (DWORD i = 0; i < count; ++i) {
        const auto& item = items[i];
        wchar_t* end = nullptr;
        unsigned long number = std::wcstoul(item.szName, &end, 10);
        if (end == item.szName || (*end && *end != L' ') ||
            (item.FmtValue.CStatus != PDH_CSTATUS_VALID_DATA && item.FmtValue.CStatus != PDH_CSTATUS_NEW_DATA)) continue;
        for (auto& disk : disks) {
            if (disk.number == number) disk.*metric = item.FmtValue.doubleValue;
        }
    }
}

void sampleThroughput(std::vector<DiskInfo>& disks) {
    PDH_HQUERY query{};
    if (disks.empty() || PdhOpenQueryW(nullptr, 0, &query) != ERROR_SUCCESS) return;
    std::unique_ptr<void, decltype(&PdhCloseQuery)> guard(query, PdhCloseQuery);
    PDH_HCOUNTER reads{}, writes{};
    const bool hasReads = PdhAddEnglishCounterW(query, L"\\PhysicalDisk(*)\\Disk Read Bytes/sec", 0, &reads) == ERROR_SUCCESS;
    const bool hasWrites = PdhAddEnglishCounterW(query, L"\\PhysicalDisk(*)\\Disk Write Bytes/sec", 0, &writes) == ERROR_SUCCESS;
    if ((!hasReads && !hasWrites) || PdhCollectQueryData(query) != ERROR_SUCCESS) return;
    Sleep(1000);
    if (PdhCollectQueryData(query) != ERROR_SUCCESS) return;
    if (hasReads) collectRates(reads, disks, &DiskInfo::readBytesPerSecond);
    if (hasWrites) collectRates(writes, disks, &DiskInfo::writeBytesPerSecond);
}
}

std::optional<std::vector<DiskInfo>> readActiveDisks() {
    HDEVINFO devices = SetupDiGetClassDevsW(&GUID_DEVINTERFACE_DISK, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (devices == INVALID_HANDLE_VALUE) return std::nullopt;
    std::unique_ptr<void, decltype(&SetupDiDestroyDeviceInfoList)> guard(devices, SetupDiDestroyDeviceInfoList);
    std::vector<DiskInfo> disks;
    for (DWORD i = 0; ; ++i) {
        SP_DEVICE_INTERFACE_DATA diskInterface{};
        diskInterface.cbSize = sizeof(diskInterface);
        if (!SetupDiEnumDeviceInterfaces(devices, nullptr, &GUID_DEVINTERFACE_DISK, i, &diskInterface)) {
            if (GetLastError() != ERROR_NO_MORE_ITEMS) return std::nullopt;
            break;
        }
        if (!(diskInterface.Flags & SPINT_ACTIVE)) continue;
        DWORD size = 0;
        SetupDiGetDeviceInterfaceDetailW(devices, &diskInterface, nullptr, 0, &size, nullptr);
        if (size < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W)) continue;
        std::vector<BYTE> buffer(size);
        auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(buffer.data());
        detail->cbSize = sizeof(*detail);
        SP_DEVINFO_DATA info{};
        info.cbSize = sizeof(info);
        if (!SetupDiGetDeviceInterfaceDetailW(devices, &diskInterface, detail, size, nullptr, &info)) continue;
        DiskInfo disk;
        wchar_t name[512]{};
        if (SetupDiGetDeviceRegistryPropertyW(devices, &info, SPDRP_FRIENDLYNAME, nullptr,
                reinterpret_cast<BYTE*>(name), sizeof(name), nullptr)) disk.name = name;
        readProperties(detail->DevicePath, disk);
        disks.push_back(disk);
    }
    sampleThroughput(disks);
    std::stable_sort(disks.begin(), disks.end(), [](const DiskInfo& left, const DiskInfo& right) {
        return left.number.value_or(MAXDWORD) < right.number.value_or(MAXDWORD);
    });
    return disks;
}
