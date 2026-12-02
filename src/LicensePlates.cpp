#include "LicensePlates.h"
#include "CFile.h"
#include "TextureManager.h"
#include "CCustomCarPlateMgr.h"
#include <cstring>

namespace LicensePlates {

void LoadPlateTextures() {
    CFile::WriteLog("Loading HD plates textures...");

    RwTextureDestroy(CCustomCarPlateMgr::pCharsetTex);
    RwTextureDestroy(CCustomCarPlateMgr::pPlatebackTexTab[0]);
    RwTextureDestroy(CCustomCarPlateMgr::pPlatebackTexTab[1]);
    RwTextureDestroy(CCustomCarPlateMgr::pPlatebackTexTab[2]);

    RwTexture* charset = TextureManager::LoadTextureFromPng(
        "IVF_platecharset",
        CFile::MakePluginPath("ImVehFt\\plates\\platecharset.png"));
    charset->filterAddressing = (charset->filterAddressing & ~0xFFFFu) | 0x3303u; // filter=3, addressing=0x33
    CCustomCarPlateMgr::pCharsetTex = charset;

    auto loadPlateDds = [](const char* relPath, const char* logName) -> RwTexture* {
        RwTexture* tex = RwD3D9DDSTextureRead(CFile::MakePluginPath(relPath), nullptr);
        CFile::WriteLog(logName);
        if (tex) {
            tex->filterAddressing = (tex->filterAddressing & ~0xFFFFu) | 0x3304u; // filter=4, addressing=0x33
        }
        return tex;
    };

    CCustomCarPlateMgr::pPlatebackTexTab[0] = loadPlateDds("ImVehFt\\plates\\plateback1", "Loaded plateback1.dds...");
    CCustomCarPlateMgr::pPlatebackTexTab[1] = loadPlateDds("ImVehFt\\plates\\plateback2", "Loaded plateback2.dds...");
    CCustomCarPlateMgr::pPlatebackTexTab[2] = loadPlateDds("ImVehFt\\plates\\plateback3", "Loaded plateback3.dds...");

    CharsetLockedData = RwRasterLock(CCustomCarPlateMgr::pCharsetTex->raster, 0, 2);

    g_apPlateBackNight[0] = loadPlateDds("ImVehFt\\plates\\plateback1_l", "Loaded plateback1_l.dds...");
#ifdef IVF_FIXES
    g_apPlateBackNight[1] = loadPlateDds("ImVehFt\\plates\\plateback2_l", "Loaded plateback2_l.dds...");
    g_apPlateBackNight[2] = loadPlateDds("ImVehFt\\plates\\plateback3_l", "Loaded plateback3_l.dds...");
#else
    // Preserved 1:1 original ImVehFt 2.1.1 behavior (copy-pasted plateback1_l path)
    g_apPlateBackNight[1] = loadPlateDds("ImVehFt\\plates\\plateback1_l", "Loaded plateback2_l.dds...");
    g_apPlateBackNight[2] = loadPlateDds("ImVehFt\\plates\\plateback1_l", "Loaded plateback3_l.dds...");
#endif
}

RwRaster* __cdecl CreatePlateRaster(RwInt32 /*width*/, RwInt32 /*height*/, RwInt32 /*depth*/, RwInt32 /*flags*/) {
    return RwRasterCreate(256, 64, 32, 0x504);
}

bool __cdecl RenderPlateTextToRaster(const char* text, RwRaster* charsetRaster, void* /*palette*/, RwRaster* resultRaster) {
    RwUInt8* dstPixels = RwRasterLock(resultRaster, 0, 5);
    if (!dstPixels || !CharsetLockedData || !charsetRaster->stride || !resultRaster->stride)
        return false;

    const RwInt32 srcStride = charsetRaster->stride;
    const RwInt32 dstStride = resultRaster->stride;

    RwUInt8* dstCharPtr = dstPixels;
    for (int charIdx = 0; charIdx < 8; ++charIdx) {
        unsigned int col = 1;
        unsigned int row = 1;
        GetCharacterPositionInCharSet(text[charIdx], col, row);

        const RwUInt8* srcRow = CharsetLockedData + (((col + (row << 8)) << 7));
        RwUInt8* dstRow = dstCharPtr;
        for (int y = 64; y != 0; --y) {
            for (int x = 0; x < 128; ++x) {
                dstRow[x] = srcRow[x];
            }
            srcRow += srcStride;
            dstRow += dstStride;
        }
        dstCharPtr += 128;
    }

    RwRasterUnlock(resultRaster);
    return true;
}

bool __cdecl RenderPlateHook(const char* text, RwRaster* charsetRaster, void* palette, RwRaster* resultRaster) {
    const char* actualText = (strncmp(text, " ZAZ ", 5) == 0) ? "ImVehFt " : text;
    return RenderPlateTextToRaster(actualText, charsetRaster, palette, resultRaster);
}

} // namespace LicensePlates
