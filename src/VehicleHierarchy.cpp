#include "VehicleHierarchy.h"
#include "CarColors.h"
#include "EmergencyLights.h"
#include <cstdio>
#include <cstring>

namespace VehicleHierarchy {

static const char* GetFrameName(RwFrame* frame) {
    return plugin::CallAndReturn<const char*, 0x72FB30>(frame);
}

RpAtomic* __cdecl SetAtomicVisibilityCB(RpAtomic* atomic, void* visible) {
    reinterpret_cast<uint8_t*>(atomic)[2] = visible ? 4 : 0;
    return atomic;
}

RwFrame* __cdecl SetFrameTreeVisibilityCB(RwFrame* frame, void* visible) {
    RwFrameForAllObjects(frame, reinterpret_cast<RwObjectCallBack>(SetAtomicVisibilityCB), visible);
    RwFrameForAllChildren(frame, SetFrameTreeVisibilityCB, visible);
    return frame;
}

void SetFrameVisibility(RwFrame* frame, bool visible) {
    void* arg = visible ? reinterpret_cast<void*>(1) : nullptr;
    RwFrameForAllObjects(frame, reinterpret_cast<RwObjectCallBack>(SetAtomicVisibilityCB), arg);
    RwFrameForAllChildren(frame, SetFrameTreeVisibilityCB, arg);
}

void AssignParentPartId(void* entryWithFrameAndPartId) {
    struct EntryHeader {
        RwFrame* frame;
        uint8_t partType;
        uint8_t partId;
    };
    auto* entry = static_cast<EntryHeader*>(entryWithFrameAndPartId);
    auto* parent = reinterpret_cast<RwFrame*>(entry->frame->object.parent);
    const char* parentName = GetFrameName(parent);
    if (strncmp(parentName, "dummy", 5) == 0) {
        parent = reinterpret_cast<RwFrame*>(parent->object.parent);
        parentName = GetFrameName(parent);
    }

    auto setTypeId = [entry](uint8_t t, uint8_t id) {
        entry->partType = t;
        entry->partId = id;
    };

    if (strcmp(parentName, "door_rf_dummy") == 0) setTypeId(2, 3);
    else if (strcmp(parentName, "door_lf_dummy") == 0) setTypeId(2, 2);
    else if (strcmp(parentName, "door_rr_dummy") == 0) setTypeId(2, 5);
    else if (strcmp(parentName, "door_lr_dummy") == 0) setTypeId(2, 4);
    else if (strcmp(parentName, "bonnet_dummy") == 0) setTypeId(3, 0);
    else if (strcmp(parentName, "boot_dummy") == 0) setTypeId(4, 1);
    else if (strcmp(parentName, "bump_front_dummy") == 0) setTypeId(0, 5);
    else if (strcmp(parentName, "bump_rear_dummy") == 0) setTypeId(0, 6);
    else if (strcmp(parentName, "wing_rf_dummy") == 0) setTypeId(0, 1);
    else if (strcmp(parentName, "wing_lf_dummy") == 0) setTypeId(0, 0);
    else entry->partType = 6;
}

void __fastcall SetupModelHook(CVehicle* self, int /*edx*/, CVehicleModelInfo* modelInfo) {
    plugin::CallMethod<0x6D10E0>(self, modelInfo);

    VehicleExtendedData& ext = GetVehicleData(self);
    auto* rootFrame = static_cast<RwFrame*>(self->m_pRwClump->object.parent);
    g_pCurrentClump = self->m_pRwClump;
    g_pSetupExtData = &ext;

    memset(ext.m_pHierarchy, 0, sizeof(VehicleHierarchyData));
    ext.m_bHighBeam = false;
    ext.m_bFogLights = false;
    ext.m_nRightTurnLight = 0;
    ext.m_nLeftTurnLight = 0;
    ext.m_bLightsOn = false;
    ext.m_bSirenInitialized = false;
    ext.m_nTurnLightStartTime = 0;

    ext.m_pHierarchy->m_pEmlEntry = EmergencyLights::FindModelEntry(self->m_nModelIndex);
    RwFrameForAllChildren(rootFrame, ScanVehicleFrameCB, ext.m_pHierarchy);

    delete[] ext.m_pCustomColors;
    ext.m_pCustomColors = nullptr;

    if (const CarColorsEntry* colorEntry = CarColors::FindByModelId(static_cast<uint16_t>(self->m_nModelIndex))) {
        ext.m_nNumCustomColors = colorEntry->numColors;
        ext.m_pCustomColors = new CRGBA[colorEntry->numColors]{};
        for (uint8_t i = 0; i < colorEntry->numColors; ++i)
            ext.m_pCustomColors[i] = colorEntry->colors[i];
    }
}

void InitMovSpoiler(IvfMovSpoiler* spoiler, RwFrame* frame, const char* name) {
    spoiler->frame = frame;
    spoiler->animState = 0;
    spoiler->damaged = 0;
    if (const char* underscore = strstr(name, "_")) {
        sscanf(underscore, "_%f_%d", &spoiler->openAngleDeg, &spoiler->animDurationMs);
    } else {
        spoiler->animDurationMs = 2500;
        spoiler->openAngleDeg = 25.0f;
    }
    AssignParentPartId(spoiler);
}

void InitEmlDummy(RwFrame* frame, VehicleHierarchyData* hier, const char* name) {
    if (!hier->m_pEmlEntry)
        return;

    int index = 0;
    sscanf(name + 8, "%d", &index);
    if (index <= 0 || index > 16)
        return;

    IvfEmlDummy& eml = hier->m_aEmlLights[index - 1];
    eml.def = &hier->m_pEmlEntry->lights[index - 1];
    eml.frame = frame;
    eml.elapsedMs = 0;
    eml.stepIndex = 0;
    eml.state = 0;
    AssignParentPartId(&eml);
}

bool ParseLightDummy(RwFrame* frame, VehicleHierarchyData* hier) {
    if (hier->m_nNumLights >= 50)
        return true;

    const char* name = GetFrameName(frame);
    int shadowParam = 0;
    int coronaDiv15 = 3;
    int r = 0, g = 0, b = 0;
    int viewType = 0;
    uint8_t lightId = 0;

    if (strncmp(name, "indicator", 9) == 0 || strncmp(name, "turnl", 5) == 0) {
        viewType = 0;
        r = 240; g = 180; b = 0;
        shadowParam = 5;
        if (strstr(name, "_lf")) lightId = 10;
        else if (strstr(name, "_rf")) lightId = 13;
        else if (strstr(name, "_lr")) lightId = 12;
        else if (strstr(name, "_rr")) lightId = 15;
        else if (strstr(name, "_lm")) lightId = 11;
        else if (strstr(name, "_rm")) lightId = 14;
        else lightId = 14;
    } else if (strncmp(name, "breakl", 6) == 0) {
        viewType = 1;
        r = 200; g = 0; b = 0;
        if (strstr(name, "_l")) {
            lightId = 4;
            hier->m_bHasLeftBrakeLight = true;
        } else {
            lightId = 5;
            hier->m_bHasRightBrakeLight = true;
        }
    } else if (strncmp(name, "fogl", 4) == 0) {
        viewType = 0;
        r = 200; g = 200; b = 220;
        coronaDiv15 = 6;
        lightId = strstr(name, "_l") ? 8 : 9;
    } else if (strncmp(name, "revl", 4) == 0 || strncmp(name, "reversingl", 10) == 0) {
        viewType = 1;
        r = 255; g = 255; b = 255;
        lightId = strstr(name, "_l") ? 6 : 7;
    } else if (strncmp(name, "light_n", 7) == 0) {
        viewType = 2;
        r = 255; g = 255; b = 255;
        lightId = 16;
    } else {
        return false;
    }

    IvfLightDummy& dummy = hier->m_aLights[hier->m_nNumLights++];
    dummy.frame = frame;
    if (const char* prm = strstr(name, "prm")) {
        sscanf(prm, "prm%2X%2X%2X%1X%1X%1X", &r, &g, &b, &viewType, &coronaDiv15, &shadowParam);
    }
    dummy.lightId = lightId;
    dummy.coronaSizeDiv15 = static_cast<uint8_t>(coronaDiv15);
    dummy.shadowSizeParam = static_cast<uint8_t>(shadowParam);
    dummy.viewType = static_cast<uint8_t>(viewType);
    dummy.r = static_cast<uint8_t>(r);
    dummy.g = static_cast<uint8_t>(g);
    dummy.b = static_cast<uint8_t>(b);
    AssignParentPartId(&dummy);
    return true;
}

RwFrame* __cdecl ScanVehicleFrameCB(RwFrame* frame, void* data) {
    auto* hier = static_cast<VehicleHierarchyData*>(data);
    const char* name = GetFrameName(frame);

    if (!ParseLightDummy(frame, hier)) {
        if (strcmp(name, "hub_rf") == 0) hier->m_aHubs[0].frame = frame;
        else if (strcmp(name, "hub_lf") == 0) hier->m_aHubs[1].frame = frame;
        else if (strcmp(name, "hub_rm") == 0) hier->m_aHubs[2].frame = frame;
        else if (strcmp(name, "hub_lm") == 0) hier->m_aHubs[3].frame = frame;
        else if (strcmp(name, "hub_rb") == 0) hier->m_aHubs[4].frame = frame;
        else if (strcmp(name, "hub_lb") == 0) hier->m_aHubs[5].frame = frame;
        else if (strncmp(name, "movspoiler", 10) == 0) {
            for (int i = 0; i < 3; ++i) {
                if (hier->m_aSpoilers[i].frame == nullptr) {
                    InitMovSpoiler(&hier->m_aSpoilers[i], frame, name);
                    break;
                }
            }
        } else if (strncmp(name, "extra", 5) == 0 && name[5] != '_') {
            for (int i = 0; i < 5; ++i) {
                if (hier->m_aExtras[i].frame == nullptr) {
                    hier->m_aExtras[i].frame = frame;
                    AssignParentPartId(&hier->m_aExtras[i]);
                    break;
                }
            }
        } else if (strncmp(name, "movsteer", 8) == 0) {
            hier->m_pSteerFrame = frame;
            if (name[8] != '_') {
                hier->m_fSteerAngleFactor = 1.0f;
                RwFrameForAllChildren(frame, ScanVehicleFrameCB, hier);
                return frame;
            }
            sscanf(name + 9, "%f", &hier->m_fSteerAngleFactor);
        } else if (strncmp(name, "light_em", 8) == 0) {
            InitEmlDummy(frame, hier, name);
        }
    }

    RwFrameForAllChildren(frame, ScanVehicleFrameCB, hier);
    return frame;
}

} // namespace VehicleHierarchy
