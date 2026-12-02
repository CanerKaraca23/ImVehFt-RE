#include "VehicleLights.h"
#include "EmergencyLights.h"
#include "TextureManager.h"
#include "VehicleHierarchy.h"
#include "CWeather.h"
#include "CTimer.h"
#include "CModelInfo.h"
#include "CVehicleModelInfo.h"
#include "CShadows.h"
#include "CVector.h"
#include <Windows.h>
#include <cmath>
#include <cstring>

namespace VehicleLights {

static constexpr double kRadToDeg = 57.2957763671875;
static constexpr double kDegToRad = 0.01745329238474369;

static bool IsStormWeather(int16_t weather) {
    return weather == 8 || weather == 9 || weather == 16 || weather == 19;
}

static bool IsKeyPressed(int vk) {
    return (static_cast<uint16_t>(GetKeyState(vk)) >> 8) == 0xFF;
}

static uint8_t GetLightStatus(const CVehicle* vehicle, int lightId) {
    return plugin::CallMethodAndReturn<uint8_t, 0x6C2130>(
        const_cast<void*>(reinterpret_cast<const void*>(reinterpret_cast<const uint8_t*>(vehicle) + 0x5A0)),
        lightId);
}

static uint8_t GetPanelStatus(const CVehicle* vehicle, int panelId) {
    return plugin::CallMethodAndReturn<uint8_t, 0x6C2180>(
        const_cast<void*>(reinterpret_cast<const void*>(reinterpret_cast<const uint8_t*>(vehicle) + 0x5A0)),
        panelId);
}

static uint8_t GetDoorStatus(const CVehicle* vehicle, int doorId) {
    return plugin::CallMethodAndReturn<uint8_t, 0x6C2230>(
        const_cast<void*>(reinterpret_cast<const void*>(reinterpret_cast<const uint8_t*>(vehicle) + 0x5A0)),
        doorId);
}

static void ReadPathNodeCoords(uint16_t packedAddr, float& outX, float& outY) {
    const auto* areaLoaded = reinterpret_cast<const uintptr_t*>(0x96F854);
    const auto* areaNodes = reinterpret_cast<const uint8_t* const*>(0x96F974);
    const uint32_t area = packedAddr >> 10;
    if (areaLoaded[area] != 0) {
        const auto* node = reinterpret_cast<const uint16_t*>(areaNodes[area] + 14 * (packedAddr & 0x3FF));
        int x = node[0];
        int y = node[1];
        if (x >= 0x8000) x -= 0x10000;
        if (y >= 0x8000) y -= 0x10000;
        outX = static_cast<float>(x * 0.125);
        outY = static_cast<float>(y * 0.125);
    }
}

static float NormalizeAngleDeg(float deg) {
    while (deg < 0.0f)
        deg += 360.0f;
    while (deg > 360.0f)
        deg -= 360.0f;
    return deg;
}

static uint8_t CalcShadowChannelAlpha(uint8_t baseState) {
    switch (baseState) {
        case 1: return 50;
        case 2: return 20;
        case 3: return 70;
        default: return 0;
    }
}

static double ClampedTrafficBrightness() {
    return (CWeather::TrafficLightsBrightness >= 0.2f)
        ? static_cast<double>(CWeather::TrafficLightsBrightness)
        : 0.2;
}

int16_t __cdecl WeatherHook() {
    const int16_t prev = g_PrevWeatherType;
    g_WeatherLightChange = 0;

    if (prev == -1) {
        g_PrevWeatherType = CWeather::OldWeatherType;
        return CWeather::OldWeatherType;
    }

    const int16_t current = CWeather::OldWeatherType;
    if (prev != current) {
        if (IsStormWeather(current)) {
            if (!IsStormWeather(prev))
                g_WeatherLightChange = 1;
        } else if (IsStormWeather(prev)) {
            g_WeatherLightChange = 2;
            g_PrevWeatherType = current;
            return prev;
        }
    }

    g_PrevWeatherType = current;
    return prev;
}

float GetVectorAngleDeg(const float* matrixAt) {
    const float rad = plugin::CallAndReturn<float, 0x53CC70>(matrixAt[0], matrixAt[1]);
    float deg = static_cast<float>(rad * kRadToDeg - 90.0);
    while (deg < 0.0f)
        deg += 360.0f;
    return deg;
}

void DrawGroundLightShadow(
    const CVector* posn, float width, float height, float angleDeg, float distance,
    RwTexture* texture, uint8_t r, uint8_t g, uint8_t b, uint8_t alpha)
{
    const double radY = angleDeg * kDegToRad;
    const double radX = (angleDeg + 90.0) * kDegToRad;

    const float frontX = static_cast<float>(std::sin(radY) * width * 0.5);
    const float frontY = static_cast<float>(std::cos(radY) * width * 0.5);
    const float sideX = static_cast<float>(std::sin(radX) * height * 0.5);
    const float sideY = static_cast<float>(std::cos(radX) * height * 0.5);

    CShadows::StoreShadowToBeRendered(
        2, texture, const_cast<CVector*>(posn),
        sideY, sideX, frontY, frontX,
        alpha, r, g, b, distance, false, 1.0f, nullptr, true);
}

void UpdateVehicleControls(CVehicle* vehicle) {
    VehicleExtendedData& ext = GetVehicleData(vehicle);
    if (!vehicle->m_pDriver || !vehicle->bEngineOn)
        return;

    if (g_WeatherLightChange == 1)
        ext.m_bFogLights = true;
    else if (g_WeatherLightChange == 2)
        ext.m_bFogLights = false;

    CPed* playerPed = *reinterpret_cast<CPed**>(0xB7CD98);
    if (vehicle->m_pDriver == playerPed) {
        const bool fogDown = IsKeyPressed(g_nKeyFog);
        if (fogDown && !g_bFogKeyWasDown)
            ext.m_bFogLights = !ext.m_bFogLights;
        g_bFogKeyWasDown = fogDown;

        if (IsKeyPressed(g_nKeyHeadlight) && (CTimer::m_snTimeInMilliseconds - g_nLastHeadlightToggleTime) > 250u) {
            ext.m_bHighBeam = !ext.m_bHighBeam;
            g_nLastHeadlightToggleTime = CTimer::m_snTimeInMilliseconds;
            plugin::CallMethod<0x506EA0>(reinterpret_cast<void*>(0xB6BC90), 37, 0.0f, 1.0f);
        }
    }

    ext.m_bLightsOn = plugin::CallMethodAndReturn<bool, 0x6D55C0>(vehicle);

    const uint32_t elapsed = CTimer::m_snTimeInMilliseconds - ext.m_nTurnLightStartTime;
    if (vehicle->m_pDriver != playerPed) {
        if (elapsed > g_nTurnLightsDoubleDelayMs) {
            ext.m_nTurnLightStartTime = CTimer::m_snTimeInMilliseconds;
            return;
        }
        if (elapsed < g_nTurnLightsDelayMs) {
            ext.m_nRightTurnLight = 0;
            ext.m_nLeftTurnLight = 0;

            const uint16_t nextNode = *reinterpret_cast<const uint16_t*>(reinterpret_cast<const uint8_t*>(vehicle) + 936);
            const uint16_t currNode = *reinterpret_cast<const uint16_t*>(reinterpret_cast<const uint8_t*>(vehicle) + 932);
            const uint16_t prevNode = *reinterpret_cast<const uint16_t*>(reinterpret_cast<const uint8_t*>(vehicle) + 934);
            if (nextNode != 0xFFFF && currNode != 0xFFFF && prevNode != 0xFFFF) {
                float nx = 0.0f, ny = 0.0f, cx = 0.0f, cy = 0.0f, px = 0.0f, py = 0.0f;
                ReadPathNodeCoords(nextNode, nx, ny);
                ReadPathNodeCoords(currNode, cx, cy);
                ReadPathNodeCoords(prevNode, px, py);

                const float ang1Rad = plugin::CallAndReturn<float, 0x53CC70>(px - cx, py - cy);
                const float ang2Rad = plugin::CallAndReturn<float, 0x53CC70>(cx - nx, cy - ny);
                const float ang1 = NormalizeAngleDeg(static_cast<float>(ang1Rad * kRadToDeg - 90.0));
                const float ang2 = NormalizeAngleDeg(static_cast<float>(ang2Rad * kRadToDeg - 90.0));

                float diff = ang1 - ang2;
                if (diff < 0.0f)
                    diff += 360.0f;

                if (diff >= 30.0f && diff < 180.0f)
                    ext.m_nLeftTurnLight = 1;
                else if (diff <= 330.0f && diff > 180.0f)
                    ext.m_nRightTurnLight = 1;
            }
        }
        return;
    }

    if (IsKeyPressed(g_nKeyTurnOff)) {
        ext.m_nRightTurnLight = 0;
        ext.m_nLeftTurnLight = 0;
    } else if (IsKeyPressed(g_nKeyTurnHazard)) {
        ext.m_nRightTurnLight = 1;
        ext.m_nLeftTurnLight = 1;
        ext.m_nTurnLightStartTime = CTimer::m_snTimeInMilliseconds;
    } else if (IsKeyPressed(g_nKeyTurnR)) {
        ext.m_nRightTurnLight = 1;
        ext.m_nLeftTurnLight = 0;
        ext.m_nTurnLightStartTime = CTimer::m_snTimeInMilliseconds;
    } else if (IsKeyPressed(g_nKeyTurnL)) {
        ext.m_nRightTurnLight = 0;
        ext.m_nLeftTurnLight = 1;
        ext.m_nTurnLightStartTime = CTimer::m_snTimeInMilliseconds;
    }
}

void __fastcall PreRenderHook(CVehicle* self, int /*edx*/) {
    plugin::CallMethod<0x6D3DB0>(self); // CVehicle::PreRenderDriverAndPassengers

    VehicleExtendedData& ext = GetVehicleData(self);
    memset(ext.m_aLightStates, 0, sizeof(ext.m_aLightStates));

    if (self->m_fHealth <= 0.0f)
        return;

    CVehicle* trailer = self->m_pTrailer;
    const uint32_t subClass = self->m_nVehicleSubClass;
    CPed* driver = self->m_pDriver;
    uint8_t* trailerStates = (trailer && trailer->m_nVehicleSubClass == 11)
        ? GetVehicleData(trailer).m_aLightStates
        : nullptr;

    UpdateVehicleControls(self);

    // Brake lights (indices 4, 5)
    if (self->m_fBreakPedal > 0.0f && driver) {
        if (GetLightStatus(self, 3) == 0) ext.m_aLightStates[4] = 1;
        if (GetLightStatus(self, 2) == 0) ext.m_aLightStates[5] = 1;
        if (trailerStates) {
            if (GetLightStatus(trailer, 3) == 0) trailerStates[4] = 1;
            if (GetLightStatus(trailer, 2) == 0) trailerStates[5] = 1;
        }
    }

    // Reversing lights (indices 6, 7)
    if (!self->m_nCurrentGear && self->m_vecMoveSpeed.y != 0.0f && driver) {
        if (subClass < 2) {
            if (GetLightStatus(self, 3) == 0) ext.m_aLightStates[6] = 1;
            if (GetLightStatus(self, 2) == 0) ext.m_aLightStates[7] = 1;
            if (trailerStates) {
                if (GetLightStatus(trailer, 3) == 0) trailerStates[6] = 1;
                if (GetLightStatus(trailer, 2) == 0) trailerStates[7] = 1;
            }
        } else if (subClass == 2) {
            if (GetLightStatus(self, 2) == 0) {
                ext.m_aLightStates[6] = 1;
                ext.m_aLightStates[7] = 1;
            }
        } else if (subClass == 9) {
            ext.m_aLightStates[6] = 1;
            ext.m_aLightStates[7] = 1;
        }
    }

    // Fog lights (indices 8, 9)
    if (ext.m_bFogLights) {
        if (subClass < 2) {
            if (GetLightStatus(self, 0) == 0) ext.m_aLightStates[8] = 1;
            if (GetLightStatus(self, 1) == 0) ext.m_aLightStates[9] = 1;
            if (trailerStates) {
                if (GetLightStatus(trailer, 0) == 0) trailerStates[8] = 1;
                if (GetLightStatus(trailer, 1) == 0) trailerStates[9] = 1;
            }
        } else if (subClass == 2) {
            if (GetLightStatus(self, 1) == 0) {
                ext.m_aLightStates[8] = 1;
                ext.m_aLightStates[9] = 1;
            }
        } else if (subClass == 9) {
            ext.m_aLightStates[8] = 1;
            ext.m_aLightStates[9] = 1;
        }
    }

    // Turn signals (left: 10,11,12 ; right: 13,14,15)
    const uint32_t blinkElapsed = CTimer::m_snTimeInMilliseconds - ext.m_nTurnLightStartTime;
    if (blinkElapsed > g_nTurnLightsDoubleDelayMs) {
        ext.m_nTurnLightStartTime = CTimer::m_snTimeInMilliseconds;
    } else if (blinkElapsed < g_nTurnLightsDelayMs) {
        if (ext.m_nLeftTurnLight) {
            if (subClass < 2) {
                if (GetLightStatus(self, 0) == 0) ext.m_aLightStates[10] = 1;
                if (GetLightStatus(self, 3) == 0) ext.m_aLightStates[12] = 1;
                ext.m_aLightStates[11] = 1;
                if (trailerStates) {
                    if (GetLightStatus(self, 0) == 0) trailerStates[10] = 1;
                    if (GetLightStatus(self, 3) == 0) trailerStates[12] = 1;
                    trailerStates[11] = 1;
                }
            } else if (subClass == 2) {
                if (GetLightStatus(self, 1) == 0) {
                    if (GetLightStatus(self, 0) == 0) ext.m_aLightStates[10] = 1;
                    if (GetLightStatus(self, 3) == 0) ext.m_aLightStates[12] = 1;
                }
                ext.m_aLightStates[11] = 1;
            } else if (subClass == 9) {
                ext.m_aLightStates[10] = 1;
                ext.m_aLightStates[11] = 1;
                ext.m_aLightStates[12] = 1;
            }
        }
        if (ext.m_nRightTurnLight) {
            if (subClass < 2) {
                if (GetLightStatus(self, 1) == 0) ext.m_aLightStates[13] = 1;
                if (GetLightStatus(self, 2) == 0) ext.m_aLightStates[15] = 1;
                ext.m_aLightStates[14] = 1;
                if (trailerStates) {
                    if (GetLightStatus(self, 1) == 0) trailerStates[13] = 1;
                    if (GetLightStatus(self, 2) == 0) trailerStates[15] = 1;
                    trailerStates[14] = 1;
                }
            } else if (subClass == 2) {
                if (GetLightStatus(self, 1) == 0) {
                    if (GetLightStatus(self, 1) == 0) ext.m_aLightStates[13] = 1;
                    if (GetLightStatus(self, 2) == 0) ext.m_aLightStates[15] = 1;
                }
                ext.m_aLightStates[14] = 1;
            } else if (subClass == 9) {
                ext.m_aLightStates[13] = 1;
                ext.m_aLightStates[14] = 1;
                ext.m_aLightStates[15] = 1;
            }
        }
    }

    // Active light state 17 + day/night illumination state (16 night / 20 day)
    ext.m_aLightStates[17] = 1;
    if (plugin::CallAndReturn<bool, 0x52CEE0>(21, 7)) {
        ext.m_aLightStates[16] = 1;
        if (trailerStates)
            trailerStates[16] = 1;
    } else {
        ext.m_aLightStates[20] = 1;
        if (trailerStates)
            trailerStates[20] = 1;
    }
}

void UpdateEmlLights(CVehicle* vehicle) {
    VehicleExtendedData& ext = GetVehicleData(vehicle);
    VehicleHierarchyData* hier = ext.m_pHierarchy;
    const uint16_t count = hier->m_pEmlEntry->numLights;

    if (vehicle->bSirenOrAlarm) {
        if (!ext.m_bSirenInitialized) {
            for (uint16_t i = 0; i < count; ++i)
                hier->m_aEmlLights[i].stepIndex = 0xFF;
            ext.m_bSirenInitialized = true;
        }

        for (uint16_t i = 0; i < count; ++i)
            hier->m_aEmlLights[i].updated = 0;

        for (uint16_t i = 0; i < count; ++i) {
            IvfEmlDummy& eml = hier->m_aEmlLights[i];
            if (eml.updated)
                continue;

            if (eml.stepIndex == 0xFF) {
                eml.elapsedMs = CTimer::m_snTimeInMilliseconds;
                eml.stepIndex = 0;
                eml.state = eml.def->startState;
            }

            const EmlLightDef* def = eml.def;
            if (def->numSwitches != 0) {
                const uint32_t nextTick = eml.elapsedMs + def->switchTimes[eml.stepIndex];
                if (CTimer::m_snTimeInMilliseconds >= nextTick) {
                    eml.state = !eml.state;
                    ++eml.stepIndex;
                    if (eml.stepIndex >= def->numSwitches)
                        eml.stepIndex = 0xFF;
                }
            } else {
                eml.state = 1;
            }
            eml.updated = 1;
        }
    } else if (ext.m_bSirenInitialized) {
        for (uint16_t i = 0; i < count; ++i)
            hier->m_aEmlLights[i].state = 0;
        ext.m_bSirenInitialized = false;
    }
}

void DrawCombinedRearLightBeam(CVehicle* vehicle, int state) {
    auto* vmi = reinterpret_cast<CVehicleModelInfo*>(CModelInfo::ms_modelInfoPtrs[vehicle->m_nModelIndex]);
    const CVector& rearLight = vmi->m_pVehicleStruct->m_avDummyPos[1];
    const CMatrix* mat = vehicle->m_matrix;

    CVector lightPos(0.0f, rearLight.y, rearLight.z);
    plugin::Call<0x54EEF0>(&lightPos, 1, mat, &lightPos);

    CVector targetPos(0.0f, rearLight.y - 2.2f, rearLight.z);
    plugin::Call<0x54EEF0>(&targetPos, 1, mat, &targetPos);

    const CVector dir = targetPos - lightPos;
    plugin::Call<0x7000E0>(1, lightPos.x, lightPos.y, lightPos.z, dir.x, dir.y, dir.z, 2.5f, 0.5f, 0.0f, 0.0f, 1, 1, 0);

    CVector shadowPos(0.0f, rearLight.y - 1.4f, rearLight.z);
    plugin::Call<0x54EEF0>(&shadowPos, 1, mat, &shadowPos);

    const uint8_t alpha = static_cast<uint8_t>(ClampedTrafficBrightness() * CalcShadowChannelAlpha(static_cast<uint8_t>(state)));
    const float angleDeg = GetVectorAngleDeg(&mat->up.x);
    const float width = rearLight.x + rearLight.x + 1.8f;
    DrawGroundLightShadow(&shadowPos, width, 2.7f, angleDeg, 2.0f, TextureManager::g_pTaillightTex, alpha, 0, 0, 1);
}

void DrawSideRearLightBeam(CVehicle* vehicle, int state, float xSign) {
    auto* vmi = reinterpret_cast<CVehicleModelInfo*>(CModelInfo::ms_modelInfoPtrs[vehicle->m_nModelIndex]);
    const CVector& rearLight = vmi->m_pVehicleStruct->m_avDummyPos[1];
    const CMatrix* mat = vehicle->m_matrix;

    const CVector localLight(xSign * rearLight.x, rearLight.y, rearLight.z);
    CVector lightPos;
    plugin::Call<0x54EEF0>(&lightPos, 1, mat, &localLight);

    const CVector localTarget(xSign * rearLight.x, rearLight.y - 2.2f, rearLight.z);
    CVector targetPos;
    plugin::Call<0x54EEF0>(&targetPos, 1, mat, &localTarget);

    const CVector dir = targetPos - lightPos;
    plugin::Call<0x7000E0>(1, lightPos.x, lightPos.y, lightPos.z, dir.x, dir.y, dir.z, 1.25f, 0.5f, 0.0f, 0.0f, 0, 0, 0);

    const CVector localShadow(xSign * rearLight.x, rearLight.y - 1.4f, rearLight.z);
    CVector shadowPos;
    plugin::Call<0x54EEF0>(&shadowPos, 1, mat, &localShadow);

    const uint8_t alpha = static_cast<uint8_t>(ClampedTrafficBrightness() * CalcShadowChannelAlpha(static_cast<uint8_t>(state)) * 0.5);
    const float angleDeg = GetVectorAngleDeg(&mat->up.x);
    DrawGroundLightShadow(&shadowPos, 2.1f, 2.5f, angleDeg, 2.0f, TextureManager::g_pTaillightTex, alpha, 0, 0, 1);
}

void UpdateBrakeAndReverseBeams(CVehicle* vehicle) {
    const uint32_t subClass = vehicle->m_nVehicleSubClass;
    if (subClass == 5 || subClass == 4 || subClass == 3 || subClass == 10)
        return;

    const bool isBraking = (vehicle->m_fBreakPedal > 0.0f && vehicle->m_pDriver && subClass != 11)
        || (subClass == 11 && vehicle->m_pTractor && vehicle->m_pTractor->m_pDriver && vehicle->m_pTractor->m_fBreakPedal > 0.0f);

    int state = 0;
    if (vehicle->bEngineOn) {
        state = isBraking ? 3 : 1;
    } else {
        if (!isBraking)
            return;
        state = 2;
    }

    const bool rearRightOn = vehicle->m_renderLights.m_bRightRear; // bit 2 (& 4)
    const bool rearLeftOn = vehicle->m_renderLights.m_bLeftRear;   // bit 3 (& 8)
    if (rearRightOn) {
        if (rearLeftOn) DrawCombinedRearLightBeam(vehicle, state);
        else DrawSideRearLightBeam(vehicle, state, 1.0f);
        return;
    }
    if (rearLeftOn) {
        DrawSideRearLightBeam(vehicle, state, -1.0f);
        return;
    }

    if (isBraking) {
        VehicleHierarchyData* hier = GetVehicleData(vehicle).m_pHierarchy;
        if (hier->m_bHasRightBrakeLight) {
            if (hier->m_bHasLeftBrakeLight) {
                switch (subClass) {
                    case 0:
                    case 1:
                    case 11:
                        if (GetLightStatus(vehicle, 3) == 0) {
                            if (GetLightStatus(vehicle, 2) == 0) DrawCombinedRearLightBeam(vehicle, 2);
                            else DrawSideRearLightBeam(vehicle, 2, -1.0f);
                        } else if (GetLightStatus(vehicle, 2) == 0) {
                            DrawSideRearLightBeam(vehicle, 2, 1.0f);
                        }
                        break;
                    case 2:
                        if (GetLightStatus(vehicle, 2) == 0) DrawSideRearLightBeam(vehicle, 2, 1.0f);
                        break;
                    case 6:
                        DrawCombinedRearLightBeam(vehicle, 2);
                        if (GetLightStatus(vehicle, 2) == 0) DrawSideRearLightBeam(vehicle, 2, 1.0f);
                        break;
                    case 9:
                        DrawSideRearLightBeam(vehicle, 2, 1.0f);
                        break;
                }
            } else {
                switch (subClass) {
                    case 0:
                    case 1:
                    case 2:
                    case 11:
                        if (GetLightStatus(vehicle, 2) == 0) DrawSideRearLightBeam(vehicle, 2, 1.0f);
                        break;
                    case 6:
                    case 9:
                        DrawSideRearLightBeam(vehicle, 2, 1.0f);
                        break;
                }
            }
        }
    }
}

static void SyncHubWithWheel(RwFrame* hub, RwFrame* wheel, float angleOffsetRad) {
    if (!hub || !wheel)
        return;

    const float angle = plugin::CallAndReturn<float, 0x53CC70>(wheel->modelling.right.x, wheel->modelling.right.y) - angleOffsetRad;
    plugin::CallMethod<0x59B020>(&hub->modelling, angle); // CMatrix::SetRotateZOnly
    hub->modelling.pos = wheel->modelling.pos;
    auto* parent = reinterpret_cast<RwFrame*>(hub->object.parent);
    RwMatrixMultiply(&hub->ltm, &hub->modelling, &parent->modelling);
}

void __cdecl UpdateWheelHubs(CVehicle* vehicle) {
    VehicleExtendedData& ext = GetVehicleData(vehicle);
    VehicleHierarchyData* hier = ext.m_pHierarchy;
    const uint32_t subClass = vehicle->m_nVehicleSubClass;
    auto* frames = reinterpret_cast<RwFrame**>(vehicle);

    if (subClass == 0 || subClass == 2 || subClass == 11 || subClass == 1) {
        // CAutomobile wheel node slots at DWORD offsets 404..409 (0x650..0x664)
        SyncHubWithWheel(hier->m_aHubs[0].frame, frames[404], 0.0f);
        SyncHubWithWheel(hier->m_aHubs[1].frame, frames[407], 3.141592f);
        SyncHubWithWheel(hier->m_aHubs[2].frame, frames[405], 0.0f);
        SyncHubWithWheel(hier->m_aHubs[3].frame, frames[408], 3.141592f);
        SyncHubWithWheel(hier->m_aHubs[4].frame, frames[406], 0.0f);
        SyncHubWithWheel(hier->m_aHubs[5].frame, frames[409], 3.141592f);
    } else if (subClass == 9 || subClass == 10) {
        // CBike wheel node slots at DWORD offsets 364, 365 (0x5B0, 0x5B4)
        SyncHubWithWheel(hier->m_aHubs[0].frame, frames[364], 0.0f);
        SyncHubWithWheel(hier->m_aHubs[4].frame, frames[365], 0.0f);
    }
}

void UpdateSpoiler(IvfMovSpoiler* spoiler, CVehicle* vehicle) {
    const uint8_t pt = spoiler->partType;
    if (pt == 0) {
        if (GetPanelStatus(vehicle, spoiler->partId) != 0) {
            if (!spoiler->damaged) {
                VehicleHierarchy::SetFrameVisibility(spoiler->frame, false);
                spoiler->animState = 2;
            }
        } else if (spoiler->damaged == 2) {
            VehicleHierarchy::SetFrameVisibility(spoiler->frame, true);
            spoiler->animState = 0;
        }
    } else if (pt >= 2 && pt <= 4) {
        const uint8_t ds = GetDoorStatus(vehicle, spoiler->partId);
        if (ds != 0 && ds != 1) {
            if (!spoiler->damaged) {
                VehicleHierarchy::SetFrameVisibility(spoiler->frame, false);
                spoiler->animState = 2;
            }
        } else if (spoiler->damaged == 2) {
            VehicleHierarchy::SetFrameVisibility(spoiler->frame, true);
            spoiler->animState = 0;
        }
    }

    if (spoiler->damaged != 0)
        return;

    const float speed = plugin::CallMethodAndReturn<float, 0x4082C0>(&vehicle->m_vecMoveSpeed) * 178.0f;
    float rotX = 0.0f;
    switch (spoiler->animState) {
        case 0:
            if (speed >= 125.0f) {
                spoiler->animState = 3;
                spoiler->animStartTime = CTimer::m_snTimeInMilliseconds;
            }
            return;
        case 1:
            if (speed < 125.0f) {
                spoiler->animState = 2;
                spoiler->animStartTime = CTimer::m_snTimeInMilliseconds;
            }
            return;
        case 2: {
            const uint32_t dt = CTimer::m_snTimeInMilliseconds - spoiler->animStartTime;
            if (dt <= spoiler->animDurationMs)
                rotX = static_cast<float>((1.0 - static_cast<double>(dt) / static_cast<double>(spoiler->animDurationMs)) * spoiler->openAngleDeg * -0.017453292);
            else {
                rotX = 0.0f;
                spoiler->animState = 0;
            }
            break;
        }
        case 3: {
            const uint32_t dt = CTimer::m_snTimeInMilliseconds - spoiler->animStartTime;
            if (dt <= spoiler->animDurationMs)
                rotX = static_cast<float>((static_cast<double>(dt) / static_cast<double>(spoiler->animDurationMs) * spoiler->openAngleDeg) * -0.017453292);
            else {
                rotX = static_cast<float>(spoiler->openAngleDeg * -0.017453292);
                spoiler->animState = 1;
            }
            break;
        }
        default:
            return;
    }
    plugin::CallMethod<0x59AFA0>(&spoiler->frame->modelling, rotX); // CMatrix::SetRotateXOnly
}

void __cdecl UpdateSpoilers(CVehicle* vehicle) {
    VehicleHierarchyData* hier = GetVehicleData(vehicle).m_pHierarchy;
    for (int i = 0; i < 3; ++i) {
        if (hier->m_aSpoilers[i].frame)
            UpdateSpoiler(&hier->m_aSpoilers[i], vehicle);
    }
}

void UpdateSteeringWheel(CVehicle* vehicle) {
    VehicleHierarchyData* hier = GetVehicleData(vehicle).m_pHierarchy;
    if (hier->m_pSteerFrame) {
        const float angle = static_cast<float>(hier->m_fSteerAngleFactor * vehicle->m_fSteerAngle * -2.5);
        plugin::CallMethod<0x59AFE0>(&hier->m_pSteerFrame->modelling, angle); // CMatrix::SetRotateYOnly
    }
}

void UpdateExtraParts(CVehicle* vehicle) {
    const uint32_t subClass = vehicle->m_nVehicleSubClass;
    if (subClass >= 2 && subClass != 11)
        return;

    VehicleHierarchyData* hier = GetVehicleData(vehicle).m_pHierarchy;
    for (int i = 0; i < 5; ++i) {
        IvfExtraPart& extra = hier->m_aExtras[i];
        if (!extra.frame || extra.type == 6)
            continue;

        bool visible = false;
        if (extra.type == 0)
            visible = (GetPanelStatus(vehicle, extra.id) == 0);
        else if (extra.type >= 2 && extra.type <= 4)
            visible = (GetDoorStatus(vehicle, extra.id) <= 1);
        else
            continue;

        VehicleHierarchy::SetFrameVisibility(extra.frame, visible);
    }
}

void RenderEmlLight(
    CVehicle* vehicle, RwFrame* frame, const CVector* camPos, int lightIndex,
    uint8_t r, uint8_t g, uint8_t b, uint8_t a,
    float coronaSize, bool hasParentTransform, float shadowSize, uint8_t lightType, float flashInertia)
{
    if (coronaSize <= 0.0f && shadowSize <= 0.0f)
        return;

    RwMatrix modMat;
    if (hasParentTransform) {
        auto* parent = reinterpret_cast<RwFrame*>(frame->object.parent);
        RwMatrixMultiply(&modMat, &frame->modelling, &parent->modelling);
    } else {
        modMat = frame->modelling;
    }

    RwMatrix ltmMat = frame->ltm;
    CVector viewDir;
    plugin::Call<0x40FE60>(&viewDir, camPos, &ltmMat.pos);
    plugin::CallMethod<0x59C910>(&viewDir);

    RwMatrix invLtm;
    RwMatrixInvert(&invLtm, &ltmMat);
    plugin::Call<0x59C790>(&viewDir, &invLtm, &viewDir);

    if (coronaSize > 0.0f) {
        uint8_t finalAlpha = a;
        bool registerCorona = true;

        if (lightType == 3 || lightType == 4) {
            if (viewDir.y < 0.5f && viewDir.y > -0.5f) {
                const float absY = (viewDir.y < 0.0f) ? (viewDir.y * -1.0f) : viewDir.y;
                finalAlpha = static_cast<uint8_t>(absY * (static_cast<double>(a) + static_cast<double>(a)));
            }
        } else if (lightType != 2) {
            float signedY = (lightType != 0) ? (viewDir.y * -1.0f) : viewDir.y;
            if (signedY <= 0.0f)
                registerCorona = false;
            else if (signedY < 0.5f)
                finalAlpha = static_cast<uint8_t>(signedY * (static_cast<double>(a) + static_cast<double>(a)));
        }

        if (registerCorona) {
            const int coronaId = reinterpret_cast<int>(vehicle) + lightIndex + 0xFF00;
            plugin::Call<0x6FC580>(
                coronaId, vehicle, r, g, b, finalAlpha,
                &modMat.pos, coronaSize, 150.0f, 1, 0, 1, 0, 0,
                0.0f, 0, 0.5f, 0, flashInertia, 0, 0);
        }
    }

    if (shadowSize > 0.0f) {
        RwTexture* shadowTex = nullptr;
        float widthMul = 1.1f;
        if (lightType == 3) {
            shadowTex = TextureManager::g_pTaillightTex;
        } else if (lightType == 2 || lightType == 4) {
            shadowTex = TextureManager::g_pPointlightTex;
            widthMul = 1.0f;
        } else {
            shadowTex = TextureManager::g_pTaillightTex;
        }

        const float shadowDist = shadowSize - 1.0f;
        const CVector localShadowPos(0.0f, 0.7f, 0.0f);
        CVector worldShadowPos;
        plugin::Call<0x54EEF0>(&worldShadowPos, 1, &ltmMat, &localShadowPos);

        const double bright = ClampedTrafficBrightness();
        const uint8_t sr = static_cast<uint8_t>(bright * r * 0.25);
        const uint8_t sg = static_cast<uint8_t>(bright * g * 0.25);
        const uint8_t sb = static_cast<uint8_t>(bright * b * 0.25);
        const float angleDeg = GetVectorAngleDeg(&ltmMat.up.x) + 180.0f;

        DrawGroundLightShadow(&worldShadowPos, shadowDist * widthMul, shadowDist, angleDeg, 2.0f, shadowTex, sr, sg, sb, 1);
    }
}

void RenderDummyLight(
    uint8_t coronaSizeDiv15, RwFrame* frame, CVehicle* vehicle, const CVector* camPos,
    int lightIndex, uint8_t r, uint8_t g, uint8_t b, bool hasParentTransform,
    uint8_t shadowParam, uint8_t viewType)
{
    if (!coronaSizeDiv15 && !shadowParam)
        return;

    RwMatrix modMat;
    if (hasParentTransform) {
        auto* parent = reinterpret_cast<RwFrame*>(frame->object.parent);
        RwMatrixMultiply(&modMat, &frame->modelling, &parent->modelling);
    } else {
        modMat = frame->modelling;
    }

    RwMatrix ltmMat = frame->ltm;
    CVector viewDir;
    plugin::Call<0x40FE60>(&viewDir, camPos, &ltmMat.pos);
    plugin::CallMethod<0x59C910>(&viewDir);

    RwMatrix invLtm;
    RwMatrixInvert(&invLtm, &ltmMat);
    plugin::Call<0x59C790>(&viewDir, &invLtm, &viewDir);

    if (coronaSizeDiv15) {
        const float coronaRadius = static_cast<float>(static_cast<double>(coronaSizeDiv15) / 15.0 - 0.05);
        const int coronaId = reinterpret_cast<int>(vehicle) + lightIndex + 0xFF00;

        if (viewType == 2) {
            plugin::Call<0x6FC580>(
                coronaId, vehicle, r, g, b, static_cast<uint8_t>(80),
                &modMat.pos, coronaRadius, 150.0f, 1, 0, 1, 0, 0,
                0.0f, 0, 0.5f, 0, 50.0f, 0, 0);
        } else {
            const float signedY = (viewType != 0) ? (viewDir.y * -1.0f) : viewDir.y;
            if (signedY > 0.0f) {
                const uint8_t alpha = (signedY >= 0.5f) ? 80 : static_cast<uint8_t>(signedY * 160.0);
                plugin::Call<0x6FC580>(
                    coronaId, vehicle, r, g, b, alpha,
                    &modMat.pos, coronaRadius, 150.0f, 1, 0, 1, 0, 0,
                    0.0f, 0, 0.5f, 0, 50.0f, 0, 0);
            }
        }
    }

    if (shadowParam) {
        RwTexture* shadowTex = (viewType == 2) ? TextureManager::g_pPointlightTex : TextureManager::g_pTaillightTex;
        const double widthMul = (viewType == 2) ? 1.0 : 1.1;
        const float shadowSize = static_cast<float>((shadowParam - 1) * 0.3 + 0.3);

        CVector localOffset(0.0f, (viewType == 0) ? 0.7f : ((viewType == 1) ? -0.7f : 0.0f), 0.0f);
        CVector worldShadowPos;
        plugin::Call<0x54EEF0>(&worldShadowPos, 1, &ltmMat, &localOffset);

        const double bright = ClampedTrafficBrightness();
        const uint8_t sr = static_cast<uint8_t>(bright * r * 0.25);
        const uint8_t sg = static_cast<uint8_t>(bright * g * 0.25);
        const uint8_t sb = static_cast<uint8_t>(bright * b * 0.25);
        const float angleDeg = GetVectorAngleDeg(&ltmMat.up.x) + 180.0f;

        DrawGroundLightShadow(&worldShadowPos, static_cast<float>(shadowSize * widthMul), shadowSize, angleDeg, 2.0f, shadowTex, sr, sg, sb, 1);
    }
}

void __cdecl RenderVehicleLights(CVehicle* vehicle) {
    if (*reinterpret_cast<const uint8_t*>(0xC7C728) != 0) // bRenderingReflection
        return;

    const uint8_t activeCam = *reinterpret_cast<const uint8_t*>(0xB6F081);
    const auto* camPos = reinterpret_cast<const CVector*>(0xB6F338 + activeCam * 0x238);

    VehicleExtendedData& ext = GetVehicleData(vehicle);
    VehicleHierarchyData* hier = ext.m_pHierarchy;

    for (uint32_t i = 0; i < hier->m_nNumLights; ++i) {
        const IvfLightDummy& dummy = hier->m_aLights[i];
        if (ext.m_aLightStates[dummy.lightId] != 1)
            continue;

        bool damaged = false;
        if (dummy.partType == 0) {
            if (GetPanelStatus(vehicle, dummy.partId) != 0)
                continue;
            damaged = true;
        } else if (dummy.partType >= 2 && dummy.partType <= 4) {
            const uint8_t ds = GetDoorStatus(vehicle, dummy.partId);
            if (ds != 0 && ds != 1)
                continue;
            damaged = true;
        }

        RenderDummyLight(
            dummy.coronaSizeDiv15, dummy.frame, vehicle, camPos, i,
            dummy.r, dummy.g, dummy.b, damaged, dummy.shadowSizeParam, dummy.viewType);
    }

    if (hier->m_pEmlEntry) {
        UpdateEmlLights(vehicle);
        for (uint16_t i = 0; i < hier->m_pEmlEntry->numLights; ++i) {
            const IvfEmlDummy& eml = hier->m_aEmlLights[i];
            if (!eml.state)
                continue;

            bool damaged = false;
            if (eml.partType == 0) {
                if (GetPanelStatus(vehicle, eml.partId) != 0)
                    continue;
                damaged = true;
            } else if (eml.partType >= 2 && eml.partType <= 4) {
                const uint8_t ds = GetDoorStatus(vehicle, eml.partId);
                if (ds != 0 && ds != 1)
                    continue;
                damaged = true;
            }

            const EmlLightDef* def = eml.def;
            RenderEmlLight(
                vehicle, eml.frame, camPos, i + 30,
                def->r, def->g, def->b, def->a,
                def->coronaSize, damaged, def->shadowSize, def->lightType, def->flashInertia);
        }
    }

    UpdateBrakeAndReverseBeams(vehicle);
}

CVehicle* __cdecl ProcessVehicleHook(CVehicle* vehicle) {
    VehicleExtendedData& ext = GetVehicleData(vehicle);
    memcpy(g_aCurrentLightStates.data(), ext.m_aLightStates, 21);

    g_aCurrentLightStates[1] = static_cast<uint8_t>(vehicle->m_renderLights.m_bRightFront);
    const uint32_t subClass = vehicle->m_nVehicleSubClass;
    if ((subClass <= 2 || subClass == 11) && GetLightStatus(vehicle, 1) != 0) {
        g_aCurrentLightStates[1] = 2;
        g_aCurrentLightStates[9] = 2;
        g_aCurrentLightStates[13] = 2;
    }

    g_aCurrentLightStates[0] = static_cast<uint8_t>(vehicle->m_renderLights.m_bLeftFront);
    if ((subClass < 2 || subClass == 11) && GetLightStatus(vehicle, 0) != 0) {
        g_aCurrentLightStates[0] = 2;
        g_aCurrentLightStates[8] = 2;
        g_aCurrentLightStates[10] = 2;
    }

    g_aCurrentLightStates[3] = static_cast<uint8_t>(vehicle->m_renderLights.m_bRightRear);
    if ((subClass <= 2 || subClass == 11) && GetLightStatus(vehicle, 2) != 0) {
        g_aCurrentLightStates[3] = 2;
        g_aCurrentLightStates[5] = 2;
        g_aCurrentLightStates[15] = 2;
        g_aCurrentLightStates[7] = 2;
    }

    g_aCurrentLightStates[2] = static_cast<uint8_t>(vehicle->m_renderLights.m_bLeftRear);
    if ((subClass < 2 || subClass == 11) && GetLightStatus(vehicle, 3) != 0) {
        g_aCurrentLightStates[2] = 2;
        g_aCurrentLightStates[4] = 2;
        g_aCurrentLightStates[12] = 2;
        g_aCurrentLightStates[6] = 2;
    }

    g_fCurrentDirtLevel = vehicle->m_fDirtLevel;
    g_pCurrentRenderVehicle = vehicle;
    g_nCurrentModelIndex = vehicle->m_nModelIndex;
    g_nCurrentDirtTexIndex = static_cast<int>(g_fCurrentDirtLevel) & 0xF;

    UpdateWheelHubs(vehicle);
    UpdateSpoilers(vehicle);
    UpdateSteeringWheel(vehicle);
    UpdateExtraParts(vehicle);
    RenderVehicleLights(vehicle);

    return vehicle;
}

__declspec(naked) void BrakeSpeedCmpHook() {
    static constexpr uintptr_t kResumeAddr = 0x6E18EB;
    __asm {
        fcomp   g_fBrakeMinSpeed
        xor     eax, eax
        fnstsw  ax
        mov     bx, ax
        jmp     kResumeAddr
    }
}

__declspec(naked) void BrakeCoronaCallHook() {
    static constexpr uintptr_t kResumeAddr = 0x6E1A32;
    __asm {
        test    bh, 41h
        jnz     skip_call
        call    EmergencyLights::TailBrakeCoronaHook
    skip_call:
        jmp     kResumeAddr
    }
}

static uint8_t CheckHasRightBrakeLight() {
    g_pBrakeHookExtData = &GetVehicleData(g_pBrakeHookVehicle);
    if (g_pBrakeHookVehicle->m_fBreakPedal > 0.0f &&
        g_pBrakeHookVehicle->m_pDriver != nullptr &&
        !g_pBrakeHookExtData->m_pHierarchy->m_bHasRightBrakeLight)
    {
        return 1;
    }
    return 0;
}

__declspec(naked) void BrakeCondHook() {
    static constexpr uintptr_t kOnTarget = 0x6E19A1;
    static constexpr uintptr_t kOffTarget = 0x6E19C8;
    __asm {
        mov     g_pBrakeHookVehicle, esi
        pushad
        call    CheckHasRightBrakeLight
        test    al, al
        popad
        jnz     brake_on
        jmp     kOffTarget
    brake_on:
        jmp     kOnTarget
    }
}

} // namespace VehicleLights
