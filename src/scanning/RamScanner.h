#pragma once

#include "HardwareInfo.h"

std::uint64_t readRamBytes();
std::vector<HardwareInfo::RamModule> readRamModules();
