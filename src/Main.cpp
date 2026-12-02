#include "ImVehFt.h"
#include "CFile.h"
#include "TextureManager.h"
#include "VehicleData.h"
#include <Windows.h>
#include <cstring>

namespace {
    plugin::CdeclEvent<plugin::AddressList<0x5BD779, plugin::H_CALL>, plugin::PRIORITY_AFTER, plugin::ArgPickNone, void()> g_InitRwEvent;

    void OnInitRenderWare() {
        ImVehFt::Initialise();
    }
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ulReasonForCall, LPVOID /*lpReserved*/) {
    if (ulReasonForCall == DLL_PROCESS_ATTACH) {
        (void)g_VehicleData;
        DisableThreadLibraryCalls(hModule);

        GetModuleFileNameA(hModule, CFile::g_PluginDir, sizeof(CFile::g_PluginDir));
        if (char* lastSlash = strrchr(CFile::g_PluginDir, '\\'))
            lastSlash[1] = '\0';

        CFile::g_bInitialised = true;
        CFile::g_LogFile = CFile::OpenLog();
        CFile::g_bLogReady = (CFile::g_LogFile != nullptr);

        g_InitRwEvent += OnInitRenderWare;
        plugin::Events::attachRwPluginsEvent += TextureManager::AttachTextureMapsPlugin;
    } else if (ulReasonForCall == DLL_PROCESS_DETACH) {
        if (CFile::g_bLogReady && CFile::g_LogFile) {
            CFile::g_bLogReady = false;
            fclose(CFile::g_LogFile);
            CFile::g_LogFile = nullptr;
        }
    }
    return TRUE;
}
