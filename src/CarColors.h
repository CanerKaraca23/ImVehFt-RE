#pragma once

#include "CRGBA.h"
#include <cstdint>
#include <list>

struct CarColorsEntry {
    uint16_t modelId = 0;       // +0x00
    uint8_t numColors = 0;      // +0x02
    uint8_t numVariations = 0;  // +0x03
    CRGBA* colors = nullptr;    // +0x04
    uint16_t* variations = nullptr; // +0x08 (4 uint16_t per variation: c1, c2, c3, c4)
};

namespace CarColors {
    inline std::list<CarColorsEntry> g_ColorEntries; // 0x1003C25C

    // 0x10001040: Reads a single .ivfc file and appends to g_ColorEntries
    void __cdecl ReadColorFile(const char* filePath);

    // 0x10001350: Applies variation tables to CVehicleModelInfo entries
    void ApplyAllColorVariations();

    // Helper: Finds entry for a vehicle model ID (used in VehicleHierarchy::SetupModel)
    const CarColorsEntry* FindByModelId(uint16_t modelId);

    // Scans ImVehFt\colors\*.ivfc and applies variations
    void LoadAll();

    // Cleanup allocated color/variation arrays
    void Shutdown();
}
