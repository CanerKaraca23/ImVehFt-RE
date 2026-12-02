#include "VehicleMaterials.h"
#include "CFile.h"
#include "TextureManager.h"
#include "ImVehFtDecals.h"
#include "LicensePlates.h"
#include "EmergencyLights.h"
#include "CarColors.h"
#include "VehicleLights.h"
#include "CModelInfo.h"
#include "CTxdStore.h"
#include "CSprite2d.h"
#include "CScene.h"
#include "CRect.h"
#include "CRGBA.h"
#include <array>
#include <cstdio>
#include <cstring>

namespace VehicleMaterials {

namespace {
    constexpr std::array<uint32_t, 18> kLightMaterialColors = {
        0x00AFFF, 0xC8FF00, 0x00FFB9, 0x003CFF, 0x00FFB8, 0x003BFF,
        0x00ADFF, 0xC6FF00, 0x00AEFF, 0xC7FF00, 0x00FFB7, 0x00FFB6,
        0x00FFB5, 0x003AFF, 0x0039FF, 0x0038FF, 0xFF1000, 0xFF1100
    };

    void PushRestore(void* restoreBufPtr, void* fieldAddr, uint32_t origVal) {
        auto** cursor = reinterpret_cast<uint8_t**>(restoreBufPtr);
        *reinterpret_cast<void**>(*cursor) = fieldAddr;
        *reinterpret_cast<uint32_t*>(*cursor + 4) = origVal;
        *cursor += 8;
    }

    template <typename T>
    void PushRestoreField(void* restoreBufPtr, T* fieldAddr) {
        static_assert(sizeof(T) == 4, "Restorable field must be 32-bit");
        uint32_t raw = 0;
        memcpy(&raw, fieldAddr, 4);
        PushRestore(restoreBufPtr, fieldAddr, raw);
    }

    RwTexture* FindTexWithOnSuffix(RwTexDictionary* txd, const char* baseName) {
        if (!txd || !baseName)
            return nullptr;
        char onName[40]{};
        strcpy_s(onName, sizeof(onName), baseName);
        strcat_s(onName, sizeof(onName), "_on");
        return RwTexDictionaryFindNamedTexture(txd, onName);
    }

    void ApplyEmlMaterial(
        RpMaterial* material, void* restoreBuf, RwTexDictionary* txd,
        uint32_t color24, VehicleExtendedData* extData, bool isVehicleLightsMat)
    {
        if (!extData || !extData->m_pHierarchy->m_pEmlEntry)
            return;

        int emlIdx = -1;
        for (int i = 0; i < 16; ++i) {
            if (color24 == static_cast<uint32_t>(255 - i)) {
                emlIdx = i;
                break;
            }
        }
        if (emlIdx < 0)
            return;

        const IvfEmlDummy& eml = extData->m_pHierarchy->m_aEmlLights[emlIdx];
        if (!eml.def)
            return;

        PushRestoreField(restoreBuf, reinterpret_cast<uint32_t*>(&material->color));
        material->color.red = eml.def->r;
        material->color.green = eml.def->g;
        material->color.blue = eml.def->b;

        if (!eml.state)
            return;

        PushRestoreField(restoreBuf, &material->surfaceProps.ambient);
        PushRestoreField(restoreBuf, &material->surfaceProps.diffuse);
        PushRestoreField(restoreBuf, &material->surfaceProps.specular);

        material->surfaceProps.ambient = 16.0f;
        if (isVehicleLightsMat) {
            float spec = 0.0f, diff = 0.0f;
            memcpy(&spec, &g_nEmlSpecular, 4);
            memcpy(&diff, &g_nEmlDiffuse, 4);
            material->surfaceProps.specular = spec;
            material->surfaceProps.diffuse = diff;
        } else {
            material->surfaceProps.specular = 0.0f;
            material->surfaceProps.diffuse = 0.0f;
        }

        if (material->texture) {
            if (RwTexture* onTex = FindTexWithOnSuffix(txd, material->texture->name)) {
                PushRestoreField(restoreBuf, &material->texture);
                material->texture = onTex;
            }
        }
    }
} // namespace

RpMaterial* __cdecl RenderMaterialCB(RpMaterial* material, void* data) {
    VehicleExtendedData* extData = VehicleLights::g_pCurrentRenderVehicle
        ? &GetVehicleData(VehicleLights::g_pCurrentRenderVehicle)
        : nullptr;

    uint32_t rawColor = 0;
    memcpy(&rawColor, &material->color, 4);
    const uint32_t color24 = rawColor & 0xFFFFFFu;

    RwTexture* origTex = material->texture;
    auto* modelInfo = CModelInfo::ms_modelInfoPtrs[VehicleLights::g_nCurrentModelIndex];
    auto* txdEntry = modelInfo ? CTxdStore::ms_pTxdPool->GetAt(modelInfo->m_nTxdIndex) : nullptr;
    RwTexDictionary* txd = txdEntry ? txdEntry->m_pRwDictionary : nullptr;

    RwTexture* remapLink = origTex ? TextureManager::GetMapsData(origTex)->m_pLinkTex : nullptr;

    RwTexture* remapTex = CVehicleModelInfo::ms_pRemapTexture;
    if (remapTex && origTex && origTex->name[0] == '#') {
        PushRestoreField(data, &material->texture);
        if (remapLink) {
            TextureMapsData* rendered = ImVehFtDecals::Render(remapLink, remapTex, VehicleLights::g_fCurrentDirtLevel / 15.0f);
            material->texture = (rendered && rendered->m_pRenderTex) ? rendered->m_pRenderTex : remapTex;
        } else {
            material->texture = remapTex;
        }

        PushRestoreField(data, reinterpret_cast<uint32_t*>(&material->color));
        rawColor |= 0xFFFFFFu;
        memcpy(&material->color, &rawColor, 4);
        return material;
    }

    static uint32_t s_nUnusedMatCounter = 0;
    s_nUnusedMatCounter = 0;
    if (origTex) {
        if (remapLink) {
            PushRestoreField(data, &material->texture);
            TextureMapsData* rendered = ImVehFtDecals::Render(remapLink, origTex, VehicleLights::g_fCurrentDirtLevel / 15.0f);
            material->texture = (rendered && rendered->m_pRenderTex) ? rendered->m_pRenderTex : origTex;
        } else if (strcmp(origTex->name, "vehiclegrunge256") == 0) {
            plugin::Call<0x74DBC0>(material, TextureManager::g_apDirtTex256[VehicleLights::g_nCurrentDirtTexIndex]);
            if (strcmp(material->texture->name, "vehiclegrunge512") == 0) {
                plugin::Call<0x74DBC0>(material, TextureManager::g_apDirtTex512[VehicleLights::g_nCurrentDirtTexIndex]);
                goto check_lights_mat;
            }
            if (strcmp(material->texture->name, "vehiclegrunge_iv") == 0) {
                plugin::Call<0x74DBC0>(material, TextureManager::g_apDirtTexIV[VehicleLights::g_nCurrentDirtTexIndex]);
                goto check_lights_mat;
            }
            if (strcmp(material->texture->name, "tyrewall_dirt_1") == 0) {
                plugin::Call<0x74DBC0>(material, TextureManager::g_apTyreDirtTex[VehicleLights::g_nCurrentDirtTexIndex]);
                goto check_lights_mat;
            }
        } else if (strcmp(origTex->name, "vehiclegrunge512") == 0) {
            plugin::Call<0x74DBC0>(material, TextureManager::g_apDirtTex512[VehicleLights::g_nCurrentDirtTexIndex]);
        } else if (strcmp(origTex->name, "vehiclegrunge_iv") == 0) {
            plugin::Call<0x74DBC0>(material, TextureManager::g_apDirtTexIV[VehicleLights::g_nCurrentDirtTexIndex]);
        } else if (strcmp(origTex->name, "tyrewall_dirt_1") == 0) {
            plugin::Call<0x74DBC0>(material, TextureManager::g_apTyreDirtTex[VehicleLights::g_nCurrentDirtTexIndex]);
        } else if (!VehicleLights::g_bSampFix && VehicleLights::g_pCurrentRenderVehicle && extData && extData->m_bLightsOn) {
            if (strncmp(origTex->name, "plateback1", 10) == 0 ||
                strncmp(origTex->name, "plateback2", 10) == 0 ||
                strncmp(origTex->name, "plateback3", 10) == 0)
            {
                PushRestoreField(data, &material->texture);
                material->texture = LicensePlates::g_apPlateBackNight[0];
                PushRestoreField(data, &material->surfaceProps.ambient);
                material->surfaceProps.ambient = 16.0f;
            }
        }
    }

check_lights_mat:
    RwTexture* defaultLightsTex = *reinterpret_cast<RwTexture**>(0xB4E68C);
    RwTexture* lightsTex = txd ? RwTexDictionaryFindNamedTexture(txd, "vehiclelights") : nullptr;
    if (!lightsTex)
        lightsTex = defaultLightsTex;

    if (origTex == lightsTex || origTex == defaultLightsTex) {
        int lightIdx = -1;
        for (int i = 0; i < 18; ++i) {
            if (color24 == kLightMaterialColors[i]) {
                lightIdx = i;
                break;
            }
        }

        PushRestoreField(data, reinterpret_cast<uint32_t*>(&material->color));
        rawColor |= 0xFFFFFFu;
        memcpy(&material->color, &rawColor, 4);

        if (lightIdx == -1) {
            ApplyEmlMaterial(material, data, txd, color24, extData, true);
            return material;
        }

        const uint8_t state = VehicleLights::g_aCurrentLightStates[lightIdx];
        if (state == 0)
            return material;
        if (state == 2) {
            if (txd) {
                if (RwTexture* damTex = RwTexDictionaryFindNamedTexture(txd, "vehiclelights_dam")) {
                    PushRestoreField(data, &material->texture);
                    material->texture = damTex;
                }
            }
            return material;
        }

        PushRestoreField(data, &material->texture);
        PushRestoreField(data, &material->surfaceProps.ambient);
        PushRestoreField(data, &material->surfaceProps.diffuse);
        PushRestoreField(data, &material->surfaceProps.specular);

        RwTexture* onTex = txd ? RwTexDictionaryFindNamedTexture(txd, "vehiclelights_on") : nullptr;
        if (!onTex)
            onTex = *reinterpret_cast<RwTexture**>(0xB4E690);
        material->texture = onTex;
        material->surfaceProps.ambient = 16.0f;
        material->surfaceProps.specular = 0.0f;
        material->surfaceProps.diffuse = 0.0f;
        return material;
    }

    int colorSlot = -1;
    switch (color24) {
        case 0x00FF3C: colorSlot = CVehicleModelInfo::ms_currentCol[0]; break;
        case 0xAF00FF: colorSlot = CVehicleModelInfo::ms_currentCol[1]; break;
        case 0xFFFF00: colorSlot = CVehicleModelInfo::ms_currentCol[2]; break;
        case 0xFF00FF: colorSlot = CVehicleModelInfo::ms_currentCol[3]; break;
        case 0xFF1100: {
            PushRestoreField(data, reinterpret_cast<uint32_t*>(&material->color));
            if (VehicleLights::g_aCurrentLightStates[20]) {
                rawColor |= 0xFFFFFFu;
                memcpy(&material->color, &rawColor, 4);
            } else {
                material->color.alpha = 0;
            }
            return material;
        }
        case 0xFF0F00: {
            PushRestoreField(data, reinterpret_cast<uint32_t*>(&material->color));
            rawColor |= 0xFFFFFFu;
            memcpy(&material->color, &rawColor, 4);
            if (VehicleLights::g_aCurrentLightStates[16]) {
                PushRestoreField(data, &material->surfaceProps.ambient);
                PushRestoreField(data, &material->surfaceProps.diffuse);
                material->surfaceProps.ambient = 16.0f;
                material->surfaceProps.diffuse = 0.0f;
                if (origTex) {
                    if (RwTexture* onTex = FindTexWithOnSuffix(txd, origTex->name)) {
                        PushRestoreField(data, &material->texture);
                        material->texture = onTex;
                    }
                }
            }
            return material;
        }
        default:
            ApplyEmlMaterial(material, data, txd, color24, extData, false);
            return material;
    }

    PushRestoreField(data, reinterpret_cast<uint32_t*>(&material->color));
    if (extData && extData->m_pCustomColors && colorSlot >= 0 && colorSlot < extData->m_nNumCustomColors) {
        material->color.red = extData->m_pCustomColors[colorSlot].r;
        material->color.green = extData->m_pCustomColors[colorSlot].g;
        material->color.blue = extData->m_pCustomColors[colorSlot].b;
    } else {
        const auto& c = CVehicleModelInfo::ms_vehicleColourTable[colorSlot];
        material->color.red = c.r;
        material->color.green = c.g;
        material->color.blue = c.b;
    }
    return material;
}

void __cdecl DrawMenuLogo() {
    CSprite2d sprite;
    const bool menuActive = *reinterpret_cast<const uint8_t*>(0xBA67A4) != 0;
    const bool wantsRestart = *reinterpret_cast<const uint8_t*>(0xBA677A) != 0;
    const bool flagA4 = *reinterpret_cast<const uint8_t*>(0xBA68A4) != 0;
    const uint8_t screenId = *reinterpret_cast<const uint8_t*>(0xBA68A5);

    if (menuActive && !wantsRestart && flagA4 && (screenId == 34 || screenId == 41)) {
        if (TextureManager::g_pLogoTex) {
            sprite.m_pTexture = TextureManager::g_pLogoTex;
            const float sw = static_cast<float>(RsGlobal.maximumWidth);
            const float sh = static_cast<float>(RsGlobal.maximumHeight);
            const float padSmall = 17.0f * sh * 0.0009765625f;
            const float padLarge = 200.0f * sh * 0.0009765625f;
            const CRect rect(sw - padLarge, sh - padLarge, sw - padSmall, sh - padSmall);
            sprite.Draw(rect, CRGBA(255, 255, 255, 255));
        } else {
            TextureManager::g_pLogoTex = TextureManager::LoadEmbeddedLogoTexture();
        }
    }
    sprite.m_pTexture = nullptr;
}

int LoadTextures() {
    auto loadGrungeStage = [](int stage, const char* relPath) {
        g_CurrentGrungeStage = stage;
        strcpy_s(g_GrungeTempPath, sizeof(g_GrungeTempPath), CFile::MakePluginPath(relPath));
        plugin::Call<0x5D5BC0>();
    };

    loadGrungeStage(1, "ImVehFt\\grunge\\vehiclegrunge256.png");
    loadGrungeStage(2, "ImVehFt\\grunge\\vehiclegrunge512.png");
    loadGrungeStage(3, "ImVehFt\\grunge\\vehiclegrunge_iv.png");

    for (int i = 0; i < 16; ++i) {
        char tyrePath[512]{};
        sprintf_s(tyrePath, sizeof(tyrePath), "%s%d.png", CFile::MakePluginPath("ImVehFt\\tyres\\tyrewall_dirt_"), i + 1);
        RwTexture* tex = TextureManager::LoadTextureFromPng("_tyre", tyrePath);
        tex->filterAddressing = 2;
        strcpy_s(tex->name, sizeof(tex->name), "tyrewall_dirt_1");
        TextureManager::g_apTyreDirtTex[i] = tex;
    }

    TextureManager::g_pHeadlightSmallTex = TextureManager::LoadTextureFromPng(
        "IVF_texHeadlightS", CFile::MakePluginPath("ImVehFt\\shadows\\headlight_s.png"));
    TextureManager::g_pHeadlightLargeTex = TextureManager::LoadTextureFromPng(
        "IVF_texHeadlightL", CFile::MakePluginPath("ImVehFt\\shadows\\headlight_l.png"));
    TextureManager::g_pTaillightTex = TextureManager::LoadTextureFromPng(
        "IVF_texTaillight", CFile::MakePluginPath("ImVehFt\\shadows\\taillight.png"));
    TextureManager::g_pBackfireTex = TextureManager::LoadTextureFromPng(
        "IVF_texBackfire", CFile::MakePluginPath("ImVehFt\\shadows\\backfire.png"));
    TextureManager::g_pPointlightTex = TextureManager::LoadTextureFromPng(
        "IVF_texPointlight", CFile::MakePluginPath("ImVehFt\\shadows\\pointlight.png"));

    EmergencyLights::g_NumEmlEntries = 0;
    EmergencyLights::LoadAll();
    CarColors::LoadAll();
    return 1;
}

static void __cdecl DoGrungeLoad1() {
    g_pTempGrungeImage = RtPNGImageRead(g_GrungeTempPath);
    RwImageFindRasterFormat(g_pTempGrungeImage, 4, &g_GrungeWidth, &g_GrungeHeight, &g_GrungeDepth, &g_GrungeFlags);
    g_pTempGrungeRaster = RwRasterCreate(g_GrungeWidth, g_GrungeHeight, g_GrungeDepth, g_GrungeFlags);
    RwRasterSetFromImage(g_pTempGrungeRaster, g_pTempGrungeImage);
    RwImageDestroy(g_pTempGrungeImage);
    g_pTempGrungeTex = RwTextureCreate(g_pTempGrungeRaster);
}

__declspec(naked) void GrungeLoadHook1() {
    static constexpr uintptr_t kResumeAddr = 0x5D5BEA;
    __asm {
        pushad
        call    DoGrungeLoad1
        popad
        mov     eax, g_pTempGrungeTex
        jmp     kResumeAddr
    }
}

static void __cdecl DoGrungeStore2() {
    switch (g_CurrentGrungeStage) {
        case 1:
            strcpy_s(g_pTempGrungeTex->name, sizeof(g_pTempGrungeTex->name), "vehiclegrunge256");
            TextureManager::g_apDirtTex256[g_CurrentGrungeIndex] = g_pTempGrungeTex;
            break;
        case 2:
            strcpy_s(g_pTempGrungeTex->name, sizeof(g_pTempGrungeTex->name), "vehiclegrunge512");
            TextureManager::g_apDirtTex512[g_CurrentGrungeIndex] = g_pTempGrungeTex;
            break;
        case 3:
            strcpy_s(g_pTempGrungeTex->name, sizeof(g_pTempGrungeTex->name), "vehiclegrunge_iv");
            TextureManager::g_apDirtTexIV[g_CurrentGrungeIndex] = g_pTempGrungeTex;
            break;
    }
}

__declspec(naked) void GrungeLoadHook2() {
    static constexpr uintptr_t kResumeAddr = 0x5D5C37;
    __asm {
        mov     g_pTempGrungeTex, eax
        mov     g_CurrentGrungeIndex, ebp
        pushad
        call    DoGrungeStore2
        popad
        sub     esp, 8
        mov     ecx, g_pTempGrungeTex
        jmp     kResumeAddr
    }
}

static void __cdecl DoGrungeUnload() {
    for (int i = 0; i < 16; ++i) {
        if (TextureManager::g_apDirtTex256[i]) RwTextureDestroy(TextureManager::g_apDirtTex256[i]);
        if (TextureManager::g_apDirtTex512[i]) RwTextureDestroy(TextureManager::g_apDirtTex512[i]);
        if (TextureManager::g_apDirtTexIV[i]) RwTextureDestroy(TextureManager::g_apDirtTexIV[i]);
        if (TextureManager::g_apTyreDirtTex[i]) TextureManager::UnloadTexture(TextureManager::g_apTyreDirtTex[i]);
        TextureManager::g_apDirtTex256[i] = nullptr;
        TextureManager::g_apDirtTex512[i] = nullptr;
        TextureManager::g_apDirtTexIV[i] = nullptr;
        TextureManager::g_apTyreDirtTex[i] = nullptr;
    }

    auto safeUnload = [](RwTexture*& tex) {
        if (tex) {
            TextureManager::UnloadTexture(tex);
            tex = nullptr;
        }
    };
    safeUnload(TextureManager::g_pLogoTex);
    safeUnload(TextureManager::g_pHeadlightSmallTex);
    safeUnload(TextureManager::g_pHeadlightLargeTex);
    safeUnload(TextureManager::g_pTaillightTex);
    safeUnload(TextureManager::g_pBackfireTex);
    safeUnload(TextureManager::g_pPointlightTex);

    for (auto& p : LicensePlates::g_apPlateBackNight) {
        if (p) {
            RwTextureDestroy(p);
            p = nullptr;
        }
    }
}

__declspec(naked) void GrungeUnloadHook() {
    static constexpr uintptr_t kResumeAddr = 0x5D5AF6;
    __asm {
        pushad
        call    DoGrungeUnload
        popad
        jmp     kResumeAddr
    }
}

RpClump* __fastcall CreateClumpInstance(CVehicleModelInfo* self, int /*edx*/) {
    RpClump* clump = plugin::CallMethodAndReturn<RpClump*, 0x4C5140>(self);
    auto* vehStruct = self->m_pVehicleStruct;

    if (vehStruct && vehStruct->m_nNumExtras != 0) {
        if (self->m_nVehicleType == 9 || self->m_nVehicleType == 10 || self->m_nVehicleType < 5)
            plugin::Call<0x4C53C0>(clump, 1);

        auto attachComponent = [&](int compIdx) {
            if (compIdx == -1)
                return;
            RpAtomic* compAtomic = vehStruct->m_apExtras[compIdx];
            if (!compAtomic)
                return;
            const char* name = plugin::CallAndReturn<const char*, 0x72FB30>(compAtomic->object.object.parent);
            if (RwFrame* dstFrame = plugin::CallAndReturn<RwFrame*, 0x4C5400>(clump, name)) {
                RpAtomic* cloned = RpAtomicClone(compAtomic);
                RpAtomicSetFrame(cloned, dstFrame);
                RpClumpAddAtomic(clump, cloned);
            }
        };

        const int comp1 = plugin::CallMethodAndReturn<int, 0x4C8040>(self);
        attachComponent(comp1);
        CVehicleModelInfo::ms_compsUsed[0] = static_cast<char>(comp1);

        const int comp2 = plugin::CallMethodAndReturn<int, 0x4C8120>(self);
        attachComponent(comp2);
        CVehicleModelInfo::ms_compsUsed[1] = static_cast<char>(comp2);
    } else {
        *reinterpret_cast<uint16_t*>(CVehicleModelInfo::ms_compsUsed) = 0xFFFFu;
    }

    RpClumpForAllAtomics(clump, reinterpret_cast<RpAtomicCallBack>(0x4C9410), nullptr);
    return clump;
}

RwFrame* __cdecl MoveObjectsCB(RwFrame* frame, void* data) {
    const char* name = plugin::CallAndReturn<const char*, 0x72FB30>(frame);
    if (strncmp(name, "extra", 5) != 0 && strncmp(name, "movspoiler", 10) != 0) {
        RwFrameForAllChildren(frame, MoveObjectsCB, data);
        RwFrameForAllObjects(frame, reinterpret_cast<RwObjectCallBack>(0x4C7700), data);
    }
    return frame;
}

} // namespace VehicleMaterials
