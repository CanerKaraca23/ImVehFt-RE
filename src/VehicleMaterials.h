#pragma once

#include "VehicleData.h"
#include "CVehicle.h"
#include "CVehicleModelInfo.h"
#include "RenderWare.h"
#include <cstdint>

namespace VehicleMaterials {
    // Textures loaded by LoadTextures (0x10008140)
    inline char g_GrungeTempPath[260]{};                    // 0x1003BC80
    inline RwImage* g_pTempGrungeImage = nullptr;           // 0x1003C200
    inline RwRaster* g_pTempGrungeRaster = nullptr;         // 0x1003BD94
    inline RwTexture* g_pTempGrungeTex = nullptr;           // 0x1003C1F0
    inline int g_GrungeWidth = 0;                           // 0x1003BBB8
    inline int g_GrungeHeight = 0;                          // 0x1003C204
    inline int g_GrungeDepth = 0;                           // 0x1003BC28
    inline int g_GrungeFlags = 0;                           // 0x1003BC10
    inline int g_CurrentGrungeStage = 0;                    // 0x1003C1F4 (1: 256, 2: 512, 3: _iv)
    inline int g_CurrentGrungeIndex = 0;                    // 0x1003BC18 (ebp loop index)

    // EML flash emission constants (defaults 0.0f)
    inline uint32_t g_nEmlSpecular = 0;                     // 0x1003C250
    inline uint32_t g_nEmlDiffuse = 0;                      // 0x1003C254

    // 0x100076D0: RpMaterial render callback replacing dirt, plates, lights, EML, and custom colors
    RpMaterial* __cdecl RenderMaterialCB(RpMaterial* material, void* data);

    // 0x10008000: Draws embedded IVF_Logo on the main menu screen
    void __cdecl DrawMenuLogo();

    // 0x10008140: Loads grunge, tyre dirt, light shadow textures, .eml, and .ivfc configs
    int LoadTextures();

    // Naked hooks inside CarFXRenderer (0x5D5BC7, 0x5D5C1E, 0x5D5AD1)
    void GrungeLoadHook1();     // 0x10008780
    void GrungeLoadHook2();     // 0x10008830
    void GrungeUnloadHook();    // 0x10008940

    // 0x10008B70: CVehicleModelInfo::CreateInstance hook (vtable 0x85C5F4)
    RpClump* __fastcall CreateClumpInstance(CVehicleModelInfo* self, int /*edx*/);

    // 0x10008CB0: VehicleModelInfo::MoveObjectsCB filter (skips extra* and movspoiler*)
    RwFrame* __cdecl MoveObjectsCB(RwFrame* frame, void* data);
}
