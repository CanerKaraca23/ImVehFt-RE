#pragma once

#include "VehicleData.h"
#include "CVehicle.h"
#include "RenderWare.h"
#include <array>
#include <cstdint>

namespace VehicleLights {
    // INI configuration
    inline bool g_bSampFix = false;                 // 0x1003AEF1
    inline bool g_bDisableBeamShape = true;         // 0x1003A6C7
    inline uint32_t g_nTurnLightsDelayMs = 500;     // 0x1003AED8
    inline uint32_t g_nTurnLightsDoubleDelayMs = 1000; // 0x1003BC70
    inline int g_nKeyFog = 74;                      // 0x1003BC04 ('J')
    inline int g_nKeyTurnL = 90;                    // 0x1003BC24 ('Z')
    inline int g_nKeyTurnR = 67;                    // 0x1003BC0C ('C')
    inline int g_nKeyTurnHazard = 88;               // 0x1003BBBC ('X')
    inline int g_nKeyTurnOff = 16;                  // 0x1003B6FC (Shift)
    inline int g_nKeyHeadlight = 71;                // 0x1003BC74 ('G')

    // Per-frame & input state
    inline int16_t g_PrevWeatherType = -1;          // 0x10037508
    inline uint8_t g_WeatherLightChange = 0;        // 0x1003A6C6 (1: entered storm, 2: left storm)
    inline bool g_bFogKeyWasDown = true;            // 0x100374BC (0xFF initial)
    inline uint32_t g_nLastHeadlightToggleTime = 0; // 0x1003BC20
    inline std::array<uint8_t, 21> g_aCurrentLightStates{}; // 0x1003AEDC..0x1003AEF0

    // Material render context
    inline float g_fCurrentDirtLevel = 0.0f;        // 0x1003C1EC
    inline CVehicle* g_pCurrentRenderVehicle = nullptr; // 0x1003C1FC
    inline int g_nCurrentModelIndex = 0;            // 0x1003AEF4
    inline int g_nCurrentDirtTexIndex = 0;          // 0x1003BC78

    // Brake light corona hooks state
    inline CVehicle* g_pBrakeHookVehicle = nullptr; // 0x1003BD88
    inline VehicleExtendedData* g_pBrakeHookExtData = nullptr; // 0x1003BD84
    inline float g_fBrakeMinSpeed = 0.0f;           // 0x1003C258

    // 0x10004B10: Weather transition hook at 0x53BFCC
    int16_t __cdecl WeatherHook();

    // 0x10004BB0: Updates player keybinds and AI turn indicators
    void UpdateVehicleControls(CVehicle* vehicle);

    // 0x100050E0: Hook at 0x6D6494 (__thiscall CVehicle::PreRenderDriverAndPassengers wrapper)
    void __fastcall PreRenderHook(CVehicle* self, int /*edx*/);

    // 0x10005670: Steps EML flash timers
    void UpdateEmlLights(CVehicle* vehicle);

    // 0x10005860: Renders all vehicle light dummies and EML lights (coronas + shadows)
    void __cdecl RenderVehicleLights(CVehicle* vehicle);

    // 0x10005B60, 0x10005D30, 0x10005EF0, 0x100060D0: Rear brake/tail/reverse beam & shadow helpers
    void DrawCombinedRearLightBeam(CVehicle* vehicle, int state);
    void DrawSideRearLightBeam(CVehicle* vehicle, int state, float xSign);
    void UpdateBrakeAndReverseBeams(CVehicle* vehicle);

    // 0x10006360: Aligns wheel hub_rf/lf/rm/lm/rb/lb frames with wheel transforms
    void __cdecl UpdateWheelHubs(CVehicle* vehicle);

    // 0x10006790 & 0x100069E0: Animates active movspoiler frames
    void UpdateSpoiler(IvfMovSpoiler* spoiler, CVehicle* vehicle);
    void __cdecl UpdateSpoilers(CVehicle* vehicle);

    // 0x10006A50: Rotates movsteer frame by steering angle
    void UpdateSteeringWheel(CVehicle* vehicle);

    // 0x10006AD0: Shows/hides extra* frames according to vehicle damage
    void UpdateExtraParts(CVehicle* vehicle);

    // 0x10006BE0 & 0x10007030: Core corona & shadow renderers for EML / standard dummies
    void RenderEmlLight(
        CVehicle* vehicle, RwFrame* frame, const CVector* camPos, int lightIndex,
        uint8_t r, uint8_t g, uint8_t b, uint8_t a,
        float coronaSize, bool hasParentTransform, float shadowSize, uint8_t lightType, float flashInertia);

    void RenderDummyLight(
        uint8_t coronaSizeDiv15, RwFrame* frame, CVehicle* vehicle, const CVector* camPos,
        int lightIndex, uint8_t r, uint8_t g, uint8_t b, bool hasParentTransform,
        uint8_t shadowParam, uint8_t viewType);

    // 0x100073F0: Ground light shadow helper
    void DrawGroundLightShadow(
        const CVector* posn, float width, float height, float angleDeg, float distance,
        RwTexture* texture, uint8_t r, uint8_t g, uint8_t b, uint8_t alpha);

    // 0x100074D0: Main render entry point hooked at 0x6D6617 (__cdecl)
    CVehicle* __cdecl ProcessVehicleHook(CVehicle* vehicle);

    // 0x10008D20: Computes 0..360 degree heading from vector x, y
    float GetVectorAngleDeg(const float* matrixAt);

    // Naked hooks for vanilla brake light corona at 0x6E18DA, 0x6E1A2D, 0x6E198E
    void BrakeSpeedCmpHook();   // 0x10007F50
    void BrakeCoronaCallHook(); // 0x10007F70
    void BrakeCondHook();       // 0x10007F90
}
