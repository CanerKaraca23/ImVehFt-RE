#pragma once

#include "VehicleData.h"
#include "CVehicle.h"
#include "CVehicleModelInfo.h"
#include "RenderWare.h"
#include <cstdint>

namespace VehicleHierarchy {
    inline RpClump* g_pCurrentClump = nullptr;              // 0x1003B6F8
    inline VehicleExtendedData* g_pSetupExtData = nullptr;  // 0x1003C1E8

    // 0x10003FE0: Sets atomic/object flags to 4 if visible != 0 else 0
    RpAtomic* __cdecl SetAtomicVisibilityCB(RpAtomic* atomic, void* visible);

    // 0x10003FB0: Recursively sets visibility flags on child frames/atomics
    RwFrame* __cdecl SetFrameTreeVisibilityCB(RwFrame* frame, void* visible);

    // 0x10003F80: Sets visibility on root frame and its subtree
    void SetFrameVisibility(RwFrame* frame, bool visible);

    // 0x10004000: Inspects frame parent name and assigns (partType, partId) at offsets +4, +5
    void AssignParentPartId(void* entryWithFrameAndPartId);

    // 0x100042C0: Hook at 0x6D6A58 (__thiscall CVehicle::SetModelIndex / CustomCarPlate setup)
    void __fastcall SetupModelHook(CVehicle* self, int /*edx*/, CVehicleModelInfo* modelInfo);

    // 0x10004430: RwFrameForAllChildren callback scanning hubs, spoilers, extras, steer, EML, lights
    RwFrame* __cdecl ScanVehicleFrameCB(RwFrame* frame, void* data);

    // 0x100046F0: Parses indicator/turnl/breakl/fogl/revl/light_n dummies
    bool ParseLightDummy(RwFrame* frame, VehicleHierarchyData* hier);

    // 0x10004A00: Initializes movspoiler[_angle_time] entry
    void InitMovSpoiler(IvfMovSpoiler* spoiler, RwFrame* frame, const char* name);

    // 0x10004AB0: Initializes light_em<N> entry
    void InitEmlDummy(RwFrame* frame, VehicleHierarchyData* hier, const char* name);
}
