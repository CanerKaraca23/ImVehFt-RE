#pragma once

#include "RenderWare.h"

namespace LicensePlates {
    inline RwTexture* g_apPlateBackNight[3]{}; // 0x1003BD9C, 0x1003BDA0, 0x1003BDA4

    // 0x10003BA0: Loads platecharset.png and plateback1..3 (+ night variants)
    void LoadPlateTextures();

    // 0x10003E40: Creates 256x64 32bpp raster (hook at 0x6FDED6)
    RwRaster* __cdecl CreatePlateRaster(RwInt32 width, RwInt32 height, RwInt32 depth, RwInt32 flags);

    // 0x10003E60: Blits 128x64 HD characters from charset into resultRaster
    bool __cdecl RenderPlateTextToRaster(const char* text, RwRaster* charsetRaster, void* palette, RwRaster* resultRaster);

    // 0x10003F40: Hook at 0x6FDF10 (replaces " ZAZ " with "ImVehFt ")
    bool __cdecl RenderPlateHook(const char* text, RwRaster* charsetRaster, void* palette, RwRaster* resultRaster);
}
