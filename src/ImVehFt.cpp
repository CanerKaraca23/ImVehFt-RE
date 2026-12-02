#include "ImVehFt.h"
#include "CFile.h"
#include "TextureManager.h"
#include "ImVehFtDecals.h"
#include "EmergencyLights.h"
#include "LicensePlates.h"
#include "VehicleHierarchy.h"
#include "VehicleLights.h"
#include "VehicleMaterials.h"
#include "VehicleData.h"
#include "CarColors.h"
#include <Windows.h>

namespace ImVehFt {

namespace {
    plugin::CdeclEvent<plugin::AddressList<0x53BC21, plugin::H_CALL>, plugin::PRIORITY_AFTER, plugin::ArgPickNone, void()> g_ShutdownEvent;
}

void __cdecl Shutdown() {
    EmergencyLights::Shutdown();
    CarColors::Shutdown();
    if (!CFile::IsSaRenderInstalled())
        ImVehFtDecals::Shutdown();
}

void Initialise() {
    CFile::WriteLog("This file was created by ImVehFt.asi\nCurrent plugin version: 2.1.1\n");
    CFile::WriteLog("Reading ImVehFt.ini...");

    VehicleLights::g_bSampFix = GetPrivateProfileIntA("MAIN", "SAMP_fix", 0, CFile::MakePluginPath("ImVehFt\\ImVehFt.ini")) != 0;
    VehicleLights::g_bDisableBeamShape = GetPrivateProfileIntA("MAIN", "disable_beam_shape", 1, CFile::MakePluginPath("ImVehFt\\ImVehFt.ini")) != 0;
    VehicleLights::g_nTurnLightsDelayMs = GetPrivateProfileIntA("MAIN", "turnlights_delay", 500, CFile::MakePluginPath("ImVehFt\\ImVehFt.ini"));
    VehicleLights::g_nTurnLightsDoubleDelayMs = 2 * VehicleLights::g_nTurnLightsDelayMs;

    VehicleLights::g_nKeyFog = GetPrivateProfileIntA("CONTROL", "key_fog", 74, CFile::MakePluginPath("ImVehFt\\ImVehFt.ini"));
    VehicleLights::g_nKeyTurnL = GetPrivateProfileIntA("CONTROL", "key_turnl_l", 90, CFile::MakePluginPath("ImVehFt\\ImVehFt.ini"));
    VehicleLights::g_nKeyTurnR = GetPrivateProfileIntA("CONTROL", "key_turnl_r", 67, CFile::MakePluginPath("ImVehFt\\ImVehFt.ini"));
    VehicleLights::g_nKeyTurnHazard = GetPrivateProfileIntA("CONTROL", "key_turnl_2", 88, CFile::MakePluginPath("ImVehFt\\ImVehFt.ini"));
    VehicleLights::g_nKeyTurnOff = GetPrivateProfileIntA("CONTROL", "key_turnl_0", 16, CFile::MakePluginPath("ImVehFt\\ImVehFt.ini"));
    VehicleLights::g_nKeyHeadlight = GetPrivateProfileIntA("CONTROL", "key_headlight", 71, CFile::MakePluginPath("ImVehFt\\ImVehFt.ini"));

    CFile::WriteLog("Finished.");
    CFile::WriteLog("Making ImVehFt memory patches...");

    plugin::patch::SetPointer(0x4C8415, reinterpret_cast<void*>(&VehicleMaterials::RenderMaterialCB));
    plugin::patch::RedirectCall(0x6D6617, reinterpret_cast<void*>(&VehicleLights::ProcessVehicleHook));
    plugin::patch::RedirectCall(0x5B8FFD, reinterpret_cast<void*>(&VehicleMaterials::LoadTextures));
    plugin::patch::RedirectCall(0x6D6494, reinterpret_cast<void*>(&VehicleLights::PreRenderHook));
    plugin::patch::RedirectCall(0x53BFCC, reinterpret_cast<void*>(&VehicleLights::WeatherHook));
    plugin::patch::RedirectCall(0x6D6A58, reinterpret_cast<void*>(&VehicleHierarchy::SetupModelHook));

    plugin::Events::drawMenuBackgroundEvent += VehicleMaterials::DrawMenuLogo;

    plugin::patch::RedirectJump(0x5D5BC7, reinterpret_cast<void*>(&VehicleMaterials::GrungeLoadHook1));
    plugin::patch::RedirectJump(0x5D5C1E, reinterpret_cast<void*>(&VehicleMaterials::GrungeLoadHook2));
    plugin::patch::RedirectJump(0x5D5AD1, reinterpret_cast<void*>(&VehicleMaterials::GrungeUnloadHook));

    plugin::patch::RedirectJump(0x6E198E, reinterpret_cast<void*>(&VehicleLights::BrakeCondHook));
    plugin::patch::RedirectJump(0x6E18DA, reinterpret_cast<void*>(&VehicleLights::BrakeSpeedCmpHook));
    plugin::patch::RedirectJump(0x6E1A2D, reinterpret_cast<void*>(&VehicleLights::BrakeCoronaCallHook));

    plugin::patch::Nop(0x5D5BFD, 3);
    plugin::patch::Nop(0x5D5D3D, 5);
    plugin::patch::Nop(0x6E18E5, 6);
    plugin::patch::Nop(0x6E28E7, 5);
    plugin::patch::SetUChar(0x6E1D4F, 2);
    plugin::patch::Nop(0x4C900D, 5);

    plugin::patch::SetPointer(0x85C5F4, reinterpret_cast<void*>(&VehicleMaterials::CreateClumpInstance));
    plugin::patch::SetPointer(0x4C9148, reinterpret_cast<void*>(&VehicleMaterials::MoveObjectsCB));

    if (!VehicleLights::g_bSampFix) {
        plugin::patch::SetUChar(0x6FDF47, 3);
        plugin::patch::RedirectCall(0x6FDED6, reinterpret_cast<void*>(&LicensePlates::CreatePlateRaster));
        plugin::patch::RedirectCall(0x6FDF10, reinterpret_cast<void*>(&LicensePlates::RenderPlateHook));
        plugin::Events::initGameEvent += LicensePlates::LoadPlateTextures;
    }

    plugin::patch::RedirectJump(0x6AB350, reinterpret_cast<void*>(&EmergencyLights::SirenCheckHook));
    plugin::patch::Nop(0x6AB355, 5);

    g_ShutdownEvent += Shutdown;

    plugin::patch::RedirectCall(0x6F3AED, reinterpret_cast<void*>(&EmergencyLights::SirenDisableHook1));
    plugin::patch::Nop(0x6F3AF2, 1);

    plugin::patch::RedirectCall(0x6F3973, reinterpret_cast<void*>(&EmergencyLights::SirenDisableHook2));
    plugin::patch::Nop(0x6F3978, 7);

    plugin::patch::RedirectCall(0x6E174B, reinterpret_cast<void*>(&EmergencyLights::HeadLightShadowHook));
    plugin::patch::RedirectCall(0x6E175E, reinterpret_cast<void*>(&EmergencyLights::HeadLightShadowHook));
    plugin::patch::RedirectCall(0x6E173C, reinterpret_cast<void*>(&EmergencyLights::SingleLightShadowHook));
    plugin::patch::RedirectCall(0x6E1773, reinterpret_cast<void*>(&EmergencyLights::SingleLightShadowHook));

    plugin::patch::RedirectJump(0x6E27E6, reinterpret_cast<void*>(&EmergencyLights::PointLightsHookTrampoline));

    if (VehicleLights::g_bDisableBeamShape) {
        plugin::patch::Nop(0x6A2ED3, 12);
        plugin::patch::Nop(0x6A2EEB, 12);
        plugin::patch::Nop(0x6BDE73, 18);
    }

    plugin::patch::RedirectCall(0x6E0DF7, reinterpret_cast<void*>(&EmergencyLights::RegisterCoronaHook));
    CFile::WriteLog("Finished.");

    if (!CFile::IsSaRenderInstalled()) {
        TextureManager::PatchTxdRead();
        ImVehFtDecals::Initialise();
    }

    CFile::WriteLog("Registering vehicle plugin...");
    // g_VehicleData is already instantiated and hooked via plugin::VehicleExtendedData<VehicleExtendedData>
    CFile::WriteLog("Finished (registered vehicle plugin %d)", 0);
}

} // namespace ImVehFt
