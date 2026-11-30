#pragma once

#include "HardwareScanner.h"

std::optional<std::vector<HardwareInfo::Monitor>> readActiveMonitors();
