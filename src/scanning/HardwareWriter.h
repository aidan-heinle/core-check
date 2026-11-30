#pragma once

#include <filesystem>

struct HardwareInfo;

std::filesystem::path writeHardwareReport(const HardwareInfo& hardware);
