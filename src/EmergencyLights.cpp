#include "EmergencyLights.h"
#include "VehicleData.h"
#include "CFile.h"
#include "TextureManager.h"
#include "CModelInfo.h"
#include "CVehicleModelInfo.h"
#include "CWeather.h"
#include "CShadows.h"
#include "CWorld.h"
#include "CPools.h"
#include <cmath>
#include <cstdio>

namespace EmergencyLights {

EmlVehicleEntry* __cdecl FindModelEntry(int modelId) {
    if (modelId == -1 || g_NumEmlEntries == 0)
        return nullptr;

    for (uint16_t i = 0; i < g_NumEmlEntries; ++i) {
        if (g_EmlEntries[i].modelId == modelId)
            return &g_EmlEntries[i];
    }
    return nullptr;
}

static void ReadNextEmlLine(FILE* file, char* buffer, int size) {
    do {
        if (!fgets(buffer, size, file)) {
            buffer[0] = '\0';
            return;
        }
    } while (buffer[0] == '#' || buffer[0] == ';');
}

void __cdecl ReadEmlFile(const char* filePath) {
    CFile::WriteLog("Reading eml file %s", filePath);
    FILE* file = fopen(filePath, "rt");
    if (!file)
        return;

    char line[512]{};
    ReadNextEmlLine(file, line, sizeof(line));

    EmlVehicleEntry& entry = g_EmlEntries[g_NumEmlEntries];
    int lightCount = 0;
    sscanf(line, "%d %d", &entry.modelId, &lightCount);
    entry.numLights = static_cast<uint16_t>(lightCount);
    entry.lights = new EmlLightDef[entry.numLights]{};

    for (uint16_t i = 0; i < entry.numLights; ++i) {
        ReadNextEmlLine(file, line, sizeof(line));

        int id = 1;
        int parentId = 0;
        unsigned int r = 0, g = 0, b = 0, a = 0;
        int lightType = 0;
        float coronaSize = 0.0f, shadowSize = 0.0f, flashInertia = 0.0f;
        int numSwitches = 0;
        int charsRead = 0;

        sscanf(line, "%d %d %X %X %X %X %d %f %f %f %d%n",
            &id, &parentId, &r, &g, &b, &a, &lightType,
            &coronaSize, &shadowSize, &flashInertia, &numSwitches, &charsRead);

        EmlLightDef& def = entry.lights[id - 1];
        def.parentId = static_cast<uint8_t>(parentId);
        def.r = static_cast<uint8_t>(r);
        def.g = static_cast<uint8_t>(g);
        def.b = static_cast<uint8_t>(b);
        def.a = static_cast<uint8_t>(a);
        def.lightType = static_cast<uint8_t>(lightType);
        def.coronaSize = coronaSize;
        def.shadowSize = shadowSize;
        def.flashInertia = flashInertia;

        if (numSwitches != 0) {
            def.numSwitches = static_cast<uint8_t>(numSwitches);
            def.switchTimes = new uint32_t[numSwitches]{};
            const char* cursor = line + charsRead;
            int startState = 0;
            int stepRead = 0;
            if (sscanf(cursor, " %d%n", &startState, &stepRead) == 1) {
                def.startState = static_cast<uint8_t>(startState);
                cursor += stepRead;
            }
            for (int s = 0; s < numSwitches; ++s) {
                int swTime = 0;
                if (sscanf(cursor, " %d%n", &swTime, &stepRead) == 1) {
                    def.switchTimes[s] = static_cast<uint32_t>(swTime);
                    cursor += stepRead;
                }
            }
        } else {
            def.switchTimes = nullptr;
            def.numSwitches = 0;
        }
    }

    ++g_NumEmlEntries;
    fclose(file);
}

void LoadAll() {
    CFile::FindFiles(CFile::MakePluginPath("ImVehFt\\eml\\*.eml"), ReadEmlFile);
}

void Shutdown() {
    CFile::WriteLog("Deleting eml lights...");
    for (uint16_t i = 0; i < g_NumEmlEntries; ++i) {
        if (g_EmlEntries[i].lights) {
            for (uint16_t j = 0; j < g_EmlEntries[i].numLights; ++j)
                delete[] g_EmlEntries[i].lights[j].switchTimes;
            delete[] g_EmlEntries[i].lights;
            g_EmlEntries[i].lights = nullptr;
        }
    }
    g_NumEmlEntries = 0;
    CFile::WriteLog("Finished.");
}

__declspec(naked) void SirenCheckHook() {
    static constexpr uintptr_t kHasEmlTarget = 0x6ABC71;
    static constexpr uintptr_t kVanillaResume = 0x6AB35A;
    __asm {
        mov     g_pCurrentSirenVehicle, esi
        movsx   eax, word ptr [esi + 22h]
        push    eax
        call    FindModelEntry
        add     esp, 4
        test    eax, eax
        jz      no_eml
        jmp     kHasEmlTarget
    no_eml:
        movsx   eax, word ptr [esi + 22h]
        lea     edi, [eax - 197h]
        jmp     kVanillaResume
    }
}

__declspec(naked) void SirenDisableHook1() {
    __asm {
        pushad
        mov     g_pCurrentSirenVehicle, esi
        mov     eax, esi
        cmp     dword ptr [eax + 594h], 0Bh
        jz      done_hook1
        and     byte ptr [eax + 428h], 0EFh
    done_hook1:
        popad
        retn
    }
}

__declspec(naked) void SirenDisableHook2() {
    __asm {
        pushad
        mov     g_pCurrentSirenVehicle, esi
        mov     eax, esi
        cmp     dword ptr [eax + 594h], 0Bh
        jz      done_hook2
        and     byte ptr [eax + 4A8h], 0E7h
        mov     eax, g_pCurrentSirenVehicle
        and     byte ptr [eax + 428h], 0BFh
    done_hook2:
        popad
        retn
    }
}

void __cdecl PointLightsAddLightHook(
    CVehicle* vehicle, uint8_t lightType,
    float px, float py, float pz,
    float dx, float dy, float dz,
    float radius, float r, float g, float b,
    uint8_t fogType, uint8_t generateExtraShadows, void* entityAffected)
{
    const float finalRadius = GetVehicleData(vehicle).m_bHighBeam ? 35.0f : radius;
    plugin::Call<0x7000E0>(
        lightType, px, py, pz, dx, dy, dz,
        finalRadius, r, g, b, fogType, generateExtraShadows, entityAffected);
}

__declspec(naked) void PointLightsHookTrampoline() {
    static constexpr uintptr_t kResumeAddr = 0x6E27EB;
    __asm {
        mov     g_pCurrentPointLightVehicle, esi
        push    esi
        call    PointLightsAddLightHook
        add     esp, 4
        jmp     kResumeAddr
    }
}

void __cdecl TailBrakeCoronaHook(
    int id, CEntity* attachTo, uint8_t r, uint8_t g, uint8_t b, uint8_t /*origAlpha*/,
    CVector* posn, float radius, float farClip, uint8_t coronaType, uint8_t flareType,
    uint8_t enableReflection, uint8_t checkObstacles, int arg14, float angle,
    uint8_t longDistance, float nearClip, uint8_t fadeState, float fadeSpeed,
    uint8_t onlyFromBelow, uint8_t whiteCore)
{
    uint8_t alpha = 200; // 0xC8 (-56 signed)
    auto* vehicle = reinterpret_cast<CVehicle*>(attachTo);
    if (!vehicle ||
        GetVehicleData(vehicle).m_pHierarchy->m_bHasRightBrakeLight ||
        GetVehicleData(vehicle).m_pHierarchy->m_bHasLeftBrakeLight ||
        vehicle->m_fBreakPedal <= 0.0f ||
        vehicle->bIsHandbrakeOn ||
        !vehicle->m_pDriver)
    {
        alpha = 120;
    }

    const float finalRadius = static_cast<float>(CWeather::Foggyness * 1.8f + radius * 1.5f);
    const uint8_t finalRed = (r != 0) ? 100 : 0;

    plugin::Call<0x6FC580>(
        id, attachTo, finalRed, g, b, alpha,
        posn, finalRadius, farClip, coronaType, flareType,
        enableReflection, checkObstacles, arg14, angle,
        longDistance, nearClip, fadeState, fadeSpeed,
        onlyFromBelow, whiteCore);
}

void __cdecl RegisterCoronaHook(
    int id, CEntity* attachTo, uint8_t r, uint8_t g, uint8_t b, uint8_t /*alpha*/,
    CVector* posn, float radius, float farClip, uint8_t coronaType, uint8_t flareType,
    uint8_t enableReflection, uint8_t checkObstacles, int arg14, float angle,
    uint8_t longDistance, float nearClip, uint8_t fadeState, float fadeSpeed,
    uint8_t onlyFromBelow, uint8_t whiteCore)
{
    auto* vehicle = reinterpret_cast<CVehicle*>(attachTo);
    const float finalRadius = CWeather::Foggyness + radius + (GetVehicleData(vehicle).m_bHighBeam ? 1.0f : 0.0f);

    plugin::Call<0x6FC580>(
        id, attachTo, r, g, b, static_cast<uint8_t>(128),
        posn, finalRadius, farClip, coronaType, flareType,
        enableReflection, checkObstacles, arg14, angle,
        longDistance, nearClip, fadeState, fadeSpeed,
        onlyFromBelow, whiteCore);
}

void __fastcall HeadLightShadowHook(CVehicle* self, int /*edx*/, float* mtx, char isRight) {
    const uint16_t modelIndex = static_cast<uint16_t>(self->m_nModelIndex);
    auto* vmi = reinterpret_cast<CVehicleModelInfo*>(CModelInfo::ms_modelInfoPtrs[modelIndex]);
    const CVector& frontLight = vmi->m_pVehicleStruct->m_avDummyPos[0];
    float sideOffset = frontLight.x;
    const float minY = frontLight.y;
    if (!isRight)
        sideOffset = -sideOffset;

    const float* basePos = self->m_matrix ? &self->m_matrix->pos.x : &self->m_placement.m_vPosn.x;
    CVector pos(basePos[0], basePos[1], basePos[2]);

    float upX = mtx[4], upY = mtx[5];
    const double upLenSq = static_cast<double>(upX) * upX + static_cast<double>(upY) * upY;
    if (upLenSq != 0.0) {
        const double invLen = 1.0 / std::sqrt(upLenSq);
        upX = static_cast<float>(upX * invLen);
        upY = static_cast<float>(upY * invLen);
    }

    float rightX = mtx[0], rightY = mtx[1];
    const double rightLenSq = static_cast<double>(rightX) * rightX + static_cast<double>(rightY) * rightY;
    if (rightLenSq != 0.0) {
        const double invLen = 1.0 / std::sqrt(rightLenSq);
        rightX = static_cast<float>(rightX * invLen);
        rightY = static_cast<float>(rightY * invLen);
    }

    const double widthHalf = (self->m_nVehicleSubClass == 9 || modelIndex == 471)
        ? 8.0
        : std::fabs(static_cast<double>(sideOffset)) * 16.0;
    const double depthScale = widthHalf + widthHalf;
    const double fwdDist = depthScale + 0.35 + minY;

    pos.x = static_cast<float>(fwdDist * upX + rightX * sideOffset + pos.x);
    pos.y = static_cast<float>(fwdDist * upY + sideOffset * rightY + pos.y);
    pos.z += 2.0f;

    RwTexture* tex = GetVehicleData(self).m_bHighBeam
        ? TextureManager::g_pHeadlightLargeTex
        : TextureManager::g_pHeadlightSmallTex;
    CVehicle* playerVeh = plugin::CallAndReturn<CVehicle*, 0x56E0D0>(-1, false);

    CShadows::StoreShadowToBeRendered(
        2, tex, &pos,
        static_cast<float>(depthScale * upX),
        static_cast<float>(upY * depthScale),
        static_cast<float>(widthHalf * upY),
        static_cast<float>(-(upX * widthHalf)),
        255, 60, 60, 60, 6.0f, false, 1.0f, nullptr, self == playerVeh);
}

void __fastcall SingleLightShadowHook(CVehicle* self, int /*edx*/, float* mtx) {
    auto* vmi = reinterpret_cast<CVehicleModelInfo*>(CModelInfo::ms_modelInfoPtrs[self->m_nModelIndex]);
    const CVector& frontLight = vmi->m_pVehicleStruct->m_avDummyPos[0];
    const float minX = frontLight.x;
    const float minY = frontLight.y;

    const float* basePos = self->m_matrix ? &self->m_matrix->pos.x : &self->m_placement.m_vPosn.x;
    CVector pos(basePos[0], basePos[1], basePos[2]);

    float upX = mtx[4], upY = mtx[5];
    const double upLenSq = static_cast<double>(upX) * upX + static_cast<double>(upY) * upY;
    if (upLenSq != 0.0) {
        const double invLen = 1.0 / std::sqrt(upLenSq);
        upX = static_cast<float>(upX * invLen);
        upY = static_cast<float>(upY * invLen);
    }

    const double widthHalf = static_cast<double>(minX) * 16.0;
    const double fwdDist = widthHalf + 1.0 + minY;

    pos.x = static_cast<float>(upX * fwdDist + pos.x);
    pos.y = static_cast<float>(fwdDist * upY + pos.y);
    pos.z += 2.0f;

    RwTexture* tex = GetVehicleData(self).m_bHighBeam
        ? TextureManager::g_pHeadlightLargeTex
        : TextureManager::g_pHeadlightSmallTex;
    CVehicle* playerVeh = plugin::CallAndReturn<CVehicle*, 0x56E0D0>(-1, false);

    CShadows::StoreShadowToBeRendered(
        2, tex, &pos,
        static_cast<float>(widthHalf * upX),
        static_cast<float>(upY * widthHalf),
        static_cast<float>(widthHalf * upY),
        static_cast<float>(-(upX * widthHalf)),
        255, 60, 60, 60, 6.0f, false, 1.0f, nullptr, self == playerVeh);
}

} // namespace EmergencyLights
