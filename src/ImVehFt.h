#pragma once

namespace ImVehFt {
    // 0x10001E70 & 0x10002210: Reads ImVehFt.ini, registers events, applies patches, registers VehicleExtendedData
    void Initialise();

    // 0x100030B0: Shutdown cleanup called at 0x53BC21
    void __cdecl Shutdown();
}
