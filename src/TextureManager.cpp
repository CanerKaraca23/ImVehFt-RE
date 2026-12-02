#include "TextureManager.h"
#include "CFile.h"
#include "EmbeddedLogo.h"
#include <cstring>

namespace {
struct RwMemoryChunk {
    const void* start;
    uint32_t length;
};
} // namespace

namespace TextureManager {

RwTexture* LoadTextureFromPng(const char* name, const char* filePath) {
    ++g_NumTexturesLoaded;
    CFile::WriteLog("____LOADED_TEXTURE %s, TEXTURES_LOADED: %d", name, g_NumTexturesLoaded);

    RwImage* image = RtPNGImageRead(filePath);
    RwInt32 width = 0, height = 0, depth = 0, flags = 0;
    RwImageFindRasterFormat(image, 4, &width, &height, &depth, &flags);
    RwRaster* raster = RwRasterCreate(width, height, depth, flags);
    RwRasterSetFromImage(raster, image);
    RwImageDestroy(image);

    RwTexture* texture = RwTextureCreate(raster);
    strcpy_s(texture->name, sizeof(texture->name), name);
    return texture;
}

RwTexture* LoadEmbeddedLogoTexture() {
    // Patch RtPNGImageRead (0x7CF9CA) from rwSTREAMFILENAME (2) to rwSTREAMMEMORY (3)
    plugin::patch::SetUChar(0x7CF9CA, 3);

    ++g_NumTexturesLoaded;
    CFile::WriteLog("____LOADED_TEXTURE %s, TEXTURES_LOADED: %d", "IVF_Logo", g_NumTexturesLoaded);

    RwMemoryChunk mem{ g_IVFLogoPng.data(), static_cast<uint32_t>(g_IVFLogoPng.size()) };
    RwImage* image = RtPNGImageRead(reinterpret_cast<const RwChar*>(&mem));

    RwInt32 width = 0, height = 0, depth = 0, flags = 0;
    RwImageFindRasterFormat(image, 4, &width, &height, &depth, &flags);
    RwRaster* raster = RwRasterCreate(width, height, depth, flags);
    RwRasterSetFromImage(raster, image);
    RwImageDestroy(image);

    // Restore rwSTREAMFILENAME (2)
    plugin::patch::SetUChar(0x7CF9CA, 2);

    RwTexture* texture = RwTextureCreate(raster);
    strcpy_s(texture->name, sizeof(texture->name), "IVF_Logo");
    return texture;
}

void UnloadTexture(RwTexture* texture) {
    if (!texture)
        return;

    if (texture->refCount <= 1) {
        --g_NumTexturesLoaded;
        CFile::WriteLog("____UNLOADED_TEXTURE %s, TEXTURES_LEFT: %d", texture->name, g_NumTexturesLoaded);
    }
    RwTextureDestroy(texture);
}

void PatchTxdRead() {
    plugin::patch::RedirectCall(0x5B388D, ReadTxdWithMaps);
    plugin::patch::RedirectCall(0x731E09, ReadTxdWithMaps);
}

void AttachTextureMapsPlugin() {
    if (CFile::IsSaRenderInstalled())
        return;

    CFile::WriteLog("Attaching texture maps plugin...");
    g_TextureMapsOffset = RwTextureRegisterPlugin(
        sizeof(TextureMapsData),
        0x5445584D, // 'TEXM'
        TextureMapsCtor,
        TextureMapsDtor,
        TextureMapsCopy);
    CFile::WriteLog("Finished (%d).", g_TextureMapsOffset);
}

RwTexDictionary* __cdecl ReadTxdWithMaps(RwStream* stream) {
    RwUInt32 length = 0;
    RwUInt32 version = 0;
    if (!RwStreamFindChunk(stream, rwID_STRUCT, &length, &version))
        return nullptr;

    uint32_t headerWords = 0;
    if (RwStreamRead(stream, &headerWords, length) != length)
        return nullptr;

    RwTexDictionary* txd = RwTexDictionaryCreate();
    if (!txd)
        return nullptr;

    uint16_t count = static_cast<uint16_t>(headerWords & 0xFFFF);
    while (count != 0) {
        --count;
        RwTexture* tex = plugin::CallAndReturn<RwTexture*, 0x730E60>(stream);
        if (!tex) {
            RwTexDictionaryForAllTextures(txd, reinterpret_cast<RwTextureCallBack>(0x730E50), nullptr);
            RwTexDictionaryDestroy(txd);
            return nullptr;
        }
        RwTexDictionaryAddTexture(txd, tex);
    }

    RwTexDictionaryForAllTextures(txd, LinkDirtTexturesCB, txd);
    return txd;
}

RwTexture* __cdecl LinkDirtTexturesCB(RwTexture* texture, void* data) {
    static const char* const kDirtSuffixes[2] = { "_dirt", "_d" };

    auto* txd = static_cast<RwTexDictionary*>(data);
    const size_t nameLen = strlen(texture->name);

    int matchedSuffix = -1;
    for (int i = 0; i < 2; ++i) {
        const size_t sufLen = strlen(kDirtSuffixes[i]);
        if (nameLen >= sufLen && _strnicmp(&texture->name[nameLen - sufLen], kDirtSuffixes[i], sufLen) == 0) {
            matchedSuffix = i;
            break;
        }
    }
    if (matchedSuffix < 0)
        return texture;

    char baseName[32]{};
    const size_t baseLen = nameLen - strlen(kDirtSuffixes[matchedSuffix]);
    strncpy_s(baseName, sizeof(baseName), texture->name, baseLen);

    RwTexture* baseTex = RwTexDictionaryFindNamedTexture(txd, baseName);
    if (baseTex) {
        int maxDim = texture->raster->width;
        if (maxDim <= texture->raster->height)
            maxDim = texture->raster->height;
        if (maxDim <= baseTex->raster->width)
            maxDim = baseTex->raster->width;
        if (maxDim <= baseTex->raster->height)
            maxDim = baseTex->raster->height;

        int targetSize = 2048;
        if (maxDim <= 1024) {
            if (maxDim <= 512)
                targetSize = (maxDim > 256) ? 512 : 256;
            else
                targetSize = 1024;
        }

        GetMapsData(baseTex)->m_pLinkTex = texture;
        TextureMapsData* dirtData = GetMapsData(texture);
        dirtData->m_pParentTex = baseTex;
        dirtData->m_nType = 4;
        RwRaster* rtRaster = RwRasterCreate(targetSize, targetSize, 0, 5);
        dirtData->m_pRenderTex = RwTextureCreate(rtRaster);
    }

    return texture;
}

void* __cdecl TextureMapsCtor(void* object, RwInt32 /*offsetInObject*/, RwInt32 /*sizeInObject*/) {
    auto* data = GetMapsData(static_cast<RwTexture*>(object));
    data->m_nType = 1;
    data->m_pParentTex = nullptr;
    data->m_pLinkTex = nullptr;
    data->m_pRenderTex = nullptr;
    return object;
}

void* __cdecl TextureMapsDtor(void* object, RwInt32 /*offsetInObject*/, RwInt32 /*sizeInObject*/) {
    if (object) {
        TextureMapsData* data = GetMapsData(static_cast<RwTexture*>(object));
        if (data->m_pRenderTex)
            RwTextureDestroy(data->m_pRenderTex);
    }
    return object;
}

void* __cdecl TextureMapsCopy(void* dstObject, const void* srcObject, RwInt32 /*offsetInObject*/, RwInt32 /*sizeInObject*/) {
    auto* dst = GetMapsData(static_cast<RwTexture*>(dstObject));
    const auto* src = GetMapsData(const_cast<RwTexture*>(static_cast<const RwTexture*>(srcObject)));

    dst->m_nType = src->m_nType;
    dst->m_pParentTex = src->m_pParentTex;
    dst->m_pLinkTex = src->m_pLinkTex;
    if (srcObject && src->m_pRenderTex) {
        RwRaster* rt = RwRasterCreate(src->m_pRenderTex->raster->width, src->m_pRenderTex->raster->height, 0, 5);
        dst->m_pRenderTex = RwTextureCreate(rt);
    }
    return dstObject;
}

} // namespace TextureManager
