#include "MonitorScanner.h"

#include <windows.h>
#include <set>

namespace {
std::wstring connectionName(DISPLAYCONFIG_VIDEO_OUTPUT_TECHNOLOGY connection) {
    switch (connection) {
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_HDMI: return L"HDMI";
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DISPLAYPORT_EXTERNAL: return L"DisplayPort";
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DISPLAYPORT_EMBEDDED: return L"Embedded DisplayPort";
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_HD15: return L"VGA";
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DVI: return L"DVI";
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_LVDS: return L"LVDS";
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_INTERNAL: return L"Internal";
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_MIRACAST: return L"Miracast";
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_INDIRECT_WIRED: return L"Indirect wired";
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_INDIRECT_VIRTUAL: return L"Virtual";
        default: return L"Other";
    }
}

void readDesktopModes(const DISPLAYCONFIG_PATH_SOURCE_INFO& source, HardwareInfo::Monitor& monitor) {
    DISPLAYCONFIG_SOURCE_DEVICE_NAME device{};
    device.header = {DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof(device), source.adapterId, source.id};
    if (DisplayConfigGetDeviceInfo(&device.header) != ERROR_SUCCESS) return;

    DEVMODEW mode{};
    mode.dmSize = sizeof(mode);
    if (!EnumDisplaySettingsW(device.viewGdiDeviceName, ENUM_CURRENT_SETTINGS, &mode)) return;
    monitor.width = mode.dmPelsWidth;
    monitor.height = mode.dmPelsHeight;
    if (!monitor.refreshHz && mode.dmDisplayFrequency > 1) monitor.refreshHz = mode.dmDisplayFrequency;

    std::set<unsigned> rates;
    for (DWORD index = 0; EnumDisplaySettingsW(device.viewGdiDeviceName, index, &mode); ++index) {
        if (mode.dmPelsWidth == monitor.width && mode.dmPelsHeight == monitor.height &&
            mode.dmDisplayFrequency > 1) {
            rates.insert(mode.dmDisplayFrequency);
        }
    }
    monitor.availableRates.assign(rates.begin(), rates.end());
}

HardwareInfo::Monitor readMonitor(const DISPLAYCONFIG_PATH_INFO& path) {
    HardwareInfo::Monitor monitor;
    const auto& target = path.targetInfo;
    DISPLAYCONFIG_TARGET_DEVICE_NAME device{};
    device.header = {DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, sizeof(device), target.adapterId, target.id};
    if (DisplayConfigGetDeviceInfo(&device.header) == ERROR_SUCCESS) {
        monitor.name = device.monitorFriendlyDeviceName;
    }
    monitor.connection = connectionName(target.outputTechnology);
    if (target.refreshRate.Denominator) {
        monitor.refreshHz = static_cast<double>(target.refreshRate.Numerator) / target.refreshRate.Denominator;
    }
    readDesktopModes(path.sourceInfo, monitor);
    return monitor;
}
}

std::optional<std::vector<HardwareInfo::Monitor>> readActiveMonitors() {
    // The desktop can change between querying buffer sizes and reading the paths.
    for (int attempt = 0; attempt < 3; ++attempt) {
        UINT32 pathCount = 0, modeCount = 0;
        if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) != ERROR_SUCCESS) break;
        std::vector<HardwareInfo::Monitor> monitors;
        if (pathCount == 0) return monitors;
        std::vector<DISPLAYCONFIG_PATH_INFO> paths(pathCount);
        std::vector<DISPLAYCONFIG_MODE_INFO> modes(modeCount);
        const auto status = QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(),
                                               &modeCount, modes.data(), nullptr);
        if (status == ERROR_INSUFFICIENT_BUFFER) continue;
        if (status != ERROR_SUCCESS) break;
        for (UINT32 index = 0; index < pathCount; ++index) {
            monitors.push_back(readMonitor(paths[index]));
        }
        return monitors;
    }
    return std::nullopt;
}
