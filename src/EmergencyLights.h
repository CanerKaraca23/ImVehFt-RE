#pragma once

#include "plugin.h"
#include "CVehicle.h"
#include "RenderWare.h"
#include <array>
#include <cstdint>

#pragma pack(push, 1)
struct EmlLightDef {
    uint8_t parentId;       // +0x00
    uint8_t lightType;      // +0x01
    uint8_t startState;     // +0x02
    uint8_t numSwitches;    // +0x03
    uint32_t* switchTimes;  // +0x04
    uint8_t r;              // +0x08
    uint8_t g;              // +0x09
    uint8_t b;              // +0x0A
    uint8_t a;              // +0x0B
    float coronaSize;       // +0x0C
    float shadowSize;       // +0x10
    float flashInertia;     // +0x14
};
static_assert(sizeof(EmlLightDef) == 0x18, "EmlLightDef must be 24 bytes");

struct EmlVehicleEntry {
    int32_t modelId;        // +0x00
    uint16_t numLights;     // +0x04
    uint16_t pad6;          // +0x06
    EmlLightDef* lights;    // +0x08
};
static_assert(sizeof(EmlVehicleEntry) == 0x0C, "EmlVehicleEntry must be 12 bytes");
#pragma pack(pop)

namespace EmergencyLights {
    inline std::array<EmlVehicleEntry, 100> g_EmlEntries{}; // 0x1003B700
    inline uint16_t g_NumEmlEntries = 0;                    // 0x1003BD8C
    inline CVehicle* g_pCurrentSirenVehicle = nullptr;      // 0x1003BC2C
    inline CVehicle* g_pCurrentPointLightVehicle = nullptr; // 0x1003BC14

    // 0x10004A60: Finds EML definition entry for model ID
    EmlVehicleEntry* __cdecl FindModelEntry(int modelId);

    // 0x10003810: Parses a single .eml file
    void __cdecl ReadEmlFile(const char* filePath);

    // Loads all ImVehFt\eml\*.eml files
    void LoadAll();

    // 0x100030B0 helper: Frees allocated EML light arrays
    void Shutdown();

    // Naked/patch hooks
    void SirenCheckHook();          // 0x10003030 (jmp @ 0x6AB350)
    void SirenDisableHook1();       // 0x10003060 (call @ 0x6F3AED)
    void SirenDisableHook2();       // 0x10003080 (call @ 0x6F3973)
    void PointLightsHookTrampoline(); // 0x100031E0 (jmp @ 0x6E27E6)

    // 0x10003130: Wrapper around CPointLights::AddLight scaling radius to 35.0f on high beam
    void __cdecl PointLightsAddLightHook(
        CVehicle* vehicle, uint8_t lightType,
        float px, float py, float pz,
        float dx, float dy, float dz,
        float radius, float r, float g, float b,
        uint8_t fogType, uint8_t generateExtraShadows, void* entityAffected);

    // 0x10003200: Tail/brake corona hook called from 0x6E1A2D via BrakeCallHook
    void __cdecl TailBrakeCoronaHook(
        int id, CEntity* attachTo, uint8_t r, uint8_t g, uint8_t b, uint8_t alpha,
        CVector* posn, float radius, float farClip, uint8_t coronaType, uint8_t flareType,
        uint8_t enableReflection, uint8_t checkObstacles, int arg14, float angle,
        uint8_t longDistance, float nearClip, uint8_t fadeState, float fadeSpeed,
        uint8_t onlyFromBelow, uint8_t whiteCore);

    // 0x10003340: Headlight corona hook at 0x6E0DF7
    void __cdecl RegisterCoronaHook(
        int id, CEntity* attachTo, uint8_t r, uint8_t g, uint8_t b, uint8_t alpha,
        CVector* posn, float radius, float farClip, uint8_t coronaType, uint8_t flareType,
        uint8_t enableReflection, uint8_t checkObstacles, int arg14, float angle,
        uint8_t longDistance, float nearClip, uint8_t fadeState, float fadeSpeed,
        uint8_t onlyFromBelow, uint8_t whiteCore);

    // 0x10003400: Dual headlight ground shadow hook at 0x6E174B / 0x6E175E
    void __fastcall HeadLightShadowHook(CVehicle* self, int /*edx*/, float* mtx, char isRight);

    // 0x10003660: Single headlight ground shadow hook at 0x6E173C / 0x6E1773
    void __fastcall SingleLightShadowHook(CVehicle* self, int /*edx*/, float* mtx);
}
