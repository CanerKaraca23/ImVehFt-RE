#pragma once

#include "plugin.h"
#include "CVehicle.h"
#include "CRGBA.h"
#include <cstdint>
#include <cstddef>

struct EmlVehicleEntry;

#pragma pack(push, 1)
struct IvfLightDummy {
    RwFrame* frame;             // +0x00
    uint8_t partType;           // +0x04
    uint8_t partId;             // +0x05 (0: left, 1: right, 2: mid/both, 3: EML, etc.)
    uint8_t viewType;           // +0x06 (0..5: camera angle/direction visibility mask)
    uint8_t pad7;               // +0x07
    uint8_t coronaSizeDiv15;    // +0x08 (scaled by / 15.0f in original)
    uint8_t shadowSizeParam;    // +0x09 (nibble/byte encoding)
    uint8_t r;                  // +0x0A
    uint8_t g;                  // +0x0B
    uint8_t b;                  // +0x0C
    uint8_t lightId;            // +0x0D (0..20 index into m_aLightStates)
    uint8_t padE[2];            // +0x0E
};
static_assert(sizeof(IvfLightDummy) == 0x10, "IvfLightDummy must be 16 bytes");

struct IvfExtraPart {
    RwFrame* frame;             // +0x00
    uint8_t type;               // +0x04
    uint8_t id;                 // +0x05
    uint8_t pad6[2];            // +0x06
};
static_assert(sizeof(IvfExtraPart) == 0x08, "IvfExtraPart must be 8 bytes");

struct IvfEmlDummy {
    RwFrame* frame;             // +0x00
    uint8_t partType;           // +0x04
    uint8_t partId;             // +0x05
    uint16_t pad6;              // +0x06
    uint8_t stepIndex;          // +0x08
    uint8_t state;              // +0x09
    uint8_t updated;            // +0x0A
    uint8_t padB;               // +0x0B
    struct EmlLightDef* def;    // +0x0C
    uint32_t elapsedMs;         // +0x10
};
static_assert(sizeof(IvfEmlDummy) == 0x14, "IvfEmlDummy must be 20 bytes");

struct IvfMovSpoiler {
    RwFrame* frame;             // +0x00
    uint8_t partType;           // +0x04
    uint8_t partId;             // +0x05
    uint16_t pad6;              // +0x06
    float openAngleDeg;         // +0x08
    uint32_t animDurationMs;    // +0x0C
    uint32_t animStartTime;     // +0x10
    uint8_t animState;          // +0x14
    uint8_t damaged;            // +0x15
    uint16_t pad16;             // +0x16
};
static_assert(sizeof(IvfMovSpoiler) == 0x18, "IvfMovSpoiler must be 24 bytes");

struct IvfHubEntry {
    RwFrame* frame;             // +0x00
    uint32_t pad4;              // +0x04
};
static_assert(sizeof(IvfHubEntry) == 0x08, "IvfHubEntry must be 8 bytes");

struct VehicleHierarchyData {
    IvfLightDummy m_aLights[50];        // +0x000
    uint32_t m_nNumLights;              // +0x320
    bool m_bHasLeftBrakeLight;          // +0x324
    bool m_bHasRightBrakeLight;         // +0x325
    uint8_t pad326[2];                  // +0x326
    IvfExtraPart m_aExtras[5];          // +0x328
    EmlVehicleEntry* m_pEmlEntry;       // +0x350
    IvfEmlDummy m_aEmlLights[16];       // +0x354
    RwFrame* m_pSteerFrame;             // +0x494
    uint32_t pad498;                    // +0x498
    float m_fSteerAngleFactor;          // +0x49C
    IvfMovSpoiler m_aSpoilers[3];       // +0x4A0
    IvfHubEntry m_aHubs[6];             // +0x4E8
};
static_assert(offsetof(VehicleHierarchyData, m_nNumLights) == 0x320);
static_assert(offsetof(VehicleHierarchyData, m_bHasLeftBrakeLight) == 0x324);
static_assert(offsetof(VehicleHierarchyData, m_bHasRightBrakeLight) == 0x325);
static_assert(offsetof(VehicleHierarchyData, m_aExtras) == 0x328);
static_assert(offsetof(VehicleHierarchyData, m_pEmlEntry) == 0x350);
static_assert(offsetof(VehicleHierarchyData, m_aEmlLights) == 0x354);
static_assert(offsetof(VehicleHierarchyData, m_pSteerFrame) == 0x494);
static_assert(offsetof(VehicleHierarchyData, m_fSteerAngleFactor) == 0x49C);
static_assert(offsetof(VehicleHierarchyData, m_aSpoilers) == 0x4A0);
static_assert(offsetof(VehicleHierarchyData, m_aHubs) == 0x4E8);
static_assert(sizeof(VehicleHierarchyData) == 0x518, "VehicleHierarchyData must be 0x518 (1304) bytes");

class VehicleExtendedData {
public:
    CVehicle* m_pVehicle;               // +0x00
    uint8_t m_aLightStates[21];         // +0x04
    uint8_t pad19[3];                   // +0x19
    bool m_bHighBeam;                   // +0x1C
    bool m_bFogLights;                  // +0x1D
    uint8_t m_nRightTurnLight;          // +0x1E
    uint8_t m_nLeftTurnLight;           // +0x1F
    bool m_bLightsOn;                   // +0x20
    bool m_bSirenInitialized;           // +0x21
    uint16_t pad22;                     // +0x22
    uint32_t m_nTurnLightStartTime;     // +0x24
    VehicleHierarchyData* m_pHierarchy; // +0x28
    uint8_t m_nNumCustomColors;         // +0x2C
    uint8_t pad2D[3];                   // +0x2D
    CRGBA* m_pCustomColors;             // +0x30

    explicit VehicleExtendedData(CVehicle* vehicle)
        : m_pVehicle(vehicle)
        , m_aLightStates{}
        , pad19{}
        , m_bHighBeam(false)
        , m_bFogLights(false)
        , m_nRightTurnLight(0)
        , m_nLeftTurnLight(0)
        , m_bLightsOn(false)
        , m_bSirenInitialized(false)
        , pad22(0)
        , m_nTurnLightStartTime(0)
        , m_pHierarchy(new VehicleHierarchyData{})
        , m_nNumCustomColors(0)
        , pad2D{}
        , m_pCustomColors(nullptr)
    {}

    ~VehicleExtendedData() {
        delete m_pHierarchy;
        m_pHierarchy = nullptr;
        delete[] m_pCustomColors;
        m_pCustomColors = nullptr;
    }
};
static_assert(offsetof(VehicleExtendedData, m_aLightStates) == 0x04);
static_assert(offsetof(VehicleExtendedData, m_bHighBeam) == 0x1C);
static_assert(offsetof(VehicleExtendedData, m_bFogLights) == 0x1D);
static_assert(offsetof(VehicleExtendedData, m_nRightTurnLight) == 0x1E);
static_assert(offsetof(VehicleExtendedData, m_nLeftTurnLight) == 0x1F);
static_assert(offsetof(VehicleExtendedData, m_bLightsOn) == 0x20);
static_assert(offsetof(VehicleExtendedData, m_bSirenInitialized) == 0x21);
static_assert(offsetof(VehicleExtendedData, m_nTurnLightStartTime) == 0x24);
static_assert(offsetof(VehicleExtendedData, m_pHierarchy) == 0x28);
static_assert(offsetof(VehicleExtendedData, m_nNumCustomColors) == 0x2C);
static_assert(offsetof(VehicleExtendedData, m_pCustomColors) == 0x30);
static_assert(sizeof(VehicleExtendedData) == 0x34, "VehicleExtendedData must be 0x34 (52) bytes");
#pragma pack(pop)

inline plugin::VehicleExtendedData<VehicleExtendedData> g_VehicleData;

inline VehicleExtendedData& GetVehicleData(CVehicle* vehicle) {
    return g_VehicleData.Get(vehicle);
}
