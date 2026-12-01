#pragma once

#include "HardwareInfo.h"

std::optional<std::vector<HardwareInfo::Monitor>> readActiveMonitors();
