#include "HardwareScanner.h"
#include "CPUScanner.h"
#include "DiskScanner.h"
#include "GPUScanner.h"
#include "MoboScanner.h"
#include "MonitorScanner.h"
#include "RamScanner.h"

HardwareInfo HardwareScanner::scan() const {
    HardwareInfo hardware;
    hardware.cpuName = readCpuName();
    hardware.cpuClockMHz = readCpuClockMHz();
    hardware.gpus = readGpus();
    hardware.totalRamBytes = readRamBytes();
    hardware.ramModules = readRamModules();
    hardware.motherboard = readMotherboard();
    hardware.monitors = readActiveMonitors();
    hardware.disks = readActiveDisks();
    return hardware;
}
