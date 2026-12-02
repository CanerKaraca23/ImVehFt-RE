#pragma once

#include "plugin.h"
#include "RenderWare.h"
#include <cstdint>

struct TextureMapsData {
    uint32_t m_nType;           // +0x00 (1 = default, 4 = dirt/normal map)
    RwTexture* m_pParentTex;    // +0x04
    RwTexture* m_pLinkTex;      // +0x08 (base texture -> dirt/map texture)
    RwTexture* m_pRenderTex;    // +0x0C (render target texture)
};
static_assert(sizeof(TextureMapsData) == 0x10, "TextureMapsData must be 16 bytes");

namespace TextureManager {
    inline int g_NumTexturesLoaded = 0;         // 0x1003AAC8
    inline int g_TextureMapsOffset = 0;         // 0x1003AACC

    // Global textures loaded by VehicleMaterials::LoadTextures (0x10008140)
    inline RwTexture* g_pLogoTex = nullptr;             // 0x1003BD90
    inline RwTexture* g_pHeadlightSmallTex = nullptr;   // 0x1003BBB4
    inline RwTexture* g_pHeadlightLargeTex = nullptr;   // 0x1003BC7C
    inline RwTexture* g_pTaillightTex = nullptr;        // 0x1003BC1C
    inline RwTexture* g_pBackfireTex = nullptr;         // 0x1003BC08
    inline RwTexture* g_pPointlightTex = nullptr;       // 0x1003C1F8
    inline RwTexture* g_apDirtTex256[16]{};             // 0x1003C1A8
    inline RwTexture* g_apDirtTex512[16]{};             // 0x1003BBC0
    inline RwTexture* g_apDirtTexIV[16]{};              // 0x1003BC30
    inline RwTexture* g_apTyreDirtTex[16]{};            // 0x1003C208

    // Access plugin data inside an RwTexture*
    inline TextureMapsData* GetMapsData(RwTexture* tex) {
        return reinterpret_cast<TextureMapsData*>(reinterpret_cast<uint8_t*>(tex) + g_TextureMapsOffset);
    }

    // 0x10001590: Load PNG file into RwTexture* with name
    RwTexture* LoadTextureFromPng(const char* name, const char* filePath);

    // 0x10001630: Load embedded IVF_Logo PNG from memory
    RwTexture* LoadEmbeddedLogoTexture();

    // 0x10001730: Decrement counter and destroy RwTexture*
    void UnloadTexture(RwTexture* texture);

    // 0x10001770: Hook CFileMgr / RwTexDictionaryStreamRead calls at 0x5B388D and 0x731E09
    void PatchTxdRead();

    // 0x10001850: Register 'TEXM' RW texture plugin (0x5445584D)
    void AttachTextureMapsPlugin();

    // 0x100018A0: Custom RwTexDictionary stream read handler
    RwTexDictionary* __cdecl ReadTxdWithMaps(RwStream* stream);

    // 0x10001980: Callback for RwTexDictionaryForAllTextures linking *_dirt / *_d textures
    RwTexture* __cdecl LinkDirtTexturesCB(RwTexture* texture, void* data);

    // RW plugin callbacks
    void* __cdecl TextureMapsCtor(void* object, RwInt32 offsetInObject, RwInt32 sizeInObject);   // 0x10001AD0
    void* __cdecl TextureMapsDtor(void* object, RwInt32 offsetInObject, RwInt32 sizeInObject);   // 0x10001B00
    void* __cdecl TextureMapsCopy(void* dstObject, const void* srcObject, RwInt32 offsetInObject, RwInt32 sizeInObject); // 0x10001B30
}
